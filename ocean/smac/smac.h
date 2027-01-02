// Pure-C SMACv2 (StarCraft II Tactical Micro, 6 scenarios + "all") — CPU env for PufferLib 5.0.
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
static inline obs_t puf_cs_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_cs_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cs_env.h"

#define OBS_SIZE  CS_OBS_SIZE
#define ACT_SIZES {CS_NUM_ACTIONS}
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

    CSmacState state;
    int scen_id;
};

static unsigned int g_puf_cs_seed = 1;

static inline void puf_cs_write_obs_and_mask(Env* env) {
    float tmp[OBS_SIZE];
    cs_write_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_cs_obs(tmp[i]);
    if (env->agents[0].action_mask) {
        uint32_t m = env->state.legal_mask;
        for (int a = 0; a < CS_NUM_ACTIONS; a++) {
            env->agents[0].action_mask[a] = (unsigned char)((m >> a) & 1u);
        }
    }
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    env->scen_id = CS_SCEN_TERRAN_5V5;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "scenario")) && it->str && it->str[0]) {
            env->scen_id = cs_scen_from_name(it->str);
        } else if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) {
            env->scen_id = cs_scen_from_name(it->str);
        }
    }
    env->rng = 1000u + (g_puf_cs_seed++) * 2654435761u;
    cs_reset(&env->state, env->scen_id, env->rng);
}

void puf_reset(Env* env) {
    uint32_t seed = cs_xorshift32(&env->rng);
    cs_reset(&env->state, env->scen_id, seed);
    puf_cs_write_obs_and_mask(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    float r = cs_step(&env->state, action);
    int term = (int)env->state.terminal;
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.battle_won;
        env->log.score += env->state.ep_return * 20.0f;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.decision_steps;
        env->log.n += 1.0f;
        uint32_t ns = cs_xorshift32(&env->state.rng);
        cs_reset(&env->state, env->scen_id, ns);
    }
    puf_cs_write_obs_and_mask(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

#include "render.h"

void puf_render(Env* env) { cs_render_state(&env->state); }
void puf_close(Env* env) { (void)env; }
