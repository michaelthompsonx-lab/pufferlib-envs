// CUDA DeepMind Melting Pot Social Dilemma Suite (cleanup, harvest, commons, territory + "all") — GPU env for --cu builds.
#ifndef PUFFER_MELTINGPOT_GPU_CU
#define PUFFER_MELTINGPOT_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CMP_GPU_BUILD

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
#include "cmp_env.h"

#define OBS_SIZE  CMP_OBS_SIZE
#define ACT_SIZES {CMP_NUM_ACTIONS}
#define NUM_ATNS  1
#define CMP_GPU_BLOCK 256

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

    CMeltingPotState state;
} Env;

static inline int cmp_gpu_grid(int n) { return (n + CMP_GPU_BLOCK - 1) / CMP_GPU_BLOCK; }

__global__ void gpu_mp_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs, int scen_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cmp_reset(&env->state, scen_id, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u));
    cmp_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_mp_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                   const float* __restrict__ actions,
                                   float* __restrict__ rewards, float* __restrict__ terminals,
                                   int num_envs, int scen_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cmp_step(&env->state, action);
    int term = (int)env->state.terminal;
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        float sc = (float)env->state.apples_eaten;
        float perf = sc / 30.0f;
        if (perf > 1.0f) perf = 1.0f;
        env->log.perf += perf;
        env->log.score += sc;
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f;
        env->log.episode_length += (float)env->state.tick;
        env->log.n += 1.0f;
        uint32_t ns = cmp_xorshift32(&env->state.rng);
        cmp_reset(&env->state, scen_id, ns);
    }
    cmp_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs; int n; int scen_id;
    obs_t* observations; float* actions; float* rewards; float* terminals;
    cudaStream_t stream; uint32_t reset_seq;
} g_mp_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_mp_gpu, 0, sizeof(g_mp_gpu));
    g_mp_gpu.scen_id = CMP_SCEN_CLEANUP;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "scenario")) && it->str && it->str[0]) g_mp_gpu.scen_id = cmp_scen_from_name(it->str);
        else if ((it = dict_find(env_kwargs, "substrate")) && it->str && it->str[0]) g_mp_gpu.scen_id = cmp_scen_from_name(it->str);
        else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_mp_gpu.scen_id = cmp_scen_from_name(it->str);
    }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);
    g_mp_gpu.envs = envs; g_mp_gpu.n = n; g_mp_gpu.observations = observations;
    g_mp_gpu.actions = actions; g_mp_gpu.rewards = rewards; g_mp_gpu.terminals = terminals;
    g_mp_gpu.stream = 0; g_mp_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_mp_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_mp_gpu.reset_seq++) * 1000003u;
    gpu_mp_reset_kernel<<<cmp_gpu_grid(g_mp_gpu.n), CMP_GPU_BLOCK, 0, g_mp_gpu.stream>>>(
        g_mp_gpu.envs, g_mp_gpu.observations, g_mp_gpu.rewards, g_mp_gpu.terminals,
        g_mp_gpu.n, g_mp_gpu.scen_id, seed);
}

void puf_step(Env*) {
    gpu_mp_step_kernel<<<cmp_gpu_grid(g_mp_gpu.n), CMP_GPU_BLOCK, 0, g_mp_gpu.stream>>>(
        g_mp_gpu.envs, g_mp_gpu.observations, g_mp_gpu.actions,
        g_mp_gpu.rewards, g_mp_gpu.terminals, g_mp_gpu.n, g_mp_gpu.scen_id);
}

void puf_close(Env*) { if (g_mp_gpu.envs) { cudaFree(g_mp_gpu.envs); g_mp_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_mp_gpu.envs) return;
    cudaStreamSynchronize(g_mp_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_mp_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        cmp_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_MELTINGPOT_GPU_CU */
