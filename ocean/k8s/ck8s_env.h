#pragma once
#include "ck8s_types.h"
#include <string.h>

static CK8S_HD inline uint32_t ck8s_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0xA511E9B3u;
    return *s;
}

static CK8S_HD inline int ck8s_scen_from_name(const char* name) {
    if (!name) return CK8S_SCEN_GPU_DAG;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'g') return CK8S_SCEN_GPU_DAG;
    if (name[0] == 't') return CK8S_SCEN_THERMAL_DC;
    if (name[0] == 's') return CK8S_SCEN_SLO_BURST;
    if (name[0] == 'c') return CK8S_SCEN_CARBON_AWARE;
    return CK8S_SCEN_GPU_DAG;
}

/* Deterministic integer cosine-like carbon intensity (gCO2/kWh: 100..500) */
static CK8S_HD inline int ck8s_carbon_intensity(const CK8sState* st) {
    static const uint16_t curve[16] = {
        480, 460, 420, 360, 290, 220, 160, 120,
        110, 140, 200, 270, 340, 410, 460, 490
    };
    int idx = ((int)(st->tick >> 2) + (int)st->carbon_phase) & 15;
    return (int)curve[idx];
}

static CK8S_HD inline void ck8s_spawn_job(CK8sState* st, int slot, uint8_t deps) {
    int sc = st->scen_id;
    st->job_state[slot] = CK8S_JOB_QUEUED;
    st->job_node[slot] = 0;
    st->job_deps[slot] = deps;
    st->job_arrival[slot] = st->tick;

    if (sc == CK8S_SCEN_GPU_DAG) {
        st->job_cpu[slot] = (uint8_t)(2 + (ck8s_rng_next(&st->rng_state) % 6u));
        st->job_gpu[slot] = (uint8_t)(1 + (ck8s_rng_next(&st->rng_state) % 4u));
        st->job_mem[slot] = (uint8_t)(4 + (ck8s_rng_next(&st->rng_state) % 10u));
        st->job_dur[slot] = (uint8_t)(3 + (ck8s_rng_next(&st->rng_state) % 6u));
        st->job_prio[slot] = (uint8_t)(1 + (ck8s_rng_next(&st->rng_state) % 3u));
        st->job_deadline[slot] = (uint16_t)(st->tick + st->job_dur[slot] + 18);
    } else if (sc == CK8S_SCEN_THERMAL_DC) {
        /* Heavy GPU jobs that generate high rack heat */
        st->job_cpu[slot] = (uint8_t)(3 + (ck8s_rng_next(&st->rng_state) % 6u));
        st->job_gpu[slot] = (uint8_t)(2 + (ck8s_rng_next(&st->rng_state) % 5u));
        st->job_mem[slot] = (uint8_t)(6 + (ck8s_rng_next(&st->rng_state) % 10u));
        st->job_dur[slot] = (uint8_t)(4 + (ck8s_rng_next(&st->rng_state) % 6u));
        st->job_prio[slot] = 2;
        st->job_deadline[slot] = (uint16_t)(st->tick + st->job_dur[slot] + 22);
    } else if (sc == CK8S_SCEN_SLO_BURST) {
        /* Mix of tight-deadline high-priority inference and longer batch jobs */
        int urgent = (ck8s_rng_next(&st->rng_state) % 3u) == 0u;
        st->job_cpu[slot] = (uint8_t)(urgent ? (1 + (ck8s_rng_next(&st->rng_state) % 3u)) : (3 + (ck8s_rng_next(&st->rng_state) % 6u)));
        st->job_gpu[slot] = (uint8_t)(urgent ? (1 + (ck8s_rng_next(&st->rng_state) % 2u)) : (2 + (ck8s_rng_next(&st->rng_state) % 4u)));
        st->job_mem[slot] = (uint8_t)(2 + (ck8s_rng_next(&st->rng_state) % 10u));
        st->job_dur[slot] = (uint8_t)(urgent ? (2 + (ck8s_rng_next(&st->rng_state) % 3u)) : (5 + (ck8s_rng_next(&st->rng_state) % 7u)));
        st->job_prio[slot] = (uint8_t)(urgent ? 4 : 1);
        st->job_deadline[slot] = (uint16_t)(st->tick + st->job_dur[slot] + (urgent ? 5 : 24));
    } else {
        /* Carbon-aware deferrable batch jobs */
        st->job_cpu[slot] = (uint8_t)(2 + (ck8s_rng_next(&st->rng_state) % 6u));
        st->job_gpu[slot] = (uint8_t)(1 + (ck8s_rng_next(&st->rng_state) % 4u));
        st->job_mem[slot] = (uint8_t)(4 + (ck8s_rng_next(&st->rng_state) % 10u));
        st->job_dur[slot] = (uint8_t)(3 + (ck8s_rng_next(&st->rng_state) % 5u));
        st->job_prio[slot] = (uint8_t)(1 + (ck8s_rng_next(&st->rng_state) % 2u));
        st->job_deadline[slot] = (uint16_t)(st->tick + st->job_dur[slot] + 32);
    }
    st->job_rem[slot] = st->job_dur[slot];
}

static CK8S_HD inline void ck8s_spawn_dag_wave(CK8sState* st) {
    st->completed_mask = 0u;
    st->wave_idx++;
    /* 8-job DAG: 0,1 roots; 2 depends on 0; 3 depends on 1; 4 depends on 0&1; 5 on 2&4; 6 on 3&4; 7 sink on 5&6 */
    static const uint8_t dag_deps[8] = {
        0x00, 0x00, 0x01, 0x02, 0x03, 0x14, 0x18, 0x60
    };
    for (int j = 0; j < CK8S_QUEUE; j++) {
        uint8_t d = (st->scen_id == CK8S_SCEN_GPU_DAG) ? dag_deps[j] :
                    (j >= 4 && st->scen_id == CK8S_SCEN_THERMAL_DC ? (uint8_t)(1u << (j - 4)) : 0u);
        ck8s_spawn_job(st, j, d);
    }
}

static CK8S_HD inline int ck8s_job_ready(const CK8sState* st, int j) {
    if (st->job_state[j] != CK8S_JOB_QUEUED) return 0;
    return ((st->job_deps[j] & st->completed_mask) == st->job_deps[j]) ? 1 : 0;
}

static CK8S_HD inline int ck8s_can_place(const CK8sState* st, int j, int r) {
    if (!ck8s_job_ready(st, j)) return 0;
    if ((int)st->node_cpu_used[r] + (int)st->job_cpu[j] > (int)st->node_cpu_cap[r]) return 0;
    if ((int)st->node_gpu_used[r] + (int)st->job_gpu[j] > (int)st->node_gpu_cap[r]) return 0;
    if ((int)st->node_mem_used[r] + (int)st->job_mem[j] > (int)st->node_mem_cap[r]) return 0;
    return 1;
}

static CK8S_HD inline uint64_t ck8s_legal_mask(const CK8sState* st) {
    if (st->done) return (1ULL << 35);
    uint64_t mask = (1ULL << 32) | (1ULL << 33) | (1ULL << 34) | (1ULL << 35);
    for (int j = 0; j < CK8S_QUEUE; j++) {
        if (!ck8s_job_ready(st, j)) continue;
        for (int r = 0; r < CK8S_NODES; r++) {
            if (ck8s_can_place(st, j, r)) {
                mask |= (1ULL << (j * 4 + r));
            }
        }
    }
    return mask;
}

static CK8S_HD inline void ck8s_reset(CK8sState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CK8sState));
    st->rng_state = seed ? seed : 0xC1057E81u;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(ck8s_rng_next(&st->rng_state) % CK8S_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CK8S_NUM_SCENARIOS);
    st->max_ticks = 96;
    st->jobs_target = 16;
    st->crac_mode = 1; /* NORMAL */
    st->ambient_temp = (uint16_t)(220 + (ck8s_rng_next(&st->rng_state) % 60u)); /* 22.0..27.9C */
    st->carbon_phase = (uint8_t)(ck8s_rng_next(&st->rng_state) & 15u);

    /* Heterogeneous cluster racks: Rack 0-1 H100 heavy, Rack 2-3 balanced */
    static const uint8_t cpu_c[4] = {16, 16, 12, 12};
    static const uint8_t gpu_c[4] = { 8,  8,  6,  6};
    static const uint8_t mem_c[4] = {32, 32, 24, 24};
    for (int r = 0; r < CK8S_NODES; r++) {
        st->node_cpu_cap[r] = cpu_c[r];
        st->node_gpu_cap[r] = gpu_c[r];
        st->node_mem_cap[r] = mem_c[r];
        st->node_temp[r] = (int16_t)(st->ambient_temp + 120); /* 34..40C idle */
        st->node_power[r] = 400;
    }
    st->peak_temp = (uint16_t)st->node_temp[0];
    ck8s_spawn_dag_wave(st);
}

static CK8S_HD inline void ck8s_write_obs(const CK8sState* st, float* obs) {
    for (int i = 0; i < CK8S_OBS_SIZE; i++) obs[i] = 0.0f;
    /* Rack features: 4 * 10 = 40 floats (0..39) */
    for (int r = 0; r < CK8S_NODES; r++) {
        int b = r * 10;
        obs[b + 0] = (float)st->node_cpu_used[r] / (float)st->node_cpu_cap[r];
        obs[b + 1] = (float)st->node_gpu_used[r] / (float)st->node_gpu_cap[r];
        obs[b + 2] = (float)st->node_mem_used[r] / (float)st->node_mem_cap[r];
        obs[b + 3] = (float)(st->node_cpu_cap[r] - st->node_cpu_used[r]) * 0.0625f;
        obs[b + 4] = (float)(st->node_gpu_cap[r] - st->node_gpu_used[r]) * 0.125f;
        obs[b + 5] = (float)(st->node_mem_cap[r] - st->node_mem_used[r]) * 0.03125f;
        obs[b + 6] = (float)(st->node_temp[r] - 200) * (1.0f / 800.0f);
        obs[b + 7] = (st->node_temp[r] >= 850) ? 1.0f : 0.0f;
        obs[b + 8] = (float)st->node_power[r] * (1.0f / 4000.0f);
        obs[b + 9] = (float)(st->node_temp[r] - (int)st->ambient_temp) * (1.0f / 700.0f);
    }

    /* Job queue features: 8 * 12 = 96 floats (40..135) */
    for (int j = 0; j < CK8S_QUEUE; j++) {
        int b = 40 + j * 12;
        obs[b + 0] = (st->job_state[j] == CK8S_JOB_QUEUED) ? 1.0f : 0.0f;
        obs[b + 1] = (st->job_state[j] == CK8S_JOB_RUNNING) ? 1.0f : 0.0f;
        obs[b + 2] = (st->job_state[j] == CK8S_JOB_DONE) ? 1.0f : 0.0f;
        obs[b + 3] = ck8s_job_ready(st, j) ? 1.0f : 0.0f;
        obs[b + 4] = (float)st->job_cpu[j] * 0.125f;
        obs[b + 5] = (float)st->job_gpu[j] * 0.16666667f;
        obs[b + 6] = (float)st->job_mem[j] * 0.0625f;
        obs[b + 7] = (float)st->job_rem[j] * 0.1f;
        obs[b + 8] = (float)st->job_prio[j] * 0.25f;
        int slack = (int)st->job_deadline[j] - (int)st->tick - (int)st->job_rem[j];
        if (slack < -16) slack = -16;
        if (slack > 32) slack = 32;
        obs[b + 9] = (float)slack * 0.03125f;
        obs[b + 10] = (float)st->job_node[j] * 0.25f;
        /* Number of unresolved deps */
        uint8_t rem_d = (uint8_t)(st->job_deps[j] & (uint8_t)(~st->completed_mask));
        int dc = 0;
        while (rem_d) { rem_d &= (uint8_t)(rem_d - 1u); dc++; }
        obs[b + 11] = (float)dc * 0.25f;
    }

    /* Global telemetry: 20 floats (136..155) */
    obs[136] = (float)st->tick / (float)st->max_ticks;
    obs[137] = (float)st->jobs_done / (float)st->jobs_target;
    obs[138] = (float)st->crac_mode * 0.5f;
    obs[139] = (float)ck8s_carbon_intensity(st) * (1.0f / 500.0f);
    obs[140] = (float)(st->ambient_temp - 200) * 0.01f;
    obs[141] = (float)st->slo_misses * 0.1f;
    obs[142] = (float)st->throttle_ticks * 0.05f;
    obs[143] = (float)(st->peak_temp - 200) * (1.0f / 800.0f);
    float pue = (st->total_it_wh > 0u) ? (1.0f + (float)st->total_cool_wh / (float)st->total_it_wh) : 1.25f;
    obs[144] = pue * 0.5f;
    if (st->scen_id < CK8S_NUM_SCENARIOS) obs[148 + st->scen_id] = 1.0f;

    /* Legal action mask: 36 floats (156..191) */
    uint64_t mask = ck8s_legal_mask(st);
    for (int a = 0; a < CK8S_NUM_ACTIONS; a++) {
        obs[156 + a] = ((mask >> a) & 1ULL) ? 1.0f : 0.0f;
    }
}

static CK8S_HD inline int32_t ck8s_advance_tick_m(CK8sState* st) {
    int32_t rew_m = -20;
    st->tick++;

    static const int cool_gain[3]  = {12, 22, 36};
    static const int crac_base_w[3] = {500, 1200, 2600};
    int it_watts_total = 0;

    for (int r = 0; r < CK8S_NODES; r++) {
        int pw = 350 + (int)st->node_cpu_used[r] * 45 + (int)st->node_gpu_used[r] * 350 + (int)st->node_mem_used[r] * 10;
        st->node_power[r] = (uint16_t)pw;
        it_watts_total += pw;

        int heat_in = pw / 38;
        int diff = (int)st->node_temp[r] - (int)st->ambient_temp;
        if (diff < 0) diff = 0;
        int cool_out = (diff * cool_gain[st->crac_mode]) / 100 + (st->crac_mode * 12);
        int nt = (int)st->node_temp[r] + heat_in - cool_out;
        if (nt < (int)st->ambient_temp + 40) nt = (int)st->ambient_temp + 40;
        if (nt > 1050) nt = 1050;
        st->node_temp[r] = (int16_t)nt;
        if (nt > (int)st->peak_temp) st->peak_temp = (uint16_t)nt;
        if (nt >= 850) {
            st->throttle_ticks++;
            rew_m -= (st->scen_id == CK8S_SCEN_THERMAL_DC) ? 250 : 100;
        }
    }

    int cool_watts = crac_base_w[st->crac_mode] + (it_watts_total * (12 + st->crac_mode * 14)) / 100;
    st->total_it_wh += (uint32_t)(it_watts_total / 10);
    st->total_cool_wh += (uint32_t)(cool_watts / 10);
    int carbon = ck8s_carbon_intensity(st);
    int step_carbon = ((it_watts_total + cool_watts) * carbon) / 10000;
    st->total_carbon += (uint32_t)step_carbon;

    if (st->scen_id == CK8S_SCEN_THERMAL_DC) {
        rew_m -= (cool_watts * 18) / 1000;
    } else if (st->scen_id == CK8S_SCEN_CARBON_AWARE) {
        rew_m -= step_carbon / 2;
    }

    int all_done = 1;
    for (int j = 0; j < CK8S_QUEUE; j++) {
        if (st->job_state[j] == CK8S_JOB_RUNNING) {
            int r = st->job_node[j];
            int progress = (st->node_temp[r] >= 850 && (st->tick & 1u)) ? 0 : 1;
            if (st->job_rem[j] > progress) {
                st->job_rem[j] = (uint8_t)(st->job_rem[j] - progress);
            } else {
                st->job_rem[j] = 0;
                st->job_state[j] = CK8S_JOB_DONE;
                st->completed_mask |= (uint8_t)(1u << j);
                st->node_cpu_used[r] = (uint8_t)(st->node_cpu_used[r] - st->job_cpu[j]);
                st->node_gpu_used[r] = (uint8_t)(st->node_gpu_used[r] - st->job_gpu[j]);
                st->node_mem_used[r] = (uint8_t)(st->node_mem_used[r] - st->job_mem[j]);
                st->jobs_done++;
                uint32_t jct = (uint32_t)(st->tick - st->job_arrival[j]);
                st->total_jct += jct;
                int32_t jrew_m = 500 + 150 * (int32_t)st->job_prio[j];
                if (st->tick <= st->job_deadline[j]) {
                    jrew_m += 250 * (int32_t)st->job_prio[j];
                } else {
                    st->slo_misses++;
                    jrew_m -= (st->scen_id == CK8S_SCEN_SLO_BURST) ? 400 : 150;
                }
                rew_m += jrew_m;
            }
        }
        if (st->job_state[j] != CK8S_JOB_DONE && st->job_state[j] != CK8S_JOB_EMPTY) {
            all_done = 0;
        }
    }

    if (all_done && st->jobs_done < st->jobs_target) {
        ck8s_spawn_dag_wave(st);
    }

    if (st->jobs_done >= st->jobs_target) {
        st->done = 1;
        uint32_t pue_m = (st->total_it_wh > 0u) ? (1000u + (1000u * st->total_cool_wh) / st->total_it_wh) : 1500u;
        int ok = 1;
        if (st->scen_id == CK8S_SCEN_THERMAL_DC && st->throttle_ticks > 6) ok = 0;
        if (st->scen_id == CK8S_SCEN_SLO_BURST && st->slo_misses > 3) ok = 0;
        if (ok) {
            st->won = 1;
            int rem = (int)st->max_ticks - (int)st->tick;
            if (rem < 0) rem = 0;
            rew_m += 3000 + (2000 * rem) / (int)st->max_ticks;
            if (pue_m < 1350u) rew_m += 1000;
        } else {
            rew_m += 1000;
        }
    } else if (st->tick >= st->max_ticks) {
        st->done = 1;
    }
    return rew_m;
}

static CK8S_HD inline float ck8s_step(CK8sState* st, int action) {
    if (st->done) return 0.0f;
    uint64_t mask = ck8s_legal_mask(st);
    if (action < 0 || action >= CK8S_NUM_ACTIONS || !((mask >> action) & 1ULL)) {
        action = 35;
    }

    int32_t rew_m = 0;
    if (action < 32) {
        int j = action >> 2;
        int r = action & 3;
        st->job_state[j] = CK8S_JOB_RUNNING;
        st->job_node[j] = (uint8_t)r;
        st->node_cpu_used[r] = (uint8_t)(st->node_cpu_used[r] + st->job_cpu[j]);
        st->node_gpu_used[r] = (uint8_t)(st->node_gpu_used[r] + st->job_gpu[j]);
        st->node_mem_used[r] = (uint8_t)(st->node_mem_used[r] + st->job_mem[j]);
        rew_m += 50;
        if ((ck8s_legal_mask(st) & 0xFFFFFFFFULL) == 0ULL) {
            rew_m += ck8s_advance_tick_m(st);
        }
    } else if (action >= 32 && action <= 34) {
        st->crac_mode = (uint8_t)(action - 32);
        rew_m += ck8s_advance_tick_m(st);
    } else {
        rew_m += ck8s_advance_tick_m(st);
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CK8S_HD inline float ck8s_score(const CK8sState* st) {
    float pue = (st->total_it_wh > 0u) ? (1.0f + (float)st->total_cool_wh / (float)st->total_it_wh) : 1.5f;
    return (float)st->jobs_done * 10.0f - (float)st->slo_misses * 5.0f - (float)st->throttle_ticks * 2.0f - (pue - 1.0f) * 20.0f;
}
