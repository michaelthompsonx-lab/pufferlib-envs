// Pure-C Hardware NES Emulator (Ricoh 2A03 6502 + 2C02 PPU + iNES Mappers 0/1/2/3/4) — CPU env for PufferLib 5.0.
// Supports any real external .nes ROM via --env.rom=/path/to/game.nes or NES_ROM_PATH,
// with RAM-watch profiles (--env.profile=smb|zelda|tetris|generic), or built-in assembled 6502 ROM.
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
static inline obs_t puf_nes_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_nes_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cnes_env.h"

#define OBS_SIZE  CNES_OBS_SIZE
#define ACT_SIZES {CNES_NUM_ACTIONS}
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

    CNesState state;
    const CNesRom* rom;
};

static CNesRom g_puf_nes_rom;
static int g_puf_nes_rom_loaded = 0;
static unsigned int g_puf_nes_seed = 1;

static inline int puf_nes_profile_from_str(const char* s) {
    if (!s || !s[0]) return -1;
    if (strcmp(s, "smb") == 0 || strcmp(s, "mario") == 0) return CNES_PROF_SMB;
    if (strcmp(s, "zelda") == 0) return CNES_PROF_ZELDA;
    if (strcmp(s, "tetris") == 0) return CNES_PROF_TETRIS;
    if (strcmp(s, "generic") == 0) return CNES_PROF_GENERIC;
    if (strcmp(s, "builtin") == 0) return CNES_PROF_BUILTIN;
    return -1;
}

static inline void puf_nes_ensure_rom(Dict* kwargs) {
    if (g_puf_nes_rom_loaded) return;
    const char* rom_path = getenv("NES_ROM_PATH");
    int prof = -1;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(kwargs, "profile")) && it->str && it->str[0]) prof = puf_nes_profile_from_str(it->str);
    }
    if (!rom_path || !rom_path[0] || !cnes_load_ines_file(&g_puf_nes_rom, rom_path, prof)) {
        cnes_build_builtin_rom(&g_puf_nes_rom);
    }
    g_puf_nes_rom_loaded = 1;
}

static inline void puf_nes_write_obs(Env* env) {
    float tmp[OBS_SIZE];
    cnes_write_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_nes_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    puf_nes_ensure_rom(kwargs);
    env->rom = &g_puf_nes_rom;
    env->rng = 1000u + (g_puf_nes_seed++) * 2654435761u;
    cnes_reset(&env->state, env->rom, env->rng);
}

void puf_reset(Env* env) {
    uint32_t seed = cnes_xorshift32(&env->rng);
    cnes_reset(&env->state, env->rom, seed);
    puf_nes_write_obs(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    float r = cnes_step(&env->state, env->rom, action);
    int term = (int)env->state.terminal;
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        env->log.perf += (float)env->state.won;
        env->log.score += (float)env->state.score;
        env->log.episode_return += (float)env->state.ep_return_milli * 0.001f;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t ns = cnes_xorshift32(&env->state.rng);
        cnes_reset(&env->state, env->rom, ns);
    }
    puf_nes_write_obs(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

#include "render.h"
void puf_render(Env* env) { cnes_render_state(&env->state, env->rom); }
void puf_close(Env* env) { (void)env; }
