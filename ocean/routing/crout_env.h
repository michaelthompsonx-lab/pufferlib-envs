#ifndef CROUT_ENV_H
#define CROUT_ENV_H

#include "crout_types.h"

#ifdef CROUT_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Vehicle Routing Suite (CVRP / VRPTW / PDP / Dynamic VRP)
//   - Integer fixed-point Euclidean isqrt distance -> 100% GPU == CPU byte-exact!
// ============================================================================

CROUT_HD uint32_t crout_isqrt(uint32_t x) {
    uint32_t r = 0, bit = 1u << 30;
    while (bit > x) bit >>= 2;
    while (bit != 0) {
        if (x >= r + bit) { x -= r + bit; r = (r >> 1) + bit; }
        else { r >>= 1; }
        bit >>= 2;
    }
    return r;
}

CROUT_HD uint32_t crout_dist(const CRoutState* s, int a, int b) {
    int32_t dx = (int32_t)s->node_x[a] - (int32_t)s->node_x[b];
    int32_t dy = (int32_t)s->node_y[a] - (int32_t)s->node_y[b];
    return crout_isqrt((uint32_t)(dx * dx + dy * dy));
}

CROUT_HD uint64_t crout_compute_legal(const CRoutState* s) {
    uint64_t m = 0ull;
    if (s->cur_node != 0) m |= 1ull; // Can return to depot whenever not at depot
    for (int i = 1; i < CROUT_NODES; ++i) {
        if ((s->visited_mask >> i) & 1ull) continue;
        if (!((s->revealed_mask >> i) & 1ull)) continue;
        if (s->active_scen == CROUT_SCEN_PDP_16) {
            // Nodes 1..16 are Pickups (+demand), Nodes 17..32 are paired Deliveries (must visit i-16 first!)
            if (i <= 16) {
                if (s->demand[i] <= s->rem_cap) m |= (1ull << i);
            } else {
                if ((s->visited_mask >> (i - 16)) & 1ull) m |= (1ull << i);
            }
        } else {
            if (s->demand[i] <= s->rem_cap) m |= (1ull << i);
        }
    }
    return m ? m : 1ull;
}

CROUT_HD_NOINLINE void crout_reset(CRoutState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CRoutState));
    s->rng = seed ? seed : 0x50770001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CROUT_SCEN_ALL) ? scenario : CROUT_SCEN_CVRP_32);
    s->active_scen = (s->scenario == CROUT_SCEN_ALL) ? (uint8_t)(crout_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_steps = CROUT_MAX_STEPS;
    s->total_cust = 32;
    s->max_cap = 40;
    s->rem_cap = 40;

    // Central depot at (500, 500)
    s->node_x[0] = 500; s->node_y[0] = 500; s->demand[0] = 0; s->tw_ready[0] = 0; s->tw_due[0] = 20000;
    s->revealed_mask = 1ull;

    for (int i = 1; i < CROUT_NODES; ++i) {
        s->node_x[i] = (uint16_t)(50 + (crout_xorshift32(&s->rng) % 901u));
        s->node_y[i] = (uint16_t)(50 + (crout_xorshift32(&s->rng) % 901u));
        s->demand[i] = (uint8_t)(2 + (crout_xorshift32(&s->rng) % 9u));
        if (s->active_scen == CROUT_SCEN_VRPTW_32) {
            uint16_t rdy = (uint16_t)((crout_xorshift32(&s->rng) % 10u) * 350u);
            s->tw_ready[i] = rdy;
            s->tw_due[i]   = (uint16_t)(rdy + 1400u);
        } else {
            s->tw_ready[i] = 0;
            s->tw_due[i]   = 20000;
        }
        if (s->active_scen == CROUT_SCEN_DYNAMIC_VRP && i > 20) {
            // Nodes 21..32 arrive dynamically mid-route!
        } else {
            s->revealed_mask |= (1ull << i);
        }
    }
    s->legal_mask = crout_compute_legal(s);
}

CROUT_HD_NOINLINE float crout_step(CRoutState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CROUT_NUM_ACTIONS) action = 0;
    if (!((s->legal_mask >> action) & 1ull)) {
        for (int a = 0; a < CROUT_NUM_ACTIONS; ++a) if ((s->legal_mask >> a) & 1ull) { action = a; break; }
    }

    uint32_t dist = crout_dist(s, s->cur_node, action);
    s->total_dist += dist;
    s->cur_time += dist;
    s->cur_node = (uint8_t)action;

    int32_t rm = -(int32_t)dist; // -1.0 per 1000 units of distance!

    if (action == 0) {
        s->rem_cap = s->max_cap;
        s->trips++;
        if (s->active_scen == CROUT_SCEN_VRPTW_32) s->cur_time = 0; // Fresh truck dispatch for next route!
    } else {
        s->visited_mask |= (1ull << action);
        s->served++;
        if (s->active_scen == CROUT_SCEN_PDP_16) {
            if (action <= 16) s->rem_cap = (s->rem_cap >= s->demand[action]) ? (uint8_t)(s->rem_cap - s->demand[action]) : 0;
            else {
                uint8_t load = s->demand[action - 16];
                s->rem_cap = (uint8_t)((s->rem_cap + load > s->max_cap) ? s->max_cap : (s->rem_cap + load));
            }
        } else {
            s->rem_cap = (s->rem_cap >= s->demand[action]) ? (uint8_t)(s->rem_cap - s->demand[action]) : 0;
        }
        rm += 250; // Service completion shaping
        if (s->active_scen == CROUT_SCEN_VRPTW_32) {
            if (s->cur_time < s->tw_ready[action]) s->cur_time = s->tw_ready[action];
            if (s->cur_time > s->tw_due[action]) {
                uint32_t late = s->cur_time - s->tw_due[action];
                s->late_pen += late;
                rm -= (int32_t)(late / 2);
            }
        }
    }

    // Dynamic VRP: reveal 2 new customer orders every 3 steps!
    if (s->active_scen == CROUT_SCEN_DYNAMIC_VRP && s->served < s->total_cust) {
        int rev_target = 20 + (s->step + 1) * 2 / 3;
        if (rev_target > 32) rev_target = 32;
        for (int i = 21; i <= rev_target; ++i) s->revealed_mask |= (1ull << i);
    }

    s->step++;
    if (s->served >= s->total_cust || s->step >= s->max_steps) {
        // Close tour back to depot!
        if (s->cur_node != 0) {
            uint32_t ret_d = crout_dist(s, s->cur_node, 0);
            s->total_dist += ret_d;
            rm -= (int32_t)ret_d;
        }
        s->terminal = 1;
        // High efficiency score (baseline greedy ~10000; good tour < 7500 -> score > 1300)
        uint32_t denom = s->total_dist + s->late_pen + 1u;
        s->score = (s->served >= s->total_cust) ? (10000000u / denom) : (uint32_t)(s->served * 10);
        if (s->served >= s->total_cust && s->total_dist + s->late_pen <= 8500u) {
            s->won = 1; rm += 3000;
        }
    }

    s->legal_mask = crout_compute_legal(s);
    s->ep_return_milli += rm;
    return (float)rm * 0.001f;
}

CROUT_HD_NOINLINE void crout_write_obs_f32(const CRoutState* s, float* out) {
    int k = 0;
    float cx = (float)s->node_x[s->cur_node] * 0.001f;
    float cy = (float)s->node_y[s->cur_node] * 0.001f;
    // 32 customers x 5 features = 160 floats (dx, dy, demand, due_norm, unvisited)
    for (int i = 1; i < CROUT_NODES; ++i) {
        int vis = (int)((s->visited_mask >> i) & 1ull);
        int rev = (int)((s->revealed_mask >> i) & 1ull);
        if (rev && !vis) {
            out[k++] = (float)s->node_x[i] * 0.001f - cx;
            out[k++] = (float)s->node_y[i] * 0.001f - cy;
            out[k++] = (float)s->demand[i] / 12.0f;
            out[k++] = (float)s->tw_due[i] * 0.0001f;
            out[k++] = 1.0f;
        } else {
            out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f;
        }
    }
    // 33 legal action mask bits -> 193
    for (int a = 0; a < CROUT_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1ull) ? 1.0f : 0.0f;
    // Vehicle & route scalars -> 224
    out[k++] = cx;
    out[k++] = cy;
    out[k++] = (float)s->rem_cap / (float)(s->max_cap ? s->max_cap : 40);
    out[k++] = (float)s->cur_time * 0.0001f;
    out[k++] = (float)s->total_dist * 0.0001f;
    out[k++] = (float)s->served / 32.0f;
    out[k++] = (float)s->step / (float)CROUT_MAX_STEPS;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    while (k < CROUT_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CROUT_GPU_BUILD
CROUT_HD void crout_write_obs_bf16(const CRoutState* s, __nv_bfloat16* out) {
    float tmp[CROUT_OBS_SIZE];
    crout_write_obs_f32(s, tmp);
    for (int i = 0; i < CROUT_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CROUT_ENV_H
