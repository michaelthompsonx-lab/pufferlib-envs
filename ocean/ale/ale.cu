// CUDA Pure-C Atari 2600 / ALE — standalone GPU env source for --cu builds.
// Runs thousands of byte-exact 6507/TIA/PIA emulators directly on the GPU with
// zero host<->device rollout transfers, warp-cooperative scanline lockstep,
// and O(1) constant/L2 reset-pool snapshots.
#ifndef PUFFER_ALE_GPU_CU
#define PUFFER_ALE_GPU_CU

#define PUF_BACKEND PUF_GPU
#define PUF_ENV_ACTION_MASK
#define CALE_GPU_BUILD

#include <cuda_bf16.h>
#include <cuda_runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"
#endif

typedef __nv_bfloat16 obs_t;
#include "pufferenv.h"
#include "cale.h"

#define OBS_SIZE  128
#define ACT_SIZES {18}
#define NUM_ATNS  1

#define ALE_GPU_BLOCK      128
#define ALE_GPU_RESET_POOL 32

struct Log {
    float perf;
    float score;
    float episode_return;
    float episode_length;
    float lives;
    float n;
};

void puf_log(Log* log, Dict* out) {
    dict_set(out, "perf", log->perf);
    dict_set(out, "score", log->score);
    dict_set(out, "episode_return", log->episode_return);
    dict_set(out, "episode_length", log->episode_length);
    dict_set(out, "lives", log->lives);
    dict_set(out, "n", log->n);
}

typedef struct GpuAleConfig {
    int frameskip;
    float repeat_action_prob;
    int max_episode_frames;
    int episodic_life;
    float reward_clip;
    int noop_max;
    int use_action_mask;
} GpuAleConfig;

// Per-env state. Log MUST be first for PufferLib GPU parallel log reduction.
typedef struct Env {
    Log log;
    Agent agents[1];
    int num_agents;
    int tag;
    int boundary_reached;
    unsigned int rng;

    CAleState state;
    float ep_return;
    float ep_raw_score;
    int ep_length;
} Env;

typedef struct AleGpuClient {
    int width;
    int height;
    int scale;
    uint8_t  fb[CALE_SCREEN_WIDTH * CALE_MAX_HEIGHT];
    uint32_t rgba[CALE_SCREEN_WIDTH * CALE_MAX_HEIGHT];
#ifndef PUF_CUSTOM_WINDOW
    Texture2D tex;
#endif
} AleGpuClient;

__device__ __constant__ CAleRom      d_ale_rom;
__device__ __constant__ GpuAleConfig d_ale_cfg;

static inline int ale_gpu_grid(int n) {
    return (n + ALE_GPU_BLOCK - 1) / ALE_GPU_BLOCK;
}

__device__ static inline void gpu_ale_write_obs(const CAleState* st, obs_t* obs) {
    const float inv = 1.0f / 255.0f;
    __nv_bfloat162* dst = reinterpret_cast<__nv_bfloat162*>(obs);
    #pragma unroll 8
    for (int i = 0; i < 64; i++) {
        float lo = (float)st->pia.ram[i * 2] * inv;
        float hi = (float)st->pia.ram[i * 2 + 1] * inv;
        dst[i] = __floats2bfloat162_rn(lo, hi);
    }
}

__device__ static inline void gpu_ale_fast_reset(CAleState* st, const CAleState* reset_pool) {
    uint32_t r0 = st->rng[0], r1 = st->rng[1], r2 = st->rng[2], r3 = st->rng[3];
    uint32_t slot = cale_rng_next(st) & (ALE_GPU_RESET_POOL - 1u);
    r0 = st->rng[0]; r1 = st->rng[1]; r2 = st->rng[2]; r3 = st->rng[3];
    *st = reset_pool[slot];
    st->rng[0] = r0; st->rng[1] = r1; st->rng[2] = r2; st->rng[3] = r3;
}

__global__ void gpu_ale_reset_kernel(Env* __restrict__ envs,
                                     const CAleState* __restrict__ reset_pool,
                                     obs_t* __restrict__ observations,
                                     float* __restrict__ rewards,
                                     float* __restrict__ terminals,
                                     int num_envs, uint32_t base_seed) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    CAleState st;
    cale_rng_seed(&st, base_seed + (uint32_t)idx * 2654435761u);
    gpu_ale_fast_reset(&st, reset_pool);
    env->state = st;
    env->ep_return = 0.0f;
    env->ep_raw_score = 0.0f;
    env->ep_length = 0;

    gpu_ale_write_obs(&st, observations + (long)idx * OBS_SIZE);
    rewards[idx] = 0.0f;
    terminals[idx] = 0.0f;
}

// Cap registers to 64/thread (1024 threads/SM on Ampere) via __launch_bounds__(128, 8)
// without affecting PPO / policy kernel register budgets.
__global__ void __launch_bounds__(ALE_GPU_BLOCK, 8)
gpu_ale_step_kernel(Env* __restrict__ envs,
                    const CAleState* __restrict__ reset_pool,
                    obs_t* __restrict__ observations,
                    const float* __restrict__ actions,
                    float* __restrict__ rewards,
                    float* __restrict__ terminals,
                    int num_envs) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;

    Env* env = &envs[idx];
    int action = (int)actions[(long)idx * NUM_ATNS];
    if (action < 0 || action >= CALE_NUM_ACTIONS) action = CALE_ACT_NOOP;
    if (d_ale_cfg.use_action_mask && !(d_ale_rom.minimal_act_mask & (1u << action))) {
        action = CALE_ACT_NOOP;
    }

    CAleState st = env->state;
    int term = 0;
    int32_t raw_r = cale_act(&st, &d_ale_rom, action,
                             d_ale_cfg.frameskip,
                             d_ale_cfg.repeat_action_prob,
                             d_ale_cfg.max_episode_frames,
                             d_ale_cfg.episodic_life,
                             &term, NULL);

    float r = (float)raw_r;
    float ep_raw = env->ep_raw_score + r;
    float clip = d_ale_cfg.reward_clip;
    if (clip > 0.0f) {
        if (r > clip) r = clip;
        else if (r < -clip) r = -clip;
    }
    float ep_ret = env->ep_return + r;
    int ep_len = env->ep_length + 1;

    rewards[idx] = r;
    terminals[idx] = (float)term;

    if (term) {
        env->log.perf += ep_raw;
        env->log.score += ep_raw;
        env->log.episode_return += ep_ret;
        env->log.episode_length += (float)ep_len;
        env->log.lives += (float)cale_game_lives(&st, &d_ale_rom);
        env->log.n += 1.0f;

        gpu_ale_fast_reset(&st, reset_pool);
        env->ep_return = 0.0f;
        env->ep_raw_score = 0.0f;
        env->ep_length = 0;
    } else {
        env->ep_return = ep_ret;
        env->ep_raw_score = ep_raw;
        env->ep_length = ep_len;
    }

    env->state = st;
    gpu_ale_write_obs(&st, observations + (long)idx * OBS_SIZE);
}

__global__ void gpu_ale_fill_mask_kernel(unsigned char* __restrict__ mask,
                                         int num_envs, uint32_t bitmask) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_envs) return;
    unsigned char* dst = mask + (size_t)idx * CALE_NUM_ACTIONS;
    #pragma unroll
    for (int a = 0; a < CALE_NUM_ACTIONS; a++) {
        dst[a] = (unsigned char)((bitmask >> a) & 1u);
    }
}

static struct {
    Env* envs;
    CAleState* reset_pool;
    int n;
    obs_t* observations;
    float* actions;
    float* rewards;
    float* terminals;
    unsigned char* action_mask;
    cudaStream_t stream;
    CAleRom rom;
    GpuAleConfig cfg;
    uint32_t reset_seq;
    AleGpuClient* client;
} g_ale_gpu;

Env* puf_vec_create(int n, Dict* env_kwargs,
        obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_ale_gpu, 0, sizeof(g_ale_gpu));
    const char* rom_spec = "breakout";
    g_ale_gpu.cfg.frameskip = 4;
    g_ale_gpu.cfg.repeat_action_prob = 0.25f;
    g_ale_gpu.cfg.max_episode_frames = 108000;
    g_ale_gpu.cfg.episodic_life = 0;
    g_ale_gpu.cfg.reward_clip = 0.0f;
    g_ale_gpu.cfg.noop_max = 30;
    g_ale_gpu.cfg.use_action_mask = 1;

    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_spec = it->str;
        if ((it = dict_find(env_kwargs, "frameskip"))) g_ale_gpu.cfg.frameskip = (int)it->value;
        if ((it = dict_find(env_kwargs, "repeat_action_probability"))) g_ale_gpu.cfg.repeat_action_prob = (float)it->value;
        if ((it = dict_find(env_kwargs, "max_episode_frames"))) g_ale_gpu.cfg.max_episode_frames = (int)it->value;
        if ((it = dict_find(env_kwargs, "episodic_life"))) g_ale_gpu.cfg.episodic_life = (it->value != 0.0);
        if ((it = dict_find(env_kwargs, "reward_clip"))) g_ale_gpu.cfg.reward_clip = (float)it->value;
        if ((it = dict_find(env_kwargs, "noop_max"))) g_ale_gpu.cfg.noop_max = (int)it->value;
        if ((it = dict_find(env_kwargs, "action_mask"))) g_ale_gpu.cfg.use_action_mask = (it->value != 0.0);
    }

    if (cale_resolve_and_load_rom(&g_ale_gpu.rom, rom_spec) != 0) {
        fprintf(stderr, "puf_ale_gpu: failed to load Atari ROM '%s' (set ALE_ROM_DIR or env.rom)\n", rom_spec);
        exit(1);
    }

    cudaMemcpyToSymbol(d_ale_rom, &g_ale_gpu.rom, sizeof(CAleRom));
    cudaMemcpyToSymbol(d_ale_cfg, &g_ale_gpu.cfg, sizeof(GpuAleConfig));

    // Pre-build 32 reset snapshots (with diverse noop_max offsets) on host in ~2 ms
    // so GPU resets are O(1) L2 copies with zero 70-frame warp stalls!
    CAleState host_pool[ALE_GPU_RESET_POOL];
    for (int k = 0; k < ALE_GPU_RESET_POOL; k++) {
        cale_init(&host_pool[k], &g_ale_gpu.rom, 777u + (uint32_t)k * 2654435761u);
        if (g_ale_gpu.cfg.noop_max > 0) {
            int noops = k % (g_ale_gpu.cfg.noop_max + 1);
            if (noops > 0) {
                cale_emulate(&host_pool[k], &g_ale_gpu.rom, CALE_ACT_NOOP, noops, NULL);
            }
        }
    }
    cudaMalloc((void**)&g_ale_gpu.reset_pool, sizeof(host_pool));
    cudaMemcpy(g_ale_gpu.reset_pool, host_pool, sizeof(host_pool), cudaMemcpyHostToDevice);

    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) {
        host_envs[i].num_agents = 1;
        host_envs[i].rng = (unsigned int)(i + 1);
        host_envs[i].agents[0].policy = 0;
    }
    Env* envs = NULL;
    cudaMalloc((void**)&envs, (size_t)n * sizeof(Env));
    cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice);
    free(host_envs);

    g_ale_gpu.envs = envs;
    g_ale_gpu.n = n;
    g_ale_gpu.observations = observations;
    g_ale_gpu.actions = actions;
    g_ale_gpu.rewards = rewards;
    g_ale_gpu.terminals = terminals;
    g_ale_gpu.stream = 0;
    g_ale_gpu.reset_seq = 1;
    return envs;
}

void puf_bind_stream(cudaStream_t stream) {
    g_ale_gpu.stream = stream;
}

void puf_bind_action_mask(unsigned char* mask) {
    g_ale_gpu.action_mask = mask;
    if (mask && g_ale_gpu.n > 0) {
        uint32_t m = g_ale_gpu.cfg.use_action_mask ? g_ale_gpu.rom.minimal_act_mask : 0x3FFFFu;
        gpu_ale_fill_mask_kernel<<<ale_gpu_grid(g_ale_gpu.n), ALE_GPU_BLOCK, 0, g_ale_gpu.stream>>>(
            mask, g_ale_gpu.n, m);
    }
}

void puf_init(Env*, Dict*) {}

void puf_reset(Env*) {
    uint32_t seed = 1000u + (g_ale_gpu.reset_seq++) * 1000003u;
    gpu_ale_reset_kernel<<<ale_gpu_grid(g_ale_gpu.n), ALE_GPU_BLOCK, 0, g_ale_gpu.stream>>>(
        g_ale_gpu.envs, g_ale_gpu.reset_pool,
        g_ale_gpu.observations, g_ale_gpu.rewards, g_ale_gpu.terminals,
        g_ale_gpu.n, seed);
}

void puf_step(Env*) {
    gpu_ale_step_kernel<<<ale_gpu_grid(g_ale_gpu.n), ALE_GPU_BLOCK, 0, g_ale_gpu.stream>>>(
        g_ale_gpu.envs, g_ale_gpu.reset_pool,
        g_ale_gpu.observations, g_ale_gpu.actions,
        g_ale_gpu.rewards, g_ale_gpu.terminals,
        g_ale_gpu.n);
}

void puf_close(Env*) {
    if (g_ale_gpu.client) {
#ifndef PUF_CUSTOM_WINDOW
        UnloadTexture(g_ale_gpu.client->tex);
        CloseWindow();
#endif
        free(g_ale_gpu.client);
        g_ale_gpu.client = NULL;
    }
    if (g_ale_gpu.reset_pool) {
        cudaFree(g_ale_gpu.reset_pool);
        g_ale_gpu.reset_pool = NULL;
    }
    if (g_ale_gpu.envs) {
        cudaFree(g_ale_gpu.envs);
        g_ale_gpu.envs = NULL;
    }
}

void puf_render(Env*) {
#ifndef PUF_CUSTOM_WINDOW
    if (!g_ale_gpu.envs || g_ale_gpu.n < 1) return;
    if (g_ale_gpu.stream) cudaStreamSynchronize(g_ale_gpu.stream);
    Env h;
    cudaMemcpy(&h, g_ale_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);

    if (!g_ale_gpu.client) {
        g_ale_gpu.client = (AleGpuClient*)calloc(1, sizeof(AleGpuClient));
        g_ale_gpu.client->width = CALE_SCREEN_WIDTH;
        g_ale_gpu.client->height = (int)g_ale_gpu.rom.height;
        g_ale_gpu.client->scale = 4;
        char title[128];
        snprintf(title, sizeof(title), "PufferLib C-ALE (GPU) — %s", g_ale_gpu.rom.name);
        InitWindow(g_ale_gpu.client->width * g_ale_gpu.client->scale,
                   g_ale_gpu.client->height * g_ale_gpu.client->scale, title);
        SetTargetFPS(60 / (g_ale_gpu.cfg.frameskip > 0 ? g_ale_gpu.cfg.frameskip : 1));
        Image img = {0};
        img.data = g_ale_gpu.client->rgba;
        img.width = g_ale_gpu.client->width;
        img.height = g_ale_gpu.client->height;
        img.mipmaps = 1;
        img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        g_ale_gpu.client->tex = LoadTextureFromImage(img);
        SetTextureFilter(g_ale_gpu.client->tex, TEXTURE_FILTER_POINT);
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    // Render 1 frame on a scratch host copy of env 0 so GPU state stays untouched.
    CAleState tmp = h.state;
    cale_tia_update(&tmp, &g_ale_gpu.rom, g_ale_gpu.client->fb);
    int npix = g_ale_gpu.client->width * g_ale_gpu.client->height;
    for (int i = 0; i < npix; i++) {
        uint32_t rgb = CALE_NTSC_PALETTE[(g_ale_gpu.client->fb[i] >> 1) & 0x7F];
        uint8_t r = (uint8_t)((rgb >> 16) & 0xFF);
        uint8_t g = (uint8_t)((rgb >> 8) & 0xFF);
        uint8_t b = (uint8_t)(rgb & 0xFF);
        g_ale_gpu.client->rgba[i] = ((uint32_t)0xFF << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
    }
    UpdateTexture(g_ale_gpu.client->tex, g_ale_gpu.client->rgba);

    BeginDrawing();
    ClearBackground(BLACK);
    DrawTextureEx(g_ale_gpu.client->tex, (Vector2){0, 0}, 0.0f, (float)g_ale_gpu.client->scale, WHITE);
    DrawText(TextFormat("%s (GPU) | Score: %.0f | Lives: %d",
             g_ale_gpu.rom.name, h.ep_raw_score, cale_game_lives(&h.state, &g_ale_gpu.rom)),
             8, 8, 18, WHITE);
    EndDrawing();
    puf_web_vsync();
#endif
}

#endif /* PUFFER_ALE_GPU_CU */
