// Pure-C NES & Game Boy Retro Classics (Mario, Tetris, Zelda, Pokemon Red + "all") — CPU env for PufferLib 5.0.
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
static inline obs_t puf_ret_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_ret_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cret_env.h"

#define OBS_SIZE  CRET_OBS_SIZE
#define ACT_SIZES {CRET_NUM_ACTIONS}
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

    CRetroState state;
    int game_id;
};

static unsigned int g_puf_ret_seed = 1;

static inline void puf_ret_write_obs(Env* env) {
    float tmp[OBS_SIZE];
    cret_write_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_ret_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    env->game_id = CRET_MARIO;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "game")) && it->str && it->str[0]) env->game_id = cret_game_from_name(it->str);
        else if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) env->game_id = cret_game_from_name(it->str);
    }
    env->rng = 1000u + (g_puf_ret_seed++) * 2654435761u;
    cret_reset(&env->state, env->game_id, env->rng);
}

void puf_reset(Env* env) {
    uint32_t seed = cret_xorshift32(&env->rng);
    cret_reset(&env->state, env->game_id, seed);
    puf_ret_write_obs(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    float r = cret_step(&env->state, action);
    int term = (int)env->state.terminal;
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.won;
        env->log.score += (float)env->state.score;
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f;
        env->log.episode_length += (float)env->state.tick;
        env->log.n += 1.0f;
        uint32_t ns = cret_xorshift32(&env->state.rng);
        cret_reset(&env->state, env->game_id, ns);
    }
    puf_ret_write_obs(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

#include "render.h"

void puf_render(Env* env) { cret_render_state(&env->state); }
void puf_close(Env* env) { (void)env; }
