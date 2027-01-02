// Pure-C OpenSpiel / RLCard Suite (Kuhn, Leduc, NLHE Poker, Hanabi) — CPU env for PufferLib 5.0.
// Features zero-table bitmask 7-card Texas Hold'em hand evaluation and exact legal action masking.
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
static inline obs_t puf_cc_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_cc_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cc_env.h"

#define OBS_SIZE  CC_OBS_SIZE
#define ACT_SIZES {CC_NUM_ACTIONS}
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

    CCardsState state;
    int game_id;
};

static unsigned int g_puf_cc_seed = 1;

static inline void puf_cc_write_obs_and_mask(Env* env) {
    float tmp[OBS_SIZE];
    cc_write_obs(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_cc_obs(tmp[i]);
    if (env->agents[0].action_mask) {
        uint32_t m = env->state.legal_mask;
        for (int a = 0; a < CC_NUM_ACTIONS; a++) {
            env->agents[0].action_mask[a] = (unsigned char)((m >> a) & 1u);
        }
    }
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    env->game_id = CC_GAME_NLHE;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "game")) && it->str && it->str[0]) {
            env->game_id = cc_game_from_name(it->str);
        } else if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) {
            env->game_id = cc_game_from_name(it->str);
        }
    }
    env->rng = 1000u + (g_puf_cc_seed++) * 2654435761u;
    cc_reset(&env->state, env->game_id, env->rng, 0);
}

void puf_reset(Env* env) {
    uint32_t seed = cc_xorshift32(&env->rng);
    cc_reset(&env->state, env->game_id, seed, 0);
    puf_cc_write_obs_and_mask(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    float r = cc_step(&env->state, action);
    int term = (int)env->state.terminal;
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        float perf = (env->game_id == CC_GAME_HANABI)
            ? ((float)env->state.score / 25.0f)
            : (float)env->state.success;
        float score = (env->game_id == CC_GAME_HANABI)
            ? (float)env->state.score
            : env->state.ep_return;
        env->log.perf += perf;
        env->log.score += score;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t next_s = cc_xorshift32(&env->state.rng);
        cc_reset(&env->state, env->game_id, next_s, 0);
    }
    puf_cc_write_obs_and_mask(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

#include "render.h"

void puf_render(Env* env) {
    cc_render_state(&env->state);
}

void puf_close(Env* env) {
    (void)env;
}
