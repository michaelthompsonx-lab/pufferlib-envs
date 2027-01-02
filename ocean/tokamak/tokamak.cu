// CUDA Magnetic Confinement Tokamak Fusion Plasma Control (8D Continuous) — GPU env for --cu builds.
#ifndef PUFFER_TOKAMAK_GPU_CU
#define PUFFER_TOKAMAK_GPU_CU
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
#include "ctok_env.h"

#define OBS_SIZE  CTOK_OBS_SIZE
#define ACT_SIZES {1, 1, 1, 1, 1, 1, 1, 1}
#define NUM_ATNS  CTOK_NUM_ACTIONS
#define CTOK_GPU_BLOCK 256

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
typedef struct Env { Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CTokState state; } Env;
static inline int ctok_gpu_grid(int n) { return (n + CTOK_GPU_BLOCK - 1) / CTOK_GPU_BLOCK; }

__device__ __forceinline__ void gpu_tok_write_obs_bf16(const CTokState* st, obs_t* dst) {
    float tmp[OBS_SIZE]; ctok_write_obs(st, tmp);
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = __float2bfloat16(tmp[i]);
}
__global__ void gpu_tok_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; ctok_reset(&env->state, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), scen_id);
    gpu_tok_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f; terminals[idx] = 0.0f;
}
__global__ void gpu_tok_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, const float* __restrict__ actions, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx];
    float r = ctok_step(&env->state, actions + (size_t)idx * NUM_ATNS); int term = (int)env->state.done;
    rewards[idx] = r; terminals[idx] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += ctok_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.tick; env->log.n += 1.0f;
        ctok_reset(&env->state, ctok_rng_next(&env->state.rng_state), scen_id);
    }
    gpu_tok_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct { Env* envs; int n; int scen_id; obs_t* observations; float* actions; float* rewards; float* terminals; cudaStream_t stream; uint32_t reset_seq; } g_tok_gpu;
Env* puf_vec_create(int n, Dict* env_kwargs, obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_tok_gpu, 0, sizeof(g_tok_gpu)); g_tok_gpu.scen_id = CTOK_SCEN_VDE_STABILIZE;
    if (env_kwargs) { DictItem* it; if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_tok_gpu.scen_id = ctok_scen_from_name(it->str); else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_tok_gpu.scen_id = ctok_scen_from_name(it->str); }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env)); for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL; cudaMalloc((void**)&envs, (size_t)n * sizeof(Env)); cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice); free(host_envs);
    g_tok_gpu.envs = envs; g_tok_gpu.n = n; g_tok_gpu.observations = observations; g_tok_gpu.actions = actions; g_tok_gpu.rewards = rewards; g_tok_gpu.terminals = terminals; g_tok_gpu.stream = 0; g_tok_gpu.reset_seq = 1;
    return envs;
}
void puf_bind_stream(cudaStream_t stream) { g_tok_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}
void puf_reset(Env*) { uint32_t seed = 21000u + (g_tok_gpu.reset_seq++) * 1000003u; gpu_tok_reset_kernel<<<ctok_gpu_grid(g_tok_gpu.n), CTOK_GPU_BLOCK, 0, g_tok_gpu.stream>>>(g_tok_gpu.envs, g_tok_gpu.observations, g_tok_gpu.rewards, g_tok_gpu.terminals, g_tok_gpu.n, g_tok_gpu.scen_id, seed); }
void puf_step(Env*) { gpu_tok_step_kernel<<<ctok_gpu_grid(g_tok_gpu.n), CTOK_GPU_BLOCK, 0, g_tok_gpu.stream>>>(g_tok_gpu.envs, g_tok_gpu.observations, g_tok_gpu.actions, g_tok_gpu.rewards, g_tok_gpu.terminals, g_tok_gpu.n, g_tok_gpu.scen_id); }
void puf_close(Env*) { if (g_tok_gpu.envs) { cudaFree(g_tok_gpu.envs); g_tok_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_tok_gpu.envs) return;
    cudaStreamSynchronize(g_tok_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_tok_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        ctok_render_state(&h->state);
    }
    free(h);
}
#endif
