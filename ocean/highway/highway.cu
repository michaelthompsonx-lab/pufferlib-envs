// CUDA Highway-Env / MetaDrive Autonomous Driving Suite (5 scenarios + "all") — GPU env for --cu builds.
// 2D continuous bicycle physics, IDM traffic, 2-disc collision, 32-ray analytical lidar!
#ifndef PUFFER_HIGHWAY_GPU_CU
#define PUFFER_HIGHWAY_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CHW_GPU_BUILD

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
#include "chw_env.h"

#define OBS_SIZE  CHW_OBS_SIZE
#define ACT_SIZES {1, 1}
#define NUM_ATNS  CHW_NUM_ACTIONS
#define CHW_GPU_BLOCK 256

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

    CHighwayState state;
} Env;

static inline int chw_gpu_grid(int n) { return (n + CHW_GPU_BLOCK - 1) / CHW_GPU_BLOCK; }

__global__ void gpu_hw_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    chw_reset(&env->state, scen_id, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u));
    chw_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_hw_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                   const float* __restrict__ actions,
                                   float* __restrict__ rewards, float* __restrict__ terminals,
                                   int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    float steer = actions[(size_t)idx * NUM_ATNS + 0];
    float accel = actions[(size_t)idx * NUM_ATNS + 1];
    float r = chw_step(&env->state, steer, accel);
    int term = (int)env->state.terminal;
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        float prog = chw_clampf(env->state.progress, 0.0f, 1.0f);
        float avg_spd = env->state.tick ? (env->state.mean_speed / (float)env->state.tick) : 0.0f;
        env->log.perf += env->state.arrived ? 1.0f : prog;
        env->log.score += avg_spd;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.tick;
        env->log.n += 1.0f;
        uint32_t ns = chw_xorshift32(&env->state.rng);
        chw_reset(&env->state, scen_id, ns);
    }
    chw_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs; int n; int scen_id;
    obs_t* observations; float* actions; float* rewards; float* terminals;
    cudaStream_t stream; uint32_t reset_seq;
} g_hw_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_hw_gpu, 0, sizeof(g_hw_gpu));
    g_hw_gpu.scen_id = CHW_SCEN_HIGHWAY;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_hw_gpu.scen_id = chw_scen_from_name(it->str);
        else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_hw_gpu.scen_id = chw_scen_from_name(it->str);
    }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);
    g_hw_gpu.envs = envs; g_hw_gpu.n = n; g_hw_gpu.observations = observations;
    g_hw_gpu.actions = actions; g_hw_gpu.rewards = rewards; g_hw_gpu.terminals = terminals;
    g_hw_gpu.stream = 0; g_hw_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_hw_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_hw_gpu.reset_seq++) * 1000003u;
    gpu_hw_reset_kernel<<<chw_gpu_grid(g_hw_gpu.n), CHW_GPU_BLOCK, 0, g_hw_gpu.stream>>>(
        g_hw_gpu.envs, g_hw_gpu.observations, g_hw_gpu.rewards, g_hw_gpu.terminals,
        g_hw_gpu.n, g_hw_gpu.scen_id, seed);
}

void puf_step(Env*) {
    gpu_hw_step_kernel<<<chw_gpu_grid(g_hw_gpu.n), CHW_GPU_BLOCK, 0, g_hw_gpu.stream>>>(
        g_hw_gpu.envs, g_hw_gpu.observations, g_hw_gpu.actions,
        g_hw_gpu.rewards, g_hw_gpu.terminals, g_hw_gpu.n, g_hw_gpu.scen_id);
}

void puf_close(Env*) { if (g_hw_gpu.envs) { cudaFree(g_hw_gpu.envs); g_hw_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_hw_gpu.envs) return;
    cudaStreamSynchronize(g_hw_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_hw_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        chw_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_HIGHWAY_GPU_CU */
