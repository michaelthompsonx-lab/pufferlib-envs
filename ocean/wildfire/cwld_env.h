#pragma once
#include "cwld_types.h"
#include <string.h>

static CWLD_HD inline uint32_t cwld_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0xF1AE0001u;
    return *s;
}

static CWLD_HD inline int cwld_scen_from_name(const char* name) {
    if (!name) return CWLD_SCEN_FOREST_FRONT;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'f') return CWLD_SCEN_FOREST_FRONT;
    if (name[0] == 'w') return CWLD_SCEN_WIND_SHIFT;
    if (name[0] == 'c') return CWLD_SCEN_CROWN_EMBER;
    if (name[0] == 'd') return CWLD_SCEN_DUAL_IGNITION;
    return CWLD_SCEN_FOREST_FRONT;
}

static CWLD_HD inline uint64_t cwld_legal_mask(const CWldState* st) {
    if (st->done) return (1ULL << 33);
    uint64_t mask = (1ULL << 33); /* Wait/monitor always legal */
    if (st->water_drops < 6) mask |= (1ULL << 32); /* Refill tanker */
    if (st->water_drops > 0) {
        mask |= ((1ULL << 16) - 1ULL); /* Water drops on any sector 0..15 */
    }
    if (st->dozer_budget > 0) {
        mask |= (((1ULL << 16) - 1ULL) << 16); /* Bulldozer firebreaks on sector 0..15 */
    }
    return mask;
}

static CWLD_HD inline void cwld_recount(CWldState* st) {
    uint16_t ta = 0, bc = 0, ac = 0;
    for (int i = 0; i < CWLD_CELLS; i++) {
        uint8_t c = st->grid[i];
        if (c == CWLD_TOWN) ta++;
        else if (c == CWLD_BURNING) bc++;
        else if (c == CWLD_ASH) ac++;
    }
    st->town_alive = ta;
    st->burning_cnt = bc;
    st->burned_cnt = ac;
}

static CWLD_HD inline void cwld_reset(CWldState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CWldState));
    st->rng_state = seed ? seed : 0xF1AECAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(cwld_rng_next(&st->rng_state) % CWLD_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CWLD_NUM_SCENARIOS);
    st->max_ticks = 48;
    st->water_drops = 5;
    st->dozer_budget = 6;
    st->wind_x = 1;  /* Blowing East toward town on East edge */
    st->wind_y = 0;

    /* Populate 12x12 terrain: forest & grass mix, natural rocky gaps, town cluster on East */
    for (int y = 0; y < CWLD_H; y++) {
        for (int x = 0; x < CWLD_W; x++) {
            uint32_t r = cwld_rng_next(&st->rng_state) % 100u;
            uint8_t c = (r < 55u) ? CWLD_FOREST : ((r < 90u) ? CWLD_GRASS : CWLD_EMPTY);
            st->grid[y * CWLD_W + x] = c;
        }
    }
    /* Protected town cluster in East-Central columns x=10..11, y=3..8 (12 town cells) */
    for (int y = 3; y <= 8; y++) {
        st->grid[y * CWLD_W + 10] = CWLD_TOWN;
        st->grid[y * CWLD_W + 11] = CWLD_TOWN;
    }

    /* Initial ignition points on West flank */
    int iy = 4 + (int)(cwld_rng_next(&st->rng_state) % 4u);
    st->grid[iy * CWLD_W + 1] = CWLD_BURNING;
    st->grid[(iy + 1) * CWLD_W + 1] = CWLD_BURNING;
    st->grid[iy * CWLD_W + 2] = CWLD_BURNING;

    if (st->scen_id == CWLD_SCEN_DUAL_IGNITION) {
        st->grid[2 * CWLD_W + 2] = CWLD_BURNING;
        st->grid[9 * CWLD_W + 2] = CWLD_BURNING;
        st->water_drops = 6;
    }
    cwld_recount(st);
    st->town_init = st->town_alive;
}

static CWLD_HD inline void cwld_write_obs(const CWldState* st, float* obs) {
    for (int i = 0; i < CWLD_OBS_SIZE; i++) obs[i] = 0.0f;
    /* Per-sector (16 sectors x 8 features = 128 floats, 0..127) */
    for (int s = 0; s < CWLD_SECTORS; s++) {
        int sr = (s >> 2) * 3;
        int sc = (s & 3) * 3;
        int n_burn = 0, n_fuel = 0, n_town = 0, n_brk = 0, n_wet = 0, n_ash = 0;
        for (int dy = 0; dy < 3; dy++) {
            for (int dx = 0; dx < 3; dx++) {
                int idx = (sr + dy) * CWLD_W + (sc + dx);
                uint8_t c = st->grid[idx];
                if (c == CWLD_BURNING) n_burn++;
                else if (c == CWLD_GRASS || c == CWLD_FOREST) n_fuel++;
                else if (c == CWLD_TOWN) n_town++;
                else if (c == CWLD_FIREBREAK) n_brk++;
                else if (c == CWLD_ASH) n_ash++;
                if (st->wet[idx] > 0) n_wet++;
            }
        }
        int b = s * 8;
        obs[b + 0] = (float)n_burn * (1.0f / 9.0f);
        obs[b + 1] = (float)n_fuel * (1.0f / 9.0f);
        obs[b + 2] = (float)n_town * (1.0f / 9.0f);
        obs[b + 3] = (float)n_brk  * (1.0f / 9.0f);
        obs[b + 4] = (float)n_wet  * (1.0f / 9.0f);
        obs[b + 5] = (float)n_ash  * (1.0f / 9.0f);
        obs[b + 6] = (n_burn > 0) ? 1.0f : 0.0f;
        obs[b + 7] = (n_town > 0 && n_burn > 0) ? 1.0f : 0.0f;
    }

    /* Global state (128..157) */
    obs[128] = (float)st->tick / (float)st->max_ticks;
    obs[129] = (float)st->wind_x;
    obs[130] = (float)st->wind_y;
    obs[131] = (float)st->water_drops * (1.0f / 6.0f);
    obs[132] = (float)st->dozer_budget * (1.0f / 8.0f);
    obs[133] = (float)st->town_alive / (float)(st->town_init ? st->town_init : 12);
    obs[134] = (float)st->burning_cnt * 0.04f;
    obs[135] = (float)st->burned_cnt * 0.01f;
    obs[136] = (float)st->extinguished_cnt * 0.05f;
    if (st->scen_id < CWLD_NUM_SCENARIOS) obs[137 + st->scen_id] = 1.0f;

    /* Legal action mask: 34 floats (158..191) */
    uint64_t mask = cwld_legal_mask(st);
    for (int a = 0; a < CWLD_NUM_ACTIONS; a++) {
        obs[158 + a] = ((mask >> a) & 1ULL) ? 1.0f : 0.0f;
    }
}

static CWLD_HD inline float cwld_step(CWldState* st, int action) {
    if (st->done) return 0.0f;
    uint64_t mask = cwld_legal_mask(st);
    if (action < 0 || action >= CWLD_NUM_ACTIONS || !((mask >> action) & 1ULL)) {
        action = 33;
    }

    int32_t rew_m = -15;
    st->tick++;

    /* 1. Execute suppression / firebreak action */
    if (action < 16 && st->water_drops > 0) {
        st->water_drops--;
        int sr = (action >> 2) * 3;
        int sc = (action & 3) * 3;
        int ext = 0;
        for (int dy = 0; dy < 3; dy++) {
            for (int dx = 0; dx < 3; dx++) {
                int idx = (sr + dy) * CWLD_W + (sc + dx);
                st->wet[idx] = 4;
                if (st->grid[idx] == CWLD_BURNING) {
                    st->grid[idx] = CWLD_ASH;
                    ext++;
                }
            }
        }
        st->extinguished_cnt += (uint16_t)ext;
        rew_m += ext * 160 - 25;
    } else if (action >= 16 && action < 32 && st->dozer_budget > 0) {
        st->dozer_budget--;
        int s = action - 16;
        int sr = (s >> 2) * 3;
        int sc = (s & 3) * 3;
        int cut = 0;
        /* Cut vertical 3-cell firebreak along center column of sector */
        for (int dy = 0; dy < 3; dy++) {
            int idx = (sr + dy) * CWLD_W + (sc + 1);
            if (st->grid[idx] == CWLD_GRASS || st->grid[idx] == CWLD_FOREST) {
                st->grid[idx] = CWLD_FIREBREAK;
                cut++;
            }
        }
        st->breaks_cut += (uint16_t)cut;
        rew_m += cut * 20 - 15;
    } else if (action == 32) {
        /* Refill air tanker at reservoir */
        int add = 3;
        if (st->water_drops + add > 6) st->water_drops = 6;
        else st->water_drops = (uint8_t)(st->water_drops + add);
        rew_m -= 20;
    }

    /* Dynamic wind shift in wind_shift scenario */
    if (st->scen_id == CWLD_SCEN_WIND_SHIFT && (st->tick == 12 || st->tick == 24)) {
        int8_t ox = st->wind_x, oy = st->wind_y;
        st->wind_x = (oy == 0) ? 1 : 0;
        st->wind_y = (ox == 1 && st->tick == 12) ? 1 : ((st->tick == 24) ? -1 : 0);
    }

    /* 2. Stochastic Rothermel fire spread (synchronized copy so order-independent!) */
    uint8_t next_grid[CWLD_CELLS];
    for (int i = 0; i < CWLD_CELLS; i++) {
        next_grid[i] = st->grid[i];
        if (st->wet[i] > 0) st->wet[i]--;
    }

    int town_lost_now = 0;
    int new_ignitions = 0;
    static const int8_t dx4[4] = {1, -1, 0, 0};
    static const int8_t dy4[4] = {0, 0, 1, -1};

    for (int y = 0; y < CWLD_H; y++) {
        for (int x = 0; x < CWLD_W; x++) {
            int idx = y * CWLD_W + x;
            if (st->grid[idx] != CWLD_BURNING) continue;

            /* Spread to 4-neighbors */
            for (int k = 0; k < 4; k++) {
                int nx = x + dx4[k], ny = y + dy4[k];
                if (nx < 0 || nx >= CWLD_W || ny < 0 || ny >= CWLD_H) continue;
                int nidx = ny * CWLD_W + nx;
                uint8_t tc = next_grid[nidx];
                if (tc != CWLD_GRASS && tc != CWLD_FOREST && tc != CWLD_TOWN) continue;
                if (st->wet[nidx] > 0) continue;

                int dot = (int)dx4[k] * (int)st->wind_x + (int)dy4[k] * (int)st->wind_y;
                uint32_t prob = (dot > 0) ? 46u : ((dot == 0) ? 18u : 6u);
                if (tc == CWLD_GRASS) prob += 12u;
                if ((cwld_rng_next(&st->rng_state) % 100u) < prob) {
                    if (tc == CWLD_TOWN) town_lost_now++;
                    next_grid[nidx] = CWLD_BURNING;
                    new_ignitions++;
                }
            }

            /* Crown ember spotting (2 cells downwind) in crown_ember scenario */
            if (st->scen_id == CWLD_SCEN_CROWN_EMBER) {
                int ex = x + 2 * (int)st->wind_x;
                int ey = y + 2 * (int)st->wind_y;
                if (ex >= 0 && ex < CWLD_W && ey >= 0 && ey < CWLD_H) {
                    int eidx = ey * CWLD_W + ex;
                    uint8_t ec = next_grid[eidx];
                    if ((ec == CWLD_GRASS || ec == CWLD_FOREST || ec == CWLD_TOWN) && st->wet[eidx] == 0) {
                        if ((cwld_rng_next(&st->rng_state) % 100u) < 12u) {
                            if (ec == CWLD_TOWN) town_lost_now++;
                            next_grid[eidx] = CWLD_BURNING;
                            new_ignitions++;
                        }
                    }
                }
            }

            /* Burnout to ash with 28% chance per tick */
            if ((cwld_rng_next(&st->rng_state) % 100u) < 28u) {
                next_grid[idx] = CWLD_ASH;
            }
        }
    }

    for (int i = 0; i < CWLD_CELLS; i++) st->grid[i] = next_grid[i];
    cwld_recount(st);

    rew_m -= town_lost_now * 900;
    rew_m -= new_ignitions * 25;

    /* 3. Termination: fire fully extinguished, town destroyed, or max_ticks reached */
    if (st->burning_cnt == 0) {
        st->done = 1;
        if (st->town_alive >= st->town_init - 2) {
            st->won = 1;
            rew_m += 4000 + (int32_t)st->town_alive * 150;
        }
    } else if (st->town_alive == 0 || st->tick >= st->max_ticks) {
        st->done = 1;
        if (st->town_alive >= st->town_init - 2 && st->burning_cnt <= 3) {
            st->won = 1;
            rew_m += 2500;
        }
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CWLD_HD inline float cwld_score(const CWldState* st) {
    return (float)st->town_alive * 100.0f + (float)st->extinguished_cnt * 10.0f - (float)st->burned_cnt * 2.0f;
}
