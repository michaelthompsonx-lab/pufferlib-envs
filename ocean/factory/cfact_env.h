#ifndef CFACT_ENV_H
#define CFACT_ENV_H

#include "cfact_sim.h"

#ifdef CFACT_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Factorio Logistics Environment (FLE) — Reset, Legal Mask, Step, Obs
// ============================================================================

CFACT_HD void cfact_place_patch(CFactState* s, int cx, int cy, uint8_t ore) {
    const int ox[4] = {0, 1, 0, 1};
    const int oy[4] = {0, 0, 1, 1};
    for (int k = 0; k < 4; ++k) {
        int x = cx + ox[k], y = cy + oy[k];
        if (cfact_in_bounds(x, y)) s->terrain[y * CFACT_W + x] = ore;
    }
}

CFACT_HD_NOINLINE void cfact_reset(CFactState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CFactState));
    s->rng = seed ? seed : 0xFA070123u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CFACT_SCEN_ALL) ? scenario : CFACT_SCEN_GEAR_AUTOMATION);
    if (s->scenario == CFACT_SCEN_ALL) {
        s->active_scen = (uint8_t)(cfact_xorshift32(&s->rng) & 3u);
    } else {
        s->active_scen = s->scenario;
    }
    s->max_ticks = CFACT_MAX_TICKS;

    // Procedural ore patch placement (guaranteed separated from Lab Sink)
    uint32_t r = cfact_xorshift32(&s->rng);
    int ix = 1 + (int)(r & 1u);
    int iy = 1 + (int)((r >> 1) & 1u);
    int cx = 1 + (int)((r >> 2) & 1u);
    int cy = 6 + (int)((r >> 3) & 1u);
    int kx = 6 + (int)((r >> 4) & 1u);
    int ky = 1 + (int)((r >> 5) & 1u);
    int lx = 7 + (int)((r >> 6) & 1u);
    int ly = 7 + (int)((r >> 7) & 1u);

    cfact_place_patch(s, ix, iy, CFACT_TER_IRON_ORE);
    s->iron_x = (uint8_t)ix; s->iron_y = (uint8_t)iy;

    if (s->active_scen != CFACT_SCEN_IRON_SMELTING) {
        cfact_place_patch(s, cx, cy, CFACT_TER_COPPER_ORE);
        s->copper_x = (uint8_t)cx; s->copper_y = (uint8_t)cy;
    } else {
        s->copper_x = (uint8_t)ix; s->copper_y = (uint8_t)iy;
    }

    if (s->active_scen >= CFACT_SCEN_GREEN_SCIENCE) {
        cfact_place_patch(s, kx, ky, CFACT_TER_COAL_ORE);
        s->coal_x = (uint8_t)kx; s->coal_y = (uint8_t)ky;
    } else {
        s->coal_x = (uint8_t)ix; s->coal_y = (uint8_t)iy;
    }

    // Place 2x1 Lab Sink hub
    s->terrain[ly * CFACT_W + lx] = CFACT_TER_LAB_SINK;
    if (lx + 1 < CFACT_W) s->terrain[ly * CFACT_W + (lx + 1)] = CFACT_TER_LAB_SINK;
    s->lab_x = (uint8_t)lx; s->lab_y = (uint8_t)ly;

    // A couple of rocks in middle-upper area on harder scenarios
    if (s->active_scen >= CFACT_SCEN_GREEN_SCIENCE) {
        int rx = 4 + (int)((r >> 8) & 1u);
        int ry = 4 + (int)((r >> 9) & 1u);
        if (s->terrain[ry * CFACT_W + rx] == CFACT_TER_EMPTY) {
            s->terrain[ry * CFACT_W + rx] = CFACT_TER_ROCK;
        }
    }

    // Starter engineer supplies (authentic Factorio crash-site starter pack!)
    s->inv[CFACT_IT_IRON_PLATE]   = 24;
    s->inv[CFACT_IT_COPPER_PLATE] = 12;
    s->inv[CFACT_IT_GEAR]         = 8;
    s->inv[CFACT_IT_COAL]         = 8;

    // Start engineer right on Iron Ore patch facing East
    s->cx = (uint8_t)ix;
    s->cy = (uint8_t)iy;
    s->cdir = CFACT_DIR_E;
    s->power_gen = 30;
    s->power_dem = 0;
}

// Compute exact 20-bit legal action mask (GPU + CPU identical)
CFACT_HD uint32_t cfact_legal_mask(const CFactState* s) {
    uint32_t m = 0u;
    int x = s->cx, y = s->cy;
    int c = y * CFACT_W + x;
    uint8_t ter = s->terrain[c];
    uint8_t ent = s->ent_type[c];

    if (y > 0)           m |= (1u << CFACT_ACT_MOVE_N);
    if (x < CFACT_W - 1) m |= (1u << CFACT_ACT_MOVE_E);
    if (y < CFACT_H - 1) m |= (1u << CFACT_ACT_MOVE_S);
    if (x > 0)           m |= (1u << CFACT_ACT_MOVE_W);
    m |= (1u << CFACT_ACT_ROTATE);

    int is_ore = (ter == CFACT_TER_IRON_ORE || ter == CFACT_TER_COPPER_ORE || ter == CFACT_TER_COAL_ORE);
    int can_build_empty = (ent == CFACT_ENT_NONE && ter == CFACT_TER_EMPTY);
    int can_build_belt  = (ent == CFACT_ENT_NONE && ter != CFACT_TER_LAB_SINK && ter != CFACT_TER_ROCK);

    // Belts & Inserters can be placed on empty or ore tiles (cost 1 iron plate, or free if >=0? require 1 plate or allow up to 30 belts)
    if (can_build_belt && s->inv[CFACT_IT_IRON_PLATE] >= 1) {
        m |= (1u << CFACT_ACT_PLACE_BELT);
        m |= (1u << CFACT_ACT_PLACE_INS);
    }
    if (ent == CFACT_ENT_NONE && is_ore && s->inv[CFACT_IT_IRON_PLATE] >= 2) {
        m |= (1u << CFACT_ACT_PLACE_MINER);
    }
    if (can_build_empty && s->inv[CFACT_IT_IRON_PLATE] >= 2) {
        m |= (1u << CFACT_ACT_PLACE_FURN);
        m |= (1u << CFACT_ACT_PLACE_POWER);
    }
    if (can_build_empty && s->inv[CFACT_IT_IRON_PLATE] >= 3) {
        if (s->active_scen >= CFACT_SCEN_GEAR_AUTOMATION) {
            m |= (1u << CFACT_ACT_PLACE_GEAR);
            m |= (1u << CFACT_ACT_PLACE_RED);
        }
        if (s->active_scen >= CFACT_SCEN_GREEN_SCIENCE) {
            m |= (1u << CFACT_ACT_PLACE_CABLE);
            m |= (1u << CFACT_ACT_PLACE_CIRC);
            m |= (1u << CFACT_ACT_PLACE_GREEN);
        }
    }

    // Mine / Deconstruct
    if (ent != CFACT_ENT_NONE || is_ore) {
        m |= (1u << CFACT_ACT_MINE_DECON);
    }
    // Craft / Feed
    m |= (1u << CFACT_ACT_CRAFT_FEED);
    m |= (1u << CFACT_ACT_JUMP_ORE);
    m |= (1u << CFACT_ACT_JUMP_LAB);
    m |= (1u << CFACT_ACT_WAIT_RUN);
    return m;
}

CFACT_HD_NOINLINE float cfact_step(CFactState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CFACT_NUM_ACTIONS) action = CFACT_ACT_WAIT_RUN;

    uint32_t legal = cfact_legal_mask(s);
    int32_t r_milli = -2; // small urgency cost so Epoch 1 rewards are never identically zero

    if (!(legal & (1u << action))) {
        r_milli -= 10;
        action = CFACT_ACT_WAIT_RUN;
    }

    int c = s->cy * CFACT_W + s->cx;
    uint8_t ter = s->terrain[c];
    uint8_t ent = s->ent_type[c];

    switch (action) {
        case CFACT_ACT_MOVE_N: s->cy--; break;
        case CFACT_ACT_MOVE_E: s->cx++; break;
        case CFACT_ACT_MOVE_S: s->cy++; break;
        case CFACT_ACT_MOVE_W: s->cx--; break;
        case CFACT_ACT_ROTATE: s->cdir = (uint8_t)((s->cdir + 1u) & 3u); break;

        case CFACT_ACT_PLACE_BELT:
            s->ent_type[c] = CFACT_ENT_BELT;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] > 0) s->inv[CFACT_IT_IRON_PLATE]--;
            cfact_grant_milestone(s, 3, 150, &r_milli);
            break;

        case CFACT_ACT_PLACE_INS:
            s->ent_type[c] = CFACT_ENT_INSERTER;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] > 0) s->inv[CFACT_IT_IRON_PLATE]--;
            break;

        case CFACT_ACT_PLACE_MINER:
            s->ent_type[c] = CFACT_ENT_MINER;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 2) s->inv[CFACT_IT_IRON_PLATE] -= 2;
            if (ter == CFACT_TER_IRON_ORE)   cfact_grant_milestone(s, 0, 350, &r_milli);
            if (ter == CFACT_TER_COPPER_ORE) cfact_grant_milestone(s, 1, 350, &r_milli);
            if (ter == CFACT_TER_COAL_ORE)   cfact_grant_milestone(s, 2, 250, &r_milli);
            break;

        case CFACT_ACT_PLACE_FURN:
            s->ent_type[c] = CFACT_ENT_FURNACE;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 2) s->inv[CFACT_IT_IRON_PLATE] -= 2;
            cfact_grant_milestone(s, 14, 300, &r_milli);
            break;

        case CFACT_ACT_PLACE_GEAR:
            s->ent_type[c] = CFACT_ENT_ASM_GEAR;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 3) s->inv[CFACT_IT_IRON_PLATE] -= 3;
            cfact_grant_milestone(s, 15, 350, &r_milli);
            break;

        case CFACT_ACT_PLACE_CABLE:
            s->ent_type[c] = CFACT_ENT_ASM_CABLE;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 3) s->inv[CFACT_IT_IRON_PLATE] -= 3;
            cfact_grant_milestone(s, 16, 300, &r_milli);
            break;

        case CFACT_ACT_PLACE_CIRC:
            s->ent_type[c] = CFACT_ENT_ASM_CIRC;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 3) s->inv[CFACT_IT_IRON_PLATE] -= 3;
            cfact_grant_milestone(s, 17, 400, &r_milli);
            break;

        case CFACT_ACT_PLACE_RED:
            s->ent_type[c] = CFACT_ENT_ASM_RED;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 3) s->inv[CFACT_IT_IRON_PLATE] -= 3;
            cfact_grant_milestone(s, 18, 450, &r_milli);
            break;

        case CFACT_ACT_PLACE_GREEN:
            s->ent_type[c] = CFACT_ENT_ASM_GREEN;
            s->ent_meta[c] = cfact_pack_meta(s->cdir, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 3) s->inv[CFACT_IT_IRON_PLATE] -= 3;
            cfact_grant_milestone(s, 19, 500, &r_milli);
            break;

        case CFACT_ACT_PLACE_POWER:
            s->ent_type[c] = CFACT_ENT_POWER;
            s->ent_meta[c] = cfact_pack_meta(0, CFACT_IT_NONE, 0);
            s->in_buf[c] = 0;
            if (s->inv[CFACT_IT_IRON_PLATE] >= 2) s->inv[CFACT_IT_IRON_PLATE] -= 2;
            cfact_grant_milestone(s, 20, 200, &r_milli);
            break;

        case CFACT_ACT_MINE_DECON:
            if (ent != CFACT_ENT_NONE) {
                uint8_t refund = (ent == CFACT_ENT_BELT || ent == CFACT_ENT_INSERTER) ? 1 :
                                 (ent == CFACT_ENT_MINER || ent == CFACT_ENT_FURNACE || ent == CFACT_ENT_POWER) ? 2 : 3;
                if ((int)s->inv[CFACT_IT_IRON_PLATE] + refund <= 250) s->inv[CFACT_IT_IRON_PLATE] += refund;
                s->ent_type[c] = CFACT_ENT_NONE;
                s->ent_meta[c] = 0;
                s->in_buf[c] = 0;
            } else {
                // Hand-mine ore at cursor!
                uint8_t it = (ter == CFACT_TER_IRON_ORE) ? CFACT_IT_IRON_ORE :
                             (ter == CFACT_TER_COPPER_ORE) ? CFACT_IT_COPPER_ORE :
                             (ter == CFACT_TER_COAL_ORE) ? CFACT_IT_COAL : CFACT_IT_NONE;
                if (it != CFACT_IT_NONE && s->inv[it] < 240) {
                    s->inv[it] += 2;
                    if (s->produced[it] < 60000u) s->produced[it] += 2;
                    r_milli += 15;
                }
            }
            break;

        case CFACT_ACT_CRAFT_FEED: {
            // Smart interact:
            // 1. If on Lab Sink: deliver highest-tier finished item from pocket!
            // 2. If on Machine: pull output item into pocket, or feed needed input from pocket!
            // 3. Otherwise: hand-craft Iron Ore -> Iron Plate (or Copper -> Plate -> Gear -> Red Sci)!
            int acted = 0;
            if (ter == CFACT_TER_LAB_SINK) {
                const uint8_t order[8] = {
                    CFACT_IT_GREEN_SCI, CFACT_IT_RED_SCI, CFACT_IT_STEEL, CFACT_IT_CIRCUIT,
                    CFACT_IT_GEAR, CFACT_IT_CABLE, CFACT_IT_IRON_PLATE, CFACT_IT_COPPER_PLATE
                };
                for (int k = 0; k < 8; ++k) {
                    uint8_t it = order[k];
                    if (s->inv[it] > 0) {
                        s->inv[it]--;
                        cfact_try_accept(s, c, it, &r_milli);
                        acted = 1;
                        break;
                    }
                }
            } else if (ent != CFACT_ENT_NONE) {
                uint8_t out_it = cfact_meta_item(s->ent_meta[c]);
                if (out_it != CFACT_IT_NONE && s->inv[out_it] < 240) {
                    s->inv[out_it]++;
                    s->ent_meta[c] = cfact_pack_meta(cfact_meta_dir(s->ent_meta[c]), CFACT_IT_NONE, cfact_meta_prog(s->ent_meta[c]));
                    acted = 1;
                } else {
                    for (uint8_t it = 1; it < CFACT_NUM_ITEMS; ++it) {
                        if (s->inv[it] > 0 && cfact_try_accept(s, c, it, &r_milli)) {
                            s->inv[it]--;
                            acted = 1;
                            break;
                        }
                    }
                }
            }
            if (!acted) {
                // Pocket hand-crafting fallback
                if (s->inv[CFACT_IT_GEAR] >= 1 && s->inv[CFACT_IT_CIRCUIT] >= 1 && s->active_scen >= CFACT_SCEN_GREEN_SCIENCE) {
                    s->inv[CFACT_IT_GEAR]--; s->inv[CFACT_IT_CIRCUIT]--; s->inv[CFACT_IT_GREEN_SCI]++;
                    s->produced[CFACT_IT_GREEN_SCI]++; r_milli += 120;
                } else if (s->inv[CFACT_IT_COPPER_PLATE] >= 1 && s->inv[CFACT_IT_GEAR] >= 1 && s->active_scen >= CFACT_SCEN_GEAR_AUTOMATION) {
                    s->inv[CFACT_IT_COPPER_PLATE]--; s->inv[CFACT_IT_GEAR]--; s->inv[CFACT_IT_RED_SCI]++;
                    s->produced[CFACT_IT_RED_SCI]++; r_milli += 80;
                } else if (s->inv[CFACT_IT_IRON_ORE] >= 1) {
                    s->inv[CFACT_IT_IRON_ORE]--; s->inv[CFACT_IT_IRON_PLATE]++;
                    s->produced[CFACT_IT_IRON_PLATE]++; r_milli += 20;
                } else if (s->inv[CFACT_IT_COPPER_ORE] >= 1) {
                    s->inv[CFACT_IT_COPPER_ORE]--; s->inv[CFACT_IT_COPPER_PLATE]++;
                    s->produced[CFACT_IT_COPPER_PLATE]++; r_milli += 20;
                } else if (s->inv[CFACT_IT_IRON_PLATE] >= 4 && s->inv[CFACT_IT_GEAR] < 20) {
                    s->inv[CFACT_IT_IRON_PLATE] -= 2; s->inv[CFACT_IT_GEAR]++;
                    s->produced[CFACT_IT_GEAR]++; r_milli += 30;
                }
            }
            break;
        }

        case CFACT_ACT_JUMP_ORE: {
            uint8_t idx = s->ore_jump_idx % 3u;
            s->ore_jump_idx++;
            if (idx == 0)      { s->cx = s->iron_x;   s->cy = s->iron_y; }
            else if (idx == 1) { s->cx = s->copper_x; s->cy = s->copper_y; }
            else               { s->cx = s->coal_x;   s->cy = s->coal_y; }
            break;
        }

        case CFACT_ACT_JUMP_LAB:
            s->cx = s->lab_x;
            s->cy = s->lab_y;
            break;

        case CFACT_ACT_WAIT_RUN:
        default:
            break;
    }

    // Build 100-bit occupied-entity bitboard ONCE per step (25 32-bit word checks!)
    uint64_t occ_lo = 0ull, occ_hi = 0ull;
    for (int i = 0; i < 64; ++i) { if (s->ent_type[i]) occ_lo |= (1ull << i); }
    for (int i = 64; i < CFACT_CELLS; ++i) { if (s->ent_type[i]) occ_hi |= (1ull << (i - 64)); }

    // Advance Factorio simulation ticks (4 ticks per normal step, 8 on WAIT_RUN)
    int n_sim = (action == CFACT_ACT_WAIT_RUN) ? 8 : 4;
    #pragma unroll 1
    for (int t = 0; t < n_sim; ++t) {
        cfact_sim_tick(s, &r_milli, occ_lo, occ_hi);
    }

    // Check scenario completion
    int won = 0;
    if (s->active_scen == CFACT_SCEN_IRON_SMELTING && s->delivered[CFACT_IT_IRON_PLATE] >= 20) {
        won = 1; r_milli += 5000;
    } else if (s->active_scen == CFACT_SCEN_GEAR_AUTOMATION && s->delivered[CFACT_IT_RED_SCI] >= 10) {
        won = 1; r_milli += 6000;
    } else if (s->active_scen == CFACT_SCEN_GREEN_SCIENCE && s->delivered[CFACT_IT_GREEN_SCI] >= 8) {
        won = 1; r_milli += 8000;
    } else if (s->active_scen == CFACT_SCEN_ROCKET_PART && s->score >= 150) {
        won = 1; r_milli += 10000;
    }

    s->tick++;
    if (won) {
        s->won = 1;
        s->terminal = 1;
    } else if (s->tick >= s->max_ticks) {
        s->terminal = 1;
    }

    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// Write 224-float structured Factorio observation
CFACT_HD_NOINLINE void cfact_write_obs_f32(const CFactState* s, float* out) {
    int k = 0;
    // 1. 5x5 local window around engineer cursor (25 * 5 = 125 floats)
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            int x = (int)s->cx + dx;
            int y = (int)s->cy + dy;
            if (cfact_in_bounds(x, y)) {
                int c = y * CFACT_W + x;
                uint8_t m = s->ent_meta[c];
                out[k++] = (float)s->terrain[c] / 5.0f;
                out[k++] = (float)s->ent_type[c] / 10.0f;
                out[k++] = (float)cfact_meta_dir(m) / 3.0f;
                out[k++] = (float)cfact_meta_item(m) / 11.0f;
                out[k++] = (float)(cfact_buf_a(s->in_buf[c]) + cfact_buf_b(s->in_buf[c])) / 16.0f;
            } else {
                out[k++] = -1.0f; out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f;
            }
        }
    }

    // 2. Engineer state + relative vectors to Iron / Copper / Coal / Lab (11 floats -> 136)
    out[k++] = (float)s->cx / (float)(CFACT_W - 1);
    out[k++] = (float)s->cy / (float)(CFACT_H - 1);
    out[k++] = (float)s->cdir / 3.0f;
    out[k++] = ((float)s->iron_x - (float)s->cx) / 10.0f;
    out[k++] = ((float)s->iron_y - (float)s->cy) / 10.0f;
    out[k++] = ((float)s->copper_x - (float)s->cx) / 10.0f;
    out[k++] = ((float)s->copper_y - (float)s->cy) / 10.0f;
    out[k++] = ((float)s->coal_x - (float)s->cx) / 10.0f;
    out[k++] = ((float)s->coal_y - (float)s->cy) / 10.0f;
    out[k++] = ((float)s->lab_x - (float)s->cx) / 10.0f;
    out[k++] = ((float)s->lab_y - (float)s->cy) / 10.0f;

    // 3. Pocket inventory (12 floats -> 148)
    for (int i = 0; i < CFACT_NUM_ITEMS; ++i) {
        float v = (float)s->inv[i] * 0.05f;
        out[k++] = v > 1.0f ? 1.0f : v;
    }

    // 4. Delivered counts (12 floats -> 160)
    for (int i = 0; i < CFACT_NUM_ITEMS; ++i) {
        float v = (float)s->delivered[i] * 0.05f;
        out[k++] = v > 1.0f ? 1.0f : v;
    }

    // 5. Coarse 5x5 global factory occupancy map (25 floats -> 185)
    for (int gy = 0; gy < 5; ++gy) {
        for (int gx = 0; gx < 5; ++gx) {
            int cnt = 0;
            for (int oy = 0; oy < 2; ++oy) {
                for (int ox = 0; ox < 2; ++ox) {
                    int c = (gy * 2 + oy) * CFACT_W + (gx * 2 + ox);
                    if (s->ent_type[c] != CFACT_ENT_NONE) cnt++;
                }
            }
            out[k++] = (float)cnt * 0.25f;
        }
    }

    // 6. Power, milestones, scenario, legal mask summary, progress (39 floats -> 224)
    out[k++] = (float)s->power_gen / 300.0f;
    out[k++] = (float)s->power_dem / 300.0f;
    out[k++] = (s->power_dem == 0 || s->power_gen >= s->power_dem) ? 1.0f : ((float)s->power_gen / (float)s->power_dem);
    out[k++] = (float)s->tick / (float)(s->max_ticks ? s->max_ticks : 300);
    out[k++] = (float)s->score / 150.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    uint32_t legal = cfact_legal_mask(s);
    for (int a = 0; a < CFACT_NUM_ACTIONS; ++a) out[k++] = ((legal >> a) & 1u) ? 1.0f : 0.0f;
    for (int b = 0; b < 10; ++b) out[k++] = ((s->milestones >> b) & 1u) ? 1.0f : 0.0f;
}

#ifdef CFACT_GPU_BUILD
CFACT_HD void cfact_write_obs_bf16(const CFactState* s, __nv_bfloat16* out) {
    float tmp[CFACT_OBS_SIZE];
    cfact_write_obs_f32(s, tmp);
    for (int i = 0; i < CFACT_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CFACT_ENV_H
