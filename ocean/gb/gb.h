// Pure-C Hardware Game Boy Emulator (Sharp SM83 + DMG PPU/Timer/Joypad/DMA + MBC0/1/2/3/5) — CPU env for PufferLib 5.0.
// Supports any real external .gb ROM via --env.rom=/path/to/pokemon_red.gb or GB_ROM_PATH,
// with RAM-watch profiles (--env.profile=pokemon_red|gb_tetris|mario_land|generic), or built-in assembled SM83 ROM.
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
static inline obs_t puf_gb_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_gb_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cgb_env.h"

#define OBS_SIZE  CGB_OBS_SIZE
#define ACT_SIZES {CGB_NUM_ACTIONS}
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

    CGbState state;
    const CGbRom* rom;
    uint8_t profile;
    uint8_t frameskip;
};

static CGbRom g_puf_gb_rom;
static int g_puf_gb_rom_loaded = 0;
static uint8_t g_puf_gb_profile = CGB_PROF_BUILTIN;
static unsigned int g_puf_gb_seed = 1;

static inline void puf_gb_ensure_rom(Dict* kwargs) {
    if (g_puf_gb_rom_loaded) return;
    const char* rom_path = getenv("GB_ROM_PATH");
    uint8_t prof = CGB_PROF_GENERIC;
    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(kwargs, "profile")) && it->str && it->str[0]) prof = cgb_profile_from_name(it->str);
    }
    if (!rom_path || !rom_path[0] || !cgb_load_gb_file(rom_path, &g_puf_gb_rom)) {
        cgb_build_builtin_rom(&g_puf_gb_rom);
        g_puf_gb_profile = CGB_PROF_BUILTIN;
    } else {
        g_puf_gb_profile = (prof == CGB_PROF_BUILTIN) ? CGB_PROF_GENERIC : prof;
    }
    g_puf_gb_rom_loaded = 1;
}

static inline void puf_gb_write_obs(Env* env) {
    float tmp[OBS_SIZE];
    cgb_extract_obs_f32(&env->state, tmp);
    obs_t* dst = env->agents[0].observations;
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = puf_gb_obs(tmp[i]);
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    puf_gb_ensure_rom(kwargs);
    env->rom = &g_puf_gb_rom;
    env->profile = g_puf_gb_profile;
    env->frameskip = 4;
    env->rng = 2000u + (g_puf_gb_seed++) * 2654435761u;
    cgb_reset(&env->state, env->rom, env->rng, env->profile, env->frameskip);
}

void puf_reset(Env* env) {
    uint32_t seed = cgb_xorshift32(&env->rng);
    cgb_reset(&env->state, env->rom, seed, env->profile, env->frameskip);
    puf_gb_write_obs(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    int term = 0;
    float r = cgb_step(&env->state, env->rom, action, &term);
    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        uint16_t sc = (uint16_t)env->state.wram[0x0006] | ((uint16_t)env->state.wram[0x0007] << 8);
        env->log.perf += (env->state.profile == CGB_PROF_BUILTIN) ? (float)env->state.wram[0x0009] / 8.0f : (env->state.ep_return > 0.0f ? 1.0f : 0.0f);
        env->log.score += (float)sc;
        env->log.episode_return += env->state.ep_return;
        env->log.episode_length += (float)env->state.step_count;
        env->log.n += 1.0f;
        uint32_t ns = cgb_xorshift32(&env->state.rng);
        cgb_reset(&env->state, env->rom, ns, env->profile, env->frameskip);
    }
    puf_gb_write_obs(env);
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "n", log->n);
}

#include "render.h"
void puf_render(Env* env) { cgb_render_state(&env->state, env->rom); }
void puf_close(Env* env) { (void)env; }
