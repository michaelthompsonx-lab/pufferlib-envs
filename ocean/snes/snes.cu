// CUDA Hardware SNES Emulator (WDC 65C816 + S-PPU + 8-ch DMA + LoROM/HiROM) — GPU env for --cu builds.
// Supports any real external .sfc/.smc ROM via --env.rom=/path/to/smw.sfc or SNES_ROM_PATH,
// with shared read-only 6 MB GPU ROM across all parallel SNES consoles, or built-in 65C816 native ROM.
#ifndef PUFFER_SNES_GPU_CU
#define PUFFER_SNES_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CSNES_GPU_BUILD

#include <cuda_bf16.h>
#include <cuda_runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"
#endif

typedef __nv_bfloat16 obs_t;
#include "pufferenv.h"
#include "csnes_env.h"

#define OBS_SIZE  CSNES_OBS_SIZE
#define ACT_SIZES {CSNES_NUM_ACTIONS}
#define NUM_ATNS  1
#define CSNES_GPU_BLOCK 128

struct Log {
    float perf;
    float score;
    float episode_return;
    float episode_length;
    float n;
};

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

typedef struct Env {
    Log log;
    Agent agents[1];
    int num_agents;
    int tag;
    int boundary_reached;
    unsigned int rng;

    CSnesState state;
} Env;

static inline int csnes_gpu_grid(int n) { return (n + CSNES_GPU_BLOCK - 1) / CSNES_GPU_BLOCK; }

__global__ void gpu_snes_reset_kernel(Env* __restrict__ envs, const CSnesRom* __restrict__ rom,
                                      obs_t* __restrict__ observations,
                                      float* __restrict__ rewards, float* __restrict__ terminals,
                                      int num_envs, uint32_t seed, uint8_t profile, uint8_t frameskip) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    csnes_reset(&env->state, rom, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), profile, frameskip);
    csnes_extract_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_snes_step_kernel(Env* __restrict__ envs, const CSnesRom* __restrict__ rom,
                                     obs_t* __restrict__ observations,
                                     const float* __restrict__ actions,
                                     float* __restrict__ rewards, float* __restrict__ terminals,
                                     int num_envs) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    int term = 0;
    float r = csnes_step(&env->state, rom, action, &term);
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        uint16_t sc = csnes_wram16(&env->state, 0x0C);
        uint16_t bdg = csnes_wram16(&env->state, 0x0E);
        env->log.perf += (env->state.profile == CSNES_PROF_BUILTIN) ? ((float)bdg / 8.0f) : (env->state.ep_return > 0.0f ? 1.0f : 0.0f);
        env->log.score += (float)sc;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t ns = csnes_xorshift32(&env->state.rng);
        csnes_reset(&env->state, rom, ns, env->state.profile, env->state.frameskip);
    }
    csnes_extract_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs;
    CSnesRom* d_rom;
    int n;
    uint8_t profile;
    uint8_t frameskip;
    obs_t* observations;
    float* actions;
    float* rewards;
    float* terminals;
    cudaStream_t stream;
    uint32_t reset_seq;
} g_snes_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_snes_gpu, 0, sizeof(g_snes_gpu));
    g_snes_gpu.frameskip = 4;

    CSnesRom* h_rom = (CSnesRom*)calloc(1, sizeof(CSnesRom));
    const char* rom_path = getenv("SNES_ROM_PATH");
    uint8_t prof = CSNES_PROF_GENERIC;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(env_kwargs, "profile")) && it->str && it->str[0]) prof = csnes_profile_from_name(it->str);
    }
    if (!rom_path || !rom_path[0] || !csnes_load_snes_file(rom_path, h_rom)) {
        csnes_build_builtin_rom(h_rom);
        g_snes_gpu.profile = CSNES_PROF_BUILTIN;
    } else {
        g_snes_gpu.profile = (prof == CSNES_PROF_BUILTIN) ? CSNES_PROF_GENERIC : prof;
    }
    cudaMalloc((void**)&g_snes_gpu.d_rom, sizeof(CSnesRom));
    cudaMemcpy(g_snes_gpu.d_rom, h_rom, sizeof(CSnesRom), cudaMemcpyHostToDevice);
    free(h_rom);

    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) {
        host_envs[i].num_agents = 1;
        host_envs[i].rng = (unsigned int)(i + 1);
    }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);

    g_snes_gpu.envs = envs;
    g_snes_gpu.n = n;
    g_snes_gpu.observations = observations;
    g_snes_gpu.actions = actions;
    g_snes_gpu.rewards = rewards;
    g_snes_gpu.terminals = terminals;
    g_snes_gpu.stream = 0;
    g_snes_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_snes_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 4000u + (g_snes_gpu.reset_seq++) * 1000003u;
    gpu_snes_reset_kernel<<<csnes_gpu_grid(g_snes_gpu.n), CSNES_GPU_BLOCK, 0, g_snes_gpu.stream>>>(
        g_snes_gpu.envs, g_snes_gpu.d_rom, g_snes_gpu.observations,
        g_snes_gpu.rewards, g_snes_gpu.terminals, g_snes_gpu.n, seed,
        g_snes_gpu.profile, g_snes_gpu.frameskip);
}

void puf_step(Env*) {
    gpu_snes_step_kernel<<<csnes_gpu_grid(g_snes_gpu.n), CSNES_GPU_BLOCK, 0, g_snes_gpu.stream>>>(
        g_snes_gpu.envs, g_snes_gpu.d_rom, g_snes_gpu.observations, g_snes_gpu.actions,
        g_snes_gpu.rewards, g_snes_gpu.terminals, g_snes_gpu.n);
}

void puf_close(Env*) {
    if (g_snes_gpu.envs) { cudaFree(g_snes_gpu.envs); g_snes_gpu.envs = NULL; }
    if (g_snes_gpu.d_rom) { cudaFree(g_snes_gpu.d_rom); g_snes_gpu.d_rom = NULL; }
}

#include "render.h"
void puf_render(Env*) {
    if (!g_snes_gpu.envs || g_snes_gpu.n < 1) return;
    if (g_snes_gpu.stream) cudaStreamSynchronize(g_snes_gpu.stream);
    static CSnesRom* s_rom = NULL;
    if (!s_rom && g_snes_gpu.d_rom) { s_rom = (CSnesRom*)malloc(sizeof(CSnesRom)); cudaMemcpy(s_rom, g_snes_gpu.d_rom, sizeof(CSnesRom), cudaMemcpyDeviceToHost); }
    Env* h = (Env*)malloc(sizeof(Env)); if (!h) return;
    cudaMemcpy(h, g_snes_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    csnes_render_state(&h->state, s_rom);
    free(h);
}

#endif /* PUFFER_SNES_GPU_CU */
