// Pure-C Hardware Sega Genesis / Mega Drive Emulator (Motorola 68000 + VDP) — CPU env for PufferLib 5.0.
// Supports any real external .md/.bin/.gen ROM via --env.rom=/path/to/sonic.md or GENESIS_ROM_PATH,
// with RAM-watch profiles (--env.profile=sonic1|sonic2|streets_of_rage|generic), or built-in 68000 ROM.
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
static inline obs_t puf_gen_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_gen_obs(float x) { return x; }
#endif
#include "pufferenv.h"
#include "cgen_env.h"

#define OBS_SIZE  CGEN_OBS_SIZE
#define ACT_SIZES {CGEN_NUM_ACTIONS}
#define NUM_ATNS  1

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
struct Env { void* client; Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CGenState state; const CGenRom* rom; int profile_id; };

static CGenRom* g_puf_gen_rom = NULL;
static int g_puf_gen_prof = CGEN_PROF_SONIC1;
static unsigned int g_puf_gen_seed = 1;

static inline void puf_gen_ensure_rom(Dict* kwargs) {
    if (g_puf_gen_rom) return;
    g_puf_gen_rom = (CGenRom*)calloc(1, sizeof(CGenRom));
    const char* rom_path = getenv("GENESIS_ROM_PATH");
    int prof = CGEN_PROF_SONIC1;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(kwargs, "profile")) && it->str && it->str[0]) prof = cgen_profile_from_name(it->str);
    }
    cgen_load_rom_file(g_puf_gen_rom, rom_path);
    g_puf_gen_prof = prof;
}

static inline void puf_gen_write_obs(Env* env) {
    float tmp[OBS_SIZE]; cgen_write_obs(&env->state, env->rom, tmp);
    obs_t* dst = env->agents[0].observations; for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_gen_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env)); env->num_agents = 1; env->agents[0].policy = 0;
    puf_gen_ensure_rom(kwargs); env->rom = g_puf_gen_rom; env->profile_id = g_puf_gen_prof;
    env->rng = 18000u + (g_puf_gen_seed++) * 2654435761u;
    cgen_reset(&env->state, env->rom, env->rng, env->profile_id);
}
void puf_reset(Env* env) {
    uint32_t x = env->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; env->rng = x ? x : 1u;
    cgen_reset(&env->state, env->rom, env->rng, env->profile_id);
    puf_gen_write_obs(env);
}
void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    float r = cgen_step(&env->state, env->rom, action);
    int term = (int)env->state.done;
    env->agents[0].rewards[0] = r; env->agents[0].terminals[0] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += cgen_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.steps; env->log.n += 1.0f;
        uint32_t x = env->state.rng_state; x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        cgen_reset(&env->state, env->rom, x ? x : 1u, env->profile_id);
    }
    puf_gen_write_obs(env);
}
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
#include "render.h"
void puf_render(Env* env) { cgen_render_state(&env->state, env->rom); }
void puf_close(Env* env) { (void)env; }
