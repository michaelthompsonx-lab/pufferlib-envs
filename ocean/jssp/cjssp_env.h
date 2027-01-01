#ifndef CJSSP_ENV_H
#define CJSSP_ENV_H

#include "cjssp_types.h"

#ifdef CJSSP_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Job-Shop Scheduling (JSSP/FJSP) & 2D Online Strip Packing
// ============================================================================

CJSSP_HD uint32_t cjssp_compute_legal(const CJsspState* s) {
    if (s->active_scen == CJSSP_SCEN_BIN_PACK_2D) {
        // Actions 0..15: place current item (w,h) at column x (0..15); 16..23: place rotated at x*2
        int idx = s->done_ops;
        if (idx >= s->total_ops) return 1u;
        int w = s->op_mach[idx >> 3][idx & 7];
        int h = s->op_dur[idx >> 3][idx & 7];
        uint32_t m = 0u;
        for (int x = 0; x <= 16 - w && x < 16; ++x) m |= (1u << x);
        for (int k = 0; k < 8; ++k) {
            int x = k * 2;
            if (x + h <= 16) m |= (1u << (16 + k));
        }
        return m ? m : 1u;
    }
    uint32_t m = 0u;
    for (int j = 0; j < CJSSP_JOBS; ++j) {
        if (s->job_op[j] < CJSSP_MACHINES) {
            m |= (1u << j);
            if (s->active_scen == CJSSP_SCEN_FJSP_ROUTING) m |= (1u << (8 + j));
            if (s->active_scen == CJSSP_SCEN_BREAKDOWN)    m |= (1u << (16 + j));
        }
    }
    return m ? m : 1u;
}

CJSSP_HD_NOINLINE void cjssp_reset(CJsspState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CJsspState));
    s->rng = seed ? seed : 0x15590001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CJSSP_SCEN_ALL) ? scenario : CJSSP_SCEN_TAILLARD_8X8);
    s->active_scen = (s->scenario == CJSSP_SCEN_ALL) ? (uint8_t)(cjssp_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_steps = CJSSP_MAX_STEPS;

    if (s->active_scen == CJSSP_SCEN_BIN_PACK_2D) {
        // 32 rectangular items (w in 2..6, h in 2..7) packed into width-16 strip!
        s->total_ops = 32;
        uint32_t area = 0;
        for (int i = 0; i < 32; ++i) {
            uint8_t w = (uint8_t)(2 + (cjssp_xorshift32(&s->rng) % 5u));
            uint8_t h = (uint8_t)(2 + (cjssp_xorshift32(&s->rng) % 6u));
            s->op_mach[i >> 3][i & 7] = w;
            s->op_dur[i >> 3][i & 7]  = h;
            area += (uint32_t)w * (uint32_t)h;
        }
        s->total_work = (uint16_t)area;
        s->lower_bound = (uint16_t)((area + 15u) / 16u); // Exact continuous area lower bound!
        s->legal_mask = cjssp_compute_legal(s);
        return;
    }

    // Taillard-style 8x8 JSSP: each job visits a random permutation of all 8 machines!
    s->total_ops = CJSSP_JOBS * CJSSP_MACHINES; // 64 ops
    uint16_t mach_load[CJSSP_MACHINES] = {0};
    uint16_t max_job = 0;
    for (int j = 0; j < CJSSP_JOBS; ++j) {
        uint8_t perm[CJSSP_MACHINES] = {0, 1, 2, 3, 4, 5, 6, 7};
        for (int k = CJSSP_MACHINES - 1; k > 0; --k) {
            int r = (int)(cjssp_xorshift32(&s->rng) % (uint32_t)(k + 1));
            uint8_t tmp = perm[k]; perm[k] = perm[r]; perm[r] = tmp;
        }
        uint16_t jsum = 0;
        for (int o = 0; o < CJSSP_MACHINES; ++o) {
            uint8_t dur = (uint8_t)(3 + (cjssp_xorshift32(&s->rng) % 14u));
            s->op_mach[j][o] = perm[o];
            s->op_dur[j][o]  = dur;
            jsum += dur;
            mach_load[perm[o]] += dur;
            s->total_work += dur;
        }
        if (jsum > max_job) max_job = jsum;
    }
    uint16_t max_mach = 0;
    for (int m = 0; m < CJSSP_MACHINES; ++m) if (mach_load[m] > max_mach) max_mach = mach_load[m];
    s->lower_bound = (max_job > max_mach) ? max_job : max_mach;
    s->legal_mask = cjssp_compute_legal(s);
}

CJSSP_HD_NOINLINE float cjssp_step(CJsspState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CJSSP_NUM_ACTIONS) action = 0;
    if (!((s->legal_mask >> action) & 1u)) {
        for (int a = 0; a < CJSSP_NUM_ACTIONS; ++a) if ((s->legal_mask >> a) & 1u) { action = a; break; }
    }

    int32_t rm = 0;

    if (s->active_scen == CJSSP_SCEN_BIN_PACK_2D) {
        int idx = s->done_ops;
        int w = s->op_mach[idx >> 3][idx & 7];
        int h = s->op_dur[idx >> 3][idx & 7];
        int x = action;
        if (action >= 16) {
            int tmp = w; w = h; h = tmp; // 90-degree rotation!
            x = (action - 16) * 2;
        }
        if (x + w > 16) x = 16 - w;
        uint16_t base_y = 0;
        for (int c = x; c < x + w; ++c) if (s->sky_h[c] > base_y) base_y = s->sky_h[c];
        uint16_t top_y = (uint16_t)(base_y + h);
        // Count wasted void area beneath placement
        int waste = 0;
        for (int c = x; c < x + w; ++c) { waste += (int)(base_y - s->sky_h[c]); s->sky_h[c] = top_y; }
        if (top_y > s->makespan) s->makespan = top_y;
        int delta_h = (int)s->makespan - (int)s->prev_makespan;
        s->prev_makespan = s->makespan;
        rm = -delta_h * 80 - waste * 15 + 60;
        s->done_ops++;
    } else {
        int alt = (action >= 8 && action < 16) ? 1 : 0;
        int expd = (action >= 16) ? 1 : 0;
        int j = action & 7;
        int o = s->job_op[j];
        int m = s->op_mach[j][o];
        int dur = s->op_dur[j][o];
        if (alt) {
            // FJSP alternative machine: (m+1)%8, slightly longer (+2) unless primary is congested!
            m = (m + 1) & 7;
            dur += 2;
        }
        if (expd && s->active_scen == CJSSP_SCEN_BREAKDOWN) {
            // Expedite maintenance reduces breakdown risk at +1 dur
            dur += 1;
        } else if (s->active_scen == CJSSP_SCEN_BREAKDOWN && (cjssp_xorshift32(&s->rng) & 15u) == 0u) {
            // Stochastic machine breakdown (+8 repair time!)
            s->mach_free[m] += 8;
        }
        uint16_t start = (s->job_ready[j] > s->mach_free[m]) ? s->job_ready[j] : s->mach_free[m];
        uint16_t idle  = (uint16_t)(start - s->mach_free[m]);
        uint16_t end   = (uint16_t)(start + dur);
        s->job_ready[j] = end;
        s->mach_free[m] = end;
        s->job_op[j]++;
        s->done_ops++;
        if (end > s->makespan) s->makespan = end;
        int delta_cmax = (int)s->makespan - (int)s->prev_makespan;
        s->prev_makespan = s->makespan;
        rm = -delta_cmax * 25 - (int)idle * 4 + 40;
    }

    s->step++;
    if (s->done_ops >= s->total_ops || s->step >= s->max_steps) {
        s->terminal = 1;
        // Exact optimality ratio score = (lower_bound / makespan) * 1000!
        uint32_t eff = (s->makespan > 0) ? ((uint32_t)s->lower_bound * 1000u / (uint32_t)s->makespan) : 0u;
        if (eff > 1000u) eff = 1000u;
        s->score = eff;
        uint32_t thresh = (s->active_scen == CJSSP_SCEN_BIN_PACK_2D) ? 780u : 750u;
        if (eff >= thresh) { s->won = 1; rm += 2500; }
        rm += (int32_t)eff;
    }

    s->legal_mask = cjssp_compute_legal(s);
    s->ep_return_milli += rm;
    return (float)rm * 0.001f;
}

CJSSP_HD_NOINLINE void cjssp_write_obs_f32(const CJsspState* s, float* out) {
    int k = 0;
    float norm = (s->lower_bound > 0) ? (1.0f / (float)s->lower_bound) : 0.01f;
    // 8 jobs x 6 features = 48 floats
    for (int j = 0; j < CJSSP_JOBS; ++j) {
        int o = s->job_op[j];
        out[k++] = (float)o / 8.0f;
        out[k++] = (float)s->job_ready[j] * norm;
        if (o < CJSSP_MACHINES) {
            int m = s->op_mach[j][o];
            out[k++] = (float)m / 7.0f;
            out[k++] = (float)s->op_dur[j][o] / 20.0f;
            out[k++] = (float)s->mach_free[m] * norm;
            out[k++] = (float)(s->job_ready[j] > s->mach_free[m] ? s->job_ready[j] - s->mach_free[m] : 0) * norm;
        } else {
            out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f;
        }
    }
    // 8 machine free times + 16 skyline heights = 24 floats -> 72
    for (int m = 0; m < CJSSP_MACHINES; ++m) out[k++] = (float)s->mach_free[m] * norm;
    for (int c = 0; c < 16; ++c) out[k++] = (float)s->sky_h[c] * norm;
    // Remaining durations summary (64 ops) -> 136
    for (int j = 0; j < CJSSP_JOBS; ++j) {
        for (int o = 0; o < CJSSP_MACHINES; ++o) {
            out[k++] = (o >= s->job_op[j]) ? ((float)s->op_dur[j][o] / 20.0f) : 0.0f;
        }
    }
    // 24 legal mask bits -> 160
    for (int a = 0; a < CJSSP_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
    // Metadata -> 192
    out[k++] = (float)s->makespan * norm;
    out[k++] = (float)s->done_ops / (float)(s->total_ops ? s->total_ops : 64);
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    if (s->active_scen == CJSSP_SCEN_BIN_PACK_2D && s->done_ops < s->total_ops) {
        int idx = s->done_ops;
        out[k++] = (float)s->op_mach[idx >> 3][idx & 7] / 8.0f;
        out[k++] = (float)s->op_dur[idx >> 3][idx & 7] / 8.0f;
    }
    while (k < CJSSP_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CJSSP_GPU_BUILD
CJSSP_HD void cjssp_write_obs_bf16(const CJsspState* s, __nv_bfloat16* out) {
    float tmp[CJSSP_OBS_SIZE];
    cjssp_write_obs_f32(s, tmp);
    for (int i = 0; i < CJSSP_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CJSSP_ENV_H
