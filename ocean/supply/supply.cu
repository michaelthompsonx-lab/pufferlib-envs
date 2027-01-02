// CUDA Multi-Echelon Supply Chain & Inventory Control — GPU env for --cu builds.
#ifndef PUFFER_SUPPLY_GPU_CU
#define PUFFER_SUPPLY_GPU_CU
#define PUF_BACKEND PUF_GPU
#define PUF_ENV_ACTION_MASK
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
#include "csup_env.h"

#define OBS_SIZE  CSUP_OBS_SIZE
#define ACT_SIZES {CSUP_NUM_ACTIONS}
#define NUM_ATNS  1
#define CSUP_GPU_BLOCK 256

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
typedef struct Env { Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CSupState state; } Env;
static inline int csup_gpu_grid(int n) { return (n + CSUP_GPU_BLOCK - 1) / CSUP_GPU_BLOCK; }

__device__ __forceinline__ void gpu_sup_write_obs_bf16(const CSupState* st, obs_t* dst) {
    float tmp[OBS_SIZE]; csup_write_obs(st, tmp);
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = __float2bfloat16(tmp[i]);
}
__device__ __forceinline__ void gpu_sup_write_mask(unsigned char* mask, int idx, uint32_t legal) {
    if (!mask) return;
    unsigned char* dst = mask + (size_t)idx * CSUP_NUM_ACTIONS;
    for (int a = 0; a < CSUP_NUM_ACTIONS; a++) dst[a] = (unsigned char)((legal >> a) & 1u);
}
__global__ void gpu_sup_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, unsigned char* __restrict__ action_mask, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; csup_reset(&env->state, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), scen_id);
    gpu_sup_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_sup_write_mask(action_mask, idx, csup_legal_mask(&env->state));
    rewards[idx] = 0.0f; terminals[idx] = 0.0f;
}
__global__ void gpu_sup_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, unsigned char* __restrict__ action_mask, const float* __restrict__ actions, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = csup_step(&env->state, action); int term = (int)env->state.done;
    rewards[idx] = r; terminals[idx] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += csup_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)(env->state.tick * 4); env->log.n += 1.0f;
        csup_reset(&env->state, csup_rng_next(&env->state.rng_state), scen_id);
    }
    gpu_sup_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_sup_write_mask(action_mask, idx, csup_legal_mask(&env->state));
}

static struct { Env* envs; int n; int scen_id; obs_t* observations; unsigned char* action_mask; float* actions; float* rewards; float* terminals; cudaStream_t stream; uint32_t reset_seq; } g_sup_gpu;
Env* puf_vec_create(int n, Dict* env_kwargs, obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_sup_gpu, 0, sizeof(g_sup_gpu)); g_sup_gpu.scen_id = CSUP_SCEN_BEER_GAME;
    if (env_kwargs) { DictItem* it; if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_sup_gpu.scen_id = csup_scen_from_name(it->str); else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_sup_gpu.scen_id = csup_scen_from_name(it->str); }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env)); for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL; cudaMalloc((void**)&envs, (size_t)n * sizeof(Env)); cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice); free(host_envs);
    g_sup_gpu.envs = envs; g_sup_gpu.n = n; g_sup_gpu.observations = observations; g_sup_gpu.actions = actions; g_sup_gpu.rewards = rewards; g_sup_gpu.terminals = terminals; g_sup_gpu.stream = 0; g_sup_gpu.reset_seq = 1;
    return envs;
}
void puf_bind_stream(cudaStream_t stream) { g_sup_gpu.stream = stream; }
void puf_bind_action_mask(unsigned char* mask) { g_sup_gpu.action_mask = mask; }
void puf_init(Env*, Dict*) {}
void puf_reset(Env*) { uint32_t seed = 20000u + (g_sup_gpu.reset_seq++) * 1000003u; gpu_sup_reset_kernel<<<csup_gpu_grid(g_sup_gpu.n), CSUP_GPU_BLOCK, 0, g_sup_gpu.stream>>>(g_sup_gpu.envs, g_sup_gpu.observations, g_sup_gpu.action_mask, g_sup_gpu.rewards, g_sup_gpu.terminals, g_sup_gpu.n, g_sup_gpu.scen_id, seed); }
void puf_step(Env*) { gpu_sup_step_kernel<<<csup_gpu_grid(g_sup_gpu.n), CSUP_GPU_BLOCK, 0, g_sup_gpu.stream>>>(g_sup_gpu.envs, g_sup_gpu.observations, g_sup_gpu.action_mask, g_sup_gpu.actions, g_sup_gpu.rewards, g_sup_gpu.terminals, g_sup_gpu.n, g_sup_gpu.scen_id); }
void puf_close(Env*) { if (g_sup_gpu.envs) { cudaFree(g_sup_gpu.envs); g_sup_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_sup_gpu.envs) return;
    cudaStreamSynchronize(g_sup_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_sup_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        csup_render_state(&h->state);
    }
    free(h);
}
#endif
