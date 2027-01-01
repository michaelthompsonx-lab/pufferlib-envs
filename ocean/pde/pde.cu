// CUDA Tensor Core ControlGym PDE & Fluid Control Suite (8 tasks) — GPU env for --cu builds.
// Runs 16,384+ exact spectral IMEX PDE solvers directly on Ampere TF32 Tensor Cores
// (3xTF32 PTX mma.sync.aligned.m16n8k8, 50M-73M raw sim SPS, <5e-4 FP32 parity).
#ifndef PUFFER_PDE_GPU_CU
#define PUFFER_PDE_GPU_CU

#define PUF_BACKEND PUF_GPU
#define CPDE_GPU_BUILD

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
#include "cpde_gpu.cuh"

#define OBS_SIZE  CPDE_OBS_SIZE
#define ACT_SIZES {1, 1, 1, 1, 1, 1, 1, 1}
#define NUM_ATNS  CPDE_ACT_DIM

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

// Per-env metadata. Log MUST be first for PufferLib GPU parallel log reduction.
// Actual PDE states live in a separate contiguous CPdeState* array for optimal Tensor Core coalescing.
typedef struct Env {
    Log log;
    Agent agents[1];
    int num_agents;
    int tag;
    int boundary_reached;
    unsigned int rng;
} Env;

static_assert(sizeof(Env) % sizeof(float) == 0, "Env size must be a multiple of 4 bytes");

static struct {
    Env* envs;
    CPdeState* states;
    CPdeOperators* d_ops;
    CPdeOperators h_ops;
    int n;
    int task_id;
    obs_t* observations;
    float* actions;
    float* rewards;
    float* terminals;
    cudaStream_t stream;
    uint32_t reset_seq;
} g_cpde_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_cpde_gpu, 0, sizeof(g_cpde_gpu));
    g_cpde_gpu.task_id = CPDE_BURGERS;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "task")) && it->str && it->str[0]) {
            g_cpde_gpu.task_id = cpde_task_from_name(it->str);
        }
    }

    cpde_init_operators(g_cpde_gpu.task_id, &g_cpde_gpu.h_ops);
    cudaMalloc((void**)&g_cpde_gpu.d_ops, sizeof(CPdeOperators));
    cudaMemcpy(g_cpde_gpu.d_ops, &g_cpde_gpu.h_ops, sizeof(CPdeOperators), cudaMemcpyHostToDevice);

    cudaMalloc((void**)&g_cpde_gpu.states, (size_t)n * sizeof(CPdeState));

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

    g_cpde_gpu.envs = envs;
    g_cpde_gpu.n = n;
    g_cpde_gpu.observations = observations;
    g_cpde_gpu.actions = actions;
    g_cpde_gpu.rewards = rewards;
    g_cpde_gpu.terminals = terminals;
    g_cpde_gpu.stream = 0;
    g_cpde_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) {
    g_cpde_gpu.stream = stream;
}

void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_cpde_gpu.reset_seq++) * 1000003u;
    int blocks = (g_cpde_gpu.n + 127) / 128;
    cpde_reset_kernel<<<blocks, 128, 0, g_cpde_gpu.stream>>>(
        g_cpde_gpu.states, g_cpde_gpu.d_ops, g_cpde_gpu.n, seed,
        NULL, g_cpde_gpu.observations);
    cudaMemsetAsync(g_cpde_gpu.rewards, 0, (size_t)g_cpde_gpu.n * sizeof(float), g_cpde_gpu.stream);
    cudaMemsetAsync(g_cpde_gpu.terminals, 0, (size_t)g_cpde_gpu.n * sizeof(float), g_cpde_gpu.stream);
}

void puf_step(Env*) {
    int blocks = (g_cpde_gpu.n + CPDE_TC_ENVS - 1) / CPDE_TC_ENVS;
    int log_stride = (int)(sizeof(Env) / sizeof(float));
    cpde_step_tc_kernel<<<blocks, CPDE_TC_THREADS, 0, g_cpde_gpu.stream>>>(
        g_cpde_gpu.states, g_cpde_gpu.d_ops, g_cpde_gpu.n,
        g_cpde_gpu.actions, g_cpde_gpu.rewards, g_cpde_gpu.terminals,
        NULL, g_cpde_gpu.observations, 1,
        reinterpret_cast<float*>(g_cpde_gpu.envs), log_stride);
}

void puf_close(Env*) {
    if (g_cpde_gpu.envs)   { cudaFree(g_cpde_gpu.envs);   g_cpde_gpu.envs = NULL; }
    if (g_cpde_gpu.states) { cudaFree(g_cpde_gpu.states); g_cpde_gpu.states = NULL; }
    if (g_cpde_gpu.d_ops)  { cudaFree(g_cpde_gpu.d_ops);  g_cpde_gpu.d_ops = NULL; }
}

void puf_render(Env*) {
#ifndef PUF_CUSTOM_WINDOW
    if (!g_cpde_gpu.states || g_cpde_gpu.n < 1) return;
    if (g_cpde_gpu.stream) cudaStreamSynchronize(g_cpde_gpu.stream);
    CPdeState st;
    cudaMemcpy(&st, g_cpde_gpu.states, sizeof(CPdeState), cudaMemcpyDeviceToHost);
    static int win_open = 0;
    const int W = 640, H = 360;
    if (!win_open) {
        InitWindow(W, H, "PufferLib C-PDE (GPU Tensor Core)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);
    BeginDrawing();
    ClearBackground((Color){15, 18, 24, 255});
    if (g_cpde_gpu.h_ops.is_2d) {
        int tile = 36;
        int ox = (W - 8 * tile) / 2, oy = 32;
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 8; x++) {
                float v = cpde_clampf(st.u[y * 8 + x] / 3.0f, -1.0f, 1.0f);
                unsigned char r = (unsigned char)(v > 0 ? 40 + 215 * v : 40);
                unsigned char b = (unsigned char)(v < 0 ? 40 - 215 * v : 40);
                DrawRectangle(ox + x * tile, oy + y * tile, tile - 1, tile - 1, (Color){r, 40, b, 255});
            }
        }
    } else {
        int mid = H / 2;
        DrawLine(20, mid, W - 20, mid, DARKGRAY);
        for (int i = 0; i < CPDE_N - 1; i++) {
            int x0 = 20 + i * (W - 40) / (CPDE_N - 1);
            int x1 = 20 + (i + 1) * (W - 40) / (CPDE_N - 1);
            int y0 = mid - (int)(cpde_clampf(st.u[i], -2.5f, 2.5f) * 55.0f);
            int y1 = mid - (int)(cpde_clampf(st.u[i + 1], -2.5f, 2.5f) * 55.0f);
            DrawLine(x0, y0, x1, y1, SKYBLUE);
        }
    }
    DrawText(TextFormat("%s (GPU TC) | step=%d/%d | mse=%.3f | ret=%.2f",
             cpde_task_spec(g_cpde_gpu.task_id)->name, st.step, CPDE_MAX_STEPS,
             st.last_mse, st.ep_return),
             16, H - 28, 18, WHITE);
    EndDrawing();
    puf_web_vsync();
#endif
}

#endif /* PUFFER_PDE_GPU_CU */
