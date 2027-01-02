// CUDA Hardware Game Boy Advance Emulator (ARM7TDMI ARM+Thumb + DMA0-3 + Timers + HLE BIOS) — GPU env for --cu builds.
// Supports any real external .gba ROM via --env.rom=/path/to/pokemon_emerald.gba or GBA_ROM_PATH,
// with shared read-only 32 MB GPU ROM across all parallel GBAs, or built-in assembled ARM+Thumb ROM.
#ifndef PUFFER_GBA_GPU_CU
#define PUFFER_GBA_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CGBA_GPU_BUILD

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
#include "cgba_env.h"

#define OBS_SIZE  CGBA_OBS_SIZE
#define ACT_SIZES {CGBA_NUM_ACTIONS}
#define NUM_ATNS  1
#define CGBA_GPU_BLOCK 128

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

    CGbaState state;
} Env;

static inline int cgba_gpu_grid(int n) { return (n + CGBA_GPU_BLOCK - 1) / CGBA_GPU_BLOCK; }

__global__ void gpu_gba_reset_kernel(Env* __restrict__ envs, const CGbaRom* __restrict__ rom,
                                     obs_t* __restrict__ observations,
                                     float* __restrict__ rewards, float* __restrict__ terminals,
                                     int num_envs, uint32_t seed, uint8_t profile, uint8_t frameskip) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cgba_reset(&env->state, rom, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), profile, frameskip);
    cgba_extract_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_gba_step_kernel(Env* __restrict__ envs, const CGbaRom* __restrict__ rom,
                                    obs_t* __restrict__ observations,
                                    const float* __restrict__ actions,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    int term = 0;
    float r = cgba_step(&env->state, rom, action, &term);
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        uint32_t sc = cgba_rd32_le(env->state.iwram, 0x18);
        uint32_t bdg = cgba_rd32_le(env->state.iwram, 0x1C);
        env->log.perf += (env->state.profile == CGBA_PROF_BUILTIN) ? ((float)bdg / 8.0f) : (env->state.ep_return > 0.0f ? 1.0f : 0.0f);
        env->log.score += (float)sc;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t ns = cgba_xorshift32(&env->state.rng);
        cgba_reset(&env->state, rom, ns, env->state.profile, env->state.frameskip);
    }
    cgba_extract_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs;
    CGbaRom* d_rom;
    int n;
    uint8_t profile;
    uint8_t frameskip;
    obs_t* observations;
    float* actions;
    float* rewards;
    float* terminals;
    cudaStream_t stream;
    uint32_t reset_seq;
} g_gba_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_gba_gpu, 0, sizeof(g_gba_gpu));
    g_gba_gpu.frameskip = 4;

    CGbaRom* h_rom = (CGbaRom*)calloc(1, sizeof(CGbaRom));
    const char* rom_path = getenv("GBA_ROM_PATH");
    uint8_t prof = CGBA_PROF_GENERIC;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(env_kwargs, "profile")) && it->str && it->str[0]) prof = cgba_profile_from_name(it->str);
    }
    if (!rom_path || !rom_path[0] || !cgba_load_gba_file(rom_path, h_rom)) {
        cgba_build_builtin_rom(h_rom);
        g_gba_gpu.profile = CGBA_PROF_BUILTIN;
    } else {
        g_gba_gpu.profile = (prof == CGBA_PROF_BUILTIN) ? CGBA_PROF_GENERIC : prof;
    }
    cudaMalloc((void**)&g_gba_gpu.d_rom, sizeof(CGbaRom));
    cudaMemcpy(g_gba_gpu.d_rom, h_rom, sizeof(CGbaRom), cudaMemcpyHostToDevice);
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

    g_gba_gpu.envs = envs;
    g_gba_gpu.n = n;
    g_gba_gpu.observations = observations;
    g_gba_gpu.actions = actions;
    g_gba_gpu.rewards = rewards;
    g_gba_gpu.terminals = terminals;
    g_gba_gpu.stream = 0;
    g_gba_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_gba_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 3000u + (g_gba_gpu.reset_seq++) * 1000003u;
    gpu_gba_reset_kernel<<<cgba_gpu_grid(g_gba_gpu.n), CGBA_GPU_BLOCK, 0, g_gba_gpu.stream>>>(
        g_gba_gpu.envs, g_gba_gpu.d_rom, g_gba_gpu.observations,
        g_gba_gpu.rewards, g_gba_gpu.terminals, g_gba_gpu.n, seed,
        g_gba_gpu.profile, g_gba_gpu.frameskip);
}

void puf_step(Env*) {
    gpu_gba_step_kernel<<<cgba_gpu_grid(g_gba_gpu.n), CGBA_GPU_BLOCK, 0, g_gba_gpu.stream>>>(
        g_gba_gpu.envs, g_gba_gpu.d_rom, g_gba_gpu.observations, g_gba_gpu.actions,
        g_gba_gpu.rewards, g_gba_gpu.terminals, g_gba_gpu.n);
}

void puf_close(Env*) {
    if (g_gba_gpu.envs) { cudaFree(g_gba_gpu.envs); g_gba_gpu.envs = NULL; }
    if (g_gba_gpu.d_rom) { cudaFree(g_gba_gpu.d_rom); g_gba_gpu.d_rom = NULL; }
}

#include "render.h"
void puf_render(Env*) {
    if (!g_gba_gpu.envs || g_gba_gpu.n < 1) return;
    if (g_gba_gpu.stream) cudaStreamSynchronize(g_gba_gpu.stream);
    static CGbaRom* s_rom = NULL;
    if (!s_rom && g_gba_gpu.d_rom) { s_rom = (CGbaRom*)malloc(sizeof(CGbaRom)); cudaMemcpy(s_rom, g_gba_gpu.d_rom, sizeof(CGbaRom), cudaMemcpyDeviceToHost); }
    Env* h = (Env*)malloc(sizeof(Env)); if (!h) return;
    cudaMemcpy(h, g_gba_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    cgba_render_state(&h->state, s_rom);
    free(h);
}

#endif /* PUFFER_GBA_GPU_CU */
