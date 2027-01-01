#pragma once

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <pthread.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"
#endif

#if defined(from_float) && !defined(PRECISION_FLOAT)
typedef precision_t obs_t;
static inline obs_t puf_ale_obs(float x) { return from_float(x); }
#else
typedef float obs_t;
static inline obs_t puf_ale_obs(float x) { return x; }
#endif

#include "pufferenv.h"
#include "cale.h"

#define OBS_SIZE  128
#define ACT_SIZES {18}
#define NUM_ATNS  1

struct Log {
    float perf;
    float score;
    float episode_return;
    float episode_length;
    float lives;
    float n;
};

typedef struct AleClient {
    int width;
    int height;
    int scale;
    uint8_t  fb[CALE_SCREEN_WIDTH * CALE_MAX_HEIGHT];
    uint32_t rgba[CALE_SCREEN_WIDTH * CALE_MAX_HEIGHT];
#ifndef PUF_CUSTOM_WINDOW
    Texture2D tex;
#endif
} AleClient;

struct Env {
    AleClient* client;
    Log log;
    Agent agents[1];
    int num_agents;
    int tag;
    int boundary_reached;
    unsigned int rng;

    CAleState state;
    const CAleRom* rom;

    int frameskip;
    float repeat_action_prob;
    int max_episode_frames;
    int episodic_life;
    float reward_clip;
    int noop_max;
    int use_action_mask;
    uint32_t seed;

    float ep_return;
    float ep_raw_score;
    int ep_length;
};

/* Thread-safe shared ROM cache so thousands of envs share one read-only CAleRom. */
#define PUF_ALE_MAX_ROMS 16
static pthread_mutex_t g_puf_ale_rom_mu = PTHREAD_MUTEX_INITIALIZER;
static CAleRom g_puf_ale_roms[PUF_ALE_MAX_ROMS];
static char g_puf_ale_rom_keys[PUF_ALE_MAX_ROMS][256];
static int g_puf_ale_rom_count = 0;
static uint32_t g_puf_ale_seed_seq = 1;

static const CAleRom* puf_ale_get_rom(const char* rom_spec) {
    pthread_mutex_lock(&g_puf_ale_rom_mu);
    cale_tia_init_tables();
    for (int i = 0; i < g_puf_ale_rom_count; i++) {
        if (strcmp(g_puf_ale_rom_keys[i], rom_spec) == 0) {
            const CAleRom* r = &g_puf_ale_roms[i];
            pthread_mutex_unlock(&g_puf_ale_rom_mu);
            return r;
        }
    }
    if (g_puf_ale_rom_count >= PUF_ALE_MAX_ROMS) {
        fprintf(stderr, "puf_ale: ROM cache full (max %d)\n", PUF_ALE_MAX_ROMS);
        pthread_mutex_unlock(&g_puf_ale_rom_mu);
        exit(1);
    }
    CAleRom* slot = &g_puf_ale_roms[g_puf_ale_rom_count];
    if (cale_resolve_and_load_rom(slot, rom_spec) != 0) {
        fprintf(stderr, "puf_ale: failed to load Atari ROM '%s' (set ALE_ROM_DIR or env.rom)\n", rom_spec);
        pthread_mutex_unlock(&g_puf_ale_rom_mu);
        exit(1);
    }
    snprintf(g_puf_ale_rom_keys[g_puf_ale_rom_count], sizeof(g_puf_ale_rom_keys[0]), "%s", rom_spec);
    g_puf_ale_rom_count++;
    pthread_mutex_unlock(&g_puf_ale_rom_mu);
    return slot;
}

static inline void puf_ale_write_obs(Env* env) {
    obs_t* obs = env->agents[0].observations;
    const float inv = 1.0f / 255.0f;
    for (int i = 0; i < OBS_SIZE; i++) {
        obs[i] = puf_ale_obs((float)env->state.pia.ram[i] * inv);
    }
    unsigned char* mask = env->agents[0].action_mask;
    if (mask) {
        uint32_t m = env->use_action_mask ? env->rom->minimal_act_mask : 0x3FFFFu;
        for (int a = 0; a < CALE_NUM_ACTIONS; a++) {
            mask[a] = (unsigned char)((m >> a) & 1u);
        }
    }
}

void puf_init(Env* env, Dict* kwargs) {
    memset(env, 0, sizeof(*env));
    env->num_agents = 1;
    env->agents[0].policy = 0;
    env->agents[0].action_mask = NULL;

    const char* rom_spec = "breakout";
    env->frameskip = 4;
    env->repeat_action_prob = 0.25f;
    env->max_episode_frames = 108000;
    env->episodic_life = 0;
    env->reward_clip = 0.0f;
    env->noop_max = 0;
    env->use_action_mask = 1;

    if (kwargs) {
        DictItem* it;
        if ((it = dict_find(kwargs, "rom")) && it->str && it->str[0]) rom_spec = it->str;
        if ((it = dict_find(kwargs, "frameskip"))) env->frameskip = (int)it->value;
        if ((it = dict_find(kwargs, "repeat_action_probability"))) env->repeat_action_prob = (float)it->value;
        if ((it = dict_find(kwargs, "max_episode_frames"))) env->max_episode_frames = (int)it->value;
        if ((it = dict_find(kwargs, "episodic_life"))) env->episodic_life = (it->value != 0.0);
        if ((it = dict_find(kwargs, "reward_clip"))) env->reward_clip = (float)it->value;
        if ((it = dict_find(kwargs, "noop_max"))) env->noop_max = (int)it->value;
        if ((it = dict_find(kwargs, "action_mask"))) env->use_action_mask = (it->value != 0.0);
    }

    env->rom = puf_ale_get_rom(rom_spec);
    pthread_mutex_lock(&g_puf_ale_rom_mu);
    env->seed = 1000u + (g_puf_ale_seed_seq++) * 2654435761u;
    pthread_mutex_unlock(&g_puf_ale_rom_mu);

    cale_init(&env->state, env->rom, env->seed);
}

void puf_reset(Env* env) {
    cale_reset(&env->state, env->rom);
    if (env->noop_max > 0) {
        int noops = (int)(cale_rng_next(&env->state) % (uint32_t)(env->noop_max + 1));
        if (noops > 0) {
            cale_emulate(&env->state, env->rom, CALE_ACT_NOOP, noops, NULL);
        }
    }
    env->ep_return = 0.0f;
    env->ep_raw_score = 0.0f;
    env->ep_length = 0;
    puf_ale_write_obs(env);
}

void puf_step(Env* env) {
    int action = (int)env->agents[0].actions[0];
    if (action < 0 || action >= CALE_NUM_ACTIONS) action = CALE_ACT_NOOP;
    if (env->use_action_mask && !(env->rom->minimal_act_mask & (1u << action))) {
        action = CALE_ACT_NOOP;
    }

    uint8_t* fb = env->client ? env->client->fb : NULL;
    int term = 0;
    int32_t raw_r = cale_act(&env->state, env->rom, action, env->frameskip,
                             env->repeat_action_prob, env->max_episode_frames,
                             env->episodic_life, &term, fb);

    float r = (float)raw_r;
    env->ep_raw_score += r;
    if (env->reward_clip > 0.0f) {
        if (r > env->reward_clip) r = env->reward_clip;
        else if (r < -env->reward_clip) r = -env->reward_clip;
    }
    env->ep_return += r;
    env->ep_length++;

    env->agents[0].rewards[0] = r;
    env->agents[0].terminals[0] = (float)term;

    if (term) {
        env->log.perf += env->ep_raw_score;
        env->log.score += env->ep_raw_score;
        env->log.episode_return += env->ep_return;
        env->log.episode_length += (float)env->ep_length;
        env->log.lives += (float)cale_game_lives(&env->state, env->rom);
        env->log.n += 1.0f;
        puf_reset(env);
    } else {
        puf_ale_write_obs(env);
    }
}

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "lives", log->lives);
    dict_set(out, "n", log->n);
}

void puf_render(Env* env) {
#ifndef PUF_CUSTOM_WINDOW
    if (!env->client) {
        env->client = (AleClient*)calloc(1, sizeof(AleClient));
        env->client->width = CALE_SCREEN_WIDTH;
        env->client->height = (int)env->rom->height;
        env->client->scale = 4;
        char title[128];
        snprintf(title, sizeof(title), "PufferLib C-ALE — %s", env->rom->name);
        InitWindow(env->client->width * env->client->scale,
                   env->client->height * env->client->scale, title);
        SetTargetFPS(60 / (env->frameskip > 0 ? env->frameskip : 1));
        Image img = {0};
        img.data = env->client->rgba;
        img.width = env->client->width;
        img.height = env->client->height;
        img.mipmaps = 1;
        img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        env->client->tex = LoadTextureFromImage(img);
        SetTextureFilter(env->client->tex, TEXTURE_FILTER_POINT);
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    int npix = env->client->width * env->client->height;
    for (int i = 0; i < npix; i++) {
        uint32_t rgb = CALE_NTSC_PALETTE[(env->client->fb[i] >> 1) & 0x7F];
        uint8_t r = (uint8_t)((rgb >> 16) & 0xFF);
        uint8_t g = (uint8_t)((rgb >> 8) & 0xFF);
        uint8_t b = (uint8_t)(rgb & 0xFF);
        env->client->rgba[i] = ((uint32_t)0xFF << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
    }
    UpdateTexture(env->client->tex, env->client->rgba);

    BeginDrawing();
    ClearBackground(BLACK);
    DrawTextureEx(env->client->tex, (Vector2){0, 0}, 0.0f, (float)env->client->scale, WHITE);
    DrawText(TextFormat("%s | Score: %.0f | Lives: %d",
             env->rom->name, env->ep_raw_score, cale_game_lives(&env->state, env->rom)),
             8, 8, 18, WHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)env;
#endif
}

void puf_close(Env* env) {
    if (env->client) {
#ifndef PUF_CUSTOM_WINDOW
        UnloadTexture(env->client->tex);
        CloseWindow();
#endif
        free(env->client);
        env->client = NULL;
    }
}
