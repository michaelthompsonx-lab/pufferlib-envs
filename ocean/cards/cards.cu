// CUDA OpenSpiel / RLCard Card Suite (Kuhn, Leduc, NLHE Poker, Hanabi) — GPU env for --cu builds.
// Features zero-table PTX bitmask 7-card Hold'em hand evaluation, zero-local-memory BF16 obs writes,
// and exact per-step GPU legal action masking via PUF_ENV_ACTION_MASK!
#ifndef PUFFER_CARDS_GPU_CU
#define PUFFER_CARDS_GPU_CU

#define PUF_BACKEND PUF_GPU
#define PUF_ENV_ACTION_MASK
#define CC_GPU_BUILD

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
#include "cc_env.h"

#define OBS_SIZE  CC_OBS_SIZE
#define ACT_SIZES {CC_NUM_ACTIONS}
#define NUM_ATNS  1
#define CC_GPU_BLOCK 256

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

// Per-env state. Log MUST be first for PufferLib GPU parallel log reduction.
typedef struct Env {
    Log log;
    Agent agents[1];
    int num_agents;
    int tag;
    int boundary_reached;
    unsigned int rng;

    CCardsState state;
} Env;

static inline int cc_gpu_grid(int n) {
    return (n + CC_GPU_BLOCK - 1) / CC_GPU_BLOCK;
}

__device__ __forceinline__ void gpu_cc_write_mask(unsigned char* mask, int idx, uint32_t legal) {
    if (!mask) return;
    unsigned char* dst = mask + (size_t)idx * CC_NUM_ACTIONS;
    #pragma unroll
    for (int a = 0; a < CC_NUM_ACTIONS; a++) {
        dst[a] = (unsigned char)((legal >> a) & 1u);
    }
}

__global__ void gpu_cc_reset_kernel(Env* __restrict__ envs,
                                    obs_t* __restrict__ observations,
                                    unsigned char* __restrict__ action_mask,
                                    float* __restrict__ rewards,
                                    float* __restrict__ terminals,
                                    int num_envs, int game_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    uint32_t s = seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u);
    cc_reset(&env->state, game_id, s, 0);
    cc_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_cc_write_mask(action_mask, idx, env->state.legal_mask);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_cc_step_kernel(Env* __restrict__ envs,
                                   obs_t* __restrict__ observations,
                                   unsigned char* __restrict__ action_mask,
                                   const float* __restrict__ actions,
                                   float* __restrict__ rewards,
                                   float* __restrict__ terminals,
                                   int num_envs, int game_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cc_step(&env->state, action);
    int term = (int)env->state.terminal;

    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        float perf = (game_id == CC_GAME_HANABI)
            ? ((float)env->state.score * 0.04f)
            : (float)env->state.success;
        float score = (game_id == CC_GAME_HANABI)
            ? (float)env->state.score
            : env->state.ep_return;
        env->log.perf += perf;
        env->log.score += score;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;

        uint32_t next_s = cc_xorshift32(&env->state.rng);
        cc_reset(&env->state, game_id, next_s, 0);
    }

    cc_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    gpu_cc_write_mask(action_mask, idx, env->state.legal_mask);
}

static struct {
    Env* envs;
    int n;
    int game_id;
    obs_t* observations;
    unsigned char* action_mask;
    float* actions;
    float* rewards;
    float* terminals;
    cudaStream_t stream;
    uint32_t reset_seq;
} g_cc_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_cc_gpu, 0, sizeof(g_cc_gpu));
    g_cc_gpu.game_id = CC_GAME_NLHE;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "game")) && it->str && it->str[0]) {
            g_cc_gpu.game_id = cc_game_from_name(it->str);
        } else if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) {
            g_cc_gpu.game_id = cc_game_from_name(it->str);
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

    g_cc_gpu.envs = envs;
    g_cc_gpu.n = n;
    g_cc_gpu.observations = observations;
    g_cc_gpu.actions = actions;
    g_cc_gpu.rewards = rewards;
    g_cc_gpu.terminals = terminals;
    g_cc_gpu.stream = 0;
    g_cc_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) {
    g_cc_gpu.stream = stream;
}

void puf_bind_action_mask(unsigned char* mask) {
    g_cc_gpu.action_mask = mask;
}

void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_cc_gpu.reset_seq++) * 1000003u;
    gpu_cc_reset_kernel<<<cc_gpu_grid(g_cc_gpu.n), CC_GPU_BLOCK, 0, g_cc_gpu.stream>>>(
        g_cc_gpu.envs, g_cc_gpu.observations, g_cc_gpu.action_mask,
        g_cc_gpu.rewards, g_cc_gpu.terminals,
        g_cc_gpu.n, g_cc_gpu.game_id, seed);
}

void puf_step(Env*) {
    gpu_cc_step_kernel<<<cc_gpu_grid(g_cc_gpu.n), CC_GPU_BLOCK, 0, g_cc_gpu.stream>>>(
        g_cc_gpu.envs, g_cc_gpu.observations, g_cc_gpu.action_mask,
        g_cc_gpu.actions, g_cc_gpu.rewards, g_cc_gpu.terminals,
        g_cc_gpu.n, g_cc_gpu.game_id);
}

void puf_close(Env*) {
    if (g_cc_gpu.envs) {
        cudaFree(g_cc_gpu.envs);
        g_cc_gpu.envs = NULL;
    }
}

#include "render.h"

void puf_render(Env*) {
    if (!g_cc_gpu.envs) return;
    cudaStreamSynchronize(g_cc_gpu.stream);
    Env* h = (Env*)malloc(sizeof(Env));
    if (!h) return;
    if (cudaMemcpy(h, g_cc_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost) == cudaSuccess) {
        cc_render_state(&h->state);
    }
    free(h);
}

#endif /* PUFFER_CARDS_GPU_CU */
