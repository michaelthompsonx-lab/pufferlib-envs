#ifndef CMG_GEN_H
#define CMG_GEN_H

#include "cmg_types.h"

/* ---------- Grid drawing helpers (CPU + CUDA __device__) ---------- */
static inline CMG_HD void cmg_clear_grid(CMgState *s, int w, int h) {
    s->width = (uint8_t)w;
    s->height = (uint8_t)h;
    uint16_t empty = cmg_make_cell(CMG_EMPTY, 0, 0);
    int n = w * h;
    for (int i = 0; i < n; i++) s->grid[i] = empty;
    s->carrying = 0;
    s->num_dyn_obs = 0;
    s->step_count = 0;
    s->terminal = 0;
    s->success = 0;
    s->last_reward = 0.0f;
    s->mission_verb = CMG_VERB_GOAL;
    s->target1_type = CMG_GOAL;
    s->target1_color = CMG_GREEN;
    s->target2_type = 0;
    s->target2_color = 0;
}

static inline CMG_HD void cmg_wall_rect(CMgState *s, int x0, int y0, int w, int h) {
    uint16_t wall = cmg_make_cell(CMG_WALL, CMG_GREY, 0);
    for (int x = x0; x < x0 + w; x++) {
        cmg_set(s, x, y0, wall);
        cmg_set(s, x, y0 + h - 1, wall);
    }
    for (int y = y0; y < y0 + h; y++) {
        cmg_set(s, x0, y, wall);
        cmg_set(s, x0 + w - 1, y, wall);
    }
}

static inline CMG_HD void cmg_vert_wall(CMgState *s, int x, int y0, int len, uint16_t cell) {
    for (int y = y0; y < y0 + len; y++) cmg_set(s, x, y, cell);
}

static inline CMG_HD void cmg_horz_wall(CMgState *s, int x0, int y, int len, uint16_t cell) {
    for (int x = x0; x < x0 + len; x++) cmg_set(s, x, y, cell);
}

static inline CMG_HD int cmg_place_in_rect(CMgState *s, int x0, int y0, int w, int h,
                                           uint16_t cell, int *out_x, int *out_y) {
    for (int tries = 0; tries < 256; tries++) {
        int x = cmg_rng_int(s, x0, x0 + w);
        int y = cmg_rng_int(s, y0, y0 + h);
        if (x == s->agent_x && y == s->agent_y) continue;
        if (cmg_cell_type(cmg_get(s, x, y)) == CMG_EMPTY) {
            if (cell != 0) cmg_set(s, x, y, cell);
            if (out_x) *out_x = x;
            if (out_y) *out_y = y;
            return 1;
        }
    }
    /* Deterministic fallback scan */
    for (int y = y0; y < y0 + h; y++) {
        for (int x = x0; x < x0 + w; x++) {
            if (x == s->agent_x && y == s->agent_y) continue;
            if (cmg_cell_type(cmg_get(s, x, y)) == CMG_EMPTY) {
                if (cell != 0) cmg_set(s, x, y, cell);
                if (out_x) *out_x = x;
                if (out_y) *out_y = y;
                return 1;
            }
        }
    }
    return 0;
}

static inline CMG_HD void cmg_place_agent_rect(CMgState *s, int x0, int y0, int w, int h) {
    s->agent_x = 255;
    s->agent_y = 255;
    int ax = x0, ay = y0;
    cmg_place_in_rect(s, x0, y0, w, h, 0, &ax, &ay);
    s->agent_x = (uint8_t)ax;
    s->agent_y = (uint8_t)ay;
    s->agent_dir = (uint8_t)cmg_rng_int(s, 0, 4);
}

/* ---------- Individual Procedural Generators ---------- */

static inline CMG_HD void cmg_gen_empty(CMgState *s, int sz, int rand_start) {
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    cmg_set(s, sz - 2, sz - 2, cmg_make_cell(CMG_GOAL, CMG_GREEN, 0));
    if (rand_start) {
        cmg_place_agent_rect(s, 1, 1, sz - 2, sz - 2);
    } else {
        s->agent_x = 1; s->agent_y = 1; s->agent_dir = 0;
    }
    s->max_steps = (uint16_t)(4 * sz * sz);
}

static inline CMG_HD void cmg_gen_four_rooms(CMgState *s) {
    const int sz = 19;
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    cmg_vert_wall(s, 9, 1, sz - 2, cmg_make_cell(CMG_WALL, CMG_GREY, 0));
    cmg_horz_wall(s, 1, 9, sz - 2, cmg_make_cell(CMG_WALL, CMG_GREY, 0));
    /* 4 doorways connecting the 4 rooms */
    uint16_t emp = cmg_make_cell(CMG_EMPTY, 0, 0);
    cmg_set(s, 9, cmg_rng_int(s, 1, 9), emp);
    cmg_set(s, 9, cmg_rng_int(s, 10, 18), emp);
    cmg_set(s, cmg_rng_int(s, 1, 9), 9, emp);
    cmg_set(s, cmg_rng_int(s, 10, 18), 9, emp);
    cmg_place_agent_rect(s, 1, 1, sz - 2, sz - 2);
    cmg_place_in_rect(s, 1, 1, sz - 2, sz - 2, cmg_make_cell(CMG_GOAL, CMG_GREEN, 0), NULL, NULL);
    s->max_steps = 100;
}

static inline CMG_HD void cmg_gen_doorkey(CMgState *s, int sz) {
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    cmg_set(s, sz - 2, sz - 2, cmg_make_cell(CMG_GOAL, CMG_GREEN, 0));
    int split_x = cmg_rng_int(s, 2, sz - 2);
    cmg_vert_wall(s, split_x, 1, sz - 2, cmg_make_cell(CMG_WALL, CMG_GREY, 0));
    int door_y = cmg_rng_int(s, 1, sz - 1);
    cmg_set(s, split_x, door_y, cmg_make_cell(CMG_DOOR, CMG_YELLOW, CMG_DOOR_LOCKED));
    cmg_place_agent_rect(s, 1, 1, split_x - 1, sz - 2);
    cmg_place_in_rect(s, 1, 1, split_x - 1, sz - 2, cmg_make_cell(CMG_KEY, CMG_YELLOW, 0), NULL, NULL);
    s->max_steps = (uint16_t)(10 * sz * sz);
}

static inline CMG_HD void cmg_gen_unlock_family(CMgState *s, int variant) {
    /* variant 0: Unlock (open locked door); 1: UnlockPickup (pickup box); 2: BlockedUnlockPickup (ball blocks door) */
    const int w = 11, h = 6;
    cmg_clear_grid(s, w, h);
    cmg_wall_rect(s, 0, 0, w, h);
    cmg_vert_wall(s, 5, 1, h - 2, cmg_make_cell(CMG_WALL, CMG_GREY, 0));
    uint8_t dcol = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
    int dy = cmg_rng_int(s, 1, h - 1);
    cmg_set(s, 5, dy, cmg_make_cell(CMG_DOOR, dcol, CMG_DOOR_LOCKED));
    if (variant == 2) {
        /* Place blocking ball right in front of the door on left side */
        uint8_t bcol = (uint8_t)((dcol + 1) % CMG_NUM_COLORS);
        cmg_set(s, 4, dy, cmg_make_cell(CMG_BALL, bcol, 0));
    }
    cmg_place_agent_rect(s, 1, 1, 4, h - 2);
    cmg_place_in_rect(s, 1, 1, 4, h - 2, cmg_make_cell(CMG_KEY, dcol, 0), NULL, NULL);
    if (variant == 0) {
        s->mission_verb = CMG_VERB_OPEN;
        s->target1_type = CMG_DOOR;
        s->target1_color = dcol;
        s->max_steps = 288;
    } else {
        uint8_t tcol = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
        cmg_place_in_rect(s, 6, 1, 4, h - 2, cmg_make_box(tcol, CMG_EMPTY, 0), NULL, NULL);
        s->mission_verb = CMG_VERB_PICKUP;
        s->target1_type = CMG_BOX;
        s->target1_color = tcol;
        s->max_steps = (variant == 2) ? 576 : 288;
    }
}

static inline CMG_HD void cmg_gen_lava_gap(CMgState *s, int sz) {
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    s->agent_x = 1; s->agent_y = 1; s->agent_dir = 0;
    cmg_set(s, sz - 2, sz - 2, cmg_make_cell(CMG_GOAL, CMG_GREEN, 0));
    int gx = cmg_rng_int(s, 2, sz - 2);
    int gy = cmg_rng_int(s, 1, sz - 1);
    cmg_vert_wall(s, gx, 1, sz - 2, cmg_make_cell(CMG_LAVA, CMG_RED, 0));
    cmg_set(s, gx, gy, cmg_make_cell(CMG_EMPTY, 0, 0));
    s->max_steps = (uint16_t)(4 * sz * sz);
}

static inline CMG_HD void cmg_gen_crossing(CMgState *s, int sz, int num_cross, uint8_t obstacle_type) {
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    s->agent_x = 1; s->agent_y = 1; s->agent_dir = 0;
    cmg_set(s, sz - 2, sz - 2, cmg_make_cell(CMG_GOAL, CMG_GREEN, 0));

    uint16_t obs = cmg_make_cell(obstacle_type, obstacle_type == CMG_LAVA ? CMG_RED : CMG_GREY, 0);
    /* Guaranteed-solvable randomized rivers using bit 15 of s->grid as temporary path flag (0 stack bytes!) */
    int path_x = 1, path_y = 1;
    s->grid[path_y * sz + path_x] |= 0x8000u;
    while (path_x < sz - 2 || path_y < sz - 2) {
        if (path_x == sz - 2) path_y++;
        else if (path_y == sz - 2) path_x++;
        else if (cmg_rng_next(s) & 1u) path_x++;
        else path_y++;
        s->grid[path_y * sz + path_x] |= 0x8000u;
    }

    /* Place num_cross vertical/horizontal rivers while punching openings on the guaranteed path */
    uint32_t used_v = 0u, used_h = 0u;
    for (int c = 0; c < num_cross; c++) {
        int horiz = (int)(cmg_rng_next(s) & 1u);
        if (horiz) {
            int y = cmg_rng_int(s, 2, sz - 2);
            if ((used_h >> y) & 1u) y = 2 + ((y - 1) % (sz - 4));
            used_h |= (1u << y);
            for (int x = 1; x < sz - 1; x++) {
                if (!(s->grid[y * sz + x] & 0x8000u)) cmg_set(s, x, y, obs);
            }
        } else {
            int x = cmg_rng_int(s, 2, sz - 2);
            if ((used_v >> x) & 1u) x = 2 + ((x - 1) % (sz - 4));
            used_v |= (1u << x);
            for (int y = 1; y < sz - 1; y++) {
                if (!(s->grid[y * sz + x] & 0x8000u)) cmg_set(s, x, y, obs);
            }
        }
    }
    for (int i = 0; i < sz * sz; i++) s->grid[i] &= 0x7FFFu;
    s->max_steps = (uint16_t)(4 * sz * sz);
}

static inline CMG_HD void cmg_gen_dynamic_obstacles(CMgState *s, int sz, int n_obs) {
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    s->agent_x = 1; s->agent_y = 1; s->agent_dir = 0;
    cmg_set(s, sz - 2, sz - 2, cmg_make_cell(CMG_GOAL, CMG_GREEN, 0));
    if (n_obs > CMG_MAX_DYN_OBS) n_obs = CMG_MAX_DYN_OBS;
    s->num_dyn_obs = (uint8_t)n_obs;
    uint16_t ball = cmg_make_cell(CMG_BALL, CMG_BLUE, 0);
    for (int i = 0; i < n_obs; i++) {
        int ox = 2, oy = 2;
        cmg_place_in_rect(s, 1, 1, sz - 2, sz - 2, ball, &ox, &oy);
        s->dyn_x[i] = (uint8_t)ox;
        s->dyn_y[i] = (uint8_t)oy;
    }
    s->max_steps = (uint16_t)(4 * sz * sz);
}

static inline CMG_HD void cmg_gen_memory(CMgState *s, int sz) {
    /* Exact MiniGrid-MemoryS{7,11,17} T-maze */
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    int mid_y = sz / 2;
    int hall_end = sz - 3;
    /* Fill everything except starting room (x in 1..2, y in mid_y-1..mid_y+1), hallway (y=mid_y), and right T-arm (x=hall_end) */
    uint16_t wall = cmg_make_cell(CMG_WALL, CMG_GREY, 0);
    uint16_t emp = cmg_make_cell(CMG_EMPTY, 0, 0);
    for (int y = 1; y < sz - 1; y++) {
        for (int x = 1; x < sz - 1; x++) cmg_set(s, x, y, wall);
    }
    for (int y = mid_y - 1; y <= mid_y + 1; y++) {
        for (int x = 1; x <= 2; x++) cmg_set(s, x, y, emp);
    }
    for (int x = 2; x <= hall_end; x++) cmg_set(s, x, mid_y, emp);
    for (int y = mid_y - 2; y <= mid_y + 2; y++) cmg_set(s, hall_end, y, emp);
    cmg_set(s, hall_end + 1, mid_y - 2, emp);
    cmg_set(s, hall_end + 1, mid_y + 2, emp);

    uint8_t cue = (cmg_rng_next(s) & 1u) ? CMG_KEY : CMG_BALL;
    uint8_t other = (cue == CMG_KEY) ? CMG_BALL : CMG_KEY;
    cmg_set(s, 1, mid_y - 1, cmg_make_cell(cue, CMG_GREEN, 0));

    int top_is_match = (int)(cmg_rng_next(s) & 1u);
    cmg_set(s, hall_end + 1, mid_y - 2, cmg_make_cell(top_is_match ? cue : other, CMG_GREEN, 0));
    cmg_set(s, hall_end + 1, mid_y + 2, cmg_make_cell(top_is_match ? other : cue, CMG_GREEN, 0));

    s->agent_x = 1; s->agent_y = (uint8_t)mid_y; s->agent_dir = 0;
    s->mission_verb = CMG_VERB_MEMORY;
    s->target1_type = cue;
    s->target1_color = CMG_GREEN;
    s->target2_type = (uint8_t)(hall_end); /* store junction x, target y in target2_type/color */
    s->target2_color = (uint8_t)(top_is_match ? (mid_y - 2) : (mid_y + 2));
    s->max_steps = (uint16_t)(5 * sz * sz);
}

static inline CMG_HD void cmg_gen_multiroom(CMgState *s, int num_rooms, int max_room_sz) {
    /* Procedural chain of connected rooms with closed colored doors inside 25x25 grid */
    const int W = 25, H = 25;
    cmg_clear_grid(s, W, H);
    uint16_t wall = cmg_make_cell(CMG_WALL, CMG_GREY, 0);
    uint16_t emp  = cmg_make_cell(CMG_EMPTY, 0, 0);
    for (int i = 0; i < W * H; i++) s->grid[i] = wall;

    int rx[6], ry[6], rw[6], rh[6];
    int placed = 0;
    rw[0] = cmg_rng_int(s, 4, max_room_sz + 1);
    rh[0] = cmg_rng_int(s, 4, max_room_sz + 1);
    rx[0] = cmg_rng_int(s, 1, W - rw[0] - 1);
    ry[0] = cmg_rng_int(s, 1, H - rh[0] - 1);
    placed = 1;

    for (int r = 1; r < num_rooms; r++) {
        int px = rx[r - 1], py = ry[r - 1], pw = rw[r - 1], ph = rh[r - 1];
        int ok = 0;
        for (int tries = 0; tries < 40 && !ok; tries++) {
            int nw = cmg_rng_int(s, 4, max_room_sz + 1);
            int nh = cmg_rng_int(s, 4, max_room_sz + 1);
            int side = cmg_rng_int(s, 0, 4);
            int nx = px, ny = py;
            if (side == 0)      { nx = px + pw - 1; ny = cmg_rng_int(s, py - nh + 3, py + ph - 2); }
            else if (side == 1) { nx = cmg_rng_int(s, px - nw + 3, px + pw - 2); ny = py + ph - 1; }
            else if (side == 2) { nx = px - nw + 1; ny = cmg_rng_int(s, py - nh + 3, py + ph - 2); }
            else                { nx = cmg_rng_int(s, px - nw + 3, px + pw - 2); ny = py - nh + 1; }
            if (nx < 0 || ny < 0 || nx + nw > W || ny + nh > H) continue;
            /* Check non-overlap of interiors with previous rooms */
            int overlap = 0;
            for (int j = 0; j < r; j++) {
                if (nx + 1 < rx[j] + rw[j] - 1 && nx + nw - 1 > rx[j] + 1 &&
                    ny + 1 < ry[j] + rh[j] - 1 && ny + nh - 1 > ry[j] + 1) {
                    overlap = 1; break;
                }
            }
            if (!overlap) {
                rx[r] = nx; ry[r] = ny; rw[r] = nw; rh[r] = nh;
                ok = 1; placed++;
            }
        }
        if (!ok) break;
    }

    /* Carve room interiors */
    for (int r = 0; r < placed; r++) {
        for (int y = ry[r] + 1; y < ry[r] + rh[r] - 1; y++) {
            for (int x = rx[r] + 1; x < rx[r] + rw[r] - 1; x++) {
                cmg_set(s, x, y, emp);
            }
        }
    }
    /* Connect consecutive rooms with colored closed doors */
    for (int r = 1; r < placed; r++) {
        int ax0 = rx[r-1], ay0 = ry[r-1], ax1 = ax0 + rw[r-1] - 1, ay1 = ay0 + rh[r-1] - 1;
        int bx0 = rx[r],   by0 = ry[r],   bx1 = bx0 + rw[r] - 1,   by1 = by0 + rh[r] - 1;
        uint8_t col = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
        uint16_t door = cmg_make_cell(CMG_DOOR, col, CMG_DOOR_CLOSED);
        if (ax1 == bx0 || bx1 == ax0) {
            int dx = (ax1 == bx0) ? ax1 : bx1;
            int ylo = (ay0 > by0 ? ay0 : by0) + 1;
            int yhi = (ay1 < by1 ? ay1 : by1);
            int dy = cmg_rng_int(s, ylo, yhi);
            cmg_set(s, dx, dy, door);
        } else {
            int dy = (ay1 == by0) ? ay1 : by1;
            int xlo = (ax0 > bx0 ? ax0 : bx0) + 1;
            int xhi = (ax1 < bx1 ? ax1 : bx1);
            int dx = cmg_rng_int(s, xlo, xhi);
            cmg_set(s, dx, dy, door);
        }
    }

    cmg_place_agent_rect(s, rx[0] + 1, ry[0] + 1, rw[0] - 2, rh[0] - 2);
    cmg_place_in_rect(s, rx[placed-1] + 1, ry[placed-1] + 1, rw[placed-1] - 2, rh[placed-1] - 2,
                      cmg_make_cell(CMG_GOAL, CMG_GREEN, 0), NULL, NULL);
    s->max_steps = (uint16_t)(placed * 20);
}

static inline CMG_HD void cmg_gen_key_corridor(CMgState *s, int num_rows) {
    /* MiniGrid-KeyCorridorS3R{1,2,3}: central corridor + 3x3 side rooms on left & right */
    const int rs = 3; /* inner room size 3 -> stride 4 */
    const int w = 13; /* 3 cols of rooms: x=0..4, 4..8, 8..12 */
    const int h = num_rows * (rs + 1) + 1;
    cmg_clear_grid(s, w, h);
    cmg_wall_rect(s, 0, 0, w, h);
    uint16_t wall = cmg_make_cell(CMG_WALL, CMG_GREY, 0);
    cmg_vert_wall(s, 4, 1, h - 2, wall);
    cmg_vert_wall(s, 8, 1, h - 2, wall);
    for (int r = 1; r < num_rows; r++) {
        cmg_horz_wall(s, 1, r * 4, 3, wall);
        cmg_horz_wall(s, 9, r * 4, 3, wall);
    }

    uint8_t locked_row = (uint8_t)cmg_rng_int(s, 0, num_rows);
    uint8_t lock_col = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
    for (int r = 0; r < num_rows; r++) {
        int dy_l = r * 4 + cmg_rng_int(s, 1, 4);
        int dy_r = r * 4 + cmg_rng_int(s, 1, 4);
        cmg_set(s, 4, dy_l, cmg_make_cell(CMG_DOOR, (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS), CMG_DOOR_CLOSED));
        if (r == locked_row) {
            cmg_set(s, 8, dy_r, cmg_make_cell(CMG_DOOR, lock_col, CMG_DOOR_LOCKED));
        } else {
            cmg_set(s, 8, dy_r, cmg_make_cell(CMG_DOOR, (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS), CMG_DOOR_CLOSED));
        }
    }
    /* Agent starts in central corridor */
    cmg_place_agent_rect(s, 5, 1, 3, h - 2);
    /* Key in a random left room */
    int key_row = cmg_rng_int(s, 0, num_rows);
    cmg_place_in_rect(s, 1, key_row * 4 + 1, 3, 3, cmg_make_cell(CMG_KEY, lock_col, 0), NULL, NULL);
    /* Target ball in the locked right room */
    uint8_t bcol = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
    cmg_place_in_rect(s, 9, locked_row * 4 + 1, 3, 3, cmg_make_cell(CMG_BALL, bcol, 0), NULL, NULL);

    s->mission_verb = CMG_VERB_PICKUP;
    s->target1_type = CMG_BALL;
    s->target1_color = bcol;
    s->max_steps = (uint16_t)(30 * rs * rs);
}

static inline CMG_HD void cmg_gen_babyai_local(CMgState *s, int variant) {
    /* variant 0: GoToRedBall (8x8, 7 distractors);
     * variant 1: GoToObj (8x8, 1 obj);
     * variant 2: GoToLocal (8x8, 8 objs);
     * variant 3: PutNextLocal (8x8, 8 objs, pick target1 & drop next to target2) */
    const int sz = 8;
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    cmg_place_agent_rect(s, 1, 1, sz - 2, sz - 2);

    uint8_t t1_type = (variant == 0) ? CMG_BALL : (uint8_t)(CMG_KEY + cmg_rng_int(s, 0, 3));
    uint8_t t1_col  = (variant == 0) ? CMG_RED  : (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
    uint16_t c1 = (t1_type == CMG_BOX) ? cmg_make_box(t1_col, CMG_EMPTY, 0) : cmg_make_cell(t1_type, t1_col, 0);
    cmg_place_in_rect(s, 1, 1, sz - 2, sz - 2, c1, NULL, NULL);

    uint8_t t2_type = 0, t2_col = 0;
    if (variant == 3) {
        do {
            t2_type = (uint8_t)(CMG_KEY + cmg_rng_int(s, 0, 3));
            t2_col  = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
        } while (t2_type == t1_type && t2_col == t1_col);
        uint16_t c2 = (t2_type == CMG_BOX) ? cmg_make_box(t2_col, CMG_EMPTY, 0) : cmg_make_cell(t2_type, t2_col, 0);
        cmg_place_in_rect(s, 1, 1, sz - 2, sz - 2, c2, NULL, NULL);
    }

    int num_dist = (variant == 1) ? 0 : (variant == 0 ? 7 : (variant == 3 ? 6 : 7));
    for (int d = 0; d < num_dist; d++) {
        uint8_t dt, dc;
        do {
            dt = (uint8_t)(CMG_KEY + cmg_rng_int(s, 0, 3));
            dc = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
        } while ((dt == t1_type && dc == t1_col) || (variant == 3 && dt == t2_type && dc == t2_col));
        uint16_t cd = (dt == CMG_BOX) ? cmg_make_box(dc, CMG_EMPTY, 0) : cmg_make_cell(dt, dc, 0);
        cmg_place_in_rect(s, 1, 1, sz - 2, sz - 2, cd, NULL, NULL);
    }

    s->mission_verb  = (variant == 3) ? CMG_VERB_PUTNEXT : CMG_VERB_GOTO;
    s->target1_type  = t1_type;
    s->target1_color = t1_col;
    s->target2_type  = t2_type;
    s->target2_color = t2_col;
    s->max_steps = (variant == 3) ? 128 : 64;
}

static inline CMG_HD void cmg_gen_babyai_2x2(CMgState *s, int is_open_door) {
    /* 2x2 rooms (15x15) with colored closed doors + distractor objects */
    const int sz = 15;
    cmg_clear_grid(s, sz, sz);
    cmg_wall_rect(s, 0, 0, sz, sz);
    uint16_t wall = cmg_make_cell(CMG_WALL, CMG_GREY, 0);
    cmg_vert_wall(s, 7, 1, sz - 2, wall);
    cmg_horz_wall(s, 1, 7, sz - 2, wall);

    uint8_t dcols[4];
    for (int i = 0; i < 4; i++) dcols[i] = (uint8_t)((i + cmg_rng_int(s, 0, 2)) % CMG_NUM_COLORS);
    /* Ensure unique colors on the 4 doors */
    for (int i = 0; i < 4; i++) dcols[i] = (uint8_t)((cmg_rng_next(s) + i) % CMG_NUM_COLORS);
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < i; j++) {
            if (dcols[i] == dcols[j]) dcols[i] = (uint8_t)((dcols[i] + 1) % CMG_NUM_COLORS);
        }
    }
    cmg_set(s, 7, cmg_rng_int(s, 1, 7),  cmg_make_cell(CMG_DOOR, dcols[0], CMG_DOOR_CLOSED));
    cmg_set(s, 7, cmg_rng_int(s, 8, 14), cmg_make_cell(CMG_DOOR, dcols[1], CMG_DOOR_CLOSED));
    cmg_set(s, cmg_rng_int(s, 1, 7),  7, cmg_make_cell(CMG_DOOR, dcols[2], CMG_DOOR_CLOSED));
    cmg_set(s, cmg_rng_int(s, 8, 14), 7, cmg_make_cell(CMG_DOOR, dcols[3], CMG_DOOR_CLOSED));

    cmg_place_agent_rect(s, 1, 1, sz - 2, sz - 2);
    if (is_open_door) {
        int pick = cmg_rng_int(s, 0, 4);
        s->mission_verb = CMG_VERB_OPEN;
        s->target1_type = CMG_DOOR;
        s->target1_color = dcols[pick];
        s->max_steps = 192;
    } else {
        uint8_t t1 = (uint8_t)(CMG_KEY + cmg_rng_int(s, 0, 3));
        uint8_t c1 = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
        uint16_t cell = (t1 == CMG_BOX) ? cmg_make_box(c1, CMG_EMPTY, 0) : cmg_make_cell(t1, c1, 0);
        cmg_place_in_rect(s, 1, 1, sz - 2, sz - 2, cell, NULL, NULL);
        for (int d = 0; d < 6; d++) {
            uint8_t dt, dc;
            do {
                dt = (uint8_t)(CMG_KEY + cmg_rng_int(s, 0, 3));
                dc = (uint8_t)cmg_rng_int(s, 0, CMG_NUM_COLORS);
            } while (dt == t1 && dc == c1);
            uint16_t cd = (dt == CMG_BOX) ? cmg_make_box(dc, CMG_EMPTY, 0) : cmg_make_cell(dt, dc, 0);
            cmg_place_in_rect(s, 1, 1, sz - 2, sz - 2, cd, NULL, NULL);
        }
        s->mission_verb = CMG_VERB_PICKUP;
        s->target1_type = t1;
        s->target1_color = c1;
        s->max_steps = 256;
    }
}

static inline CMG_HD void cmg_reset(CMgState *s, int task_id) {
    if (task_id < 0 || task_id >= CMG_NUM_TASKS) {
        task_id = cmg_rng_int(s, 0, CMG_NUM_TASKS);
    }
    s->task_id = (uint8_t)task_id;

    switch (task_id) {
        case CMG_TASK_EMPTY_5X5:            cmg_gen_empty(s, 5, 0); break;
        case CMG_TASK_EMPTY_8X8:            cmg_gen_empty(s, 8, 0); break;
        case CMG_TASK_EMPTY_16X16:          cmg_gen_empty(s, 16, 0); break;
        case CMG_TASK_EMPTY_RANDOM_6X6:     cmg_gen_empty(s, 6, 1); break;
        case CMG_TASK_FOUR_ROOMS:           cmg_gen_four_rooms(s); break;
        case CMG_TASK_DOORKEY_5X5:          cmg_gen_doorkey(s, 5); break;
        case CMG_TASK_DOORKEY_6X6:          cmg_gen_doorkey(s, 6); break;
        case CMG_TASK_DOORKEY_8X8:          cmg_gen_doorkey(s, 8); break;
        case CMG_TASK_DOORKEY_16X16:        cmg_gen_doorkey(s, 16); break;
        case CMG_TASK_UNLOCK:               cmg_gen_unlock_family(s, 0); break;
        case CMG_TASK_UNLOCK_PICKUP:        cmg_gen_unlock_family(s, 1); break;
        case CMG_TASK_BLOCKED_UNLOCK_PICKUP:cmg_gen_unlock_family(s, 2); break;
        case CMG_TASK_LAVA_GAP_S5:          cmg_gen_lava_gap(s, 5); break;
        case CMG_TASK_LAVA_GAP_S7:          cmg_gen_lava_gap(s, 7); break;
        case CMG_TASK_LAVA_CROSSING_S9N1:   cmg_gen_crossing(s, 9, 1, CMG_LAVA); break;
        case CMG_TASK_LAVA_CROSSING_S9N2:   cmg_gen_crossing(s, 9, 2, CMG_LAVA); break;
        case CMG_TASK_LAVA_CROSSING_S9N3:   cmg_gen_crossing(s, 9, 3, CMG_LAVA); break;
        case CMG_TASK_SIMPLE_CROSSING_S9N1: cmg_gen_crossing(s, 9, 1, CMG_WALL); break;
        case CMG_TASK_SIMPLE_CROSSING_S9N2: cmg_gen_crossing(s, 9, 2, CMG_WALL); break;
        case CMG_TASK_DYNAMIC_OBSTACLES_5X5:cmg_gen_dynamic_obstacles(s, 5, 2); break;
        case CMG_TASK_DYNAMIC_OBSTACLES_8X8:cmg_gen_dynamic_obstacles(s, 8, 4); break;
        case CMG_TASK_MEMORY_S7:            cmg_gen_memory(s, 7); break;
        case CMG_TASK_MEMORY_S11:           cmg_gen_memory(s, 11); break;
        case CMG_TASK_MEMORY_S17:           cmg_gen_memory(s, 17); break;
        case CMG_TASK_MULTIROOM_N2_S4:      cmg_gen_multiroom(s, 2, 4); break;
        case CMG_TASK_MULTIROOM_N4_S5:      cmg_gen_multiroom(s, 4, 5); break;
        case CMG_TASK_MULTIROOM_N6:         cmg_gen_multiroom(s, 6, 6); break;
        case CMG_TASK_KEY_CORRIDOR_S3R1:    cmg_gen_key_corridor(s, 1); break;
        case CMG_TASK_KEY_CORRIDOR_S3R2:    cmg_gen_key_corridor(s, 2); break;
        case CMG_TASK_KEY_CORRIDOR_S3R3:    cmg_gen_key_corridor(s, 3); break;
        case CMG_TASK_BABYAI_GOTO_RED_BALL: cmg_gen_babyai_local(s, 0); break;
        case CMG_TASK_BABYAI_GOTO_OBJ:      cmg_gen_babyai_local(s, 1); break;
        case CMG_TASK_BABYAI_GOTO_LOCAL:    cmg_gen_babyai_local(s, 2); break;
        case CMG_TASK_BABYAI_PICKUP:        cmg_gen_babyai_2x2(s, 0); break;
        case CMG_TASK_BABYAI_OPEN_DOOR:     cmg_gen_babyai_2x2(s, 1); break;
        case CMG_TASK_BABYAI_PUTNEXT_LOCAL: cmg_gen_babyai_local(s, 3); break;
        default:                            cmg_gen_doorkey(s, 8); break;
    }
}

#endif /* CMG_GEN_H */
