// Pure-C 5G/6G MIMO OpenRAN Spectrum & Beamforming Scheduler — CPU env for PufferLib 5.0.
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
static inline obs_t puf_wir_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_wir_obs(float x) { return x; }
#endif
#include "pufferenv.h"
#include "cwir_env.h"

#define OBS_SIZE  CWIR_OBS_SIZE
#define ACT_SIZES {CWIR_NUM_ACTIONS}
#define NUM_ATNS  1

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
struct Env { void* client; Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CWirState state; int scen_id; };
static unsigned int g_puf_wir_seed = 1;
static inline void puf_wir_write_obs(Env* env) {
    float tmp[OBS_SIZE]; cwir_write_obs(&env->state, tmp);
    obs_t* dst = env->agents[0].observations; for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_wir_obs(tmp[i]);
}
void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env)); env->num_agents = 1; env->agents[0].policy = 0; env->scen_id = CWIR_SCEN_EMBB_THROUGHPUT;
    if (kwargs) { DictItem* it; if ((it = dict_find(kwargs, "scenario")) && it->str && it->str[0]) env->scen_id = cwir_scen_from_name(it->str); else if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) env->scen_id = cwir_scen_from_name(it->str); }
    env->rng = 27000u + (g_puf_wir_seed++) * 2654435761u; cwir_reset(&env->state, env->rng, env->scen_id);
}
void puf_reset(Env* env) { cwir_reset(&env->state, cwir_rng_next(&env->rng), env->scen_id); puf_wir_write_obs(env); }
void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0]; float r = cwir_step(&env->state, action); int term = (int)env->state.done;
    env->agents[0].rewards[0] = r; env->agents[0].terminals[0] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += cwir_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)(env->state.tti * 4); env->log.n += 1.0f;
        cwir_reset(&env->state, cwir_rng_next(&env->state.rng_state), env->scen_id);
    }
    puf_wir_write_obs(env);
}
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
#include "render.h"

void puf_render(Env* env) { cwir_render_state(&env->state); }
void puf_close(Env* env) { (void)env; }
