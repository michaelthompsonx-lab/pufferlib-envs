// CUDA Hardware NES Emulator (Ricoh 2A03 6502 + 2C02 PPU + iNES Mappers 0/1/2/3/4) — GPU env for --cu builds.
// Supports any real external .nes ROM via --env.rom=/path/to/game.nes or NES_ROM_PATH,
// with shared read-only GPU ROM across all parallel consoles, or built-in assembled 6502 ROM.
#ifndef PUFFER_NES_GPU_CU
#define PUFFER_NES_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CNES_GPU_BUILD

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
#include "cnes_env.h"

#define OBS_SIZE  CNES_OBS_SIZE
#define ACT_SIZES {CNES_NUM_ACTIONS}
#define NUM_ATNS  1
#define CNES_GPU_BLOCK 128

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

    CNesState state;
} Env;

static inline int cnes_gpu_grid(int n) { return (n + CNES_GPU_BLOCK - 1) / CNES_GPU_BLOCK; }

static inline int puf_nes_gpu_profile(const char* s) {
    if (!s || !s[0]) return -1;
    if (strcmp(s, "smb") == 0 || strcmp(s, "mario") == 0) return CNES_PROF_SMB;
    if (strcmp(s, "zelda") == 0) return CNES_PROF_ZELDA;
    if (strcmp(s, "tetris") == 0) return CNES_PROF_TETRIS;
    if (strcmp(s, "generic") == 0) return CNES_PROF_GENERIC;
    if (strcmp(s, "builtin") == 0) return CNES_PROF_BUILTIN;
    return -1;
}

__global__ void gpu_nes_reset_kernel(Env* __restrict__ envs, const CNesRom* __restrict__ rom,
                                     obs_t* __restrict__ observations,
                                     float* __restrict__ rewards, float* __restrict__ terminals,
                                     int num_envs, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cnes_reset(&env->state, rom, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u));
    cnes_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_nes_step_kernel(Env* __restrict__ envs, const CNesRom* __restrict__ rom,
                                    obs_t* __restrict__ observations,
                                    const float* __restrict__ actions,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cnes_step(&env->state, rom, action);
    int term = (int)env->state.terminal;
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.won;
        env->log.score += (float)env->state.score;
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t ns = cnes_xorshift32(&env->state.rng);
        cnes_reset(&env->state, rom, ns);
    }
    cnes_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs;
    CNesRom* d_rom;
    int n;
    obs_t* observations;
    float* actions;
    float* rewards;
    float* terminals;
    cudaStream_t stream;
    uint32_t reset_seq;
} g_nes_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_nes_gpu, 0, sizeof(g_nes_gpu));

    CNesRom* h_rom = (CNesRom*)calloc(1, sizeof(CNesRom));
    const char* rom_path = getenv("NES_ROM_PATH");
    int prof = -1;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(env_kwargs, "profile")) && it->str && it->str[0]) prof = puf_nes_gpu_profile(it->str);
    }
    if (!rom_path || !rom_path[0] || !cnes_load_ines_file(h_rom, rom_path, prof)) {
        cnes_build_builtin_rom(h_rom);
    }
    cudaMalloc((void**)&g_nes_gpu.d_rom, sizeof(CNesRom));
    cudaMemcpy(g_nes_gpu.d_rom, h_rom, sizeof(CNesRom), cudaMemcpyHostToDevice);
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

    g_nes_gpu.envs = envs;
    g_nes_gpu.n = n;
    g_nes_gpu.observations = observations;
    g_nes_gpu.actions = actions;
    g_nes_gpu.rewards = rewards;
    g_nes_gpu.terminals = terminals;
    g_nes_gpu.stream = 0;
    g_nes_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_nes_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_nes_gpu.reset_seq++) * 1000003u;
    gpu_nes_reset_kernel<<<cnes_gpu_grid(g_nes_gpu.n), CNES_GPU_BLOCK, 0, g_nes_gpu.stream>>>(
        g_nes_gpu.envs, g_nes_gpu.d_rom, g_nes_gpu.observations,
        g_nes_gpu.rewards, g_nes_gpu.terminals, g_nes_gpu.n, seed);
}

void puf_step(Env*) {
    gpu_nes_step_kernel<<<cnes_gpu_grid(g_nes_gpu.n), CNES_GPU_BLOCK, 0, g_nes_gpu.stream>>>(
        g_nes_gpu.envs, g_nes_gpu.d_rom, g_nes_gpu.observations, g_nes_gpu.actions,
        g_nes_gpu.rewards, g_nes_gpu.terminals, g_nes_gpu.n);
}

void puf_close(Env*) {
    if (g_nes_gpu.envs) { cudaFree(g_nes_gpu.envs); g_nes_gpu.envs = NULL; }
    if (g_nes_gpu.d_rom) { cudaFree(g_nes_gpu.d_rom); g_nes_gpu.d_rom = NULL; }
}

#include "render.h"
void puf_render(Env*) {
    if (!g_nes_gpu.envs || g_nes_gpu.n < 1) return;
    if (g_nes_gpu.stream) cudaStreamSynchronize(g_nes_gpu.stream);
    static CNesRom* s_rom = NULL;
    if (!s_rom && g_nes_gpu.d_rom) { s_rom = (CNesRom*)malloc(sizeof(CNesRom)); cudaMemcpy(s_rom, g_nes_gpu.d_rom, sizeof(CNesRom), cudaMemcpyDeviceToHost); }
    Env* h = (Env*)malloc(sizeof(Env)); if (!h) return;
    cudaMemcpy(h, g_nes_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    cnes_render_state(&h->state, s_rom);
    free(h);
}

#endif /* PUFFER_NES_GPU_CU */
