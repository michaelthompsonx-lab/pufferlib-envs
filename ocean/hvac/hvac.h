// Pure-C CityLearn/EnergyPlus Smart Building HVAC + Battery Microgrid (6D Continuous) — CPU env for PufferLib 5.0.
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
static inline obs_t puf_hvc_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_hvc_obs(float x) { return x; }
#endif
#include "pufferenv.h"
#include "chvc_env.h"

#define OBS_SIZE  CHVC_OBS_SIZE
#define ACT_SIZES {1, 1, 1, 1, 1, 1}
#define NUM_ATNS  CHVC_NUM_ACTIONS

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
struct Env { void* client; Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CHvcState state; int scen_id; };
static unsigned int g_puf_hvc_seed = 1;
static inline void puf_hvc_write_obs(Env* env) {
    float tmp[OBS_SIZE]; chvc_write_obs(&env->state, tmp);
    obs_t* dst = env->agents[0].observations; for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_hvc_obs(tmp[i]);
}
void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env)); env->num_agents = 1; env->agents[0].policy = 0; env->scen_id = CHVC_SCEN_SUMMER_PEAK;
    if (kwargs) { DictItem* it; if ((it = dict_find(kwargs, "scenario")) && it->str && it->str[0]) env->scen_id = chvc_scen_from_name(it->str); else if ((it = dict_find(kwargs, "task")) && it->str && it->str[0]) env->scen_id = chvc_scen_from_name(it->str); }
    env->rng = 28000u + (g_puf_hvc_seed++) * 2654435761u; chvc_reset(&env->state, env->rng, env->scen_id);
}
void puf_reset(Env* env) { chvc_reset(&env->state, chvc_rng_next(&env->rng), env->scen_id); puf_hvc_write_obs(env); }
void puf_step(Env* env) {
    float r = chvc_step(&env->state, env->agents[0].actions); int term = (int)env->state.done;
    env->agents[0].rewards[0] = r; env->agents[0].terminals[0] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += chvc_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.tick; env->log.n += 1.0f;
        chvc_reset(&env->state, chvc_rng_next(&env->state.rng_state), env->scen_id);
    }
    puf_hvc_write_obs(env);
}
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
#include "render.h"

void puf_render(Env* env) { chvc_render_state(&env->state); }
void puf_close(Env* env) { (void)env; }
