// CUDA CityLearn/EnergyPlus Smart Building HVAC + Battery Microgrid (6D Continuous) — GPU env for --cu builds.
#ifndef PUFFER_HVAC_GPU_CU
#define PUFFER_HVAC_GPU_CU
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
#include "chvc_env.h"

#define OBS_SIZE  CHVC_OBS_SIZE
#define ACT_SIZES {1, 1, 1, 1, 1, 1}
#define NUM_ATNS  CHVC_NUM_ACTIONS
#define CHVC_GPU_BLOCK 256

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
typedef struct Env { Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CHvcState state; } Env;
static inline int chvc_gpu_grid(int n) { return (n + CHVC_GPU_BLOCK - 1) / CHVC_GPU_BLOCK; }

__device__ __forceinline__ void gpu_hvc_write_obs_bf16(const CHvcState* st, obs_t* dst) {
    float tmp[OBS_SIZE]; chvc_write_obs(st, tmp);
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = __float2bfloat16(tmp[i]);
}
__global__ void gpu_hvc_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; chvc_reset(&env->state, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), scen_id);
    gpu_hvc_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f; terminals[idx] = 0.0f;
}
__global__ void gpu_hvc_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, const float* __restrict__ actions, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx];
    float r = chvc_step(&env->state, actions + (size_t)idx * NUM_ATNS); int term = (int)env->state.done;
    rewards[idx] = r; terminals[idx] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += chvc_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.tick; env->log.n += 1.0f;
        chvc_reset(&env->state, chvc_rng_next(&env->state.rng_state), scen_id);
    }
    gpu_hvc_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct { Env* envs; int n; int scen_id; obs_t* observations; float* actions; float* rewards; float* terminals; cudaStream_t stream; uint32_t reset_seq; } g_hvc_gpu;
Env* puf_vec_create(int n, Dict* env_kwargs, obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_hvc_gpu, 0, sizeof(g_hvc_gpu)); g_hvc_gpu.scen_id = CHVC_SCEN_SUMMER_PEAK;
    if (env_kwargs) { DictItem* it; if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_hvc_gpu.scen_id = chvc_scen_from_name(it->str); else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_hvc_gpu.scen_id = chvc_scen_from_name(it->str); }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env)); for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL; cudaMalloc((void**)&envs, (size_t)n * sizeof(Env)); cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice); free(host_envs);
    g_hvc_gpu.envs = envs; g_hvc_gpu.n = n; g_hvc_gpu.observations = observations; g_hvc_gpu.actions = actions; g_hvc_gpu.rewards = rewards; g_hvc_gpu.terminals = terminals; g_hvc_gpu.stream = 0; g_hvc_gpu.reset_seq = 1;
    return envs;
}
void puf_bind_stream(cudaStream_t stream) { g_hvc_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}
void puf_reset(Env*) { uint32_t seed = 28000u + (g_hvc_gpu.reset_seq++) * 1000003u; gpu_hvc_reset_kernel<<<chvc_gpu_grid(g_hvc_gpu.n), CHVC_GPU_BLOCK, 0, g_hvc_gpu.stream>>>(g_hvc_gpu.envs, g_hvc_gpu.observations, g_hvc_gpu.rewards, g_hvc_gpu.terminals, g_hvc_gpu.n, g_hvc_gpu.scen_id, seed); }
void puf_step(Env*) { gpu_hvc_step_kernel<<<chvc_gpu_grid(g_hvc_gpu.n), CHVC_GPU_BLOCK, 0, g_hvc_gpu.stream>>>(g_hvc_gpu.envs, g_hvc_gpu.observations, g_hvc_gpu.actions, g_hvc_gpu.rewards, g_hvc_gpu.terminals, g_hvc_gpu.n, g_hvc_gpu.scen_id); }
void puf_close(Env*) { if (g_hvc_gpu.envs) { cudaFree(g_hvc_gpu.envs); g_hvc_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_hvc_gpu.envs) return;
    cudaStreamSynchronize(g_hvc_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_hvc_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        chvc_render_state(&h->state);
    }
    free(h);
}
#endif
