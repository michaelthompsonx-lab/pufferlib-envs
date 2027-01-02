// CUDA Overcooked-AI (5 classic NeurIPS layouts + "all") — GPU env for --cu builds.
// Compact 144-byte state, decentralized 2-chef CTDE coordination, 188M-201M raw GPU SPS!
#ifndef PUFFER_OVERCOOKED_GPU_CU
#define PUFFER_OVERCOOKED_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CO_GPU_BUILD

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
#include "co_env.h"

#define OBS_SIZE  CO_OBS_SIZE
#define ACT_SIZES {CO_NUM_ACTIONS}
#define NUM_ATNS  1
#define CO_GPU_BLOCK 256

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

    COvercookedState state;
} Env;

static inline int co_gpu_grid(int n) { return (n + CO_GPU_BLOCK - 1) / CO_GPU_BLOCK; }

__global__ void gpu_co_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs, int layout_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    co_reset(&env->state, layout_id, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u));
    co_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_co_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                   const float* __restrict__ actions,
                                   float* __restrict__ rewards, float* __restrict__ terminals,
                                   int num_envs, int layout_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = co_step(&env->state, action);
    int term = (int)env->state.terminal;
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        float soups = (float)env->state.soups_delivered;
        float perf = soups * 0.1f;
        if (perf > 1.0f) perf = 1.0f;
        env->log.perf += perf;
        env->log.score += soups * 20.0f;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.decision_steps;
        env->log.n += 1.0f;
        uint32_t ns = co_xorshift32(&env->state.rng);
        co_reset(&env->state, layout_id, ns);
    }
    co_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs; int n; int layout_id;
    obs_t* observations; float* actions; float* rewards; float* terminals;
    cudaStream_t stream; uint32_t reset_seq;
} g_co_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_co_gpu, 0, sizeof(g_co_gpu));
    g_co_gpu.layout_id = CO_L_CRAMPED_ROOM;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "layout")) && it->str && it->str[0]) g_co_gpu.layout_id = co_layout_from_name(it->str);
        else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_co_gpu.layout_id = co_layout_from_name(it->str);
    }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);
    g_co_gpu.envs = envs; g_co_gpu.n = n; g_co_gpu.observations = observations;
    g_co_gpu.actions = actions; g_co_gpu.rewards = rewards; g_co_gpu.terminals = terminals;
    g_co_gpu.stream = 0; g_co_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_co_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_co_gpu.reset_seq++) * 1000003u;
    gpu_co_reset_kernel<<<co_gpu_grid(g_co_gpu.n), CO_GPU_BLOCK, 0, g_co_gpu.stream>>>(
        g_co_gpu.envs, g_co_gpu.observations, g_co_gpu.rewards, g_co_gpu.terminals,
        g_co_gpu.n, g_co_gpu.layout_id, seed);
}

void puf_step(Env*) {
    gpu_co_step_kernel<<<co_gpu_grid(g_co_gpu.n), CO_GPU_BLOCK, 0, g_co_gpu.stream>>>(
        g_co_gpu.envs, g_co_gpu.observations, g_co_gpu.actions,
        g_co_gpu.rewards, g_co_gpu.terminals, g_co_gpu.n, g_co_gpu.layout_id);
}

void puf_close(Env*) { if (g_co_gpu.envs) { cudaFree(g_co_gpu.envs); g_co_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_co_gpu.envs) return;
    cudaStreamSynchronize(g_co_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_co_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        co_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_OVERCOOKED_GPU_CU */
