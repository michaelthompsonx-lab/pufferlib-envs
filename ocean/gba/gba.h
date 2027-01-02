// Pure-C Hardware Game Boy Advance Emulator (ARM7TDMI ARM+Thumb + DMA0-3 + Timers + HLE BIOS) — CPU env for PufferLib 5.0.
// Supports any real external .gba ROM via --env.rom=/path/to/pokemon_emerald.gba or GBA_ROM_PATH,
// with RAM-watch profiles (--env.profile=pokemon_emerald|pokemon_firered|advance_wars|generic), or built-in ARM+Thumb ROM.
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
static inline obs_t puf_gba_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_gba_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cgba_env.h"

#define OBS_SIZE  CGBA_OBS_SIZE
#define ACT_SIZES {CGBA_NUM_ACTIONS}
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

    CGbaState state;
    const CGbaRom* rom;
    uint8_t profile;
    uint8_t frameskip;
};

static CGbaRom* g_puf_gba_rom = NULL;
static uint8_t g_puf_gba_profile = CGBA_PROF_BUILTIN;
static unsigned int g_puf_gba_seed = 1;

static inline void puf_gba_ensure_rom(Dict* kwargs) {
    if (g_puf_gba_rom) return;
    g_puf_gba_rom = (CGbaRom*)calloc(1, sizeof(CGbaRom));
    const char* rom_path = getenv("GBA_ROM_PATH");
    uint8_t prof = CGBA_PROF_GENERIC;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(kwargs, "profile")) && it->str && it->str[0]) prof = cgba_profile_from_name(it->str);
    }
    if (!rom_path || !rom_path[0] || !cgba_load_gba_file(rom_path, g_puf_gba_rom)) {
        cgba_build_builtin_rom(g_puf_gba_rom);
        g_puf_gba_profile = CGBA_PROF_BUILTIN;
    } else {
        g_puf_gba_profile = (prof == CGBA_PROF_BUILTIN) ? CGBA_PROF_GENERIC : prof;
    }
}

static inline void puf_gba_write_obs(Env* env) {
    float tmp[OBS_SIZE];
    cgba_extract_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_gba_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    puf_gba_ensure_rom(kwargs);
    env->rom = g_puf_gba_rom;
    env->profile = g_puf_gba_profile;
    env->frameskip = 4;
    env->rng = 3000u + (g_puf_gba_seed++) * 2654435761u;
    cgba_reset(&env->state, env->rom, env->rng, env->profile, env->frameskip);
}

void puf_reset(Env* env) {
    uint32_t seed = cgba_xorshift32(&env->rng);
    cgba_reset(&env->state, env->rom, seed, env->profile, env->frameskip);
    puf_gba_write_obs(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    int term = 0;
    float r = cgba_step(&env->state, env->rom, action, &term);
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        uint32_t sc = cgba_rd32_le(env->state.iwram, 0x18);
        uint32_t bdg = cgba_rd32_le(env->state.iwram, 0x1C);
        env->log.perf += (env->state.profile == CGBA_PROF_BUILTIN) ? ((float)bdg / 8.0f) : (env->state.ep_return > 0.0f ? 1.0f : 0.0f);
        env->log.score += (float)sc;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t ns = cgba_xorshift32(&env->state.rng);
        cgba_reset(&env->state, env->rom, ns, env->profile, env->frameskip);
    }
    puf_gba_write_obs(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

#include "render.h"
void puf_render(Env* env) { cgba_render_state(&env->state, env->rom); }
void puf_close(Env* env) { (void)env; }
