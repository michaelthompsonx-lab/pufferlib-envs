// CUDA MicroRTS & Lux AI Full RTS Suite (4 scenarios + "all") — GPU env for --cu builds.
#ifndef PUFFER_RTS_GPU_CU
#define PUFFER_RTS_GPU_CU

#define PUF_BACKEND PUF_GPU
#define PUF_ENV_ACTION_MASK
#define CRTS_GPU_BUILD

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
#include "crts_env.h"

#define OBS_SIZE  CRTS_OBS_SIZE
#define ACT_SIZES {CRTS_NUM_ACTIONS}
#define NUM_ATNS  1
#define CRTS_GPU_BLOCK 256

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

    CRtsState state;
} Env;

static inline int crts_gpu_grid(int n) { return (n + CRTS_GPU_BLOCK - 1) / CRTS_GPU_BLOCK; }

__device__ __forceinline__ void gpu_rts_write_mask(unsigned char* mask, int idx, uint32_t legal) {
    if (!mask) return;
    unsigned char* dst = mask + (size_t)idx * CRTS_NUM_ACTIONS;
    #pragma unroll
    for (int a = 0; a < CRTS_NUM_ACTIONS; a++) {
        dst[a] = (unsigned char)((legal >> a) & 1u);
    }
}

__global__ void gpu_rts_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                     unsigned char* __restrict__ action_mask,
                                     float* __restrict__ rewards, float* __restrict__ terminals,
                                     int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    crts_reset(&env->state, scen_id, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u));
    crts_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_rts_write_mask(action_mask, idx, env->state.legal_mask);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_rts_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                    unsigned char* __restrict__ action_mask,
                                    const float* __restrict__ actions,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = crts_step(&env->state, action);
    int term = (int)env->state.terminal;
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.won;
        env->log.score += (float)(env->state.harvested_total + env->state.units_killed * 3);
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f;
        env->log.episode_length += (float)env->state.tick;
        env->log.n += 1.0f;
        uint32_t ns = crts_xorshift32(&env->state.rng);
        crts_reset(&env->state, scen_id, ns);
    }
    crts_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_rts_write_mask(action_mask, idx, env->state.legal_mask);
}

static struct {
    Env* envs; int n; int scen_id;
    obs_t* observations; unsigned char* action_mask; float* actions; float* rewards; float* terminals;
    cudaStream_t stream; uint32_t reset_seq;
} g_rts_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_rts_gpu, 0, sizeof(g_rts_gpu));
    g_rts_gpu.scen_id = CRTS_SCEN_BASES_WORKERS;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_rts_gpu.scen_id = crts_scen_from_name(it->str);
        else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_rts_gpu.scen_id = crts_scen_from_name(it->str);
    }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);
    g_rts_gpu.envs = envs; g_rts_gpu.n = n; g_rts_gpu.observations = observations;
    g_rts_gpu.actions = actions; g_rts_gpu.rewards = rewards; g_rts_gpu.terminals = terminals;
    g_rts_gpu.stream = 0; g_rts_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_rts_gpu.stream = stream; }
void puf_bind_action_mask(unsigned char* mask) { g_rts_gpu.action_mask = mask; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_rts_gpu.reset_seq++) * 1000003u;
    gpu_rts_reset_kernel<<<crts_gpu_grid(g_rts_gpu.n), CRTS_GPU_BLOCK, 0, g_rts_gpu.stream>>>(
        g_rts_gpu.envs, g_rts_gpu.observations, g_rts_gpu.action_mask,
        g_rts_gpu.rewards, g_rts_gpu.terminals, g_rts_gpu.n, g_rts_gpu.scen_id, seed);
}

void puf_step(Env*) {
    gpu_rts_step_kernel<<<crts_gpu_grid(g_rts_gpu.n), CRTS_GPU_BLOCK, 0, g_rts_gpu.stream>>>(
        g_rts_gpu.envs, g_rts_gpu.observations, g_rts_gpu.action_mask,
        g_rts_gpu.actions, g_rts_gpu.rewards, g_rts_gpu.terminals, g_rts_gpu.n, g_rts_gpu.scen_id);
}

void puf_close(Env*) { if (g_rts_gpu.envs) { cudaFree(g_rts_gpu.envs); g_rts_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_rts_gpu.envs) return;
    cudaStreamSynchronize(g_rts_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_rts_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        crts_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_RTS_GPU_CU */
