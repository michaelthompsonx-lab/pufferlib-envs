#ifndef CMG_ENV_H
#define CMG_ENV_H

#include "cmg_types.h"
#include "cmg_gen.h"

static inline CMG_HD float cmg_success_reward(const CMgState *s) {
    return 1.0f - 0.9f * ((float)s->step_count / (float)s->max_steps);
}

/* Map 7x7 egocentric view cell (lx in 0..6, ly in 0..6) to world (wx, wy).
 * Agent sits at local (3, 6) facing local UP (decreasing ly).
 * Exact match to Farama MiniGrid gen_obs_grid() rotation!
 */
static inline CMG_HD void cmg_view_to_world(const CMgState *s, int lx, int ly, int *wx, int *wy) {
    int fwd = 6 - ly; /* 0..6 steps ahead of agent */
    int rgt = lx - 3; /* -3..+3 steps right of agent */
    int ax = (int)s->agent_x;
    int ay = (int)s->agent_y;
    switch (s->agent_dir) {
        case 0: *wx = ax + fwd; *wy = ay + rgt; break; /* Facing Right (+x), right-hand is +y */
        case 1: *wx = ax - rgt; *wy = ay + fwd; break; /* Facing Down  (+y), right-hand is -x */
        case 2: *wx = ax - fwd; *wy = ay - rgt; break; /* Facing Left  (-x), right-hand is -y */
        default:*wx = ax + rgt; *wy = ay - fwd; break; /* Facing Up    (-y), right-hand is +x */
    }
}

/* Single-register 64-bit visibility mask (exact Farama MiniGrid Grid.process_vis!) */
static inline CMG_HD uint64_t cmg_compute_vis_mask(const CMgState *s, uint16_t view_cells[49]) {
    int W = (int)s->width, H = (int)s->height;
    uint16_t wall = cmg_make_cell(CMG_WALL, CMG_GREY, 0);

    for (int ly = 0; ly < 7; ly++) {
        for (int lx = 0; lx < 7; lx++) {
            int wx, wy;
            cmg_view_to_world(s, lx, ly, &wx, &wy);
            uint16_t c = (wx >= 0 && wx < W && wy >= 0 && wy < H) ? cmg_get(s, wx, wy) : wall;
            view_cells[ly * 7 + lx] = c;
        }
    }

    uint64_t vis = UINT64_C(1) << (6 * 7 + 3); /* agent position (3, 6) */
    for (int j = 6; j >= 0; j--) {
        /* Left half: i = 0..3 */
        for (int i = 0; i <= 3; i++) {
            int idx = j * 7 + i;
            if (!((vis >> idx) & 1u)) continue;
            if (!cmg_see_behind(view_cells[idx])) continue;
            if (j > 0) vis |= UINT64_C(1) << ((j - 1) * 7 + i);
            if (i > 0) {
                vis |= UINT64_C(1) << (j * 7 + (i - 1));
                if (j > 0) vis |= UINT64_C(1) << ((j - 1) * 7 + (i - 1));
            }
        }
        /* Right half: i = 6..3 */
        for (int i = 6; i >= 3; i--) {
            int idx = j * 7 + i;
            if (!((vis >> idx) & 1u)) continue;
            if (!cmg_see_behind(view_cells[idx])) continue;
            if (j > 0) vis |= UINT64_C(1) << ((j - 1) * 7 + i);
            if (i < 6) {
                vis |= UINT64_C(1) << (j * 7 + (i + 1));
                if (j > 0) vis |= UINT64_C(1) << ((j - 1) * 7 + (i + 1));
            }
        }
    }
    return vis;
}

static inline CMG_HD void cmg_write_obs_f32(const CMgState *s, float *out) {
    uint16_t view[49];
    uint64_t vis = cmg_compute_vis_mask(s, view);

    const float inv_t = 1.0f / 10.0f;
    const float inv_c = 1.0f / 5.0f;
    const float inv_s = 1.0f / 2.0f;

    for (int idx = 0; idx < 49; idx++) {
        if (idx == 45) {
            /* Agent cell (3, 6): encodes carried object (exact MiniGrid convention) */
            if (s->carrying != 0) {
                out[idx * 3 + 0] = (float)cmg_cell_type(s->carrying) * inv_t;
                out[idx * 3 + 1] = (float)cmg_cell_color(s->carrying) * inv_c;
                out[idx * 3 + 2] = 0.0f;
            } else {
                out[idx * 3 + 0] = (float)CMG_EMPTY * inv_t;
                out[idx * 3 + 1] = 0.0f;
                out[idx * 3 + 2] = 0.0f;
            }
        } else if ((vis >> idx) & 1u) {
            uint16_t c = view[idx];
            out[idx * 3 + 0] = (float)cmg_cell_type(c) * inv_t;
            out[idx * 3 + 1] = (float)cmg_cell_color(c) * inv_c;
            out[idx * 3 + 2] = (float)cmg_cell_state(c) * inv_s;
        } else {
            out[idx * 3 + 0] = 0.0f;
            out[idx * 3 + 1] = 0.0f;
            out[idx * 3 + 2] = 0.0f;
        }
    }

    /* Direction one-hot (147..150) */
    out[147] = (s->agent_dir == 0) ? 1.0f : 0.0f;
    out[148] = (s->agent_dir == 1) ? 1.0f : 0.0f;
    out[149] = (s->agent_dir == 2) ? 1.0f : 0.0f;
    out[150] = (s->agent_dir == 3) ? 1.0f : 0.0f;

    /* Structured BabyAI / MiniGrid mission + carry + step progress (151..159) */
    out[151] = (float)s->mission_verb * 0.2f;
    out[152] = (float)s->target1_type * inv_t;
    out[153] = (float)s->target1_color * inv_c;
    out[154] = (float)s->target2_type * inv_t;
    out[155] = (float)s->target2_color * inv_c;
    out[156] = s->carrying ? ((float)cmg_cell_type(s->carrying) * inv_t) : 0.0f;
    out[157] = s->carrying ? ((float)cmg_cell_color(s->carrying) * inv_c) : 0.0f;
    out[158] = (s->max_steps > 0) ? ((float)s->step_count / (float)s->max_steps) : 0.0f;
    out[159] = (float)s->task_id * (1.0f / (float)CMG_NUM_TASKS);
}

/* Check if (x, y) is 4-neighbor adjacent to an object matching (type, color) */
static inline CMG_HD int cmg_adjacent_to(const CMgState *s, int x, int y, uint8_t type, uint8_t color) {
    const int dx[4] = {1, 0, -1, 0};
    const int dy[4] = {0, 1, 0, -1};
    for (int d = 0; d < 4; d++) {
        int nx = x + dx[d], ny = y + dy[d];
        if (nx >= 0 && nx < s->width && ny >= 0 && ny < s->height) {
            uint16_t c = cmg_get(s, nx, ny);
            if (cmg_cell_type(c) == type && cmg_cell_color(c) == color) return 1;
        }
    }
    return 0;
}

static inline CMG_HD float cmg_step(CMgState *s, int action) {
    if (s->terminal) {
        s->last_reward = 0.0f;
        return 0.0f;
    }

    s->step_count++;
    float reward = 0.0f;
    int term = 0;
    int succ = 0;

    /* 1. Move dynamic obstacles (MiniGrid-Dynamic-Obstacles): random adjacent empty cell */
    if (s->num_dyn_obs > 0) {
        uint16_t emp  = cmg_make_cell(CMG_EMPTY, 0, 0);
        uint16_t ball = cmg_make_cell(CMG_BALL, CMG_BLUE, 0);
        for (int i = 0; i < (int)s->num_dyn_obs; i++) {
            int ox = (int)s->dyn_x[i];
            int oy = (int)s->dyn_y[i];
            int nx = ox + cmg_rng_int(s, -1, 2);
            int ny = oy + cmg_rng_int(s, -1, 2);
            if (nx > 0 && nx < s->width - 1 && ny > 0 && ny < s->height - 1 &&
                !(nx == s->agent_x && ny == s->agent_y) &&
                cmg_cell_type(cmg_get(s, nx, ny)) == CMG_EMPTY) {
                cmg_set(s, ox, oy, emp);
                cmg_set(s, nx, ny, ball);
                s->dyn_x[i] = (uint8_t)nx;
                s->dyn_y[i] = (uint8_t)ny;
            }
        }
    }

    int fx = (int)s->agent_x + cmg_dir_dx((int)s->agent_dir);
    int fy = (int)s->agent_y + cmg_dir_dy((int)s->agent_dir);
    int in_bounds = (fx >= 0 && fx < s->width && fy >= 0 && fy < s->height);
    uint16_t fwd_cell = in_bounds ? cmg_get(s, fx, fy) : cmg_make_cell(CMG_WALL, CMG_GREY, 0);
    uint8_t  fwd_type = cmg_cell_type(fwd_cell);

    switch (action) {
        case CMG_ACT_LEFT:
            s->agent_dir = (uint8_t)((s->agent_dir + 3u) & 3u);
            break;

        case CMG_ACT_RIGHT:
            s->agent_dir = (uint8_t)((s->agent_dir + 1u) & 3u);
            break;

        case CMG_ACT_FORWARD:
            if (in_bounds && cmg_can_overlap(fwd_cell)) {
                s->agent_x = (uint8_t)fx;
                s->agent_y = (uint8_t)fy;
                if (fwd_type == CMG_GOAL && s->mission_verb == CMG_VERB_GOAL) {
                    reward = cmg_success_reward(s);
                    term = 1; succ = 1;
                } else if (fwd_type == CMG_LAVA) {
                    reward = 0.0f;
                    term = 1;
                }
            } else if (s->num_dyn_obs > 0 && fwd_type == CMG_BALL) {
                /* Collision with moving obstacle in Dynamic-Obstacles */
                reward = -1.0f;
                term = 1;
            }
            break;

        case CMG_ACT_PICKUP:
            if (in_bounds && cmg_can_pickup(fwd_cell) && s->carrying == 0) {
                s->carrying = fwd_cell;
                cmg_set(s, fx, fy, cmg_make_cell(CMG_EMPTY, 0, 0));
            }
            break;

        case CMG_ACT_DROP:
            if (in_bounds && fwd_type == CMG_EMPTY && s->carrying != 0) {
                cmg_set(s, fx, fy, s->carrying);
                s->carrying = 0;
                if (s->mission_verb == CMG_VERB_PUTNEXT) {
                    uint16_t placed = cmg_get(s, fx, fy);
                    if (cmg_cell_type(placed) == s->target1_type &&
                        cmg_cell_color(placed) == s->target1_color &&
                        cmg_adjacent_to(s, fx, fy, s->target2_type, s->target2_color)) {
                        reward = cmg_success_reward(s);
                        term = 1; succ = 1;
                    }
                }
            }
            break;

        case CMG_ACT_TOGGLE:
            if (in_bounds) {
                if (fwd_type == CMG_DOOR) {
                    uint8_t st = cmg_cell_state(fwd_cell);
                    uint8_t col = cmg_cell_color(fwd_cell);
                    if (st == CMG_DOOR_LOCKED) {
                        if (s->carrying != 0 &&
                            cmg_cell_type(s->carrying) == CMG_KEY &&
                            cmg_cell_color(s->carrying) == col) {
                            cmg_set(s, fx, fy, cmg_make_cell(CMG_DOOR, col, CMG_DOOR_OPEN));
                            if (s->mission_verb == CMG_VERB_OPEN && col == s->target1_color) {
                                reward = cmg_success_reward(s);
                                term = 1; succ = 1;
                            }
                        }
                    } else if (st == CMG_DOOR_CLOSED) {
                        cmg_set(s, fx, fy, cmg_make_cell(CMG_DOOR, col, CMG_DOOR_OPEN));
                        if (s->mission_verb == CMG_VERB_OPEN && col == s->target1_color) {
                            reward = cmg_success_reward(s);
                            term = 1; succ = 1;
                        }
                    } else {
                        cmg_set(s, fx, fy, cmg_make_cell(CMG_DOOR, col, CMG_DOOR_CLOSED));
                    }
                } else if (fwd_type == CMG_BOX) {
                    uint8_t it = cmg_box_inner_type(fwd_cell);
                    uint8_t ic = cmg_box_inner_color(fwd_cell);
                    cmg_set(s, fx, fy, it ? cmg_make_cell(it, ic, 0) : cmg_make_cell(CMG_EMPTY, 0, 0));
                }
            }
            break;

        default: /* CMG_ACT_DONE */
            break;
    }

    /* Check non-GOAL mission completions */
    if (!term) {
        if (s->mission_verb == CMG_VERB_PICKUP) {
            if (s->carrying != 0 &&
                cmg_cell_type(s->carrying) == s->target1_type &&
                cmg_cell_color(s->carrying) == s->target1_color) {
                reward = cmg_success_reward(s);
                term = 1; succ = 1;
            }
        } else if (s->mission_verb == CMG_VERB_GOTO) {
            /* BabyAI GoTo: agent faces target directly in front cell */
            int nfx = (int)s->agent_x + cmg_dir_dx((int)s->agent_dir);
            int nfy = (int)s->agent_y + cmg_dir_dy((int)s->agent_dir);
            if (nfx >= 0 && nfx < s->width && nfy >= 0 && nfy < s->height) {
                uint16_t fc = cmg_get(s, nfx, nfy);
                if (cmg_cell_type(fc) == s->target1_type && cmg_cell_color(fc) == s->target1_color) {
                    reward = cmg_success_reward(s);
                    term = 1; succ = 1;
                }
            }
        } else if (s->mission_verb == CMG_VERB_MEMORY) {
            /* MiniGrid-Memory: stepping onto either T-junction arm ends episode */
            int jx = (int)s->target2_type;
            int ty = (int)s->target2_color;
            int mid_y = (int)s->height / 2;
            if ((int)s->agent_x == jx && ((int)s->agent_y == mid_y - 2 || (int)s->agent_y == mid_y + 2)) {
                if ((int)s->agent_y == ty) {
                    reward = cmg_success_reward(s);
                    succ = 1;
                }
                term = 1;
            }
        }
    }

    if (!term && s->step_count >= s->max_steps) {
        term = 1;
    }

    s->terminal = (uint8_t)term;
    s->success  = (uint8_t)succ;
    s->last_reward = reward;
    return reward;
}

#endif /* CMG_ENV_H */
