// CUDA Hardware Bandai WonderSwan / WSC Emulator (NEC V30MZ 16-bit x86) — GPU env for --cu builds.
#ifndef PUFFER_WONDERSWAN_GPU_CU
#define PUFFER_WONDERSWAN_GPU_CU
#define PUF_BACKEND PUF_GPU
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
#include "cws_env.h"

#define OBS_SIZE  CWS_OBS_SIZE
#define ACT_SIZES {CWS_NUM_ACTIONS}
#define NUM_ATNS  1
#define CWS_GPU_BLOCK 128

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
typedef struct Env { Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CWsState state; } Env;
static inline int cws_gpu_grid(int n) { return (n + CWS_GPU_BLOCK - 1) / CWS_GPU_BLOCK; }

__device__ __forceinline__ void gpu_ws_write_obs_bf16(const CWsState* st, obs_t* dst) {
    float tmp[OBS_SIZE]; cws_write_obs(st, tmp);
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = __float2bfloat16(tmp[i]);
}
__global__ void gpu_ws_reset_kernel(Env* __restrict__ envs, const CWsRom* __restrict__ rom, obs_t* __restrict__ observations, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, uint32_t seed, int profile_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx];
    cws_reset(&env->state, rom, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), profile_id);
    gpu_ws_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f; terminals[idx] = 0.0f;
}
__global__ void gpu_ws_step_kernel(Env* __restrict__ envs, const CWsRom* __restrict__ rom, obs_t* __restrict__ observations, const float* __restrict__ actions, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int profile_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = cws_step(&env->state, rom, action); int term = (int)env->state.done;
    rewards[idx] = r; terminals[idx] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += cws_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.step_count; env->log.n += 1.0f;
        cws_reset(&env->state, rom, cws_rng_next(&env->state.rng_state), profile_id);
    }
    gpu_ws_write_obs_bf16(&env->state, observations + (size_t)idx * OBS_SIZE);
}

static struct { Env* envs; CWsRom* d_rom; int n; int profile_id; obs_t* observations; float* actions; float* rewards; float* terminals; cudaStream_t stream; uint32_t reset_seq; } g_ws_gpu;
Env* puf_vec_create(int n, Dict* env_kwargs, obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_ws_gpu, 0, sizeof(g_ws_gpu));
    CWsRom* h_rom = (CWsRom*)calloc(1, sizeof(CWsRom));
    const char* rom_path = getenv("WS_ROM_PATH");
    int prof = CWS_PROF_GUNPEY;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(env_kwargs, "profile")) && it->str && it->str[0]) prof = cws_profile_from_name(it->str);
    }
    cws_load_rom_file(h_rom, rom_path);
    g_ws_gpu.profile_id = prof;
    cudaMalloc((void**)&g_ws_gpu.d_rom, sizeof(CWsRom));
    cudaMemcpy(g_ws_gpu.d_rom, h_rom, sizeof(CWsRom), cudaMemcpyHostToDevice);
    free(h_rom);

    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL; cudaMalloc((void**)&envs, (size_t)n * sizeof(Env)); cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice); free(host_envs);
    g_ws_gpu.envs = envs; g_ws_gpu.n = n; g_ws_gpu.observations = observations; g_ws_gpu.actions = actions; g_ws_gpu.rewards = rewards; g_ws_gpu.terminals = terminals; g_ws_gpu.stream = 0; g_ws_gpu.reset_seq = 1;
    return envs;
}
void puf_bind_stream(cudaStream_t stream) { g_ws_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}
void puf_reset(Env*) { uint32_t seed = 30000u + (g_ws_gpu.reset_seq++) * 1000003u; gpu_ws_reset_kernel<<<cws_gpu_grid(g_ws_gpu.n), CWS_GPU_BLOCK, 0, g_ws_gpu.stream>>>(g_ws_gpu.envs, g_ws_gpu.d_rom, g_ws_gpu.observations, g_ws_gpu.rewards, g_ws_gpu.terminals, g_ws_gpu.n, seed, g_ws_gpu.profile_id); }
void puf_step(Env*) { gpu_ws_step_kernel<<<cws_gpu_grid(g_ws_gpu.n), CWS_GPU_BLOCK, 0, g_ws_gpu.stream>>>(g_ws_gpu.envs, g_ws_gpu.d_rom, g_ws_gpu.observations, g_ws_gpu.actions, g_ws_gpu.rewards, g_ws_gpu.terminals, g_ws_gpu.n, g_ws_gpu.profile_id); }
void puf_close(Env*) { if (g_ws_gpu.envs) { cudaFree(g_ws_gpu.envs); g_ws_gpu.envs = NULL; } if (g_ws_gpu.d_rom) { cudaFree(g_ws_gpu.d_rom); g_ws_gpu.d_rom = NULL; } }
#include "render.h"
void puf_render(Env*) {
    if (!g_ws_gpu.envs || g_ws_gpu.n < 1) return;
    if (g_ws_gpu.stream) cudaStreamSynchronize(g_ws_gpu.stream);
    static CWsRom* s_rom = NULL;
    if (!s_rom && g_ws_gpu.d_rom) { s_rom = (CWsRom*)malloc(sizeof(CWsRom)); cudaMemcpy(s_rom, g_ws_gpu.d_rom, sizeof(CWsRom), cudaMemcpyDeviceToHost); }
    Env* h = (Env*)malloc(sizeof(Env)); if (!h) return;
    cudaMemcpy(h, g_ws_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    cws_render_state(&h->state, s_rom);
    free(h);
}
#endif
