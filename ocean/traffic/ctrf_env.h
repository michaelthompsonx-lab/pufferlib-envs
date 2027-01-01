#pragma once
#include "ctrf_types.h"
#include <string.h>

static CTRF_HD inline uint32_t ctrf_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x72AF1001u;
    return *s;
}

static CTRF_HD inline int ctrf_scen_from_name(const char* name) {
    if (!name) return CTRF_SCEN_GRID_4X4;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'g') return CTRF_SCEN_GRID_4X4;
    if (name[0] == 'r') return CTRF_SCEN_RUSH_HOUR;
    if (name[0] == 's') return CTRF_SCEN_SPILLBACK_JAM;
    if (name[0] == 'e') return CTRF_SCEN_EV_PREEMPT;
    return CTRF_SCEN_GRID_4X4;
}

static CTRF_HD inline uint32_t ctrf_legal_mask(const CTrafState* st) {
    if (st->done) return (1u << 24);
    uint32_t mask = (1u << CTRF_NUM_ACTIONS) - 1u;
    /* Cannot flip a node while it is already in yellow clearance */
    for (int i = 0; i < CTRF_NODES; i++) {
        if (st->yellow[i] > 0) {
            mask &= ~(1u << i);
            mask &= ~(1u << (8 + i));
        }
    }
    /* EV preemption actions (20..23) only active when EV is present */
    if (!st->ev_active) {
        mask &= ~((1u << 20) | (1u << 21) | (1u << 22) | (1u << 23));
    }
    if (mask == 0u) mask = (1u << 24);
    return mask;
}

static CTRF_HD inline void ctrf_reset(CTrafState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CTrafState));
    st->rng_state = seed ? seed : 0x72AFCAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(ctrf_rng_next(&st->rng_state) % CTRF_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CTRF_NUM_SCENARIOS);
    st->max_ticks = 120;
    st->max_q = (st->scen_id == CTRF_SCEN_SPILLBACK_JAM) ? 12 : CTRF_MAX_QUEUE;

    for (int i = 0; i < CTRF_NODES; i++) {
        st->phase[i] = (uint8_t)(i & 1);
        for (int d = 0; d < CTRF_DIRS; d++) {
            st->queue[i][d] = (uint8_t)(2 + (ctrf_rng_next(&st->rng_state) % 4u));
        }
    }
    if (st->scen_id == CTRF_SCEN_EV_PREEMPT) {
        st->ev_active = 1;
        st->ev_node = 0;
        st->ev_progress = 0;
    }
}

static CTRF_HD inline void ctrf_write_obs(const CTrafState* st, float* obs) {
    for (int i = 0; i < CTRF_OBS_SIZE; i++) obs[i] = 0.0f;
    float inv_mq = 1.0f / (float)(st->max_q ? st->max_q : 20);
    /* Per-node features: 8 * 12 = 96 floats (0..95) */
    for (int i = 0; i < CTRF_NODES; i++) {
        int b = i * 12;
        for (int d = 0; d < CTRF_DIRS; d++) {
            obs[b + d] = (float)st->queue[i][d] * inv_mq;
        }
        obs[b + 4 + (st->phase[i] & 3)] = 1.0f;
        obs[b + 8] = (st->yellow[i] > 0) ? 1.0f : 0.0f;
        obs[b + 9] = (float)(st->phase_age[i] < 16 ? st->phase_age[i] : 16) * 0.0625f;
        int ns_q = (int)st->queue[i][0] + (int)st->queue[i][1];
        int ew_q = (int)st->queue[i][2] + (int)st->queue[i][3];
        obs[b + 10] = (float)(ns_q - ew_q) * 0.025f;
        obs[b + 11] = (st->ev_active && st->ev_node == i) ? 1.0f : 0.0f;
    }
    /* Global features (96..134) */
    obs[96] = (float)st->tick / (float)st->max_ticks;
    obs[97] = (float)st->total_served * 0.001f;
    obs[98] = (float)st->spillback_events * 0.02f;
    obs[99] = (float)st->ev_active;
    obs[100] = (float)st->ev_progress * 0.125f;
    obs[101] = (float)st->ev_cleared * 0.25f;
    if (st->scen_id < CTRF_NUM_SCENARIOS) obs[102 + st->scen_id] = 1.0f;

    /* Legal action mask: 25 floats (135..159) */
    uint32_t mask = ctrf_legal_mask(st);
    for (int a = 0; a < CTRF_NUM_ACTIONS; a++) {
        obs[135 + a] = ((mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

static CTRF_HD inline void ctrf_set_phase(CTrafState* st, int node, uint8_t target_phase) {
    if (st->phase[node] != target_phase && st->yellow[node] == 0) {
        st->phase[node] = target_phase;
        st->yellow[node] = 1; /* 1-tick yellow/all-red clearance */
        st->phase_age[node] = 0;
    }
}

static CTRF_HD inline float ctrf_step(CTrafState* st, int action) {
    if (st->done) return 0.0f;
    uint32_t mask = ctrf_legal_mask(st);
    if (action < 0 || action >= CTRF_NUM_ACTIONS || !((mask >> action) & 1u)) {
        action = 24;
    }

    /* 1. Apply signal control action */
    if (action < 8) {
        /* Toggle node NS-Thru (0) <-> EW-Thru (1) */
        uint8_t tgt = (st->phase[action] == 0) ? 1 : 0;
        ctrf_set_phase(st, action, tgt);
    } else if (action < 16) {
        int n = action - 8;
        uint8_t tgt = (st->phase[n] == 2) ? 3 : 2;
        ctrf_set_phase(st, n, tgt);
    } else if (action == 16) {
        /* Row 0 EW Green Wave */
        for (int c = 0; c < 4; c++) ctrf_set_phase(st, c, 1);
    } else if (action == 17) {
        /* Row 1 EW Green Wave */
        for (int c = 0; c < 4; c++) ctrf_set_phase(st, 4 + c, 1);
    } else if (action == 18) {
        /* All columns NS Green Wave */
        for (int i = 0; i < 8; i++) ctrf_set_phase(st, i, 0);
    } else if (action == 19) {
        /* All nodes EW Green Wave */
        for (int i = 0; i < 8; i++) ctrf_set_phase(st, i, 1);
    } else if (action >= 20 && action <= 23) {
        /* Preempt column (action - 20) or EV node to EW green immediately */
        int col = action - 20;
        ctrf_set_phase(st, col, 1);
        ctrf_set_phase(st, 4 + col, 1);
    }

    st->tick++;
    int32_t rew_m = 0;

    /* 2. Compute vehicle discharge and inter-intersection transfer (with spillback!) */
    uint8_t inflow[CTRF_NODES][CTRF_DIRS];
    for (int i = 0; i < CTRF_NODES; i++)
        for (int d = 0; d < CTRF_DIRS; d++) inflow[i][d] = 0;

    int served_this_tick = 0;
    int spill_this_tick = 0;

    for (int i = 0; i < CTRF_NODES; i++) {
        int r = i >> 2;
        int c = i & 3;
        if (st->yellow[i] > 0) {
            st->yellow[i]--;
            continue;
        }
        if (st->phase_age[i] < 250) st->phase_age[i]++;

        /* Determine active approaches & saturation discharge rate */
        int p = st->phase[i];
        int d0 = (p == 0 || p == 2) ? 0 : 2;
        int d1 = d0 + 1;
        int cap = (p < 2) ? 3 : 2; /* Thru serves up to 3/lane, Left-Turn serves 2/lane */

        int dirs[2] = {d0, d1};
        for (int k = 0; k < 2; k++) {
            int d = dirs[k];
            int avail = (int)st->queue[i][d];
            if (avail <= 0) continue;
            int want = (avail < cap) ? avail : cap;

            /* Determine downstream neighbor for through-movement */
            int nr = r, nc = c;
            if (d == 0) nr = r + 1;      /* Coming from N -> goes South */
            else if (d == 1) nr = r - 1; /* Coming from S -> goes North */
            else if (d == 2) nc = c - 1; /* Coming from E -> goes West */
            else nc = c + 1;             /* Coming from W -> goes East */

            int moved = 0;
            if (nr >= 0 && nr < CTRF_ROWS && nc >= 0 && nc < CTRF_COLS) {
                int nb = nr * CTRF_COLS + nc;
                int room = (int)st->max_q - ((int)st->queue[nb][d] + (int)inflow[nb][d]);
                if (room <= 0) {
                    spill_this_tick++;
                } else {
                    moved = (want < room) ? want : room;
                    /* 75% proceed straight to downstream link, 25% exit local street */
                    int fwd = (moved * 3) >> 2;
                    inflow[nb][d] = (uint8_t)(inflow[nb][d] + fwd);
                }
            } else {
                /* Exits city boundary cleanly! */
                moved = want;
            }
            st->queue[i][d] = (uint8_t)(st->queue[i][d] - moved);
            served_this_tick += moved;
        }
    }

    /* Apply downstream inflows */
    for (int i = 0; i < CTRF_NODES; i++) {
        for (int d = 0; d < CTRF_DIRS; d++) {
            int q = (int)st->queue[i][d] + (int)inflow[i][d];
            if (q > (int)st->max_q) q = (int)st->max_q;
            st->queue[i][d] = (uint8_t)q;
        }
    }

    /* 3. Exogenous boundary vehicle arrivals */
    int arrived_this_tick = 0;
    for (int i = 0; i < CTRF_NODES; i++) {
        int r = i >> 2;
        int c = i & 3;
        for (int d = 0; d < CTRF_DIRS; d++) {
            int is_bnd = (d == 0 && r == 0) || (d == 1 && r == 1) ||
                         (d == 2 && c == 3) || (d == 3 && c == 0);
            if (!is_bnd) continue;
            /* Arrival rate depends on scenario & direction */
            uint32_t rate_pct = 55u;
            if (st->scen_id == CTRF_SCEN_RUSH_HOUR) {
                /* Surge on E-W arterial (d=2,3) during ticks 20..90 */
                if (d >= 2 && st->tick >= 20 && st->tick <= 90) rate_pct = 90u;
                else rate_pct = 40u;
            } else if (st->scen_id == CTRF_SCEN_SPILLBACK_JAM) {
                rate_pct = 65u;
            }
            uint32_t roll = ctrf_rng_next(&st->rng_state) % 100u;
            int add = 0;
            if (roll < rate_pct) {
                add = 1 + (int)(ctrf_rng_next(&st->rng_state) % (rate_pct > 75u ? 3u : 2u));
            }
            if (add > 0) {
                int room = (int)st->max_q - (int)st->queue[i][d];
                if (add > room) {
                    spill_this_tick++;
                    add = room;
                }
                st->queue[i][d] = (uint8_t)(st->queue[i][d] + add);
                arrived_this_tick += add;
            }
        }
    }

    /* 4. Emergency vehicle progress (travels W->E across Row 0: nodes 0->1->2->3, then respawns) */
    if (st->ev_active) {
        int en = st->ev_node;
        if (st->yellow[en] == 0 && (st->phase[en] == 1 || st->phase[en] == 3)) {
            st->ev_progress++;
            rew_m += 180;
            if ((st->ev_progress & 1) == 0) {
                st->ev_node++;
                if (st->ev_node >= 4) {
                    st->ev_cleared++;
                    rew_m += 800;
                    st->ev_node = 0;
                    st->ev_progress = 0;
                }
            }
        } else {
            rew_m -= 60; /* Ambulance stuck at red light */
        }
    }

    /* 5. Accumulate queues & compute integer millipoint reward */
    int total_q = 0;
    for (int i = 0; i < CTRF_NODES; i++)
        for (int d = 0; d < CTRF_DIRS; d++) total_q += (int)st->queue[i][d];

    st->total_served += (uint32_t)served_this_tick;
    st->total_arrived += (uint32_t)arrived_this_tick;
    st->total_wait += (uint32_t)total_q;
    st->spillback_events += (uint32_t)spill_this_tick;

    rew_m += served_this_tick * 12;
    rew_m -= total_q * 2;
    rew_m -= spill_this_tick * 45;

    if (st->tick >= st->max_ticks) {
        st->done = 1;
        /* Win condition: high throughput & low average queue (< 85 cars across 32 approaches) */
        uint32_t avg_q = st->total_wait / (uint32_t)st->max_ticks;
        if (st->scen_id == CTRF_SCEN_EV_PREEMPT) {
            if (st->ev_cleared >= 4u && avg_q <= 110u) { st->won = 1; rew_m += 3000; }
        } else if (st->total_served >= 1400u && avg_q <= 115u) {
            st->won = 1;
            rew_m += 3000;
        }
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CTRF_HD inline float ctrf_score(const CTrafState* st) {
    return (float)st->total_served * 0.1f - (float)st->spillback_events * 2.0f + (float)st->ev_cleared * 40.0f;
}
