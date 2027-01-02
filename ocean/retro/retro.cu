// CUDA NES & Game Boy Retro Classics (Mario, Tetris, Zelda, Pokemon Red + "all") — GPU env for --cu builds.
#ifndef PUFFER_RETRO_GPU_CU
#define PUFFER_RETRO_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CRET_GPU_BUILD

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
#include "cret_env.h"

#define OBS_SIZE  CRET_OBS_SIZE
#define ACT_SIZES {CRET_NUM_ACTIONS}
#define NUM_ATNS  1
#define CRET_GPU_BLOCK 256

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

    CRetroState state;
} Env;

static inline int cret_gpu_grid(int n) { return (n + CRET_GPU_BLOCK - 1) / CRET_GPU_BLOCK; }

__global__ void gpu_ret_reset_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                     float* __restrict__ rewards, float* __restrict__ terminals,
                                     int num_envs, int game_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cret_reset(&env->state, game_id, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u));
    cret_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_ret_step_kernel(Env* __restrict__ envs, obs_t* __restrict__ observations,
                                    const float* __restrict__ actions,
                                    float* __restrict__ rewards, float* __restrict__ terminals,
                                    int num_envs, int game_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cret_step(&env->state, action);
    int term = (int)env->state.terminal;
    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.won;
        env->log.score += (float)env->state.score;
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f;
        env->log.episode_length += (float)env->state.tick;
        env->log.n += 1.0f;
        uint32_t ns = cret_xorshift32(&env->state.rng);
        cret_reset(&env->state, game_id, ns);
    }
    cret_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct {
    Env* envs; int n; int game_id;
    obs_t* observations; float* actions; float* rewards; float* terminals;
    cudaStream_t stream; uint32_t reset_seq;
} g_ret_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_ret_gpu, 0, sizeof(g_ret_gpu));
    g_ret_gpu.game_id = CRET_MARIO;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "game")) && it->str && it->str[0]) g_ret_gpu.game_id = cret_game_from_name(it->str);
        else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) g_ret_gpu.game_id = cret_game_from_name(it->str);
    }
    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);
    g_ret_gpu.envs = envs; g_ret_gpu.n = n; g_ret_gpu.observations = observations;
    g_ret_gpu.actions = actions; g_ret_gpu.rewards = rewards; g_ret_gpu.terminals = terminals;
    g_ret_gpu.stream = 0; g_ret_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) { g_ret_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_ret_gpu.reset_seq++) * 1000003u;
    gpu_ret_reset_kernel<<<cret_gpu_grid(g_ret_gpu.n), CRET_GPU_BLOCK, 0, g_ret_gpu.stream>>>(
        g_ret_gpu.envs, g_ret_gpu.observations, g_ret_gpu.rewards, g_ret_gpu.terminals,
        g_ret_gpu.n, g_ret_gpu.game_id, seed);
}

void puf_step(Env*) {
    gpu_ret_step_kernel<<<cret_gpu_grid(g_ret_gpu.n), CRET_GPU_BLOCK, 0, g_ret_gpu.stream>>>(
        g_ret_gpu.envs, g_ret_gpu.observations, g_ret_gpu.actions,
        g_ret_gpu.rewards, g_ret_gpu.terminals, g_ret_gpu.n, g_ret_gpu.game_id);
}

void puf_close(Env*) { if (g_ret_gpu.envs) { cudaFree(g_ret_gpu.envs); g_ret_gpu.envs = NULL; } }
#include "render.h"

void puf_render(Env*) {
    if (!g_ret_gpu.envs) return;
    cudaStreamSynchronize(g_ret_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_ret_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        cret_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_RETRO_GPU_CU */
