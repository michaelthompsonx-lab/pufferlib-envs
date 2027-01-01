#pragma once
#include "csup_types.h"
#include <string.h>

static CSUP_HD inline uint32_t csup_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x50991101u;
    return *s;
}

static CSUP_HD inline int csup_scen_from_name(const char* name) {
    if (!name) return CSUP_SCEN_BEER_GAME;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'b') return CSUP_SCEN_BEER_GAME;
    if (name[0] == 'p') return CSUP_SCEN_PERISHABLE_COLD;
    if (name[0] == 'd') return CSUP_SCEN_DISRUPTION_NET;
    if (name[0] == 's') return CSUP_SCEN_SEASONAL_SURGE;
    return CSUP_SCEN_BEER_GAME;
}

static CSUP_HD inline uint32_t csup_legal_mask(const CSupState* st) {
    if (st->done) return 1u;
    uint32_t mask = (1u << CSUP_NUM_ACTIONS) - 1u;
    /* Actions 24..26 (pricing) only on retailer stage 0 */
    if (st->cur_stage != 0) mask &= ~((1u << 24) | (1u << 25) | (1u << 26));
    /* Action 27 (transship from upstream) only on stages 0..2 when upstream has stock */
    if (st->cur_stage >= 3 || st->inv[st->cur_stage + 1] < 4) mask &= ~(1u << 27);
    return mask;
}

static CSUP_HD inline void csup_reset(CSupState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CSupState));
    st->rng_state = seed ? seed : 0x5099CAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(csup_rng_next(&st->rng_state) % CSUP_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CSUP_NUM_SCENARIOS);
    st->max_ticks = 30; /* 30 periods * 4 stages = 120 agent steps */
    st->last_demand = 10;
    st->prev_demand = 10;
    for (int s = 0; s < CSUP_STAGES; s++) {
        st->inv[s] = 18;
        st->age[s][0] = 12;
        st->age[s][1] = 6;
        st->age[s][2] = 0;
        st->lead_time[s] = (uint8_t)((s < 2) ? 2 : 3);
        st->pipe[s][0] = 10;
        st->pipe[s][1] = 10;
        st->last_order[s] = 10;
    }
}

static CSUP_HD inline void csup_write_obs(const CSupState* st, float* obs) {
    for (int i = 0; i < CSUP_OBS_SIZE; i++) obs[i] = 0.0f;
    /* Per-echelon features: 4 * 16 = 64 floats (0..63) */
    for (int s = 0; s < CSUP_STAGES; s++) {
        int b = s * 16;
        obs[b + 0] = (float)st->inv[s] * 0.02f;
        obs[b + 1] = (float)st->backlog[s] * 0.02f;
        for (int l = 0; l < CSUP_MAX_LEAD; l++) obs[b + 2 + l] = (float)st->pipe[s][l] * 0.02f;
        for (int a = 0; a < 3; a++) obs[b + 6 + a] = (float)st->age[s][a] * 0.02f;
        obs[b + 9] = (float)st->last_order[s] * 0.03f;
        obs[b + 10] = (float)st->lead_time[s] * 0.25f;
        obs[b + 11] = (st->disrupted_ticks[s] > 0) ? 1.0f : 0.0f;
        obs[b + 12] = (s == st->cur_stage) ? 1.0f : 0.0f;
        int pipe_sum = st->pipe[s][0] + st->pipe[s][1] + st->pipe[s][2] + st->pipe[s][3];
        obs[b + 13] = (float)(st->inv[s] + pipe_sum - st->backlog[s]) * 0.01f;
    }
    /* Global features (64..95) */
    obs[64] = (float)st->tick / (float)st->max_ticks;
    obs[65] = (float)st->last_demand * 0.04f;
    obs[66] = (float)st->prev_demand * 0.04f;
    obs[67] = (float)(st->last_demand - st->prev_demand) * 0.05f;
    obs[68] = (float)st->profit_cents * 0.00001f;
    obs[69] = (float)st->total_sales / (float)(st->total_demand ? st->total_demand : 1);
    obs[70] = (float)st->total_spoil * 0.01f;
    obs[71] = (float)st->price_mode * 0.5f;
    obs[72 + (st->cur_stage & 3)] = 1.0f;
    if (st->scen_id < CSUP_NUM_SCENARIOS) obs[76 + st->scen_id] = 1.0f;
    /* Seasonality phase indicator */
    static const int16_t seas[8] = {0, 4, 8, 10, 6, 0, -4, -2};
    obs[80] = (float)seas[(st->tick >> 2) & 7] * 0.1f;

    /* Legal action mask: 28 floats (132..159) */
    uint32_t mask = csup_legal_mask(st);
    for (int a = 0; a < CSUP_NUM_ACTIONS; a++) {
        obs[132 + a] = ((mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

static CSUP_HD inline int32_t csup_advance_period(CSupState* st) {
    st->tick++;
    int32_t period_profit_cents = 0;

    /* 1. Compute stochastic customer demand at retailer */
    int base_d = 10;
    if (st->scen_id == CSUP_SCEN_BEER_GAME) {
        /* Classic MIT Beer Game step shock at tick 5 (8 -> 16) */
        base_d = (st->tick < 5) ? 8 : 16;
    } else if (st->scen_id == CSUP_SCEN_SEASONAL_SURGE) {
        static const int16_t seas[8] = {10, 14, 20, 22, 16, 10, 8, 10};
        base_d = (int)seas[(st->tick >> 2) & 7];
    } else {
        base_d = 12;
    }
    int noise = (int)(csup_rng_next(&st->rng_state) % 5u) - 2; /* -2..+2 */
    int dem = base_d + noise;
    if (st->price_mode == 1) dem = (dem * 5) / 4;      /* Promo +25% */
    else if (st->price_mode == 2) dem = (dem * 3) / 4; /* Surge -25% */
    if (dem < 2) dem = 2;
    st->prev_demand = st->last_demand;
    st->last_demand = (int16_t)dem;
    st->total_demand += (uint32_t)dem;

    /* 2. Stochastic port/supplier disruptions in disruption_net */
    if (st->scen_id == CSUP_SCEN_DISRUPTION_NET) {
        for (int s = 0; s < CSUP_STAGES; s++) {
            if (st->disrupted_ticks[s] > 0) st->disrupted_ticks[s]--;
            else if ((csup_rng_next(&st->rng_state) % 16u) == 0u) st->disrupted_ticks[s] = 3;
        }
    }

    /* 3. Receive incoming pipeline shipments at each echelon */
    for (int s = 0; s < CSUP_STAGES; s++) {
        int arr = st->pipe[s][0];
        for (int l = 0; l < CSUP_MAX_LEAD - 1; l++) st->pipe[s][l] = st->pipe[s][l + 1];
        st->pipe[s][CSUP_MAX_LEAD - 1] = 0;
        st->inv[s] = (int16_t)(st->inv[s] + arr);
        st->age[s][0] = (int16_t)(st->age[s][0] + arr);
        if (st->inv[s] > 120) st->inv[s] = 120;
    }

    /* 4. Fulfill retail customer demand (FIFO from oldest age bucket first!) */
    int total_req = dem + (int)st->backlog[0];
    int sold = (st->inv[0] >= total_req) ? total_req : (int)st->inv[0];
    st->inv[0] = (int16_t)(st->inv[0] - sold);
    int rem_s = sold;
    for (int a = 2; a >= 0 && rem_s > 0; a--) {
        int take = (st->age[0][a] >= rem_s) ? rem_s : (int)st->age[0][a];
        st->age[0][a] = (int16_t)(st->age[0][a] - take);
        rem_s -= take;
    }
    int new_bl = total_req - sold;
    if (new_bl > 60) {
        st->total_lost += (uint32_t)(new_bl - 60);
        new_bl = 60;
    }
    st->backlog[0] = (int16_t)new_bl;
    st->total_sales += (uint32_t)sold;

    int unit_rev_cents = (st->price_mode == 1) ? 1700 : ((st->price_mode == 2) ? 2500 : 2000);
    period_profit_cents += sold * unit_rev_cents;

    /* 5. Perishable aging & spoilage (in perishable_cold) + holding & backlog penalties across all 4 echelons */
    static const int hold_c[4] = {45, 35, 25, 20};
    static const int back_c[4] = {220, 90, 60, 40};
    for (int s = 0; s < CSUP_STAGES; s++) {
        if (st->scen_id == CSUP_SCEN_PERISHABLE_COLD) {
            int spoiled = st->age[s][2];
            if (spoiled > 0) {
                st->total_spoil += (uint32_t)spoiled;
                st->inv[s] = (int16_t)(st->inv[s] - spoiled);
                if (st->inv[s] < 0) st->inv[s] = 0;
                period_profit_cents -= spoiled * 500;
            }
            st->age[s][2] = st->age[s][1];
            st->age[s][1] = st->age[s][0];
            st->age[s][0] = 0;
        }
        period_profit_cents -= (int)st->inv[s] * hold_c[s];
        period_profit_cents -= (int)st->backlog[s] * back_c[s];
    }

    /* Bullwhip variance tracking between factory order and retail demand */
    int bw = (int)st->last_order[3] - dem;
    st->bullwhip_sq += (uint32_t)(bw * bw);
    if (st->scen_id == CSUP_SCEN_BEER_GAME) {
        period_profit_cents -= (bw * bw) * 2;
    }

    st->profit_cents += period_profit_cents;
    int32_t rew_m = period_profit_cents / 40; /* Scaled millipoints */

    if (st->tick >= st->max_ticks) {
        st->done = 1;
        uint32_t fill_pct = (st->total_demand > 0u) ? (100u * st->total_sales) / st->total_demand : 0u;
        if (st->profit_cents >= 180000 && fill_pct >= 80u) {
            st->won = 1;
            rew_m += 3000;
        }
    }
    return rew_m;
}

static CSUP_HD inline float csup_step(CSupState* st, int action) {
    if (st->done) return 0.0f;
    uint32_t mask = csup_legal_mask(st);
    if (action < 0 || action >= CSUP_NUM_ACTIONS || !((mask >> action) & 1u)) {
        action = 5; /* Order 10 fallback */
    }

    int s = st->cur_stage;
    int q = 0;
    int expedited = 0;
    int32_t step_cost_cents = 0;
    if (action < 16) {
        q = action * 2;
    } else if (action < 24) {
        q = (action - 15) * 2;
        expedited = 1;
    } else if (action == 24) {
        st->price_mode = 0; q = 10;
    } else if (action == 25) {
        st->price_mode = 1; q = 14;
    } else if (action == 26) {
        st->price_mode = 2; q = 6;
    } else {
        /* Emergency lateral transfer of 4 units from upstream stage s+1 */
        q = 4;
        if (s < 3 && st->inv[s + 1] >= 4) {
            st->inv[s + 1] = (int16_t)(st->inv[s + 1] - 4);
            st->inv[s] = (int16_t)(st->inv[s] + 4);
            st->age[s][0] = (int16_t)(st->age[s][0] + 4);
            step_cost_cents += 1200;
        }
    }

    st->last_order[s] = (int16_t)q;
    /* Place order into upstream echelon (or raw material supplier for Factory stage 3) */
    int shipped = q;
    if (s < 3) {
        int up_req = q + (int)st->backlog[s + 1];
        shipped = (st->inv[s + 1] >= up_req) ? up_req : (int)st->inv[s + 1];
        st->inv[s + 1] = (int16_t)(st->inv[s + 1] - shipped);
        int rem = shipped;
        for (int a = 2; a >= 0 && rem > 0; a--) {
            int tk = (st->age[s + 1][a] >= rem) ? rem : (int)st->age[s + 1][a];
            st->age[s + 1][a] = (int16_t)(st->age[s + 1][a] - tk);
            rem -= tk;
        }
        int nbl = up_req - shipped;
        if (nbl > 60) nbl = 60;
        st->backlog[s + 1] = (int16_t)nbl;
    } else {
        /* Factory raw material production cost */
        int unit_cost = expedited ? 950 : 600;
        step_cost_cents += shipped * unit_cost;
    }
    if (expedited && s < 3) {
        step_cost_cents += shipped * 250;
    }
    st->profit_cents -= step_cost_cents;

    int lt = expedited ? 0 : ((int)st->lead_time[s] - 1 + (st->disrupted_ticks[s] > 0 ? 1 : 0));
    if (lt < 0) lt = 0;
    if (lt >= CSUP_MAX_LEAD) lt = CSUP_MAX_LEAD - 1;
    st->pipe[s][lt] = (int16_t)(st->pipe[s][lt] + shipped);

    int32_t rew_m = -step_cost_cents / 40;
    st->cur_stage = (uint8_t)((s + 1) & 3);
    if (st->cur_stage == 0) {
        rew_m += csup_advance_period(st);
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CSUP_HD inline float csup_score(const CSupState* st) {
    return (float)st->profit_cents * 0.001f;
}
