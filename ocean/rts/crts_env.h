#ifndef CRTS_ENV_H
#define CRTS_ENV_H

#include "crts_types.h"

/* ============================================================================
 * Pure-C / CUDA MicroRTS & Lux AI Full RTS Suite
 *
 * Full Real-Time Strategy Loop on an 8x8 Tactical Grid:
 *   - Economy: Workers harvest crystal deposits & return to Base (+1 crystal)
 *   - Production: Bases train Workers (1); Workers build Barracks (5);
 *     Barracks train Light (2), Heavy (3), and Ranged (2) combat units!
 *   - Fog of War: Exact 64-bit bitboard visibility mask updated every tick
 *   - Tactical Combat: Melee & Range-3 attacks + scripted AI rush opponent
 *   - 100% integer math -> BIT-EXACT CPU == GPU parity!
 * ============================================================================ */

CRTS_HD int crts_unit_max_hp(uint8_t t) {
    const int hp[7] = {0, 12, 6, 2, 4, 8, 3};
    return hp[t <= 6 ? t : 0];
}

CRTS_HD int crts_unit_dmg(uint8_t t) {
    const int dm[7] = {0, 0, 0, 1, 2, 4, 2};
    return dm[t <= 6 ? t : 0];
}

CRTS_HD int crts_unit_range(uint8_t t) {
    return (t == CRTS_U_RANGED) ? 3 : ((t >= CRTS_U_WORKER) ? 1 : 0);
}

CRTS_HD int crts_unit_cost(uint8_t t) {
    const int c[7] = {0, 10, 5, 1, 2, 3, 2};
    return c[t <= 6 ? t : 0];
}

CRTS_HD int crts_unit_at(const CRtsState* s, int x, int y) {
#ifdef __CUDA_ARCH__
    #pragma unroll 1
#endif
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        if (s->units[i].alive && s->units[i].x == (uint8_t)x && s->units[i].y == (uint8_t)y) return i;
    }
    return -1;
}

CRTS_HD int crts_spawn_unit(CRtsState* s, int team, uint8_t type, int x, int y) {
    if (x < 0 || x >= CRTS_G || y < 0 || y >= CRTS_G) return -1;
    if (crts_unit_at(s, x, y) >= 0) return -1;
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        if (!s->units[i].alive) {
            s->units[i].x = (uint8_t)x;
            s->units[i].y = (uint8_t)y;
            s->units[i].hp = (uint8_t)crts_unit_max_hp(type);
            s->units[i].type = type;
            s->units[i].team = (uint8_t)team;
            s->units[i].carry = 0;
            s->units[i].cd = 1;
            s->units[i].alive = 1;
            return i;
        }
    }
    return -1;
}

CRTS_HD int crts_find_free_adj(const CRtsState* s, int x, int y, int* ox, int* oy) {
    for (int d = 0; d < 4; d++) {
        int nx = x + crts_dx(d), ny = y + crts_dy(d);
        if (nx >= 0 && nx < CRTS_G && ny >= 0 && ny < CRTS_G && crts_unit_at(s, nx, ny) < 0 && s->res[ny * CRTS_G + nx] == 0) {
            *ox = nx; *oy = ny; return 1;
        }
    }
    return 0;
}

CRTS_HD void crts_update_fog(CRtsState* s) {
    if (!s->fog_enabled) { s->vis_mask = ~0ULL; return; }
    uint64_t m = 0ULL;
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        if (!s->units[i].alive || s->units[i].team != 0) continue;
        int ux = s->units[i].x, uy = s->units[i].y;
        int rad = (s->units[i].type == CRTS_U_BASE || s->units[i].type == CRTS_U_RANGED) ? 3 : 2;
        for (int dy = -rad; dy <= rad; dy++) {
            int ny = uy + dy;
            if (ny < 0 || ny >= CRTS_G) continue;
            for (int dx = -rad; dx <= rad; dx++) {
                int nx = ux + dx;
                if (nx < 0 || nx >= CRTS_G) continue;
                int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
                if (adx + ady <= rad + 1) m |= (1ULL << (ny * CRTS_G + nx));
            }
        }
    }
    s->vis_mask = m;
}

CRTS_HD int crts_find_enemy_in_range(const CRtsState* s, int ui) {
    const CRtsUnit* u = &s->units[ui];
    int rng = crts_unit_range(u->type);
    if (rng == 0) return -1;
    int best = -1, best_hp = 999;
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        if (!s->units[i].alive || s->units[i].team == u->team) continue;
        int dx = (int)s->units[i].x - (int)u->x;
        int dy = (int)s->units[i].y - (int)u->y;
        int md = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (md <= rng && s->units[i].hp < best_hp) { best_hp = s->units[i].hp; best = i; }
    }
    return best;
}

CRTS_HD int crts_find_next_unit(const CRtsState* s, int start_after) {
    for (int off = 1; off <= CRTS_MAX_UNITS; off++) {
        int i = (start_after + off) % CRTS_MAX_UNITS;
        if (s->units[i].alive && s->units[i].team == 0) return i;
    }
    return 0;
}

CRTS_HD uint32_t crts_compute_legal_mask(const CRtsState* s) {
    if (s->terminal) return 1u;
    uint32_t m = 1u; /* 0 = WAIT always legal */
    int ui = s->cur_unit;
    if (ui >= CRTS_MAX_UNITS || !s->units[ui].alive || s->units[ui].team != 0) return m;
    const CRtsUnit* u = &s->units[ui];
    int x = u->x, y = u->y;

    if (u->type >= CRTS_U_WORKER) {
        for (int d = 0; d < 4; d++) {
            int nx = x + crts_dx(d), ny = y + crts_dy(d);
            if (nx >= 0 && nx < CRTS_G && ny >= 0 && ny < CRTS_G &&
                crts_unit_at(s, nx, ny) < 0 && s->res[ny * CRTS_G + nx] == 0) {
                m |= (1u << (1 + d));
                m |= (1u << (12 + d)); /* Attack-move */
            }
        }
        if (crts_find_enemy_in_range(s, ui) >= 0) m |= (1u << 6);
    }
    if (u->type == CRTS_U_WORKER) {
        /* Harvest adjacent crystal OR return to adjacent Base */
        for (int d = 0; d < 4; d++) {
            int nx = x + crts_dx(d), ny = y + crts_dy(d);
            if (nx < 0 || nx >= CRTS_G || ny < 0 || ny >= CRTS_G) continue;
            if (!u->carry && s->res[ny * CRTS_G + nx] > 0) m |= (1u << 5);
            int adj = crts_unit_at(s, nx, ny);
            if (u->carry && adj >= 0 && s->units[adj].team == 0 && s->units[adj].type == CRTS_U_BASE) m |= (1u << 5);
        }
        int bx, by;
        if (s->crystals[0] >= crts_unit_cost(CRTS_U_BARRACKS) && crts_find_free_adj(s, x, y, &bx, &by)) {
            m |= (1u << 7);
        }
    } else if (u->type == CRTS_U_BASE) {
        int bx, by;
        if (s->crystals[0] >= crts_unit_cost(CRTS_U_WORKER) && crts_find_free_adj(s, x, y, &bx, &by)) {
            m |= (1u << 8);
        }
    } else if (u->type == CRTS_U_BARRACKS) {
        int bx, by;
        if (crts_find_free_adj(s, x, y, &bx, &by)) {
            if (s->crystals[0] >= crts_unit_cost(CRTS_U_LIGHT))  m |= (1u << 9);
            if (s->crystals[0] >= crts_unit_cost(CRTS_U_HEAVY))  m |= (1u << 10);
            if (s->crystals[0] >= crts_unit_cost(CRTS_U_RANGED)) m |= (1u << 11);
        }
    }
    return m;
}

CRTS_HD void crts_reset(CRtsState* s, int requested_scen, uint32_t seed) {
    uint32_t rng = seed ? seed : 0x57527501u;
    memset(s, 0, sizeof(CRtsState));
    s->rng = rng;

    int sid = requested_scen;
    if (sid == CRTS_SCEN_ALL || sid < 0 || sid >= CRTS_NUM_SCENS) {
        sid = (int)(crts_xorshift32(&s->rng) % (uint32_t)CRTS_NUM_SCENS);
    }
    s->scen_id = (uint8_t)sid;
    s->fog_enabled = (sid == CRTS_SCEN_FOG_SKIRMISH) ? 1 : 0;
    s->max_ticks = (sid == CRTS_SCEN_LUX_HARVEST) ? 240 : CRTS_MAX_TICKS;
    s->crystals[0] = 5;
    s->crystals[1] = 5;

    /* Corner crystal deposits (symmetric!) */
    s->res[0 * CRTS_G + 0] = 20; s->res[0 * CRTS_G + 1] = 20;
    s->res[7 * CRTS_G + 7] = 20; s->res[7 * CRTS_G + 6] = 20;
    if (sid == CRTS_SCEN_LUX_HARVEST) {
        /* Rich contested central crystal clusters! */
        s->res[3 * CRTS_G + 3] = 25; s->res[3 * CRTS_G + 4] = 25;
        s->res[4 * CRTS_G + 3] = 25; s->res[4 * CRTS_G + 4] = 25;
    }

    /* Spawn Bases + initial Workers */
    crts_spawn_unit(s, 0, CRTS_U_BASE,   1, 1);
    crts_spawn_unit(s, 0, CRTS_U_WORKER, 1, 2);
    crts_spawn_unit(s, 1, CRTS_U_BASE,   6, 6);
    crts_spawn_unit(s, 1, CRTS_U_WORKER, 6, 5);

    if (sid == CRTS_SCEN_COMBAT_RUSH) {
        crts_spawn_unit(s, 0, CRTS_U_BARRACKS, 2, 1);
        crts_spawn_unit(s, 0, CRTS_U_LIGHT,    2, 3);
        crts_spawn_unit(s, 0, CRTS_U_HEAVY,    3, 2);
        crts_spawn_unit(s, 0, CRTS_U_RANGED,   1, 3);

        crts_spawn_unit(s, 1, CRTS_U_BARRACKS, 5, 6);
        crts_spawn_unit(s, 1, CRTS_U_LIGHT,    5, 4);
        crts_spawn_unit(s, 1, CRTS_U_HEAVY,    4, 5);
        crts_spawn_unit(s, 1, CRTS_U_RANGED,   6, 4);
    } else if (sid == CRTS_SCEN_LUX_HARVEST) {
        crts_spawn_unit(s, 0, CRTS_U_WORKER, 2, 1);
        crts_spawn_unit(s, 1, CRTS_U_WORKER, 5, 6);
    }

    s->cur_unit = (uint8_t)crts_find_next_unit(s, CRTS_MAX_UNITS - 1);
    crts_update_fog(s);
    s->legal_mask = crts_compute_legal_mask(s);
}

/* Execute one action for unit `ui` (team 0 or 1); returns Team-0 reward millipoints */
#ifdef __CUDACC__
__host__ __device__ __noinline__ static
#else
static inline
#endif
int32_t crts_exec_unit(CRtsState* s, int ui, int act) {
    CRtsUnit* u = &s->units[ui];
    if (!u->alive) return 0;
    int team = u->team;
    int32_t r_milli = 0;

    if (act >= 1 && act <= 4 && u->type >= CRTS_U_WORKER) {
        int d = act - 1;
        int nx = (int)u->x + crts_dx(d), ny = (int)u->y + crts_dy(d);
        if (nx >= 0 && nx < CRTS_G && ny >= 0 && ny < CRTS_G &&
            crts_unit_at(s, nx, ny) < 0 && s->res[ny * CRTS_G + nx] == 0) {
            u->x = (uint8_t)nx; u->y = (uint8_t)ny;
        }
    } else if (act == 5 && u->type == CRTS_U_WORKER) {
        for (int d = 0; d < 4; d++) {
            int nx = (int)u->x + crts_dx(d), ny = (int)u->y + crts_dy(d);
            if (nx < 0 || nx >= CRTS_G || ny < 0 || ny >= CRTS_G) continue;
            if (!u->carry && s->res[ny * CRTS_G + nx] > 0) {
                s->res[ny * CRTS_G + nx]--;
                u->carry = 1;
                if (team == 0) r_milli += 80;
                break;
            }
            int adj = crts_unit_at(s, nx, ny);
            if (u->carry && adj >= 0 && s->units[adj].team == team && s->units[adj].type == CRTS_U_BASE) {
                u->carry = 0;
                s->crystals[team]++;
                if (team == 0) { s->harvested_total++; r_milli += 200; }
                break;
            }
        }
    } else if (act == 6 || (act >= 12 && act <= 15)) {
        int tgt = crts_find_enemy_in_range(s, ui);
        if (tgt >= 0) {
            int dmg = crts_unit_dmg(u->type);
            if (s->units[tgt].hp <= dmg) {
                uint8_t killed_type = s->units[tgt].type;
                s->units[tgt].hp = 0;
                s->units[tgt].alive = 0;
                int val = (killed_type == CRTS_U_BASE) ? 2000 : ((killed_type == CRTS_U_BARRACKS) ? 800 : 400);
                if (team == 0) { s->units_killed++; r_milli += val; }
                else r_milli -= val;
            } else {
                s->units[tgt].hp = (uint8_t)(s->units[tgt].hp - dmg);
                r_milli += (team == 0) ? (dmg * 35) : -(dmg * 35);
            }
        } else if (act >= 12 && act <= 15 && u->type >= CRTS_U_WORKER) {
            int d = act - 12;
            int nx = (int)u->x + crts_dx(d), ny = (int)u->y + crts_dy(d);
            if (nx >= 0 && nx < CRTS_G && ny >= 0 && ny < CRTS_G &&
                crts_unit_at(s, nx, ny) < 0 && s->res[ny * CRTS_G + nx] == 0) {
                u->x = (uint8_t)nx; u->y = (uint8_t)ny;
            }
        }
    } else if (act == 7 && u->type == CRTS_U_WORKER) {
        int bx, by;
        if (s->crystals[team] >= crts_unit_cost(CRTS_U_BARRACKS) && crts_find_free_adj(s, u->x, u->y, &bx, &by)) {
            if (crts_spawn_unit(s, team, CRTS_U_BARRACKS, bx, by) >= 0) {
                s->crystals[team] -= crts_unit_cost(CRTS_U_BARRACKS);
                if (team == 0) r_milli += 450;
            }
        }
    } else if (act == 8 && u->type == CRTS_U_BASE) {
        int bx, by;
        if (s->crystals[team] >= crts_unit_cost(CRTS_U_WORKER) && crts_find_free_adj(s, u->x, u->y, &bx, &by)) {
            if (crts_spawn_unit(s, team, CRTS_U_WORKER, bx, by) >= 0) {
                s->crystals[team] -= crts_unit_cost(CRTS_U_WORKER);
                if (team == 0) r_milli += 120;
            }
        }
    } else if (act >= 9 && act <= 11 && u->type == CRTS_U_BARRACKS) {
        uint8_t utype = (act == 9) ? CRTS_U_LIGHT : ((act == 10) ? CRTS_U_HEAVY : CRTS_U_RANGED);
        int bx, by;
        if (s->crystals[team] >= crts_unit_cost(utype) && crts_find_free_adj(s, u->x, u->y, &bx, &by)) {
            if (crts_spawn_unit(s, team, utype, bx, by) >= 0) {
                s->crystals[team] -= crts_unit_cost(utype);
                if (team == 0) r_milli += 250;
            }
        }
    }
    return r_milli;
}

/* Scripted Enemy RTS AI (Team 1) */
#ifdef __CUDACC__
__host__ __device__ __noinline__ static
#else
static inline
#endif
int32_t crts_step_enemy_ai(CRtsState* s) {
    int32_t r_milli = 0;
    int n_workers = 0, n_barracks = 0;
    int base_x = 6, base_y = 6;
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        if (!s->units[i].alive || s->units[i].team != 1) continue;
        if (s->units[i].type == CRTS_U_WORKER) n_workers++;
        else if (s->units[i].type == CRTS_U_BARRACKS) n_barracks++;
        else if (s->units[i].type == CRTS_U_BASE) { base_x = s->units[i].x; base_y = s->units[i].y; }
    }

    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        if (!s->units[i].alive || s->units[i].team != 1) continue;
        CRtsUnit* u = &s->units[i];
        int act = 0;
        if (u->type == CRTS_U_BASE) {
            if (n_workers < 3 && s->crystals[1] >= 1) { act = 8; n_workers++; }
        } else if (u->type == CRTS_U_BARRACKS) {
            if (s->crystals[1] >= 3) act = 10;      /* Heavy */
            else if (s->crystals[1] >= 2) act = ((s->tick & 1u) ? 9 : 11); /* Light / Ranged */
        } else if (u->type == CRTS_U_WORKER) {
            if (n_barracks == 0 && s->crystals[1] >= 5 && s->scen_id != CRTS_SCEN_LUX_HARVEST) {
                act = 7; n_barracks++;
            } else {
                /* Harvest or return */
                int tx = -1, ty = -1, best_d = 999;
                if (u->carry) { tx = base_x; ty = base_y; best_d = ((int)u->x > tx ? u->x - tx : tx - u->x) + ((int)u->y > ty ? u->y - ty : ty - u->y); }
                else {
                    for (int cy = 0; cy < CRTS_G; cy++)
                        for (int cx = 0; cx < CRTS_G; cx++)
                            if (s->res[cy * CRTS_G + cx] > 0) {
                                int d = (cx > u->x ? cx - u->x : u->x - cx) + (cy > u->y ? cy - u->y : u->y - cy);
                                if (d < best_d) { best_d = d; tx = cx; ty = cy; }
                            }
                }
                if (best_d == 1) act = 5;
                else if (tx >= 0) {
                    int dx = tx - (int)u->x, dy = ty - (int)u->y;
                    if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) act = (dx > 0) ? 3 : 4;
                    else act = (dy > 0) ? 2 : 1;
                }
            }
        } else {
            /* Combat unit: attack nearest enemy or march toward Team-0 unit */
            if (crts_find_enemy_in_range(s, i) >= 0) act = 6;
            else {
                int tx = 1, ty = 1, best_d = 999;
                for (int j = 0; j < CRTS_MAX_UNITS; j++) {
                    if (!s->units[j].alive || s->units[j].team != 0) continue;
                    int d = ((int)s->units[j].x > u->x ? s->units[j].x - u->x : u->x - s->units[j].x) +
                            ((int)s->units[j].y > u->y ? s->units[j].y - u->y : u->y - s->units[j].y);
                    if (d < best_d) { best_d = d; tx = s->units[j].x; ty = s->units[j].y; }
                }
                int dx = tx - (int)u->x, dy = ty - (int)u->y;
                if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) act = (dx > 0) ? 14 : 15;
                else act = (dy > 0) ? 13 : 12;
            }
        }
        r_milli += crts_exec_unit(s, i, act);
    }
    return r_milli;
}

CRTS_HD float crts_step(CRtsState* s, int action) {
    if (s->terminal) return 0.0f;
    uint32_t mask = s->legal_mask;
    if (action < 0 || action >= CRTS_NUM_ACTIONS || !(mask & (1u << action))) {
        action = mask ? crts_ctz32(mask) : 0;
    }

    int32_t r_milli = -2; /* Tiny -0.002 step cost */
    int prev_unit = s->cur_unit;
    r_milli += crts_exec_unit(s, prev_unit, action);

    /* Advance to next Team-0 unit; when we wrap around, step Enemy AI & advance world tick! */
    int next_u = crts_find_next_unit(s, prev_unit);
    if (next_u <= prev_unit) {
        r_milli += crts_step_enemy_ai(s);
        s->tick++;
    }
    s->cur_unit = (uint8_t)next_u;

    /* Count alive units per team */
    int a0 = 0, a1 = 0;
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        if (!s->units[i].alive) continue;
        if (s->units[i].team == 0) a0++; else a1++;
    }
    if (a1 == 0) {
        s->terminal = 1; s->won = 1; r_milli += 5000;
    } else if (a0 == 0) {
        s->terminal = 1; s->won = 0; r_milli -= 5000;
    } else if (s->tick >= s->max_ticks) {
        s->terminal = 1;
        int sc0 = (int)s->crystals[0] * 3 + a0 * 4;
        int sc1 = (int)s->crystals[1] * 3 + a1 * 4;
        s->won = (sc0 > sc1) ? 1 : 0;
        r_milli += s->won ? 2000 : -1000;
    }

    crts_update_fog(s);
    s->ep_return_milli += r_milli;
    s->legal_mask = crts_compute_legal_mask(s);
    return (float)r_milli * 0.001f;
}

CRTS_HD void crts_write_obs_f32(const CRtsState* s, float* out) {
    for (int i = 0; i < CRTS_OBS_SIZE; i++) out[i] = 0.0f;

    /* [0..63] Fog-masked crystal map */
    for (int i = 0; i < CRTS_CELLS; i++) {
        int vis = (int)((s->vis_mask >> i) & 1ULL);
        out[i] = vis ? ((float)s->res[i] * 0.05f) : -0.25f;
    }
    /* [64..127] Fog-masked unit map (+type/6 for ally, -type/6 for enemy) */
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        const CRtsUnit* u = &s->units[i];
        if (!u->alive) continue;
        int cell = (int)u->y * CRTS_G + (int)u->x;
        if (u->team == 1 && !((s->vis_mask >> cell) & 1ULL)) continue;
        float v = (float)u->type / 6.0f;
        out[64 + cell] = (u->team == 0) ? v : -v;
    }
    /* [128..191] Unit HP map (normalized) */
    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        const CRtsUnit* u = &s->units[i];
        if (!u->alive) continue;
        int cell = (int)u->y * CRTS_G + (int)u->x;
        if (u->team == 1 && !((s->vis_mask >> cell) & 1ULL)) continue;
        out[128 + cell] = (float)u->hp / 12.0f;
    }
    /* [192..207] Current active unit + economy + scenario features (16) */
    if (s->cur_unit < CRTS_MAX_UNITS && s->units[s->cur_unit].alive) {
        const CRtsUnit* u = &s->units[s->cur_unit];
        out[192] = (float)u->x / 7.0f;
        out[193] = (float)u->y / 7.0f;
        out[194] = (float)u->hp / 12.0f;
        out[195] = (float)u->carry;
        out[196 + (u->type % 6)] = 1.0f;
    }
    out[202] = (float)s->crystals[0] / 25.0f;
    out[203] = (float)s->tick / (float)CRTS_MAX_TICKS;
    out[204 + (s->scen_id & 3)] = 1.0f;

    /* [208..223] Legal Action Mask (16 floats) */
    for (int a = 0; a < CRTS_NUM_ACTIONS; a++) {
        out[208 + a] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

#ifdef CRTS_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void crts_write_obs_bf16(const CRtsState* s, __nv_bfloat16* out) {
    float tmp[CRTS_OBS_SIZE];
    crts_write_obs_f32(s, tmp);
    for (int i = 0; i < CRTS_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CRTS_ENV_H */
