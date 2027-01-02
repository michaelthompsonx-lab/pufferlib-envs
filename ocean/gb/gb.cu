// CUDA Hardware Game Boy Emulator (Sharp SM83 + DMG PPU/Timer/Joypad/DMA + MBC0/1/2/3/5) — GPU env for --cu builds.
// Supports any real external .gb ROM via --env.rom=/path/to/pokemon_red.gb or GB_ROM_PATH,
// with shared read-only GPU ROM across all parallel Game Boys, or built-in assembled SM83 ROM.
#ifndef PUFFER_GB_GPU_CU
#define PUFFER_GB_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CGB_GPU_BUILD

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
#include "cgb_env.h"

#define OBS_SIZE  CGB_OBS_SIZE
#define ACT_SIZES {CGB_NUM_ACTIONS}
#define NUM_ATNS  1
#define CGB_GPU_BLOCK 128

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

    CGbState state;
} Env;

static inline int cgb_gpu_grid(int n) { return (n + CGB_GPU_BLOCK - 1) / CGB_GPU_BLOCK; }

__global__ void gpu_gb_reset_kernel(Env* __restrict__ envs, const CGbRom* __restrict__ rom,
                                    obs_t* __restrict__ observations,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs, uint32_t seed, uint8_t profile, uint8_t frameskip) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cgb_reset(&env->state, rom, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), profile, frameskip);
    cgb_extract_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_gb_step_kernel(Env* __restrict__ envs, const CGbRom* __restrict__ rom,
                                   obs_t* __restrict__ observations,
                                   const float* __restrict__ actions,
                                   float* __restrict__ rewards, float* __restrict__ terminals,
                                   int num_envs) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    int term = 0;
    float r = cgb_step(&env->state, rom, action, &term);
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        uint16_t sc = (uint16_t)env->state.wram[0x0006] | ((uint16_t)env->state.wram[0x0007] << 8);
        env->log.perf += (env->state.profile == CGB_PROF_BUILTIN) ? (float)env->state.wram[0x0009] / 8.0f : (env->state.ep_return > 0.0f ? 1.0f : 0.0f);
        env->log.score += (float)sc;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t ns = cgb_xorshift32(&env->state.rng);
        cgb_reset(&env->state, rom, ns, env->state.profile, env->state.frameskip);
    }
    cgb_extract_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs;
    CGbRom* d_rom;
    int n;
    uint8_t profile;
    uint8_t frameskip;
    obs_t* observations;
    float* actions;
    float* rewards;
    float* terminals;
    cudaStream_t stream;
    uint32_t reset_seq;
} g_gb_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_gb_gpu, 0, sizeof(g_gb_gpu));
    g_gb_gpu.frameskip = 4;

    CGbRom* h_rom = (CGbRom*)calloc(1, sizeof(CGbRom));
    const char* rom_path = getenv("GB_ROM_PATH");
    uint8_t prof = CGB_PROF_GENERIC;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(env_kwargs, "profile")) && it->str && it->str[0]) prof = cgb_profile_from_name(it->str);
    }
    if (!rom_path || !rom_path[0] || !cgb_load_gb_file(rom_path, h_rom)) {
        cgb_build_builtin_rom(h_rom);
        g_gb_gpu.profile = CGB_PROF_BUILTIN;
    } else {
        g_gb_gpu.profile = (prof == CGB_PROF_BUILTIN) ? CGB_PROF_GENERIC : prof;
    }
    cudaMalloc((void**)&g_gb_gpu.d_rom, sizeof(CGbRom));
    cudaMemcpy(g_gb_gpu.d_rom, h_rom, sizeof(CGbRom), cudaMemcpyHostToDevice);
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

    g_gb_gpu.envs = envs;
    g_gb_gpu.n = n;
    g_gb_gpu.observations = observations;
    g_gb_gpu.actions = actions;
    g_gb_gpu.rewards = rewards;
    g_gb_gpu.terminals = terminals;
    g_gb_gpu.stream = 0;
    g_gb_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_gb_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 2000u + (g_gb_gpu.reset_seq++) * 1000003u;
    gpu_gb_reset_kernel<<<cgb_gpu_grid(g_gb_gpu.n), CGB_GPU_BLOCK, 0, g_gb_gpu.stream>>>(
        g_gb_gpu.envs, g_gb_gpu.d_rom, g_gb_gpu.observations,
        g_gb_gpu.rewards, g_gb_gpu.terminals, g_gb_gpu.n, seed,
        g_gb_gpu.profile, g_gb_gpu.frameskip);
}

void puf_step(Env*) {
    gpu_gb_step_kernel<<<cgb_gpu_grid(g_gb_gpu.n), CGB_GPU_BLOCK, 0, g_gb_gpu.stream>>>(
        g_gb_gpu.envs, g_gb_gpu.d_rom, g_gb_gpu.observations, g_gb_gpu.actions,
        g_gb_gpu.rewards, g_gb_gpu.terminals, g_gb_gpu.n);
}

void puf_close(Env*) {
    if (g_gb_gpu.envs) { cudaFree(g_gb_gpu.envs); g_gb_gpu.envs = NULL; }
    if (g_gb_gpu.d_rom) { cudaFree(g_gb_gpu.d_rom); g_gb_gpu.d_rom = NULL; }
}

#include "render.h"
void puf_render(Env*) {
    if (!g_gb_gpu.envs || g_gb_gpu.n < 1) return;
    if (g_gb_gpu.stream) cudaStreamSynchronize(g_gb_gpu.stream);
    static CGbRom* s_rom = NULL;
    if (!s_rom && g_gb_gpu.d_rom) { s_rom = (CGbRom*)malloc(sizeof(CGbRom)); cudaMemcpy(s_rom, g_gb_gpu.d_rom, sizeof(CGbRom), cudaMemcpyDeviceToHost); }
    Env* h = (Env*)malloc(sizeof(Env)); if (!h) return;
    cudaMemcpy(h, g_gb_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    cgb_render_state(&h->state, s_rom);
    free(h);
}

#endif /* PUFFER_GB_GPU_CU */
