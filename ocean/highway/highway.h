// Pure-C Highway-Env / MetaDrive Autonomous Driving Suite (5 scenarios + "all") — CPU env for PufferLib 5.0.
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
static inline obs_t puf_hw_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_hw_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "chw_env.h"

#define OBS_SIZE  CHW_OBS_SIZE
#define ACT_SIZES {1, 1}
#define NUM_ATNS  CHW_NUM_ACTIONS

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

    CHighwayState state;
    int scen_id;
};

static unsigned int g_puf_hw_seed = 1;

static inline void puf_hw_write_obs(Env* env) {
    float tmp[OBS_SIZE];
    chw_write_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_hw_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    env->scen_id = CHW_SCEN_HIGHWAY;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "scenario")) && it->str && it->str[0]) env->scen_id = chw_scen_from_name(it->str);
        else if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) env->scen_id = chw_scen_from_name(it->str);
    }
    env->rng = 1000u + (g_puf_hw_seed++) * 2654435761u;
    chw_reset(&env->state, env->scen_id, env->rng);
}

void puf_reset(Env* env) {
    uint32_t seed = chw_xorshift32(&env->rng);
    chw_reset(&env->state, env->scen_id, seed);
    puf_hw_write_obs(env);
}

void puf_step(Env* env) {
    float steer = env->agents[0].actions[0];
    float accel = env->agents[0].actions[1];
    float r = chw_step(&env->state, steer, accel);
    int term = (int)env->state.terminal;
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        float prog = chw_clampf(env->state.progress, 0.0f, 1.0f);
        float avg_spd = env->state.tick ? (env->state.mean_speed / (float)env->state.tick) : 0.0f;
        env->log.perf += env->state.arrived ? 1.0f : prog;
        env->log.score += avg_spd;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.tick;
        env->log.n += 1.0f;
        uint32_t ns = chw_xorshift32(&env->state.rng);
        chw_reset(&env->state, env->scen_id, ns);
    }
    puf_hw_write_obs(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

#include "render.h"

void puf_render(Env* env) { chw_render_state(&env->state); }
void puf_close(Env* env) { (void)env; }
