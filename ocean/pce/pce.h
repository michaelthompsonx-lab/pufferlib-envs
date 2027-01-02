// Pure-C Hardware PC Engine / TurboGrafx-16 Emulator (Hudson HuC6280 + VDC) — CPU env for PufferLib 5.0.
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
static inline obs_t puf_pce_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_pce_obs(float x) { return x; }
#endif
#include "pufferenv.h"
#include "cpce_env.h"

#define OBS_SIZE  CPCE_OBS_SIZE
#define ACT_SIZES {CPCE_NUM_ACTIONS}
#define NUM_ATNS  1

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
struct Env { void* client; Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CPceState state; const CPceRom* rom; int profile_id; };

static CPceRom* g_puf_pce_rom = NULL;
static int g_puf_pce_prof = CPCE_PROF_BONK;
static unsigned int g_puf_pce_seed = 1;

static inline void puf_pce_ensure_rom(Dict* kwargs) {
    if (g_puf_pce_rom) return;
    g_puf_pce_rom = (CPceRom*)calloc(1, sizeof(CPceRom));
    const char* rom_path = getenv("PCE_ROM_PATH");
    int prof = CPCE_PROF_BONK;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(kwargs, "profile")) && it->str && it->str[0]) prof = cpce_profile_from_name(it->str);
    }
    cpce_load_rom_file(g_puf_pce_rom, rom_path);
    g_puf_pce_prof = prof;
}

static inline void puf_pce_write_obs(Env* env) {
    float tmp[OBS_SIZE]; cpce_write_obs(&env->state, tmp);
    obs_t* dst = env->agents[0].observations; for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_pce_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env)); env->num_agents = 1; env->agents[0].policy = 0;
    puf_pce_ensure_rom(kwargs); env->rom = g_puf_pce_rom; env->profile_id = g_puf_pce_prof;
    env->rng = 26000u + (g_puf_pce_seed++) * 2654435761u;
    cpce_reset(&env->state, env->rom, env->rng, env->profile_id);
}
void puf_reset(Env* env) {
    cpce_reset(&env->state, env->rom, cpce_rng_next(&env->rng), env->profile_id);
    puf_pce_write_obs(env);
}
void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    float r = cpce_step(&env->state, env->rom, action);
    int term = (int)env->state.done;
    env->agents[0].rewards[0] = r; env->agents[0].terminals[0] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += cpce_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.step_count; env->log.n += 1.0f;
        cpce_reset(&env->state, env->rom, cpce_rng_next(&env->state.rng_state), env->profile_id);
    }
    puf_pce_write_obs(env);
}
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
#include "render.h"
void puf_render(Env* env) { cpce_render_state(&env->state, env->rom); }
void puf_close(Env* env) { (void)env; }
