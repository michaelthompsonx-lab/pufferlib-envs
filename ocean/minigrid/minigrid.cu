// CUDA Pure-C MiniGrid + BabyAI (36 procedural tasks) — standalone GPU env for --cu builds.
// Runs tens of thousands of procedural MiniGrid/BabyAI envs directly on GPU at 200M+ sim SPS
// with 64-bit single-register 7x7 LOS visibility and coalesced bf16x2 observation writes.
#ifndef PUFFER_MINIGRID_GPU_CU
#define PUFFER_MINIGRID_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CMG_GPU_BUILD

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
#include "cmg_env.h"

#define OBS_SIZE  CMG_OBS_SIZE
#define ACT_SIZES {CMG_NUM_ACTIONS}
#define NUM_ATNS  1
#define CMG_GPU_BLOCK 256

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

    CMgState state;
    float ep_return;
    int ep_length;
} Env;

static inline int cmg_gpu_grid(int n) {
    return (n + CMG_GPU_BLOCK - 1) / CMG_GPU_BLOCK;
}

__device__ static inline void gpu_cmg_write_obs(const CMgState* s, obs_t* obs) {
    float tmp[CMG_OBS_SIZE];
    cmg_write_obs_f32(s, tmp);
    __nv_bfloat162* dst = reinterpret_cast<__nv_bfloat162*>(obs);
    #pragma unroll 8
    for (int i = 0; i < CMG_OBS_SIZE / 2; i++) {
        dst[i] = __floats2bfloat162_rn(tmp[i * 2], tmp[i * 2 + 1]);
    }
}

__global__ void gpu_cmg_reset_kernel(Env* __restrict__ envs,
                                     obs_t* __restrict__ observations,
                                     float* __restrict__ rewards,
                                     float* __restrict__ terminals,
                                     int num_envs, int task_id, uint32_t seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    env->state.rng = seed + (uint32_t)idx * 2654435761u + 1u;
    cmg_reset(&env->state, task_id);
    env->ep_return = 0.0f;
    env->ep_length = 0;

    gpu_cmg_write_obs(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

__global__ void gpu_cmg_step_kernel(Env* __restrict__ envs,
                                    obs_t* __restrict__ observations,
                                    const float* __restrict__ actions,
                                    float* __restrict__ rewards,
                                    float* __restrict__ terminals,
                                    int num_envs, int task_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(size_t)idx * NUM_ATNS];
    if (action < 0 || action >= CMG_NUM_ACTIONS) action = CMG_ACT_DONE;

    float r = cmg_step(&env->state, action);
    float ep_ret = env->ep_return + r;
    int ep_len = env->ep_length + 1;
    int term = (int)env->state.terminal;

    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.success;
        env->log.score += ep_ret;
        env->log.episode_return += ep_ret;
        env->log.episode_length += (float)ep_len;
        env->log.n += 1.0f;

        cmg_reset(&env->state, task_id);
        env->ep_return = 0.0f;
        env->ep_length = 0;
    } else {
        env->ep_return = ep_ret;
        env->ep_length = ep_len;
    }

    gpu_cmg_write_obs(&env->state, observations + (size_t)idx * OBS_SIZE);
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
} g_cmg_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_cmg_gpu, 0, sizeof(g_cmg_gpu));
    g_cmg_gpu.task_id = CMG_TASK_DOORKEY_8X8;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) {
            g_cmg_gpu.task_id = cmg_parse_task_name(it->str);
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

    g_cmg_gpu.envs = envs;
    g_cmg_gpu.n = n;
    g_cmg_gpu.observations = observations;
    g_cmg_gpu.actions = actions;
    g_cmg_gpu.rewards = rewards;
    g_cmg_gpu.terminals = terminals;
    g_cmg_gpu.stream = 0;
    g_cmg_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) {
    g_cmg_gpu.stream = stream;
}

void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_cmg_gpu.reset_seq++) * 1000003u;
    gpu_cmg_reset_kernel<<<cmg_gpu_grid(g_cmg_gpu.n), CMG_GPU_BLOCK, 0, g_cmg_gpu.stream>>>(
        g_cmg_gpu.envs, g_cmg_gpu.observations, g_cmg_gpu.rewards, g_cmg_gpu.terminals,
        g_cmg_gpu.n, g_cmg_gpu.task_id, seed);
}

void puf_step(Env*) {
    gpu_cmg_step_kernel<<<cmg_gpu_grid(g_cmg_gpu.n), CMG_GPU_BLOCK, 0, g_cmg_gpu.stream>>>(
        g_cmg_gpu.envs, g_cmg_gpu.observations, g_cmg_gpu.actions,
        g_cmg_gpu.rewards, g_cmg_gpu.terminals,
        g_cmg_gpu.n, g_cmg_gpu.task_id);
}

void puf_close(Env*) {
    if (g_cmg_gpu.envs) {
        cudaFree(g_cmg_gpu.envs);
        g_cmg_gpu.envs = NULL;
    }
}

void puf_render(Env*) {
#ifndef PUF_CUSTOM_WINDOW
    if (!g_cmg_gpu.envs || g_cmg_gpu.n < 1) return;
    if (g_cmg_gpu.stream) cudaStreamSynchronize(g_cmg_gpu.stream);
    Env h;
    cudaMemcpy(&h, g_cmg_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    static int win_open = 0;
    const int tile = 28;
    int W = h.state.width, H = h.state.height;
    if (!win_open) {
        InitWindow(CMG_MAX_W * tile, CMG_MAX_H * tile + 28, "PufferLib C-MiniGrid (GPU)");
        SetTargetFPS(15);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);
    static const Color pal[6] = {RED, GREEN, BLUE, PURPLE, YELLOW, GRAY};
    BeginDrawing();
    ClearBackground((Color){18, 18, 22, 255});
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            uint16_t c = cmg_get(&h.state, x, y);
            uint8_t t = cmg_cell_type(c), col = cmg_cell_color(c);
            Color rc = (col < 6) ? pal[col] : WHITE;
            int px = x * tile, py = y * tile;
            DrawRectangleLines(px, py, tile, tile, (Color){40, 40, 48, 255});
            if (t == CMG_WALL) DrawRectangle(px + 1, py + 1, tile - 2, tile - 2, DARKGRAY);
            else if (t == CMG_GOAL) DrawRectangle(px + 2, py + 2, tile - 4, tile - 4, GREEN);
            else if (t == CMG_LAVA) DrawRectangle(px + 1, py + 1, tile - 2, tile - 2, ORANGE);
            else if (t == CMG_DOOR) {
                if (cmg_cell_state(c) == CMG_DOOR_OPEN) DrawRectangleLines(px + 2, py + 2, tile - 4, tile - 4, rc);
                else DrawRectangle(px + 3, py + 3, tile - 6, tile - 6, rc);
            } else if (t == CMG_KEY) DrawCircle(px + tile / 2, py + tile / 2, tile * 0.25f, rc);
            else if (t == CMG_BALL) DrawCircle(px + tile / 2, py + tile / 2, tile * 0.35f, rc);
            else if (t == CMG_BOX) DrawRectangle(px + 5, py + 5, tile - 10, tile - 10, rc);
        }
    }
    int ax = h.state.agent_x * tile + tile / 2;
    int ay = h.state.agent_y * tile + tile / 2;
    DrawCircle(ax, ay, tile * 0.38f, RED);
    DrawLine(ax, ay, ax + cmg_dir_dx(h.state.agent_dir) * (tile / 2),
             ay + cmg_dir_dy(h.state.agent_dir) * (tile / 2), WHITE);
    DrawText(TextFormat("%s (GPU) | step=%d/%d | ret=%.2f",
             CMG_TASK_NAMES[h.state.task_id], h.state.step_count, h.state.max_steps, h.ep_return),
             8, CMG_MAX_H * tile + 4, 18, WHITE);
    EndDrawing();
    puf_web_vsync();
#endif
}

#endif /* PUFFER_MINIGRID_GPU_CU */
