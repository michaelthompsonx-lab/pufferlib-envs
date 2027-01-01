// Pure-C ControlGym PDE & Fluid Control Suite (8 tasks) — CPU env for PufferLib 5.0.
// Tasks: burgers, ks, allen_cahn, conv_diff, wave, fisher_kpp, ginzburg_landau, ns2d.
#pragma once

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"
#endif

#if defined(from_float) && !defined(PRECISION_FLOAT)
typedef precision_t obs_t;
static inline obs_t puf_pde_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_pde_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cpde_env.h"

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

struct Env {
    void* client;
    Log log;
    Agent agents[1];
    int num_agents;
    int tag;
    int boundary_reached;
    unsigned int rng;

    CPdeState state;
    CPdeOperators ops;
    int task_id;
};

static unsigned int g_puf_pde_seed = 1;

static inline void puf_pde_write_obs(Env* env) {
    float tmp[OBS_SIZE];
    cpde_write_obs(&env->state, env->ops.obs_scale, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_pde_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    env->task_id = CPDE_BURGERS;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) {
            env->task_id = cpde_task_from_name(it->str);
        }
    }
    cpde_init_operators(env->task_id, &env->ops);
    env->rng = 1000u + (g_puf_pde_seed++) * 2654435761u;
    cpde_reset(&env->state, env->task_id, env->rng);
}

void puf_reset(Env* env) {
    uint32_t seed = cpde_xorshift32(&env->rng);
    cpde_reset(&env->state, env->task_id, seed);
    puf_pde_write_obs(env);
}

void puf_step(Env* env) {
    float r = 0.0f;
    int done = 0;
    cpde_step_cpu(&env->state, &env->ops, env->agents[0].actions, &r, &done, 0);
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)done;

    if (done) {
        float perf = (env->state.last_mse < 24.0f) ? expf(-env->state.last_mse) : 0.0f;
        env->log.perf += perf;
        env->log.score += env->state.ep_return;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step;
        env->log.n += 1.0f;
        uint32_t seed = cpde_xorshift32(&env->state.rng);
        cpde_reset(&env->state, env->task_id, seed);
    }
    puf_pde_write_obs(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

void puf_render(Env* env) {
#ifndef PUF_CUSTOM_WINDOW
    static int win_open = 0;
    const int W = 640, H = 360;
    if (!win_open) {
        InitWindow(W, H, "PufferLib C-PDE");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);
    BeginDrawing();
    ClearBackground((Color){15, 18, 24, 255});
    if (env->ops.is_2d) {
        int tile = 36;
        int ox = (W - 8 * tile) / 2, oy = 32;
        for (int y = 0; y < 8; y++) {
            for (int x = 0; x < 8; x++) {
                float v = cpde_clampf(env->state.u[y * 8 + x] / 3.0f, -1.0f, 1.0f);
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
            int y0 = mid - (int)(cpde_clampf(env->state.u[i], -2.5f, 2.5f) * 55.0f);
            int y1 = mid - (int)(cpde_clampf(env->state.u[i + 1], -2.5f, 2.5f) * 55.0f);
            DrawLine(x0, y0, x1, y1, SKYBLUE);
        }
    }
    DrawText(TextFormat("%s | step=%d/%d | mse=%.3f | ret=%.2f",
             cpde_task_spec(env->task_id)->name, env->state.step, CPDE_MAX_STEPS,
             env->state.last_mse, env->state.ep_return),
             16, H - 28, 18, WHITE);
    EndDrawing();
    puf_web_vsync();
#endif
}

void puf_close(Env* env) {
    (void)env;
}
