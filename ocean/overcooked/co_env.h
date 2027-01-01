#ifndef CO_ENV_H
#define CO_ENV_H

#include "co_types.h"

/* ============================================================================
 * Pure-C / CUDA Overcooked-AI Multi-Agent Kitchen Engine
 *
 * Exact 5 canonical NeurIPS layouts (Carroll et al. 2019):
 *   0. cramped_room          (5x4)
 *   1. asymmetric_advantages (9x5)
 *   2. coordination_ring     (5x5)
 *   3. forced_coordination   (5x5)
 *   4. counter_circuit       (8x5)
 * ============================================================================ */

CO_HD void co_load_layout(COvercookedState* s, int lid) {
    /* Official ASCII grids padded to 9x5 with '#' (WALL):
     *   'X' = Counter, 'O' = Onion, 'D' = Dish, 'P' = Pot, 'S' = Serve, ' ' = Floor, '1','2' = Chef spawns */
    static const char* GRIDS[CO_NUM_LAYOUTS][CO_H] = {
        /* 0: cramped_room */
        { "XXPXX####",
          "O1  O####",
          "X  2X####",
          "XDXSX####",
          "#########" },
        /* 1: asymmetric_advantages */
        { "XXXXXXXXX",
          "O XSXOX S",
          "X 1 P 2 X",
          "X   P   X",
          "XXXDXDXXX" },
        /* 2: coordination_ring */
        { "XXXPX####",
          "X 1 P####",
          "D2X X####",
          "O   X####",
          "XOSXX####" },
        /* 3: forced_coordination */
        { "XXXPX####",
          "O X1P####",
          "O2X X####",
          "D X X####",
          "XXXSX####" },
        /* 4: counter_circuit */
        { "XXXPPXXX#",
          "X   1  X#",
          "D XXXX S#",
          "X   2  X#",
          "XXXOOXXX#" }
    };

    for (int i = 0; i < CO_CELLS; i++) { s->tiles[i] = CO_T_WALL; s->items[i] = CO_I_NONE; }
    s->n_pots = 0;
    for (int y = 0; y < CO_H; y++) {
        for (int x = 0; x < CO_W; x++) {
            char c = GRIDS[lid][y][x];
            int idx = y * CO_W + x;
            uint8_t t = CO_T_WALL;
            if (c == ' ') t = CO_T_EMPTY;
            else if (c == 'X') t = CO_T_COUNTER;
            else if (c == 'O') t = CO_T_ONION;
            else if (c == 'D') t = CO_T_DISH;
            else if (c == 'S') t = CO_T_SERVE;
            else if (c == 'P') {
                t = CO_T_POT;
                if (s->n_pots < CO_MAX_POTS) {
                    s->pot_x[s->n_pots] = (uint8_t)x;
                    s->pot_y[s->n_pots] = (uint8_t)y;
                    s->pot_onions[s->n_pots] = 0;
                    s->pot_timer[s->n_pots] = 0;
                    s->n_pots++;
                }
            } else if (c == '1') {
                t = CO_T_EMPTY;
                s->chef_x[0] = (uint8_t)x; s->chef_y[0] = (uint8_t)y; s->chef_dir[0] = CO_DIR_N;
            } else if (c == '2') {
                t = CO_T_EMPTY;
                s->chef_x[1] = (uint8_t)x; s->chef_y[1] = (uint8_t)y; s->chef_dir[1] = CO_DIR_N;
            }
            s->tiles[idx] = t;
        }
    }
    /* Randomly swap chef 0/1 starting roles 50% of episodes for symmetric training */
    if (co_xorshift32(&s->rng) & 1u) {
        uint8_t tx = s->chef_x[0], ty = s->chef_y[0];
        s->chef_x[0] = s->chef_x[1]; s->chef_y[0] = s->chef_y[1];
        s->chef_x[1] = tx;           s->chef_y[1] = ty;
    }
}

CO_HD void co_reset(COvercookedState* s, int requested_layout, uint32_t seed) {
    uint32_t rng = seed ? seed : 0xC00C1E55u;
    memset(s, 0, sizeof(COvercookedState));
    s->rng = rng;

    int lid = requested_layout;
    if (lid == CO_LAYOUT_ALL || lid < 0 || lid >= CO_NUM_LAYOUTS) {
        lid = (int)(co_xorshift32(&s->rng) % (uint32_t)CO_NUM_LAYOUTS);
    }
    s->layout_id = (uint8_t)lid;
    co_load_layout(s, lid);
}

CO_HD int co_find_pot(const COvercookedState* s, int x, int y) {
    for (int p = 0; p < (int)s->n_pots; p++) {
        if ((int)s->pot_x[p] == x && (int)s->pot_y[p] == y) return p;
    }
    return -1;
}

/* Execute INTERACT for chef c; returns integer reward points (scaled x100 for exactness) */
CO_HD int co_interact(COvercookedState* s, int c) {
    int fx = (int)s->chef_x[c] + co_dx(s->chef_dir[c]);
    int fy = (int)s->chef_y[c] + co_dy(s->chef_dir[c]);
    if (fx < 0 || fx >= CO_W || fy < 0 || fy >= CO_H) return 0;
    int fidx = fy * CO_W + fx;
    uint8_t tile = s->tiles[fidx];
    uint8_t held = s->chef_held[c];

    if (tile == CO_T_ONION) {
        if (held == CO_I_NONE) { s->chef_held[c] = CO_I_ONION; return 5; } /* tiny pickup shaping */
    } else if (tile == CO_T_DISH) {
        if (held == CO_I_NONE) {
            s->chef_held[c] = CO_I_DISH;
            /* Dense shaping if a pot is cooking or ready */
            for (int p = 0; p < (int)s->n_pots; p++) {
                if (s->pot_onions[p] == 3) return 30;
            }
        }
    } else if (tile == CO_T_POT) {
        int pid = co_find_pot(s, fx, fy);
        if (pid >= 0) {
            if (held == CO_I_ONION && s->pot_onions[pid] < 3) {
                s->pot_onions[pid]++;
                s->chef_held[c] = CO_I_NONE;
                return 300; /* +3.0 official Overcooked onion-in-pot shaping */
            } else if (held == CO_I_DISH && s->pot_onions[pid] == 3 && s->pot_timer[pid] >= CO_COOK_TIME) {
                s->pot_onions[pid] = 0;
                s->pot_timer[pid] = 0;
                s->chef_held[c] = CO_I_SOUP;
                return 500; /* +5.0 official Overcooked soup-pickup shaping */
            }
        }
    } else if (tile == CO_T_SERVE) {
        if (held == CO_I_SOUP) {
            s->chef_held[c] = CO_I_NONE;
            s->soups_delivered++;
            return 2000; /* +20.0 official Overcooked delivery reward! */
        }
    } else if (tile == CO_T_COUNTER) {
        if (held != CO_I_NONE && s->items[fidx] == CO_I_NONE) {
            s->items[fidx] = held;
            s->chef_held[c] = CO_I_NONE;
            return 10; /* subtle counter-handoff encouragement */
        } else if (held == CO_I_NONE && s->items[fidx] != CO_I_NONE) {
            s->chef_held[c] = s->items[fidx];
            s->items[fidx] = CO_I_NONE;
        }
    }
    return 0;
}

/* Resolve simultaneous tick for both chefs + pot cooking timers */
CO_HD float co_resolve_tick(COvercookedState* s) {
    int r_centi = 0;
    /* 1. Compute proposed moves & handle orientation + INTERACT */
    uint8_t nx[2] = { s->chef_x[0], s->chef_x[1] };
    uint8_t ny[2] = { s->chef_y[0], s->chef_y[1] };
    int wants_move[2] = { 0, 0 };

    /* Alternate interact priority each tick for exact symmetry */
    int first = (int)(s->tick & 1u);
    for (int k = 0; k < 2; k++) {
        int c = first ^ k;
        int act = s->pending_act[c];
        if (act >= CO_ACT_NORTH && act <= CO_ACT_WEST) {
            int dir = act - CO_ACT_NORTH;
            s->chef_dir[c] = (uint8_t)dir;
            int tx = (int)s->chef_x[c] + co_dx(dir);
            int ty = (int)s->chef_y[c] + co_dy(dir);
            if (tx >= 0 && tx < CO_W && ty >= 0 && ty < CO_H && s->tiles[ty * CO_W + tx] == CO_T_EMPTY) {
                nx[c] = (uint8_t)tx;
                ny[c] = (uint8_t)ty;
                wants_move[c] = 1;
            }
        } else if (act == CO_ACT_INTERACT) {
            r_centi += co_interact(s, c);
        }
    }

    /* 2. Collision-free simultaneous chef movement (prevents same-cell & swap collisions!) */
    int same_dst = (nx[0] == nx[1] && ny[0] == ny[1]);
    int swap_pos = (wants_move[0] && wants_move[1] &&
                    nx[0] == s->chef_x[1] && ny[0] == s->chef_y[1] &&
                    nx[1] == s->chef_x[0] && ny[1] == s->chef_y[0]);
    if (!same_dst && !swap_pos) {
        if (wants_move[0]) { s->chef_x[0] = nx[0]; s->chef_y[0] = ny[0]; }
        if (wants_move[1]) { s->chef_x[1] = nx[1]; s->chef_y[1] = ny[1]; }
    } else if (!swap_pos) {
        /* If only one moved into the other's stationary cell, block the mover; if both aimed at same cell, block both */
        if (!wants_move[0] && wants_move[1]) { /* blocked by stationary chef 0 */ }
        else if (wants_move[0] && !wants_move[1]) { /* blocked by stationary chef 1 */ }
    }

    /* 3. Advance pot cooking timers */
    for (int p = 0; p < (int)s->n_pots; p++) {
        if (s->pot_onions[p] == 3 && s->pot_timer[p] < CO_COOK_TIME) {
            s->pot_timer[p]++;
        }
    }

    s->tick++;
    if (s->tick >= CO_MAX_TICKS) {
        s->terminal = 1;
    }
    return (float)r_centi * 0.001f; /* 1 soup delivery = +2.0 scaled return (20 raw points) */
}

/* Decentralized CTDE step: active chef `s->cur_chef` submits action */
CO_HD float co_step(COvercookedState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CO_NUM_ACTIONS) action = CO_ACT_STAY;
    s->decision_steps++;
    s->pending_act[s->cur_chef] = (uint8_t)action;

    if (s->cur_chef == 0) {
        s->cur_chef = 1;
        return 0.0f;
    }
    s->cur_chef = 0;
    float r = co_resolve_tick(s);
    s->ep_return += r;
    return r;
}

/* Write 160-float egocentric Overcooked observation for active chef */
CO_HD void co_write_obs_f32(const COvercookedState* s, float* obs) {
    for (int i = 0; i < CO_OBS_SIZE; i++) obs[i] = 0.0f;
    int me = s->cur_chef;
    int ot = 1 - me;

    /* [0..13]: Self features */
    obs[0] = (float)s->chef_x[me] * (1.0f / 8.0f);
    obs[1] = (float)s->chef_y[me] * (1.0f / 4.0f);
    obs[2 + (s->chef_dir[me] & 3)] = 1.0f;
    obs[6 + (s->chef_held[me] & 3)] = 1.0f;
    obs[10] = (float)me;
    obs[11] = (float)s->tick * (1.0f / (float)CO_MAX_TICKS);
    obs[12] = (float)s->soups_delivered * 0.1f;
    /* Facing tile type */
    int fx = (int)s->chef_x[me] + co_dx(s->chef_dir[me]);
    int fy = (int)s->chef_y[me] + co_dy(s->chef_dir[me]);
    if (fx >= 0 && fx < CO_W && fy >= 0 && fy < CO_H) {
        obs[13] = (float)s->tiles[fy * CO_W + fx] * (1.0f / 6.0f);
    }

    /* [14..25]: Partner relative features */
    obs[14] = (float)s->chef_x[ot] * (1.0f / 8.0f);
    obs[15] = (float)s->chef_y[ot] * (1.0f / 4.0f);
    obs[16] = (float)((int)s->chef_x[ot] - (int)s->chef_x[me]) * (1.0f / 8.0f);
    obs[17] = (float)((int)s->chef_y[ot] - (int)s->chef_y[me]) * (1.0f / 4.0f);
    obs[18 + (s->chef_dir[ot] & 3)] = 1.0f;
    obs[22 + (s->chef_held[ot] & 3)] = 1.0f;

    /* [26..41]: 2 pots x 8 features */
    for (int p = 0; p < (int)s->n_pots && p < CO_MAX_POTS; p++) {
        int off = 26 + p * 8;
        obs[off + 0] = 1.0f;
        obs[off + 1] = (float)s->pot_x[p] * (1.0f / 8.0f);
        obs[off + 2] = (float)s->pot_y[p] * (1.0f / 4.0f);
        obs[off + 3] = (float)((int)s->pot_x[p] - (int)s->chef_x[me]) * (1.0f / 8.0f);
        obs[off + 4] = (float)((int)s->pot_y[p] - (int)s->chef_y[me]) * (1.0f / 4.0f);
        obs[off + 5] = (float)s->pot_onions[p] * (1.0f / 3.0f);
        obs[off + 6] = (float)s->pot_timer[p] * (1.0f / (float)CO_COOK_TIME);
        obs[off + 7] = (s->pot_onions[p] == 3 && s->pot_timer[p] >= CO_COOK_TIME) ? 1.0f : 0.0f;
    }

    /* [42..131]: 9x5 static tiles (45) + 9x5 dynamic counter items (45) = 90 */
    for (int i = 0; i < CO_CELLS; i++) {
        obs[42 + i] = (float)s->tiles[i] * (1.0f / 6.0f);
        obs[87 + i] = (float)s->items[i] * (1.0f / 3.0f);
    }

    /* [132..136]: Layout one-hot */
    if (s->layout_id < CO_NUM_LAYOUTS) obs[132 + s->layout_id] = 1.0f;
}

#if defined(__CUDACC__) && defined(CO_GPU_BUILD)
#include <cuda_bf16.h>
__device__ __forceinline__ void co_write_obs_bf16(const COvercookedState* s, __nv_bfloat16* dst) {
    float tmp[CO_OBS_SIZE];
    co_write_obs_f32(s, tmp);
    __nv_bfloat162* d2 = reinterpret_cast<__nv_bfloat162*>(dst);
    #pragma unroll 8
    for (int i = 0; i < CO_OBS_SIZE / 2; i++) {
        d2[i] = __floats2bfloat162_rn(tmp[i * 2], tmp[i * 2 + 1]);
    }
}
#endif

#endif /* CO_ENV_H */
