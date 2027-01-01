// Pure-C MiniGrid + BabyAI (36 procedural tasks) — CPU env for PufferLib 5.0.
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
static inline obs_t puf_mg_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_mg_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cmg_env.h"

#define OBS_SIZE  CMG_OBS_SIZE
#define ACT_SIZES {CMG_NUM_ACTIONS}
#define NUM_ATNS  1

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

    CMgState state;
    int task_id;
    float ep_return;
    int ep_length;
};

static unsigned int g_puf_mg_seed = 1;

static inline void puf_mg_write_obs(Env* env) {
    float tmp[OBS_SIZE];
    cmg_write_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_mg_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    env->task_id = CMG_TASK_DOORKEY_8X8;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) {
            env->task_id = cmg_parse_task_name(it->str);
        }
    }
    env->rng = 1000u + (g_puf_mg_seed++) * 2654435761u;
    env->state.rng = env->rng;
    cmg_reset(&env->state, env->task_id);
}

void puf_reset(Env* env) {
    cmg_reset(&env->state, env->task_id);
    env->ep_return = 0.0f;
    env->ep_length = 0;
    puf_mg_write_obs(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    if (action < 0 || action >= CMG_NUM_ACTIONS) action = CMG_ACT_DONE;
    float r = cmg_step(&env->state, action);
    env->ep_return += r;
    env->ep_length++;
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)env->state.terminal;

    if (env->state.terminal) {
        env->log.perf += (float)env->state.success;
        env->log.score += env->ep_return;
        env->log.episode_return += env->ep_return;
        env->log.episode_length += (float)env->ep_length;
        env->log.n += 1.0f;
        puf_reset(env);
    } else {
        puf_mg_write_obs(env);
    }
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
    const int tile = 28;
    int W = env->state.width, H = env->state.height;
    if (!win_open) {
        InitWindow(CMG_MAX_W * tile, CMG_MAX_H * tile + 28, "PufferLib C-MiniGrid");
        SetTargetFPS(15);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);
    static const Color pal[6] = {RED, GREEN, BLUE, PURPLE, YELLOW, GRAY};
    BeginDrawing();
    ClearBackground((Color){18, 18, 22, 255});
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            uint16_t c = cmg_get(&env->state, x, y);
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
    int ax = env->state.agent_x * tile + tile / 2;
    int ay = env->state.agent_y * tile + tile / 2;
    DrawCircle(ax, ay, tile * 0.38f, RED);
    DrawLine(ax, ay, ax + cmg_dir_dx(env->state.agent_dir) * (tile / 2),
             ay + cmg_dir_dy(env->state.agent_dir) * (tile / 2), WHITE);
    DrawText(TextFormat("%s | step=%d/%d | ret=%.2f",
             CMG_TASK_NAMES[env->state.task_id], env->state.step_count, env->state.max_steps, env->ep_return),
             8, CMG_MAX_H * tile + 4, 18, WHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)env;
#endif
}

void puf_close(Env* env) { (void)env; }
