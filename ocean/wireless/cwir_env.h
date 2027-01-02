#pragma once
#include "cwir_types.h"
#include <string.h>

static CWIR_HD inline uint32_t cwir_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x56001001u;
    return *s;
}

static CWIR_HD inline int cwir_scen_from_name(const char* name) {
    if (!name) return CWIR_SCEN_EMBB_THROUGHPUT;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'e') return CWIR_SCEN_EMBB_THROUGHPUT;
    if (name[0] == 'u') return CWIR_SCEN_URLLC_LATENCY;
    if (name[0] == 'i') return CWIR_SCEN_INTERFERENCE_JAM;
    if (name[0] == 'g') return CWIR_SCEN_GREEN_RAN;
    return CWIR_SCEN_EMBB_THROUGHPUT;
}

static CWIR_HD inline uint64_t cwir_legal_mask(const CWirState* st) {
    if (st->done) return (1ULL << 32);
    uint64_t mask = (1ULL << 32); /* PRB sleep always legal */
    for (int u = 0; u < CWIR_UES; u++) {
        if (st->queue[u] > 0) {
            mask |= (0xFULL << (u * 4));
        }
    }
    return mask;
}

/* Exact integer Shannon throughput table: packets served per PRB from integer SINR_q4 */
static CWIR_HD inline int cwir_shannon_pkts(int chan_q8, int interf, int pwr_mode) {
    static const int tx_gain[4] = {24, 44, 72, 56}; /* LOW, MED, HIGH, BEAM_NULL */
    int eff_i = (pwr_mode == 3) ? ((interf >> 1) + 6) : (interf + 10);
    int sinr = (chan_q8 * tx_gain[pwr_mode]) / eff_i;
    /* log2(1 + sinr/32) quantized to 1..9 packets */
    if (sinr >= 768) return 9;
    if (sinr >= 512) return 8;
    if (sinr >= 352) return 7;
    if (sinr >= 240) return 6;
    if (sinr >= 160) return 5;
    if (sinr >= 104) return 4;
    if (sinr >= 64)  return 3;
    if (sinr >= 32)  return 2;
    return 1;
}

static CWIR_HD inline void cwir_reset(CWirState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CWirState));
    st->rng_state = seed ? seed : 0x5600CAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(cwir_rng_next(&st->rng_state) % CWIR_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CWIR_NUM_SCENARIOS);
    st->max_ttis = 32; /* 32 TTIs * 4 PRBs = 128 steps */

    for (int r = 0; r < CWIR_PRBS; r++) {
        st->interf[r] = (uint8_t)(16 + (cwir_rng_next(&st->rng_state) % 24u));
    }
    for (int u = 0; u < CWIR_UES; u++) {
        st->queue[u] = (uint8_t)(4 + (cwir_rng_next(&st->rng_state) % 6u));
        st->hol_age[u] = 1;
        for (int r = 0; r < CWIR_PRBS; r++) {
            st->chan[u][r] = (uint8_t)(48 + (cwir_rng_next(&st->rng_state) % 160u));
        }
    }
}

static CWIR_HD inline void cwir_write_obs(const CWirState* st, float* obs) {
    for (int i = 0; i < CWIR_OBS_SIZE; i++) obs[i] = 0.0f;
    /* Per-UE features: 8 * 10 = 80 floats (0..79) */
    for (int u = 0; u < CWIR_UES; u++) {
        int b = u * 10;
        obs[b + 0] = (float)st->queue[u] * (1.0f / 32.0f);
        obs[b + 1] = (float)st->hol_age[u] * 0.25f;
        obs[b + 2] = (u < 2) ? 1.0f : 0.0f; /* URLLC flag */
        obs[b + 3] = (float)st->ue_served[u] * 0.01f;
        obs[b + 4] = ((st->alloc_mask >> u) & 1u) ? 1.0f : 0.0f;
        for (int r = 0; r < CWIR_PRBS; r++) {
            obs[b + 5 + r] = (float)st->chan[u][r] * (1.0f / 255.0f);
        }
        /* Channel quality on active PRB */
        obs[b + 9] = (float)st->chan[u][st->cur_prb] * (1.0f / 255.0f);
    }

    /* PRB interference & global features (80..126) */
    for (int r = 0; r < CWIR_PRBS; r++) obs[80 + r] = (float)st->interf[r] * (1.0f / 128.0f);
    obs[84 + (st->cur_prb & 3)] = 1.0f;
    obs[88] = (float)st->tti / (float)st->max_ttis;
    obs[89] = (float)st->energy_used * 0.002f;
    obs[90] = (float)st->total_delivered * 0.002f;
    obs[91] = (float)st->urllc_drops * 0.1f;
    if (st->scen_id < CWIR_NUM_SCENARIOS) obs[92 + st->scen_id] = 1.0f;

    /* Legal action mask: 33 floats (127..159) */
    uint64_t mask = cwir_legal_mask(st);
    for (int a = 0; a < CWIR_NUM_ACTIONS; a++) {
        obs[127 + a] = ((mask >> a) & 1ULL) ? 1.0f : 0.0f;
    }
}

static CWIR_HD inline int32_t cwir_advance_tti(CWirState* st) {
    st->tti++;
    st->alloc_mask = 0;
    int32_t rew_m = 0;

    /* 1. Age packets & check URLLC latency SLO (deadline = 3 TTIs) */
    for (int u = 0; u < CWIR_UES; u++) {
        if (st->queue[u] > 0) {
            if (st->hol_age[u] < 15) st->hol_age[u]++;
            if (u < 2 && st->hol_age[u] > 3) {
                /* URLLC deadline violation -> drop oldest burst */
                int drop = (st->queue[u] >= 3) ? 3 : (int)st->queue[u];
                st->queue[u] = (uint8_t)(st->queue[u] - drop);
                st->hol_age[u] = (st->queue[u] > 0) ? 2 : 0;
                st->urllc_drops += (uint32_t)drop;
                rew_m -= (st->scen_id == CWIR_SCEN_URLLC_LATENCY) ? (drop * 260) : (drop * 110);
            }
        } else {
            st->hol_age[u] = 0;
        }
    }

    /* 2. Stochastic traffic arrivals */
    for (int u = 0; u < CWIR_UES; u++) {
        uint32_t r = cwir_rng_next(&st->rng_state) % 100u;
        int arr = 0;
        if (u < 2) {
            /* URLLC bursts */
            uint32_t p = (st->scen_id == CWIR_SCEN_URLLC_LATENCY) ? 65u : 45u;
            if (r < p) arr = 2 + (int)(cwir_rng_next(&st->rng_state) % 3u);
        } else {
            /* eMBB streaming arrivals */
            if (r < 65u) arr = 2 + (int)(cwir_rng_next(&st->rng_state) % 4u);
        }
        if (arr > 0) {
            if (st->queue[u] == 0) st->hol_age[u] = 1;
            int nq = (int)st->queue[u] + arr;
            if (nq > 32) {
                rew_m -= (nq - 32) * 35; /* Buffer overflow */
                nq = 32;
            }
            st->queue[u] = (uint8_t)nq;
            st->total_arrived += (uint32_t)arr;
        }
    }

    /* 3. Time-correlated Markov Rayleigh fading & cross-cell interference update */
    for (int r = 0; r < CWIR_PRBS; r++) {
        int di = (int)(cwir_rng_next(&st->rng_state) % 17u) - 8;
        int ni = (int)st->interf[r] + di;
        if (st->scen_id == CWIR_SCEN_INTERFERENCE_JAM && (cwir_rng_next(&st->rng_state) % 8u) == 0u) {
            ni = 96 + (int)(cwir_rng_next(&st->rng_state) % 24u); /* Jammer burst! */
        }
        if (ni < 10) ni = 10;
        if (ni > 120) ni = 120;
        st->interf[r] = (uint8_t)ni;

        for (int u = 0; u < CWIR_UES; u++) {
            int dh = (int)(cwir_rng_next(&st->rng_state) % 49u) - 24;
            int nh = (int)st->chan[u][r] + dh;
            if (nh < 20) nh = 20;
            if (nh > 240) nh = 240;
            st->chan[u][r] = (uint8_t)nh;
        }
    }

    if (st->tti >= st->max_ttis) {
        st->done = 1;
        int win = 0;
        if (st->scen_id == CWIR_SCEN_URLLC_LATENCY) {
            win = (st->urllc_drops <= 3u && st->total_delivered >= 380u);
        } else if (st->scen_id == CWIR_SCEN_GREEN_RAN) {
            win = (st->total_delivered >= 400u && st->energy_used <= 340u);
        } else {
            win = (st->total_delivered >= 450u && st->urllc_drops <= 8u);
        }
        if (win) {
            st->won = 1;
            rew_m += 3500;
        }
    }
    return rew_m;
}

static CWIR_HD inline float cwir_step(CWirState* st, int action) {
    if (st->done) return 0.0f;
    uint64_t mask = cwir_legal_mask(st);
    if (action < 0 || action >= CWIR_NUM_ACTIONS || !((mask >> action) & 1ULL)) {
        action = 32;
    }

    int32_t rew_m = 0;
    int prb = st->cur_prb;
    if (action < 32) {
        int ue = action >> 2;
        int pwr = action & 3;
        static const uint16_t pwr_cost[4] = {1, 2, 4, 3};
        st->energy_used += pwr_cost[pwr];
        int cap = cwir_shannon_pkts((int)st->chan[ue][prb], (int)st->interf[prb], pwr);
        int sent = ((int)st->queue[ue] < cap) ? (int)st->queue[ue] : cap;
        st->queue[ue] = (uint8_t)(st->queue[ue] - sent);
        if (st->queue[ue] == 0) st->hol_age[ue] = 0;
        st->alloc_mask |= (uint8_t)(1u << ue);
        if (st->ue_served[ue] + sent <= 255) st->ue_served[ue] = (uint8_t)(st->ue_served[ue] + sent);
        else st->ue_served[ue] = 255;
        st->total_delivered += (uint32_t)sent;

        int e_pen = (st->scen_id == CWIR_SCEN_GREEN_RAN) ? 45 : 14;
        rew_m += sent * ((ue < 2) ? 75 : 50) - (int)pwr_cost[pwr] * e_pen;
        if (ue < 2 && sent > 0 && st->hol_age[ue] <= 2) {
            st->slo_hits++;
            rew_m += 40;
        }
        /* High TX power increases neighbor interference slightly */
        if (pwr == 2 && st->interf[prb] < 110) st->interf[prb] = (uint8_t)(st->interf[prb] + 4);
    } else {
        /* PRB Sleep: zero power */
        if (st->scen_id == CWIR_SCEN_GREEN_RAN) rew_m += 12;
    }

    st->cur_prb = (uint8_t)((prb + 1) & 3);
    if (st->cur_prb == 0) {
        rew_m += cwir_advance_tti(st);
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CWIR_HD inline float cwir_score(const CWirState* st) {
    return (float)st->total_delivered - (float)st->urllc_drops * 10.0f - (float)st->energy_used * 0.25f;
}
