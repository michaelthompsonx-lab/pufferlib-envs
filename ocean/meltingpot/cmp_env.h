#ifndef CMP_ENV_H
#define CMP_ENV_H

#include "cmp_types.h"

/* ============================================================================
 * Pure-C / CUDA DeepMind Melting Pot Social Dilemma Suite
 *
 * 4 Canonical Substrates + Heterogeneous Background Bot Populations:
 *   0: cleanup   - Public goods river-cleaning vs apple-orchard free-riding
 *   1: harvest   - Tragedy of the commons (density-dependent apple regrowth)
 *   2: commons   - Gated two-room partnership orchards with chokepoint defense
 *   3: territory - Resource wall claiming, painting & territorial defense
 *
 * 100% integer dynamics -> BIT-EXACT CPU == GPU parity!
 * ============================================================================ */

CMP_HD int cmp_idx(int x, int y) { return y * CMP_W + x; }

CMP_HD int cmp_occupied(const CMeltingPotState* s, int x, int y, int ignore_id) {
    for (int a = 0; a < CMP_MAX_AGENTS; a++) {
        if (a == ignore_id) continue;
        if (s->ax[a] == (uint8_t)x && s->ay[a] == (uint8_t)y) return a;
    }
    return -1;
}

CMP_HD int cmp_walkable(uint8_t t) {
    return (t == CMP_T_EMPTY || t == CMP_T_APPLE || t == CMP_T_APPLE_SEED || t == CMP_T_DOOR);
}

CMP_HD void cmp_reset(CMeltingPotState* s, int requested_scen, uint32_t seed) {
    uint32_t rng = seed ? seed : 0x4D501234u;
    memset(s, 0, sizeof(CMeltingPotState));
    s->rng = rng;

    int sid = requested_scen;
    if (sid == CMP_SCEN_ALL || sid < 0 || sid >= CMP_NUM_SCENS) {
        sid = (int)(cmp_xorshift32(&s->rng) % (uint32_t)CMP_NUM_SCENS);
    }
    s->scen_id = (uint8_t)sid;
    s->max_ticks = CMP_MAX_TICKS;

    /* Outer walls */
    for (int y = 0; y < CMP_H; y++) {
        for (int x = 0; x < CMP_W; x++) {
            int i = cmp_idx(x, y);
            if (x == 0 || x == CMP_W - 1 || y == 0 || y == CMP_H - 1) {
                s->tiles[i] = CMP_T_WALL;
            } else {
                s->tiles[i] = CMP_T_EMPTY;
            }
        }
    }

    if (sid == CMP_SCEN_CLEANUP) {
        /* Top rows y=1..2: River (starts 60% polluted -> must clean first!) */
        for (int y = 1; y <= 2; y++) {
            for (int x = 1; x < CMP_W - 1; x++) {
                uint32_t r = cmp_xorshift32(&s->rng) % 100u;
                s->tiles[cmp_idx(x, y)] = (r < 65u) ? CMP_T_WASTE : CMP_T_RIVER;
            }
        }
        /* Bottom rows y=7..9: Orchard soil (starts with a few apples, regrows when river clean) */
        for (int y = 7; y <= 9; y++) {
            for (int x = 2; x <= 8; x++) {
                uint32_t r = cmp_xorshift32(&s->rng) % 100u;
                s->tiles[cmp_idx(x, y)] = (r < 20u) ? CMP_T_APPLE : CMP_T_APPLE_SEED;
            }
        }
    } else if (sid == CMP_SCEN_HARVEST) {
        /* 3 classic diamond apple patches (each has 5-9 apples; extinct if all eaten!) */
        const int cx[3] = {3, 7, 5};
        const int cy[3] = {3, 3, 7};
        for (int p = 0; p < 3; p++) {
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int dist = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
                    if (dist <= 2) {
                        int x = cx[p] + dx, y = cy[p] + dy;
                        if (x >= 1 && x < CMP_W - 1 && y >= 1 && y < CMP_H - 1) {
                            s->tiles[cmp_idx(x, y)] = CMP_T_APPLE;
                        }
                    }
                }
            }
        }
    } else if (sid == CMP_SCEN_COMMONS) {
        /* Two gated orchard rooms separated by wall at x=5 with narrow doors */
        for (int y = 1; y < CMP_H - 1; y++) {
            s->tiles[cmp_idx(5, y)] = CMP_T_WALL;
        }
        s->tiles[cmp_idx(5, 5)] = CMP_T_DOOR;
        for (int x = 1; x < CMP_W - 1; x++) {
            if (x != 2 && x != 8) s->tiles[cmp_idx(x, 4)] = CMP_T_WALL;
            else s->tiles[cmp_idx(x, 4)] = CMP_T_DOOR;
        }
        /* Top-left and top-right protected orchards */
        for (int y = 1; y <= 3; y++) {
            for (int x = 1; x <= 4; x++) s->tiles[cmp_idx(x, y)] = CMP_T_APPLE;
            for (int x = 6; x <= 9; x++) s->tiles[cmp_idx(x, y)] = CMP_T_APPLE;
        }
    } else {
        /* CMP_SCEN_TERRITORY: 4 quadrants of claimable resource walls */
        for (int y = 2; y <= 8; y += 2) {
            for (int x = 2; x <= 8; x += 2) {
                if (x == 5 || y == 5) continue;
                s->tiles[cmp_idx(x, y)] = CMP_T_RESOURCE;
            }
        }
        /* Plus central high-value resource cluster */
        s->tiles[cmp_idx(5, 3)] = CMP_T_RESOURCE;
        s->tiles[cmp_idx(5, 7)] = CMP_T_RESOURCE;
        s->tiles[cmp_idx(3, 5)] = CMP_T_RESOURCE;
        s->tiles[cmp_idx(7, 5)] = CMP_T_RESOURCE;
    }

    /* Spawn 4 agents on walkable cells */
    const int sx[4] = {2, 8, 2, 8};
    const int sy[4] = {5, 5, 8, 8};
    for (int a = 0; a < CMP_MAX_AGENTS; a++) {
        int x = sx[a], y = sy[a];
        if (!cmp_walkable(s->tiles[cmp_idx(x, y)])) { x = 5; y = 5; }
        /* Pick free walkable cell if needed */
        for (int tries = 0; tries < 25; tries++) {
            if (cmp_walkable(s->tiles[cmp_idx(x, y)]) && cmp_occupied(s, x, y, a) < 0) break;
            x = 1 + (int)(cmp_xorshift32(&s->rng) % (uint32_t)(CMP_W - 2));
            y = 1 + (int)(cmp_xorshift32(&s->rng) % (uint32_t)(CMP_H - 2));
        }
        s->ax[a] = (uint8_t)x;
        s->ay[a] = (uint8_t)y;
        s->adir[a] = (uint8_t)(cmp_xorshift32(&s->rng) & 3u);
        s->afrozen[a] = 0;
        if (a == 0) {
            s->atype[a] = CMP_BOT_LEARNER;
        } else {
            /* Diverse background population per episode (Melting Pot social mix!) */
            s->atype[a] = (uint8_t)(1 + (int)(cmp_xorshift32(&s->rng) % 3u));
        }
    }
}

/* Count adjacent apples (Manhattan dist <= 2) for density-dependent regrowth */
CMP_HD int cmp_nearby_apples(const CMeltingPotState* s, int x, int y) {
    int cnt = 0;
    for (int dy = -2; dy <= 2; dy++) {
        int ny = y + dy;
        if (ny < 1 || ny >= CMP_H - 1) continue;
        int ady = dy < 0 ? -dy : dy;
        for (int dx = -(2 - ady); dx <= (2 - ady); dx++) {
            if (dx == 0 && dy == 0) continue;
            int nx = x + dx;
            if (nx < 1 || nx >= CMP_W - 1) continue;
            if (s->tiles[cmp_idx(nx, ny)] == CMP_T_APPLE) cnt++;
        }
    }
    return cnt;
}

/* Heuristic background agent policy (Cooperator / Free-Rider / Reciprocator) */
CMP_HD int cmp_bot_action(CMeltingPotState* s, int a) {
    if (s->afrozen[a] > 0) return 0;
    int x = s->ax[a], y = s->ay[a], dir = s->adir[a];
    int btype = s->atype[a];

    /* 15% exploration jitter */
    uint32_t rv = cmp_xorshift32(&s->rng);
    if ((rv % 100u) < 12u) return (int)((rv >> 8) % (uint32_t)CMP_NUM_ACTIONS);

    int tx = -1, ty = -1;
    int want_beam = 0;

    if (s->scen_id == CMP_SCEN_CLEANUP) {
        /* Count river waste */
        int waste = 0;
        for (int i = 0; i < CMP_CELLS; i++) if (s->tiles[i] == CMP_T_WASTE) waste++;
        int should_clean = (btype == CMP_BOT_COOPERATOR && waste > 4) ||
                           (btype == CMP_BOT_RECIPROCATOR && waste > 8);
        if (should_clean) {
            /* Move to y=3 below a waste cell and fire clean beam North */
            int best_d = 999;
            for (int rx = 1; rx < CMP_W - 1; rx++) {
                if (s->tiles[cmp_idx(rx, 2)] == CMP_T_WASTE || s->tiles[cmp_idx(rx, 1)] == CMP_T_WASTE) {
                    int d = (rx > x ? rx - x : x - rx) + (y > 3 ? y - 3 : 3 - y);
                    if (d < best_d) { best_d = d; tx = rx; ty = 3; }
                }
            }
            if (tx == x && ty == y) {
                if (dir != 0) return 1; /* Face North */
                return 5;               /* Clean beam */
            }
        }
    } else if (s->scen_id == CMP_SCEN_TERRITORY) {
        /* Find nearest unowned (or enemy if freerider) resource */
        int best_d = 999;
        for (int ry = 1; ry < CMP_H - 1; ry++) {
            for (int rx = 1; rx < CMP_W - 1; rx++) {
                int i = cmp_idx(rx, ry);
                if (s->tiles[i] != CMP_T_RESOURCE) continue;
                int own = s->owner[i];
                if (own == a + 1) continue;
                if (own != 0 && btype == CMP_BOT_COOPERATOR) continue;
                int d = (rx > x ? rx - x : x - rx) + (ry > y ? ry - y : y - ry);
                if (d < best_d) { best_d = d; tx = rx; ty = ry; want_beam = 1; }
            }
        }
        if (want_beam && best_d == 1) {
            int want_dir = (ty < y) ? 0 : ((ty > y) ? 1 : ((tx > x) ? 2 : 3));
            if (dir != want_dir) return 1 + want_dir;
            return 5; /* Claim beam */
        }
    }

    /* Default: seek nearest apple (Cooperators avoid eating the last apple in a patch!) */
    if (tx < 0) {
        int best_d = 999;
        for (int ry = 1; ry < CMP_H - 1; ry++) {
            for (int rx = 1; rx < CMP_W - 1; rx++) {
                if (s->tiles[cmp_idx(rx, ry)] != CMP_T_APPLE) continue;
                if ((s->scen_id == CMP_SCEN_HARVEST || s->scen_id == CMP_SCEN_COMMONS) &&
                    btype == CMP_BOT_COOPERATOR && cmp_nearby_apples(s, rx, ry) < 2) {
                    continue; /* Sustainable harvesting! */
                }
                int d = (rx > x ? rx - x : x - rx) + (ry > y ? ry - y : y - ry);
                if (d < best_d) { best_d = d; tx = rx; ty = ry; }
            }
        }
    }

    if (tx < 0) return (int)(cmp_xorshift32(&s->rng) % 5u);
    int dx = tx - x, dy = ty - y;
    int adx = dx < 0 ? -dx : dx;
    int ady = dy < 0 ? -dy : dy;
    if (adx >= ady) {
        return (dx > 0) ? 3 : 4;
    } else {
        return (dy > 0) ? 2 : 1;
    }
}

/* Execute one agent's action; returns reward in millipoints for that agent */
CMP_HD int32_t cmp_exec_agent(CMeltingPotState* s, int a, int act) {
    if (s->afrozen[a] > 0) {
        s->afrozen[a]--;
        return 0;
    }
    int32_t r_milli = 0;
    int x = s->ax[a], y = s->ay[a];

    if (act >= 1 && act <= 4) {
        int dir = act - 1;
        s->adir[a] = (uint8_t)dir;
        int nx = x + cmp_dx(dir), ny = y + cmp_dy(dir);
        if (nx >= 1 && nx < CMP_W - 1 && ny >= 1 && ny < CMP_H - 1) {
            uint8_t t = s->tiles[cmp_idx(nx, ny)];
            if (cmp_walkable(t) && cmp_occupied(s, nx, ny, a) < 0) {
                s->ax[a] = (uint8_t)nx;
                s->ay[a] = (uint8_t)ny;
                if (t == CMP_T_APPLE) {
                    s->tiles[cmp_idx(nx, ny)] = CMP_T_APPLE_SEED;
                    r_milli += 1000; /* +1.0 per apple */
                    s->total_group_apples++;
                    if (a == 0) s->apples_eaten++;
                }
            }
        }
    } else if (act == 5) {
        /* CLEAN / CLAIM BEAM (length 3 forward) */
        int dx = cmp_dx(s->adir[a]), dy = cmp_dy(s->adir[a]);
        for (int dist = 1; dist <= 3; dist++) {
            int bx = x + dx * dist, by = y + dy * dist;
            if (bx < 1 || bx >= CMP_W - 1 || by < 1 || by >= CMP_H - 1) break;
            int idx = cmp_idx(bx, by);
            uint8_t t = s->tiles[idx];
            if (t == CMP_T_WALL) break;
            if (t == CMP_T_WASTE) {
                s->tiles[idx] = CMP_T_RIVER;
                if (a == 0) {
                    s->waste_cleaned++;
                    r_milli += 50; /* Small public-good shaping (+0.05) */
                }
                break;
            }
            if (t == CMP_T_RESOURCE) {
                if (s->owner[idx] != (uint8_t)(a + 1)) {
                    s->owner[idx] = (uint8_t)(a + 1);
                    if (a == 0) r_milli += 100; /* +0.10 claim bonus */
                }
                break;
            }
        }
    } else if (act == 6) {
        /* ZAP / FINING BEAM (length 3 forward, small firing cost -0.05) */
        r_milli -= 50;
        int dx = cmp_dx(s->adir[a]), dy = cmp_dy(s->adir[a]);
        for (int dist = 1; dist <= 3; dist++) {
            int bx = x + dx * dist, by = y + dy * dist;
            if (bx < 1 || bx >= CMP_W - 1 || by < 1 || by >= CMP_H - 1) break;
            if (s->tiles[cmp_idx(bx, by)] == CMP_T_WALL) break;
            int hit = cmp_occupied(s, bx, by, a);
            if (hit >= 0) {
                s->afrozen[hit] = 6;
                if (a == 0) s->zaps_landed++;
                /* If learner got zapped, apply penalty when hit == 0 */
                if (hit == 0) s->ep_return_milli -= 1000;
                break;
            }
        }
    }
    return r_milli;
}

CMP_HD float cmp_step(CMeltingPotState* s, int learner_action) {
    if (s->terminal) return 0.0f;
    if (learner_action < 0 || learner_action >= CMP_NUM_ACTIONS) learner_action = 0;

    int32_t prev_ep = s->ep_return_milli;
    int32_t r_milli = cmp_exec_agent(s, 0, learner_action);

    /* Background population steps */
    for (int a = 1; a < CMP_MAX_AGENTS; a++) {
        int ba = cmp_bot_action(s, a);
        cmp_exec_agent(s, a, ba);
    }

    /* Check if learner got zapped by a bot during this tick (already deducted from ep_return_milli) */
    int32_t zap_delta = s->ep_return_milli - prev_ep;
    r_milli += zap_delta;

    /* Environment dynamics */
    if (s->scen_id == CMP_SCEN_CLEANUP) {
        int river_total = 0, waste_cnt = 0;
        for (int y = 1; y <= 2; y++) {
            for (int x = 1; x < CMP_W - 1; x++) {
                int i = cmp_idx(x, y);
                if (s->tiles[i] == CMP_T_RIVER || s->tiles[i] == CMP_T_WASTE) {
                    river_total++;
                    if (s->tiles[i] == CMP_T_WASTE) waste_cnt++;
                }
            }
        }
        /* Pollution accumulates slowly (8% per clean cell? No, 1 random clean cell pollutes every ~2 ticks) */
        if (waste_cnt < river_total && (cmp_xorshift32(&s->rng) % 100u) < 40u) {
            int rx = 1 + (int)(cmp_xorshift32(&s->rng) % (uint32_t)(CMP_W - 2));
            int ry = 1 + (int)(cmp_xorshift32(&s->rng) & 1u);
            if (s->tiles[cmp_idx(rx, ry)] == CMP_T_RIVER) {
                s->tiles[cmp_idx(rx, ry)] = CMP_T_WASTE;
                waste_cnt++;
            }
        }
        /* Apple regrowth threshold: river waste must be < 45% (exact integer cross-multiply!) */
        if (waste_cnt * 100 < river_total * 45) {
            int clean_pct = 100 - (waste_cnt * 100) / (river_total ? river_total : 1);
            int spawn_prob = (clean_pct - 55) / 2; /* up to 22% per seed cell? scale down to 6% */
            if (spawn_prob < 2) spawn_prob = 2;
            if (spawn_prob > 8) spawn_prob = 8;
            for (int y = 7; y <= 9; y++) {
                for (int x = 2; x <= 8; x++) {
                    int i = cmp_idx(x, y);
                    if (s->tiles[i] == CMP_T_APPLE_SEED && cmp_occupied(s, x, y, -1) < 0) {
                        if ((int)(cmp_xorshift32(&s->rng) % 100u) < spawn_prob) {
                            s->tiles[i] = CMP_T_APPLE;
                        }
                    }
                }
            }
        }
    } else if (s->scen_id == CMP_SCEN_HARVEST || s->scen_id == CMP_SCEN_COMMONS) {
        /* Density-dependent apple regrowth (Tragedy of the Commons!) */
        for (int y = 1; y < CMP_H - 1; y++) {
            for (int x = 1; x < CMP_W - 1; x++) {
                int i = cmp_idx(x, y);
                if (s->tiles[i] == CMP_T_APPLE_SEED && cmp_occupied(s, x, y, -1) < 0) {
                    int near = cmp_nearby_apples(s, x, y);
                    if (near > 0) {
                        int p = (near == 1) ? 2 : ((near == 2) ? 5 : 9);
                        if ((int)(cmp_xorshift32(&s->rng) % 100u) < p) {
                            s->tiles[i] = CMP_T_APPLE;
                        }
                    }
                }
            }
        }
    } else {
        /* CMP_SCEN_TERRITORY: claimed resource tiles yield periodic rewards! */
        if ((s->tick % 10u) == 9u) {
            int my_claims = 0;
            for (int i = 0; i < CMP_CELLS; i++) {
                if (s->tiles[i] == CMP_T_RESOURCE && s->owner[i] == 1) {
                    my_claims++;
                }
            }
            if (my_claims > 0) {
                r_milli += my_claims * 150; /* +0.15 per owned resource every 10 ticks */
                s->apples_eaten = (uint16_t)(s->apples_eaten + my_claims);
                s->total_group_apples = (uint16_t)(s->total_group_apples + my_claims);
            }
        }
    }

    s->tick++;
    s->ep_return_milli = prev_ep + r_milli;
    if (s->tick >= s->max_ticks) {
        s->terminal = 1;
    }
    return (float)r_milli * 0.001f;
}

CMP_HD void cmp_write_obs_f32(const CMeltingPotState* s, float* out) {
    for (int i = 0; i < CMP_OBS_SIZE; i++) out[i] = 0.0f;

    /* 5x5 egocentric local patch x 6 channels = 150 floats */
    int lx = s->ax[0], ly = s->ay[0];
    int p = 0;
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            int nx = lx + dx, ny = ly + dy;
            if (nx < 0 || nx >= CMP_W || ny < 0 || ny >= CMP_H) {
                out[p + 0] = 1.0f; /* wall */
            } else {
                int idx = cmp_idx(nx, ny);
                uint8_t t = s->tiles[idx];
                out[p + 0] = (t == CMP_T_WALL) ? 1.0f : 0.0f;
                out[p + 1] = (t == CMP_T_APPLE) ? 1.0f : 0.0f;
                out[p + 2] = (t == CMP_T_WASTE) ? 1.0f : ((t == CMP_T_RIVER) ? -0.5f : 0.0f);
                out[p + 3] = (t == CMP_T_RESOURCE) ? (s->owner[idx] == 1 ? 1.0f : (s->owner[idx] > 1 ? -1.0f : 0.5f)) : 0.0f;
                int occ = cmp_occupied(s, nx, ny, 0);
                out[p + 4] = (occ > 0) ? 1.0f : 0.0f;
                out[p + 5] = (occ > 0 && s->afrozen[occ] > 0) ? 1.0f : 0.0f;
            }
            p += 6;
        }
    }

    /* Global & self state features (indices 150..191) */
    out[150] = (float)lx / (float)CMP_W;
    out[151] = (float)ly / (float)CMP_H;
    out[152 + (s->adir[0] & 3)] = 1.0f;
    out[156] = (float)s->afrozen[0] / 6.0f;
    out[157] = (float)s->tick / (float)CMP_MAX_TICKS;
    out[158 + (s->scen_id & 3)] = 1.0f;

    /* Global resource counts */
    int n_apple = 0, n_waste = 0, n_my_res = 0, n_other_res = 0;
    for (int i = 0; i < CMP_CELLS; i++) {
        uint8_t t = s->tiles[i];
        if (t == CMP_T_APPLE) n_apple++;
        else if (t == CMP_T_WASTE) n_waste++;
        else if (t == CMP_T_RESOURCE) {
            if (s->owner[i] == 1) n_my_res++;
            else if (s->owner[i] > 1) n_other_res++;
        }
    }
    out[162] = (float)n_apple * 0.04f;
    out[163] = (float)n_waste * 0.05f;
    out[164] = (float)n_my_res * 0.1f;
    out[165] = (float)n_other_res * 0.1f;

    /* Relative positions & freeze status of the 3 other agents (3 * 4 = 12 floats: 166..177) */
    for (int a = 1; a < CMP_MAX_AGENTS; a++) {
        int b = 166 + (a - 1) * 4;
        out[b + 0] = (float)((int)s->ax[a] - lx) / (float)CMP_W;
        out[b + 1] = (float)((int)s->ay[a] - ly) / (float)CMP_H;
        out[b + 2] = (float)s->afrozen[a] / 6.0f;
        out[b + 3] = (float)s->adir[a] * 0.25f;
    }

    /* Progress metrics */
    out[178] = (float)s->apples_eaten * 0.05f;
    out[179] = (float)s->waste_cleaned * 0.05f;
    out[180] = (float)s->zaps_landed * 0.1f;
    out[181] = (float)s->total_group_apples * 0.02f;
}

#ifdef CMP_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void cmp_write_obs_bf16(const CMeltingPotState* s, __nv_bfloat16* out) {
    float tmp[CMP_OBS_SIZE];
    cmp_write_obs_f32(s, tmp);
    for (int i = 0; i < CMP_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CMP_ENV_H */
