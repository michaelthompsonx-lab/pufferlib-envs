#ifndef CFACT_SIM_H
#define CFACT_SIM_H

#include "cfact_types.h"

// ============================================================================
// Pure-C / CUDA Factorio Grid Automation Tick Engine
//   - Power network (generation / demand / satisfaction scaling)
//   - Mining drills (auto-drop onto facing belt/machine/lab)
//   - Furnaces (Iron Ore -> Iron Plate, Copper Ore -> Copper Plate, Iron Plate -> Steel)
//   - Assembling Machines (Gears, Copper Cables, Electronic Circuits, Red & Green Science)
//   - Inserters (behind -> front transfer with smart recipe slot matching)
//   - Transport Belts (1 tile/tick collision-free movement into belts or Lab Sink)
// ============================================================================

// Attempt to insert `item` into target cell `nc` (belt, furnace, assembler, power, or lab sink).
// Returns 1 if accepted, 0 otherwise. Credits `r_milli` on Lab delivery!
CFACT_HD int cfact_try_accept(CFactState* s, int nc, uint8_t item, int32_t* r_milli) {
    if (item == CFACT_IT_NONE) return 0;

    // 1. Lab Sink accepts finished goods directly!
    if (s->terrain[nc] == CFACT_TER_LAB_SINK) {
        if (s->delivered[item] < 60000u) s->delivered[item]++;
        int32_t pts = 0;
        switch (item) {
            case CFACT_IT_IRON_PLATE:   pts = (s->active_scen == CFACT_SCEN_IRON_SMELTING) ? 250 : 40; break;
            case CFACT_IT_COPPER_PLATE: pts = 40; break;
            case CFACT_IT_GEAR:         pts = (s->active_scen == CFACT_SCEN_GEAR_AUTOMATION) ? 400 : 150; break;
            case CFACT_IT_CABLE:        pts = 60; break;
            case CFACT_IT_CIRCUIT:      pts = 500; break;
            case CFACT_IT_STEEL:        pts = (s->active_scen == CFACT_SCEN_ROCKET_PART) ? 600 : 200; break;
            case CFACT_IT_RED_SCI:      pts = 1500; break;
            case CFACT_IT_GREEN_SCI:    pts = 2500; break;
            default:                    pts = 10; break;
        }
        *r_milli += pts;
        s->score += (uint32_t)(pts / 20 > 0 ? pts / 20 : 1);
        return 1;
    }

    uint8_t et = s->ent_type[nc];
    if (et == CFACT_ENT_BELT) {
        if (cfact_meta_item(s->ent_meta[nc]) == CFACT_IT_NONE) {
            s->ent_meta[nc] = cfact_pack_meta(cfact_meta_dir(s->ent_meta[nc]), item, 0);
            return 1;
        }
        return 0;
    }

    uint8_t a = cfact_buf_a(s->in_buf[nc]);
    uint8_t b = cfact_buf_b(s->in_buf[nc]);

    if (et == CFACT_ENT_FURNACE) {
        // Slot A = Iron Ore (or Iron Plate for Steel in rocket_part if slot B unused)
        // Slot B = Copper Ore
        if (item == CFACT_IT_IRON_ORE && a < 8) {
            s->in_buf[nc] = cfact_pack_buf((uint8_t)(a + 1), b);
            return 1;
        }
        if (item == CFACT_IT_COPPER_ORE && b < 8) {
            s->in_buf[nc] = cfact_pack_buf(a, (uint8_t)(b + 1));
            return 1;
        }
        if (s->active_scen == CFACT_SCEN_ROCKET_PART && item == CFACT_IT_IRON_PLATE && b < 8) {
            // In rocket_part, feeding Iron Plate into slot B smelts Steel!
            // Distinguish by storing steel-mode flag in dir bit 1? Better: slot B = copper ore normally,
            // and if furnace is placed on empty tile with cdir >= 2 (S/W), it's a Steel Furnace!
            if (cfact_meta_dir(s->ent_meta[nc]) >= 2) {
                s->in_buf[nc] = cfact_pack_buf(a, (uint8_t)(b + 1));
                return 1;
            }
        }
        return 0;
    }

    if (et == CFACT_ENT_ASM_GEAR) {
        if (item == CFACT_IT_IRON_PLATE && a < 8) {
            s->in_buf[nc] = cfact_pack_buf((uint8_t)(a + 1), b);
            return 1;
        }
        return 0;
    }

    if (et == CFACT_ENT_ASM_CABLE) {
        if (item == CFACT_IT_COPPER_PLATE && a < 8) {
            s->in_buf[nc] = cfact_pack_buf((uint8_t)(a + 1), b);
            return 1;
        }
        return 0;
    }

    if (et == CFACT_ENT_ASM_CIRC) {
        if (item == CFACT_IT_IRON_PLATE && a < 8) {
            s->in_buf[nc] = cfact_pack_buf((uint8_t)(a + 1), b);
            return 1;
        }
        if (item == CFACT_IT_CABLE && b < 8) {
            s->in_buf[nc] = cfact_pack_buf(a, (uint8_t)(b + 1));
            return 1;
        }
        return 0;
    }

    if (et == CFACT_ENT_ASM_RED) {
        if (item == CFACT_IT_COPPER_PLATE && a < 8) {
            s->in_buf[nc] = cfact_pack_buf((uint8_t)(a + 1), b);
            return 1;
        }
        if (item == CFACT_IT_GEAR && b < 8) {
            s->in_buf[nc] = cfact_pack_buf(a, (uint8_t)(b + 1));
            return 1;
        }
        return 0;
    }

    if (et == CFACT_ENT_ASM_GREEN) {
        if (item == CFACT_IT_GEAR && a < 8) {
            s->in_buf[nc] = cfact_pack_buf((uint8_t)(a + 1), b);
            return 1;
        }
        if (item == CFACT_IT_CIRCUIT && b < 8) {
            s->in_buf[nc] = cfact_pack_buf(a, (uint8_t)(b + 1));
            return 1;
        }
        return 0;
    }

    if (et == CFACT_ENT_POWER) {
        if (item == CFACT_IT_COAL && a < 12) {
            s->in_buf[nc] = cfact_pack_buf((uint8_t)(a + 1), b);
            return 1;
        }
        return 0;
    }

    return 0;
}

CFACT_HD void cfact_grant_milestone(CFactState* s, int bit, int32_t bonus, int32_t* r_milli) {
    uint32_t mask = 1u << (uint32_t)bit;
    if (!(s->milestones & mask)) {
        s->milestones |= mask;
        *r_milli += bonus;
    }
}

CFACT_HD int cfact_ctz64(uint64_t x) {
#ifdef __CUDA_ARCH__
    return __ffsll((long long)x) - 1;
#else
    return __builtin_ctzll(x);
#endif
}

// Run 1 deterministic Factorio simulation tick across the 10x10 factory grid
// Uses 100-bit occupied-entity bitboard + PTX ctz64 to skip empty tiles in O(active_entities)!
CFACT_HD_NOINLINE void cfact_sim_tick(CFactState* s, int32_t* r_milli, uint64_t occ_lo, uint64_t occ_hi) {
    s->sim_ticks++;
    if ((occ_lo | occ_hi) == 0ull) {
        s->power_gen = 30u;
        s->power_dem = 0u;
        return;
    }

    // 1. Power Network Pass
    uint16_t gen = 30u; // Starter burner/solar base power so small bootstrap factories run
    uint16_t dem = 0u;
    uint64_t ins_lo = 0ull, ins_hi = 0ull;
    uint64_t blt_lo = 0ull, blt_hi = 0ull;
    uint64_t prd_lo = 0ull, prd_hi = 0ull;

    for (int half = 0; half < 2; ++half) {
        uint64_t mask = (half == 0) ? occ_lo : occ_hi;
        int base = half * 64;
        while (mask) {
            int bit = cfact_ctz64(mask);
            mask &= mask - 1ull;
            int i = base + bit;
            uint8_t et = s->ent_type[i];
            if (et == CFACT_ENT_POWER) {
                uint8_t fuel = cfact_buf_a(s->in_buf[i]);
                if (fuel > 0) {
                    gen += 80u;
                    if ((s->sim_ticks & 7u) == 0u) s->in_buf[i] = cfact_pack_buf((uint8_t)(fuel - 1), 0);
                } else {
                    gen += 35u;
                }
            } else if (et == CFACT_ENT_INSERTER) {
                dem += 5u;
                if (half == 0) ins_lo |= (1ull << bit); else ins_hi |= (1ull << bit);
            } else if (et == CFACT_ENT_BELT) {
                if (half == 0) blt_lo |= (1ull << bit); else blt_hi |= (1ull << bit);
            } else if (et != CFACT_ENT_NONE) {
                if (et != CFACT_ENT_FURNACE) dem += 15u;
                if (half == 0) prd_lo |= (1ull << bit); else prd_hi |= (1ull << bit);
            }
        }
    }
    s->power_gen = gen;
    s->power_dem = dem;
    // If underpowered, machines run at half speed (only on even sim_ticks)
    int powered = (dem <= gen) || ((s->sim_ticks & 1u) == 0u);

    // 2. Inserters Pass (transfer behind -> front)
    uint64_t belt_locked_lo = 0ull, belt_locked_hi = 0ull;
    if (powered && (ins_lo | ins_hi)) {
        for (int half = 0; half < 2; ++half) {
            uint64_t mask = (half == 0) ? ins_lo : ins_hi;
            int base = half * 64;
            while (mask) {
                int bit = cfact_ctz64(mask);
                mask &= mask - 1ull;
                int i = base + bit;
                int x = i % CFACT_W;
                int y = i / CFACT_W;
                uint8_t dir = cfact_meta_dir(s->ent_meta[i]);
                int dx = cfact_dx(dir), dy = cfact_dy(dir);
                int bx = x - dx, by = y - dy;
                int fx = x + dx, fy = y + dy;
                if (!cfact_in_bounds(bx, by) || !cfact_in_bounds(fx, fy)) continue;

                int bc = by * CFACT_W + bx;
                int fc = fy * CFACT_W + fx;
                uint8_t bet = s->ent_type[bc];
                if (bet == CFACT_ENT_NONE || bet == CFACT_ENT_INSERTER || bet == CFACT_ENT_POWER) continue;

                uint8_t item = cfact_meta_item(s->ent_meta[bc]);
                if (item == CFACT_IT_NONE) continue;

                if (cfact_try_accept(s, fc, item, r_milli)) {
                    s->ent_meta[bc] = cfact_pack_meta(cfact_meta_dir(s->ent_meta[bc]), CFACT_IT_NONE, cfact_meta_prog(s->ent_meta[bc]));
                    if (fc < 64) belt_locked_lo |= (1ull << fc);
                    else         belt_locked_hi |= (1ull << (fc - 64));
                    cfact_grant_milestone(s, 5, 300, r_milli);
                }
            }
        }
    }

    // 3. Transport Belts Pass (each belt item advances at most 1 tile/tick)
    if (blt_lo | blt_hi) {
        for (int half = 0; half < 2; ++half) {
            uint64_t mask = (half == 0) ? (blt_lo & ~belt_locked_lo) : (blt_hi & ~belt_locked_hi);
            int base = half * 64;
            while (mask) {
                int bit = cfact_ctz64(mask);
                mask &= mask - 1ull;
                int i = base + bit;
                if ((i < 64) ? ((belt_locked_lo >> i) & 1ull) : ((belt_locked_hi >> (i - 64)) & 1ull)) continue;

                uint8_t item = cfact_meta_item(s->ent_meta[i]);
                if (item == CFACT_IT_NONE) continue;

                int x = i % CFACT_W;
                int y = i / CFACT_W;
                uint8_t dir = cfact_meta_dir(s->ent_meta[i]);
                int nx = x + cfact_dx(dir);
                int ny = y + cfact_dy(dir);
                if (!cfact_in_bounds(nx, ny)) continue;
                int nc = ny * CFACT_W + nx;

                if (s->ent_type[nc] == CFACT_ENT_BELT || s->terrain[nc] == CFACT_TER_LAB_SINK) {
                    if (cfact_try_accept(s, nc, item, r_milli)) {
                        s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, 0);
                        if (nc < 64) belt_locked_lo |= (1ull << nc);
                        else         belt_locked_hi |= (1ull << (nc - 64));
                    }
                }
            }
        }
    }

    // 4. Production Pass: Miners, Furnaces, Assemblers
    if (prd_lo | prd_hi) {
        for (int half = 0; half < 2; ++half) {
            uint64_t mask = (half == 0) ? prd_lo : prd_hi;
            int base = half * 64;
            while (mask) {
                int bit = cfact_ctz64(mask);
                mask &= mask - 1ull;
                int i = base + bit;
                uint8_t et = s->ent_type[i];
                uint8_t m = s->ent_meta[i];
                uint8_t dir = cfact_meta_dir(m);
                uint8_t out_item = cfact_meta_item(m);
                uint8_t prog = cfact_meta_prog(m);

                if (et == CFACT_ENT_MINER) {
                    if (out_item == CFACT_IT_NONE && powered) {
                        if (prog < 1) {
                            s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1));
                        } else {
                            uint8_t ter = s->terrain[i];
                            uint8_t mined = (ter == CFACT_TER_IRON_ORE) ? CFACT_IT_IRON_ORE :
                                            (ter == CFACT_TER_COPPER_ORE) ? CFACT_IT_COPPER_ORE :
                                            (ter == CFACT_TER_COAL_ORE) ? CFACT_IT_COAL : CFACT_IT_NONE;
                            if (mined != CFACT_IT_NONE) {
                                out_item = mined;
                                if (s->produced[mined] < 60000u) s->produced[mined]++;
                                s->ent_meta[i] = cfact_pack_meta(dir, out_item, 0);
                            }
                        }
                    }
                    if (out_item != CFACT_IT_NONE) {
                        int nx = (i % CFACT_W) + cfact_dx(dir);
                        int ny = (i / CFACT_W) + cfact_dy(dir);
                        if (cfact_in_bounds(nx, ny)) {
                            int nc = ny * CFACT_W + nx;
                            if (cfact_try_accept(s, nc, out_item, r_milli)) {
                                s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, 0);
                                cfact_grant_milestone(s, 4, 250, r_milli);
                            }
                        }
                    }
                    continue;
                }

                if (et == CFACT_ENT_FURNACE) {
                    if (out_item == CFACT_IT_NONE) {
                        uint8_t a = cfact_buf_a(s->in_buf[i]);
                        uint8_t b = cfact_buf_b(s->in_buf[i]);
                        uint8_t made = CFACT_IT_NONE;
                        if (a >= 1) {
                            if (prog < 1) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                            else { s->in_buf[i] = cfact_pack_buf((uint8_t)(a - 1), b); made = CFACT_IT_IRON_PLATE; }
                        } else if (b >= 1) {
                            if (s->active_scen == CFACT_SCEN_ROCKET_PART && dir >= 2) {
                                if (b >= 2) {
                                    if (prog < 2) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                                    else { s->in_buf[i] = cfact_pack_buf(a, (uint8_t)(b - 2)); made = CFACT_IT_STEEL; }
                                }
                            } else {
                                if (prog < 1) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                                else { s->in_buf[i] = cfact_pack_buf(a, (uint8_t)(b - 1)); made = CFACT_IT_COPPER_PLATE; }
                            }
                        }
                        if (made != CFACT_IT_NONE) {
                            s->ent_meta[i] = cfact_pack_meta(dir, made, 0);
                            if (s->produced[made] < 60000u) s->produced[made]++;
                            if (made == CFACT_IT_IRON_PLATE)   cfact_grant_milestone(s, 6, 500, r_milli);
                            if (made == CFACT_IT_COPPER_PLATE) cfact_grant_milestone(s, 7, 500, r_milli);
                            if (made == CFACT_IT_STEEL)        cfact_grant_milestone(s, 12, 800, r_milli);
                            *r_milli += 30;
                        }
                    }
                    continue;
                }

                if (!powered || out_item != CFACT_IT_NONE) continue;
                uint8_t a = cfact_buf_a(s->in_buf[i]);
                uint8_t b = cfact_buf_b(s->in_buf[i]);
                uint8_t made = CFACT_IT_NONE;
                if (et == CFACT_ENT_ASM_GEAR && a >= 2) {
                    if (prog < 1) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                    else { s->in_buf[i] = cfact_pack_buf((uint8_t)(a - 2), b); made = CFACT_IT_GEAR; }
                } else if (et == CFACT_ENT_ASM_CABLE && a >= 1) {
                    if (prog < 1) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                    else { s->in_buf[i] = cfact_pack_buf((uint8_t)(a - 1), b); made = CFACT_IT_CABLE; }
                } else if (et == CFACT_ENT_ASM_CIRC && a >= 1 && b >= 2) {
                    if (prog < 1) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                    else { s->in_buf[i] = cfact_pack_buf((uint8_t)(a - 1), (uint8_t)(b - 2)); made = CFACT_IT_CIRCUIT; }
                } else if (et == CFACT_ENT_ASM_RED && a >= 1 && b >= 1) {
                    if (prog < 2) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                    else { s->in_buf[i] = cfact_pack_buf((uint8_t)(a - 1), (uint8_t)(b - 1)); made = CFACT_IT_RED_SCI; }
                } else if (et == CFACT_ENT_ASM_GREEN && a >= 1 && b >= 1) {
                    if (prog < 2) { s->ent_meta[i] = cfact_pack_meta(dir, CFACT_IT_NONE, (uint8_t)(prog + 1)); }
                    else { s->in_buf[i] = cfact_pack_buf((uint8_t)(a - 1), (uint8_t)(b - 1)); made = CFACT_IT_GREEN_SCI; }
                }

                if (made != CFACT_IT_NONE) {
                    s->ent_meta[i] = cfact_pack_meta(dir, made, 0);
                    if (s->produced[made] < 60000u) s->produced[made]++;
                    if (made == CFACT_IT_GEAR)      { cfact_grant_milestone(s, 8,  800, r_milli); *r_milli += 80; }
                    if (made == CFACT_IT_CABLE)     { cfact_grant_milestone(s, 9,  600, r_milli); *r_milli += 50; }
                    if (made == CFACT_IT_CIRCUIT)   { cfact_grant_milestone(s, 10, 1200, r_milli); *r_milli += 150; }
                    if (made == CFACT_IT_RED_SCI)   { cfact_grant_milestone(s, 11, 2000, r_milli); *r_milli += 300; }
                    if (made == CFACT_IT_GREEN_SCI) { cfact_grant_milestone(s, 13, 3000, r_milli); *r_milli += 500; }
                }
            }
        }
    }
}

#endif // CFACT_SIM_H
