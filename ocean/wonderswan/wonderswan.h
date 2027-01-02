// Pure-C Hardware Bandai WonderSwan / WSC Emulator (NEC V30MZ 16-bit x86) — CPU env for PufferLib 5.0.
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
static inline obs_t puf_ws_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_ws_obs(float x) { return x; }
#endif
#include "pufferenv.h"
#include "cws_env.h"

#define OBS_SIZE  CWS_OBS_SIZE
#define ACT_SIZES {CWS_NUM_ACTIONS}
#define NUM_ATNS  1

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
struct Env { void* client; Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CWsState state; const CWsRom* rom; int profile_id; };

static CWsRom* g_puf_ws_rom = NULL;
static int g_puf_ws_prof = CWS_PROF_GUNPEY;
static unsigned int g_puf_ws_seed = 1;

static inline void puf_ws_ensure_rom(Dict* kwargs) {
    if (g_puf_ws_rom) return;
    g_puf_ws_rom = (CWsRom*)calloc(1, sizeof(CWsRom));
    const char* rom_path = getenv("WS_ROM_PATH");
    int prof = CWS_PROF_GUNPEY;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(kwargs, "profile")) && it->str && it->str[0]) prof = cws_profile_from_name(it->str);
    }
    cws_load_rom_file(g_puf_ws_rom, rom_path);
    g_puf_ws_prof = prof;
}

static inline void puf_ws_write_obs(Env* env) {
    float tmp[OBS_SIZE]; cws_write_obs(&env->state, tmp);
    obs_t* dst = env->agents[0].observations; for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_ws_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env)); env->num_agents = 1; env->agents[0].policy = 0;
    puf_ws_ensure_rom(kwargs); env->rom = g_puf_ws_rom; env->profile_id = g_puf_ws_prof;
    env->rng = 30000u + (g_puf_ws_seed++) * 2654435761u;
    cws_reset(&env->state, env->rom, env->rng, env->profile_id);
}
void puf_reset(Env* env) {
    cws_reset(&env->state, env->rom, cws_rng_next(&env->rng), env->profile_id);
    puf_ws_write_obs(env);
}
void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    float r = cws_step(&env->state, env->rom, action);
    int term = (int)env->state.done;
    env->agents[0].rewards[0] = r; env->agents[0].terminals[0] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += cws_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.step_count; env->log.n += 1.0f;
        cws_reset(&env->state, env->rom, cws_rng_next(&env->state.rng_state), env->profile_id);
    }
    puf_ws_write_obs(env);
}
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
#include "render.h"
void puf_render(Env* env) { cws_render_state(&env->state, env->rom); }
void puf_close(Env* env) { (void)env; }
