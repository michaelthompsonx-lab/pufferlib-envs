#pragma once
#include "cauc_types.h"
#include <string.h>

static CAUC_HD inline uint32_t cauc_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0xA0C71001u;
    return *s;
}

static CAUC_HD inline int cauc_scen_from_name(const char* name) {
    if (!name) return CAUC_SCEN_FIRST_PRICE_RTB;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'f') return CAUC_SCEN_FIRST_PRICE_RTB;
    if (name[0] == 's') return CAUC_SCEN_SPECTRUM_COMBO;
    if (name[0] == 'v') return CAUC_SCEN_VICKREY_BUDGET;
    if (name[0] == 'a') return CAUC_SCEN_ADVERSARIAL_SNIPER;
    return CAUC_SCEN_FIRST_PRICE_RTB;
}

static CAUC_HD inline int32_t cauc_bid_for_action(const CAucState* st, int action) {
    if (action <= 0) return 0;
    if (action <= 16) return (st->cur_est_val * (action * 10)) / 100;
    if (action <= 22) {
        /* Combinatorial package bid: 105% of est_val (extra synergy premium) */
        return (st->cur_est_val * 105) / 100;
    }
    if (action == 23) return (st->cur_est_val * 125) / 100; /* Jump bid */
    return st->cur_reserve + 5; /* Action 24: exact reserve + $5 */
}

static CAUC_HD inline uint32_t cauc_legal_mask(const CAucState* st) {
    if (st->done) return 1u;
    uint32_t mask = 1u; /* Action 0 (Pass) always legal */
    for (int a = 1; a < CAUC_NUM_ACTIONS; a++) {
        if (a >= 17 && a <= 22) {
            /* Synergy bid action (17 + b) only legal when current lot is band b */
            if ((a - 17) != (int)st->cur_band) continue;
        }
        int32_t b = cauc_bid_for_action(st, a);
        if (b >= st->cur_reserve && b <= st->budget) {
            mask |= (1u << a);
        }
    }
    return mask;
}

static CAUC_HD inline void cauc_spawn_lot(CAucState* st) {
    st->cur_band = (uint8_t)(cauc_rng_next(&st->rng_state) % CAUC_BANDS);
    int32_t tv = 60 + (int32_t)(cauc_rng_next(&st->rng_state) % 101u); /* $60..$160 true common+private value */
    int32_t noise = (int32_t)(cauc_rng_next(&st->rng_state) % 31u) - 15; /* +/- $15 estimation error */
    st->cur_true_val = tv;
    st->cur_est_val = tv + noise;
    if (st->cur_est_val < 30) st->cur_est_val = 30;
    int res_pct = (st->scen_id == CAUC_SCEN_ADVERSARIAL_SNIPER) ? 55 : 40;
    st->cur_reserve = (tv * res_pct) / 100;
}

static CAUC_HD inline void cauc_reset(CAucState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CAucState));
    st->rng_state = seed ? seed : 0xA0C7CAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(cauc_rng_next(&st->rng_state) % CAUC_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CAUC_NUM_SCENARIOS);
    st->max_rounds = 24;
    st->init_budget = (st->scen_id == CAUC_SCEN_VICKREY_BUDGET) ? 650 : 1000;
    st->budget = st->init_budget;
    for (int r = 0; r < CAUC_RIVALS; r++) st->rival_budget[r] = st->init_budget;
    cauc_spawn_lot(st);
}

static CAUC_HD inline void cauc_write_obs(const CAucState* st, float* obs) {
    for (int i = 0; i < CAUC_OBS_SIZE; i++) obs[i] = 0.0f;
    obs[0] = (float)st->round / (float)st->max_rounds;
    obs[1] = (float)st->budget / (float)st->init_budget;
    obs[2] = (float)st->cur_est_val * 0.005f;
    obs[3] = (float)st->cur_reserve * 0.005f;
    obs[4] = (float)st->total_surplus * 0.002f;
    obs[5] = (float)st->lots_won * 0.05f;
    obs[6] = (float)st->synergies_hit * 0.25f;
    obs[7] = (float)st->last_win_price * 0.005f;

    /* Current lot band one-hot (8..13) + partner synergy indicator (14) */
    obs[8 + (st->cur_band % CAUC_BANDS)] = 1.0f;
    int partner = st->cur_band ^ 1;
    obs[14] = ((st->held_mask >> partner) & 1u) ? 1.0f : 0.0f;

    /* Owned band counts & mask (15..26) */
    for (int b = 0; b < CAUC_BANDS; b++) {
        obs[15 + b] = (float)st->band_counts[b] * 0.25f;
        obs[21 + b] = ((st->held_mask >> b) & 1u) ? 1.0f : 0.0f;
    }

    /* Rival budgets & last bids (27..32) */
    for (int r = 0; r < CAUC_RIVALS; r++) {
        obs[27 + r] = (float)st->rival_budget[r] / (float)st->init_budget;
        obs[30 + r] = (float)st->rival_last_bid[r] * 0.005f;
    }
    if (st->scen_id < CAUC_NUM_SCENARIOS) obs[33 + st->scen_id] = 1.0f;

    /* Legal action mask: 25 floats (103..127) */
    uint32_t mask = cauc_legal_mask(st);
    for (int a = 0; a < CAUC_NUM_ACTIONS; a++) {
        obs[103 + a] = ((mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

static CAUC_HD inline float cauc_step(CAucState* st, int action) {
    if (st->done) return 0.0f;
    uint32_t mask = cauc_legal_mask(st);
    if (action < 0 || action >= CAUC_NUM_ACTIONS || !((mask >> action) & 1u)) {
        action = 0;
    }

    int32_t my_bid = cauc_bid_for_action(st, action);
    int is_jump = (action == 23);

    /* 1. Compute 3 strategic rival bids (noisy private signals + rival personalities) */
    int32_t best_rival = 0;
    int best_rival_idx = -1;
    int32_t second_bid = st->cur_reserve;
    static const int rival_shade[3] = {68, 78, 88}; /* Conservative, balanced, aggressive */

    for (int r = 0; r < CAUC_RIVALS; r++) {
        int32_t rn = (int32_t)(cauc_rng_next(&st->rng_state) % 25u) - 12;
        int sh = rival_shade[r];
        if (st->scen_id == CAUC_SCEN_ADVERSARIAL_SNIPER) sh += 12;
        else if (st->scen_id == CAUC_SCEN_VICKREY_BUDGET) sh += 8;
        if (is_jump && r == 0) sh -= 15; /* Jump bid intimidates conservative rival */

        int32_t rb = ((st->cur_true_val + rn) * sh) / 100;
        if (rb < st->cur_reserve || rb > st->rival_budget[r]) rb = 0;
        st->rival_last_bid[r] = rb;
        if (rb > best_rival) {
            if (best_rival > second_bid) second_bid = best_rival;
            best_rival = rb;
            best_rival_idx = r;
        } else if (rb > second_bid) {
            second_bid = rb;
        }
    }

    /* 2. Auction clearing (First-Price or Vickrey Second-Price) */
    int32_t rew_m = 0;
    if (my_bid >= st->cur_reserve && my_bid > best_rival) {
        int32_t pay = (st->scen_id == CAUC_SCEN_VICKREY_BUDGET)
            ? ((best_rival > st->cur_reserve) ? best_rival : st->cur_reserve)
            : my_bid;
        st->budget -= pay;
        st->total_spend += pay;
        st->last_win_price = pay;
        st->lots_won++;
        st->band_counts[st->cur_band]++;

        int32_t val = st->cur_true_val;
        /* Combinatorial synergy bonus if holding complementary partner band (0<->1, 2<->3, 4<->5)! */
        int partner = st->cur_band ^ 1;
        if (!((st->held_mask >> st->cur_band) & 1u) && ((st->held_mask >> partner) & 1u)) {
            int32_t syn = (st->scen_id == CAUC_SCEN_SPECTRUM_COMBO) ? 65 : 35;
            val += syn;
            st->synergies_hit++;
        }
        st->held_mask |= (uint8_t)(1u << st->cur_band);

        int32_t surplus = val - pay; /* Positive = profit, Negative = Winner's Curse! */
        st->total_surplus += surplus;
        rew_m = surplus * 15;
    } else if (best_rival_idx >= 0 && best_rival >= st->cur_reserve) {
        int32_t rpay = (st->scen_id == CAUC_SCEN_VICKREY_BUDGET)
            ? ((my_bid > second_bid) ? my_bid : second_bid)
            : best_rival;
        if (rpay < st->cur_reserve) rpay = st->cur_reserve;
        st->rival_budget[best_rival_idx] -= rpay;
        st->last_win_price = rpay;
        rew_m = -10;
    } else {
        st->last_win_price = 0;
        rew_m = -15;
    }

    st->round++;
    if (st->round >= st->max_rounds) {
        st->done = 1;
        int32_t target = (st->scen_id == CAUC_SCEN_ADVERSARIAL_SNIPER) ? 110 : 160;
        if (st->total_surplus >= target && st->lots_won >= 4) {
            st->won = 1;
            rew_m += 3000;
        }
    } else {
        cauc_spawn_lot(st);
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CAUC_HD inline float cauc_score(const CAucState* st) {
    return (float)st->total_surplus + (float)st->synergies_hit * 25.0f;
}
