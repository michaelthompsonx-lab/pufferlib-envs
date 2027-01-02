// CUDA Cluster / GPU DAG Scheduling & Datacenter Thermal Control — GPU env for --cu builds.
#ifndef PUFFER_K8S_GPU_CU
#define PUFFER_K8S_GPU_CU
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
#include "ck8s_env.h"

#define OBS_SIZE  CK8S_OBS_SIZE
#define ACT_SIZES {CK8S_NUM_ACTIONS}
#define NUM_ATNS  1
#define CK8S_GPU_BLOCK 256

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
typedef struct Env { Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CK8sState state; } Env;
static inline int ck8s_gpu_grid(int n) { return (n + CK8S_GPU_BLOCK - 1) / CK8S_GPU_BLOCK; }

__device__ __forceinline__ void gpu_k8s_write_obs_bf16(const CK8sState* st, obs_t* dst) {
    float tmp[OBS_SIZE]; ck8s_write_obs(st, tmp);
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = __float2bfloat16(tmp[i]);
}
__device__ __forceinline__ void gpu_k8s_write_mask(unsigned char* mask, int idx, uint64_t legal) {
    if (!mask) return;
    unsigned char* dst = mask + (size_t)idx * CK8S_NUM_ACTIONS;
    for (int a = 0; a < CK8S_NUM_ACTIONS; a++) dst[a] = (unsigned char)((legal >> a) & 1ULL);
}
__global__ void gpu_k8s_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, unsigned char* __restrict__ action_mask, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; ck8s_reset(&env->state, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), scen_id);
    gpu_k8s_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_k8s_write_mask(action_mask, idx, ck8s_legal_mask(&env->state));
    rewards[idx] = 0.0f; terminals[idx] = 0.0f;
}
__global__ void gpu_k8s_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations, unsigned char* __restrict__ action_mask, const float* __restrict__ actions, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = ck8s_step(&env->state, action); int term = (int)env->state.done;
    rewards[idx] = r; terminals[idx] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += ck8s_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.tick; env->log.n += 1.0f;
        ck8s_reset(&env->state, ck8s_rng_next(&env->state.rng_state), scen_id);
    }
    gpu_k8s_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_k8s_write_mask(action_mask, idx, ck8s_legal_mask(&env->state));
}

static struct { Env* envs; int n; int scen_id; obs_t* observations; unsigned char* action_mask; float* actions; float* rewards; float* terminals; cudaStream_t stream; uint32_t reset_seq; } g_k8s_gpu;
Env* puf_vec_create(int n, Dict* env_kwargs, obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_k8s_gpu, 0, sizeof(g_k8s_gpu)); g_k8s_gpu.scen_id = CK8S_SCEN_GPU_DAG;
    if (env_kwargs) { DictItem* it; if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_k8s_gpu.scen_id = ck8s_scen_from_name(it->str); else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_k8s_gpu.scen_id = ck8s_scen_from_name(it->str); }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env)); for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL; cudaMalloc((void**)&envs, (size_t)n * sizeof(Env)); cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice); free(host_envs);
    g_k8s_gpu.envs = envs; g_k8s_gpu.n = n; g_k8s_gpu.observations = observations; g_k8s_gpu.actions = actions; g_k8s_gpu.rewards = rewards; g_k8s_gpu.terminals = terminals; g_k8s_gpu.stream = 0; g_k8s_gpu.reset_seq = 1;
    return envs;
}
void puf_bind_stream(cudaStream_t stream) { g_k8s_gpu.stream = stream; }
void puf_bind_action_mask(unsigned char* mask) { g_k8s_gpu.action_mask = mask; }
void puf_init(Env*, Dict*) {}
void puf_reset(Env*) { uint32_t seed = 16000u + (g_k8s_gpu.reset_seq++) * 1000003u; gpu_k8s_reset_kernel<<<ck8s_gpu_grid(g_k8s_gpu.n), CK8S_GPU_BLOCK, 0, g_k8s_gpu.stream>>>(g_k8s_gpu.envs, g_k8s_gpu.observations, g_k8s_gpu.action_mask, g_k8s_gpu.rewards, g_k8s_gpu.terminals, g_k8s_gpu.n, g_k8s_gpu.scen_id, seed); }
void puf_step(Env*) { gpu_k8s_step_kernel<<<ck8s_gpu_grid(g_k8s_gpu.n), CK8S_GPU_BLOCK, 0, g_k8s_gpu.stream>>>(g_k8s_gpu.envs, g_k8s_gpu.observations, g_k8s_gpu.action_mask, g_k8s_gpu.actions, g_k8s_gpu.rewards, g_k8s_gpu.terminals, g_k8s_gpu.n, g_k8s_gpu.scen_id); }
void puf_close(Env*) { if (g_k8s_gpu.envs) { cudaFree(g_k8s_gpu.envs); g_k8s_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_k8s_gpu.envs) return;
    cudaStreamSynchronize(g_k8s_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_k8s_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        ck8s_render_state(&h->state);
    }
    free(h);
}
#endif
