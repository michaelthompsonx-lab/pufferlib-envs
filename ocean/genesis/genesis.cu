// CUDA Hardware Sega Genesis / Mega Drive Emulator (Motorola 68000 + VDP) — GPU env for --cu builds.
// Shared read-only 4 MB GPU ROM across all parallel Genesis consoles, or built-in assembled 68000 ROM.
#ifndef PUFFER_GENESIS_GPU_CU
#define PUFFER_GENESIS_GPU_CU
#define PUF_BACKEND PUF_GPU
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
#include "cgen_env.h"

#define OBS_SIZE  CGEN_OBS_SIZE
#define ACT_SIZES {CGEN_NUM_ACTIONS}
#define NUM_ATNS  1
#define CGEN_GPU_BLOCK 128

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
typedef struct Env { Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CGenState state; } Env;
static inline int cgen_gpu_grid(int n) { return (n + CGEN_GPU_BLOCK - 1) / CGEN_GPU_BLOCK; }

__device__ __forceinline__ void gpu_gen_write_obs_bf16(const CGenState* st, const CGenRom* rom, obs_t* dst) {
    float tmp[OBS_SIZE]; cgen_write_obs(st, rom, tmp);
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = __float2bfloat16(tmp[i]);
}
__global__ void gpu_gen_reset_kernel(Env* __restrict__ envs, const CGenRom* __restrict__ rom, obs_t* __restrict__ observations, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, uint32_t seed, int profile_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cgen_reset(&env->state, rom, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), profile_id);
    gpu_gen_write_obs_bf16(&env->state, rom, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f; terminals[idx] = 0.0f;
}
__global__ void gpu_gen_step_kernel(Env* __restrict__ envs, const CGenRom* __restrict__ rom, obs_t* __restrict__ observations, const float* __restrict__ actions, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int profile_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cgen_step(&env->state, rom, action); int term = (int)env->state.done;
    rewards[idx] = r; terminals[idx] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += cgen_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.steps; env->log.n += 1.0f;
        uint32_t x = env->state.rng_state; x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        cgen_reset(&env->state, rom, x ? x : 1u, profile_id);
    }
    gpu_gen_write_obs_bf16(&env->state, rom, observations + (size_t)idx * OBS_SIZE);
}

static struct { Env* envs; CGenRom* d_rom; int n; int profile_id; obs_t* observations; float* actions; float* rewards; float* terminals; cudaStream_t stream; uint32_t reset_seq; } g_gen_gpu;
Env* puf_vec_create(int n, Dict* env_kwargs, obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_gen_gpu, 0, sizeof(g_gen_gpu));
    CGenRom* h_rom = (CGenRom*)calloc(1, sizeof(CGenRom));
    const char* rom_path = getenv("GENESIS_ROM_PATH");
    int prof = CGEN_PROF_SONIC1;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(env_kwargs, "profile")) && it->str && it->str[0]) prof = cgen_profile_from_name(it->str);
    }
    cgen_load_rom_file(h_rom, rom_path);
    g_gen_gpu.profile_id = prof;
    cudaMalloc((void**)&g_gen_gpu.d_rom, sizeof(CGenRom));
    cudaMemcpy(g_gen_gpu.d_rom, h_rom, sizeof(CGenRom), cudaMemcpyHostToDevice);
    free(h_rom);

    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL; cudaMalloc((void**)&envs, (size_t)n * sizeof(Env)); cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice); free(host_envs);
    g_gen_gpu.envs = envs; g_gen_gpu.n = n; g_gen_gpu.observations = observations; g_gen_gpu.actions = actions; g_gen_gpu.rewards = rewards; g_gen_gpu.terminals = terminals; g_gen_gpu.stream = 0; g_gen_gpu.reset_seq = 1;
    return envs;
}
void puf_bind_stream(cudaStream_t stream) { g_gen_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}
void puf_reset(Env*) { uint32_t seed = 18000u + (g_gen_gpu.reset_seq++) * 1000003u; gpu_gen_reset_kernel<<<cgen_gpu_grid(g_gen_gpu.n), CGEN_GPU_BLOCK, 0, g_gen_gpu.stream>>>(g_gen_gpu.envs, g_gen_gpu.d_rom, g_gen_gpu.observations, g_gen_gpu.rewards, g_gen_gpu.terminals, g_gen_gpu.n, seed, g_gen_gpu.profile_id); }
void puf_step(Env*) { gpu_gen_step_kernel<<<cgen_gpu_grid(g_gen_gpu.n), CGEN_GPU_BLOCK, 0, g_gen_gpu.stream>>>(g_gen_gpu.envs, g_gen_gpu.d_rom, g_gen_gpu.observations, g_gen_gpu.actions, g_gen_gpu.rewards, g_gen_gpu.terminals, g_gen_gpu.n, g_gen_gpu.profile_id); }
void puf_close(Env*) { if (g_gen_gpu.envs) { cudaFree(g_gen_gpu.envs); g_gen_gpu.envs = NULL; } if (g_gen_gpu.d_rom) { cudaFree(g_gen_gpu.d_rom); g_gen_gpu.d_rom = NULL; } }
#include "render.h"
void puf_render(Env*) {
    if (!g_gen_gpu.envs || g_gen_gpu.n < 1) return;
    if (g_gen_gpu.stream) cudaStreamSynchronize(g_gen_gpu.stream);
    static CGenRom* s_rom = NULL;
    if (!s_rom && g_gen_gpu.d_rom) { s_rom = (CGenRom*)malloc(sizeof(CGenRom)); cudaMemcpy(s_rom, g_gen_gpu.d_rom, sizeof(CGenRom), cudaMemcpyDeviceToHost); }
    Env* h = (Env*)malloc(sizeof(Env)); if (!h) return;
    cudaMemcpy(h, g_gen_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    cgen_render_state(&h->state, s_rom);
    free(h);
}
#endif
