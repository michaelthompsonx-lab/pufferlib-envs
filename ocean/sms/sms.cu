// CUDA Hardware Sega Master System / Game Gear Emulator (Zilog Z80 + VDP) — GPU env for --cu builds.
#ifndef PUFFER_SMS_GPU_CU
#define PUFFER_SMS_GPU_CU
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
#include "csms_env.h"

#define OBS_SIZE  CSMS_OBS_SIZE
#define ACT_SIZES {CSMS_NUM_ACTIONS}
#define NUM_ATNS  1
#define CSMS_GPU_BLOCK 128

struct Log { float perf; float score; float episode_return; float episode_length; float n; };
void puf_log(Log* log, Dict* out) { dict_set(out, "perf", log->perf); dict_set(out, "score", log->score); dict_set(out, "episode_return", log->episode_return); dict_set(out, "episode_length", log->episode_length); dict_set(out, "n", log->n); }
typedef struct Env { Log log; Agent agents[1]; int num_agents; int tag; int boundary_reached; unsigned int rng; CSmsState state; } Env;
static inline int csms_gpu_grid(int n) { return (n + CSMS_GPU_BLOCK - 1) / CSMS_GPU_BLOCK; }

__device__ __forceinline__ void gpu_sms_write_obs_bf16(const CSmsState* st, const CSmsRom* rom, obs_t* dst) {
    float tmp[OBS_SIZE]; csms_write_obs(st, rom, tmp);
    for (int i = 0; i < OBS_SIZE; i++) dst[i] = __float2bfloat16(tmp[i]);
}
__global__ void gpu_sms_reset_kernel(Env* __restrict__ envs, const CSmsRom* __restrict__ rom, obs_t* __restrict__ observations, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, uint32_t seed, int profile_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx];
    csms_reset(&env->state, rom, seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u), profile_id);
    gpu_sms_write_obs_bf16(&env->state, rom, observations + (size_t)idx * OBS_SIZE);
    rewards[idx] = 0.0f; terminals[idx] = 0.0f;
}
__global__ void gpu_sms_step_kernel(Env* __restrict__ envs, const CSmsRom* __restrict__ rom, obs_t* __restrict__ observations, const float* __restrict__ actions, float* __restrict__ rewards, float* __restrict__ terminals, int num_envs, int profile_id) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x; if (idx >= num_envs) return;
    Env* env = &envs[idx]; int action = (int)actions[(size_t)idx * NUM_ATNS];
    float r = csms_step(&env->state, rom, action); int term = (int)env->state.done;
    rewards[idx] = r; terminals[idx] = (float)term;
    if (term) {
        env->log.perf += (float)env->state.won; env->log.score += csms_score(&env->state);
        env->log.episode_return += env->state.ep_return; env->log.episode_length += (float)env->state.steps; env->log.n += 1.0f;
        uint32_t x = env->state.rng_state; x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        csms_reset(&env->state, rom, x ? x : 1u, profile_id);
    }
    gpu_sms_write_obs_bf16(&env->state, rom, observations + (size_t)idx * OBS_SIZE);
}

static struct { Env* envs; CSmsRom* d_rom; int n; int profile_id; obs_t* observations; float* actions; float* rewards; float* terminals; cudaStream_t stream; uint32_t reset_seq; } g_sms_gpu;
Env* puf_vec_create(int n, Dict* env_kwargs, obs_t* observations, float* actions, float* rewards, float* terminals) {
    memset(&g_sms_gpu, 0, sizeof(g_sms_gpu));
    CSmsRom* h_rom = (CSmsRom*)calloc(1, sizeof(CSmsRom));
    const char* rom_path = getenv("SMS_ROM_PATH");
    int prof = CSMS_PROF_ALEX_KIDD;
    if (env_kwargs) {
        DictItem* it;
        if ((it = dict_find(env_kwargs, "rom")) && it->str && it->str[0]) rom_path = it->str;
        if ((it = dict_find(env_kwargs, "profile")) && it->str && it->str[0]) prof = csms_profile_from_name(it->str);
    }
    csms_load_rom_file(h_rom, rom_path);
    g_sms_gpu.profile_id = prof;
    cudaMalloc((void**)&g_sms_gpu.d_rom, sizeof(CSmsRom));
    cudaMemcpy(g_sms_gpu.d_rom, h_rom, sizeof(CSmsRom), cudaMemcpyHostToDevice);
    free(h_rom);

    Env* host_envs = (Env*)calloc((size_t)n, sizeof(Env));
    for (int i = 0; i < n; i++) { host_envs[i].num_agents = 1; host_envs[i].rng = (unsigned int)(i + 1); }
    Env* envs = NULL; cudaMalloc((void**)&envs, (size_t)n * sizeof(Env)); cudaMemcpy(envs, host_envs, (size_t)n * sizeof(Env), cudaMemcpyHostToDevice); free(host_envs);
    g_sms_gpu.envs = envs; g_sms_gpu.n = n; g_sms_gpu.observations = observations; g_sms_gpu.actions = actions; g_sms_gpu.rewards = rewards; g_sms_gpu.terminals = terminals; g_sms_gpu.stream = 0; g_sms_gpu.reset_seq = 1;
    return envs;
}
void puf_bind_stream(cudaStream_t stream) { g_sms_gpu.stream = stream; }
void puf_init(Env*, Dict*) {}
void puf_reset(Env*) { uint32_t seed = 22000u + (g_sms_gpu.reset_seq++) * 1000003u; gpu_sms_reset_kernel<<<csms_gpu_grid(g_sms_gpu.n), CSMS_GPU_BLOCK, 0, g_sms_gpu.stream>>>(g_sms_gpu.envs, g_sms_gpu.d_rom, g_sms_gpu.observations, g_sms_gpu.rewards, g_sms_gpu.terminals, g_sms_gpu.n, seed, g_sms_gpu.profile_id); }
void puf_step(Env*) { gpu_sms_step_kernel<<<csms_gpu_grid(g_sms_gpu.n), CSMS_GPU_BLOCK, 0, g_sms_gpu.stream>>>(g_sms_gpu.envs, g_sms_gpu.d_rom, g_sms_gpu.observations, g_sms_gpu.actions, g_sms_gpu.rewards, g_sms_gpu.terminals, g_sms_gpu.n, g_sms_gpu.profile_id); }
void puf_close(Env*) { if (g_sms_gpu.envs) { cudaFree(g_sms_gpu.envs); g_sms_gpu.envs = NULL; } if (g_sms_gpu.d_rom) { cudaFree(g_sms_gpu.d_rom); g_sms_gpu.d_rom = NULL; } }
#include "render.h"
void puf_render(Env*) {
    if (!g_sms_gpu.envs || g_sms_gpu.n < 1) return;
    if (g_sms_gpu.stream) cudaStreamSynchronize(g_sms_gpu.stream);
    static CSmsRom* s_rom = NULL;
    if (!s_rom && g_sms_gpu.d_rom) { s_rom = (CSmsRom*)malloc(sizeof(CSmsRom)); cudaMemcpy(s_rom, g_sms_gpu.d_rom, sizeof(CSmsRom), cudaMemcpyDeviceToHost); }
    Env* h = (Env*)malloc(sizeof(Env)); if (!h) return;
    cudaMemcpy(h, g_sms_gpu.envs, sizeof(Env), cudaMemcpyDeviceToHost);
    csms_render_state(&h->state, s_rom);
    free(h);
}
#endif
