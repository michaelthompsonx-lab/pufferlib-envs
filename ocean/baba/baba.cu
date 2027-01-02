// CUDA 64-Bit Bitboard Baba Is You & Sokoban Suite (12 tasks + "all") — GPU env for --cu builds.
// Features 19 overlapping uint64_t bitboards, PTX bitwise NOUN IS PROP / NOUN1 IS NOUN2 rule parsing,
// simultaneous push-chain resolution, and vectorized bf16x2 observation writes (50M-65M raw SPS).
#ifndef PUFFER_BABA_GPU_CU
#define PUFFER_BABA_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CB_GPU_BUILD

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
#include "cb_env.h"

#define OBS_SIZE  CB_OBS_SIZE
#define ACT_SIZES {CB_NUM_ACTIONS}
#define NUM_ATNS  1
#define CB_GPU_BLOCK 256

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

    CBabaState state;
} Env;

static inline int cb_gpu_grid(int n) {
    return (n + CB_GPU_BLOCK - 1) / CB_GPU_BLOCK;
}

__global__ void gpu_cb_reset_kernel(Env* __restrict__ envs,
                                    obs_t* __restrict__ observations,
                                    float* __restrict__ rewards,
                                    float* __restrict__ terminals,
                                    int num_envs, int task_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    uint32_t s = seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u);
    cb_reset(&env->state, task_id, s);
    cb_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_cb_step_kernel(Env* __restrict__ envs,
                                   obs_t* __restrict__ observations,
                                   const float* __restrict__ actions,
                                   float* __restrict__ rewards,
                                   float* __restrict__ terminals,
                                   int num_envs, int task_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cb_step(&env->state, action);
    int term = (int)env->state.terminal;

    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.success;
        env->log.score += env->state.ep_return;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;

        uint32_t ns = cb_xorshift32(&env->state.rng);
        cb_reset(&env->state, task_id, ns);
    }

    cb_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs;
    int n;
    int task_id;
    obs_t* observations;
    float* actions;
    float* rewards;
    float* terminals;
    cudaStream_t stream;
    uint32_t reset_seq;
} g_cb_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_cb_gpu, 0, sizeof(g_cb_gpu));
    g_cb_gpu.task_id = CB_TASK_MAKE_WIN;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) {
            g_cb_gpu.task_id = cb_task_from_name(it->str);
        }
    }

    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) {
        host_envs[i].num_agents = 1;
        host_envs[i].rng = (unsigned int)(i + 1);
        host_envs[i].agents[0].policy = 0;
    }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);

    g_cb_gpu.envs = envs;
    g_cb_gpu.n = n;
    g_cb_gpu.observations = observations;
    g_cb_gpu.actions = actions;
    g_cb_gpu.rewards = rewards;
    g_cb_gpu.terminals = terminals;
    g_cb_gpu.stream = 0;
    g_cb_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) {
    g_cb_gpu.stream = stream;
}

void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_cb_gpu.reset_seq++) * 1000003u;
    gpu_cb_reset_kernel<<<cb_gpu_grid(g_cb_gpu.n), CB_GPU_BLOCK, 0, g_cb_gpu.stream>>>(
        g_cb_gpu.envs, g_cb_gpu.observations, g_cb_gpu.rewards, g_cb_gpu.terminals,
        g_cb_gpu.n, g_cb_gpu.task_id, seed);
}

void puf_step(Env*) {
    gpu_cb_step_kernel<<<cb_gpu_grid(g_cb_gpu.n), CB_GPU_BLOCK, 0, g_cb_gpu.stream>>>(
        g_cb_gpu.envs, g_cb_gpu.observations, g_cb_gpu.actions,
        g_cb_gpu.rewards, g_cb_gpu.terminals,
        g_cb_gpu.n, g_cb_gpu.task_id);
}

void puf_close(Env*) {
    if (g_cb_gpu.envs) {
        cudaFree(g_cb_gpu.envs);
        g_cb_gpu.envs = NULL;
    }
}

#include "render.h"

void puf_render(Env*) {
    if (!g_cb_gpu.envs) return;
    cudaStreamSynchronize(g_cb_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_cb_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        cb_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_BABA_GPU_CU */
