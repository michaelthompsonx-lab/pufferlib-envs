// CUDA Dota 2 1v1 Solo Mid (OpenAI Five Shadow Fiend Mirror) — GPU env for --cu builds.
// Exact integer lane geometry, Shadowraze Q/W/E + stacks, Necromastery souls, tower aggro, runes, legal masks!
#ifndef PUFFER_DOTA1V1_GPU_CU
#define PUFFER_DOTA1V1_GPU_CU

#define PUF_BACKEND PUF_GPU
#define PUF_ENV_ACTION_MASK
#define CD1_GPU_BUILD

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
#include "cd1_env.h"

#define OBS_SIZE  CD1_OBS_SIZE
#define ACT_SIZES {CD1_NUM_ACTIONS}
#define NUM_ATNS  1
#define CD1_GPU_BLOCK 256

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

    CDota1v1State state;
} Env;

static inline int cd1_gpu_grid(int n) { return (n + CD1_GPU_BLOCK - 1) / CD1_GPU_BLOCK; }

__device__ __forceinline__ void gpu_d1_write_mask(unsigned char* mask, int idx, uint32_t legal) {
    if (!mask) return;
    unsigned char* dst = mask + (size_t)idx * CD1_NUM_ACTIONS;
    #pragma unroll
    for (int a = 0; a < CD1_NUM_ACTIONS; a++) {
        dst[a] = (unsigned char)((legal >> a) & 1u);
    }
}

__global__ void gpu_d1_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                    unsigned char* __restrict__ action_mask,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cd1_reset(&env->state, scen_id, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u));
    cd1_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_d1_write_mask(action_mask, idx, env->state.legal_mask);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_d1_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                   unsigned char* __restrict__ action_mask,
                                   const float* __restrict__ actions,
                                   float* __restrict__ rewards, float* __restrict__ terminals,
                                   int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cd1_step(&env->state, action);
    int term = (int)env->state.terminal;
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        float score = (float)(env->state.hero[0].cs + env->state.hero[0].denies + env->state.hero[0].kills * 10);
        env->log.perf += (float)env->state.won;
        env->log.score += score;
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f;
        env->log.episode_length += (float)env->state.tick;
        env->log.n += 1.0f;
        uint32_t ns = cd1_xorshift32(&env->state.rng);
        cd1_reset(&env->state, scen_id, ns);
    }
    cd1_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_d1_write_mask(action_mask, idx, env->state.legal_mask);
}

static struct {
    Env* envs; int n; int scen_id;
    obs_t* observations; unsigned char* action_mask; float* actions; float* rewards; float* terminals;
    cudaStream_t stream; uint32_t reset_seq;
} g_d1_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_d1_gpu, 0, sizeof(g_d1_gpu));
    g_d1_gpu.scen_id = CD1_SCEN_SF_STANDARD;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_d1_gpu.scen_id = cd1_scen_from_name(it->str);
        else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_d1_gpu.scen_id = cd1_scen_from_name(it->str);
    }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);
    g_d1_gpu.envs = envs; g_d1_gpu.n = n; g_d1_gpu.observations = observations;
    g_d1_gpu.actions = actions; g_d1_gpu.rewards = rewards; g_d1_gpu.terminals = terminals;
    g_d1_gpu.stream = 0; g_d1_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_d1_gpu.stream = stream; }
void puf_bind_action_mask(unsigned char* mask) { g_d1_gpu.action_mask = mask; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_d1_gpu.reset_seq++) * 1000003u;
    gpu_d1_reset_kernel<<<cd1_gpu_grid(g_d1_gpu.n), CD1_GPU_BLOCK, 0, g_d1_gpu.stream>>>(
        g_d1_gpu.envs, g_d1_gpu.observations, g_d1_gpu.action_mask,
        g_d1_gpu.rewards, g_d1_gpu.terminals, g_d1_gpu.n, g_d1_gpu.scen_id, seed);
}

void puf_step(Env*) {
    gpu_d1_step_kernel<<<cd1_gpu_grid(g_d1_gpu.n), CD1_GPU_BLOCK, 0, g_d1_gpu.stream>>>(
        g_d1_gpu.envs, g_d1_gpu.observations, g_d1_gpu.action_mask,
        g_d1_gpu.actions, g_d1_gpu.rewards, g_d1_gpu.terminals, g_d1_gpu.n, g_d1_gpu.scen_id);
}

void puf_close(Env*) { if (g_d1_gpu.envs) { cudaFree(g_d1_gpu.envs); g_d1_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_d1_gpu.envs) return;
    cudaStreamSynchronize(g_d1_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_d1_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        cd1_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_DOTA1V1_GPU_CU */
