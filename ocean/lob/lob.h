// Pure-C Limit Order Book (ABIDES / Market Making & Optimal Execution) — CPU env for PufferLib 5.0.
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
static inline obs_t puf_lob_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_lob_obs(float x) { return x; }
#endif
#include "pufferenv.h"
#include "clob_env.h"

#define OBS_SIZE  CLOB_OBS_SIZE
#define ACT_SIZES {CLOB_NUM_ACTIONS}
#define NUM_ATNS  1

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
struct Env { void* client; Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CLobState state; int scen_id; };
static unsigned int g_puf_lob_seed = 1;
static inline void puf_lob_write_obs(Env* env) {
    float tmp[OBS_SIZE]; clob_write_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations; for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_lob_obs(tmp[i]);
}
void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env)); env->num_agents = 1; env->agents[0].policy = 0; env->scen_id = CLOB_SCEN_MARKET_MAKING;
    if (kwargs) { DictItem* it; if ((it = dict_find(kwargs, "scenario")) && it->str && it->str[0]) env->scen_id = clob_scen_from_name(it->str); else if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) env->scen_id = clob_scen_from_name(it->str); }
    env->rng = 8000u + (g_puf_lob_seed++) * 2654435761u; clob_reset(&env->state, env->scen_id, env->rng);
}
void puf_reset(Env* env) { clob_reset(&env->state, env->scen_id, clob_xorshift32(&env->rng)); puf_lob_write_obs(env); }
void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0]; float r = clob_step(&env->state, action); int term = (int)env->state.terminal;
    env->agents[0].rewards[0] = r; env->agents[0].terminals[0] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += (float)env->state.score;
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f; env->log.episode_length += (float)env->state.tick; env->log.n += 1.0f;
        clob_reset(&env->state, env->scen_id, clob_xorshift32(&env->state.rng));
    }
    puf_lob_write_obs(env);
}
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
#include "render.h"

void puf_render(Env* env) { clob_render_state(&env->state); }
void puf_close(Env* env) { (void)env; }
