#ifndef CB_GEN_H
#define CB_GEN_H

#include "cb_types.h"
#include "cb_rules.h"

/* ============================================================================
 * 12 Procedural & Iconic Baba Is You / Sokoban Rule-Rewriting Puzzle Generators
 * Every puzzle randomizes coordinates/orientations per seed so policies must
 * generalize logical rule manipulation rather than memorize fixed scripts!
 * ============================================================================ */

CB_HD void cb_place(CBabaState* s, int layer, int x, int y) {
    if (x >= 0 && x < 8 && y >= 0 && y < 8) {
        s->bb[layer] |= cb_bit(x, y);
    }
}

CB_HD void cb_place_rule_h(CBabaState* s, int l1, int l2, int l3, int x, int y) {
    cb_place(s, l1, x, y);
    cb_place(s, l2, x + 1, y);
    cb_place(s, l3, x + 2, y);
}

CB_HD void cb_place_rule_v(CBabaState* s, int l1, int l2, int l3, int x, int y) {
    cb_place(s, l1, x, y);
    cb_place(s, l2, x, y + 1);
    cb_place(s, l3, x, y + 2);
}

CB_HD int cb_rand_range(uint32_t* rng, int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + (int)(cb_xorshift32(rng) % (uint32_t)(hi - lo + 1));
}

/* Optional 8-way dihedral symmetry (flip X / flip Y) for non-rule-breaking puzzles?
 * Keep horizontal text readable left-to-right (so never mirror text horizontally;
 * randomize positions cleanly within valid interior coordinates!). */
CB_HD void cb_reset(CBabaState* s, int requested_task, uint32_t seed) {
    uint32_t rng = seed ? seed : 0xCAFE1234u;
    memset(s, 0, sizeof(CBabaState));
    s->rng = rng;

    int tid = requested_task;
    if (tid == CB_TASK_ALL || tid < 0 || tid >= CB_NUM_TASKS) {
        tid = (int)(cb_xorshift32(&s->rng) % (uint32_t)CB_NUM_TASKS);
    }
    s->task_id = (uint8_t)tid;
    s->max_steps = CB_MAX_STEPS;

    switch (tid) {
        case CB_TASK_MAKE_WIN: {
            /* BABA IS YOU fixed top-left; FLAG IS (gap) WIN in middle -> push WIN left 1-2 tiles! */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU, 0, 0);
            int ry = cb_rand_range(&s->rng, 2, 5);
            int rx = cb_rand_range(&s->rng, 1, 3);
            cb_place(s, CB_TXT_FLAG, rx, ry);
            cb_place(s, CB_TXT_IS,   rx + 1, ry);
            /* Displace WIN by 1 cell vertically or horizontally */
            if (cb_xorshift32(&s->rng) & 1u) {
                cb_place(s, CB_TXT_WIN, rx + 2, ry + 1);
            } else {
                cb_place(s, CB_TXT_WIN, rx + 3, ry);
            }
            int fx = cb_rand_range(&s->rng, 5, 7);
            int fy = cb_rand_range(&s->rng, 5, 7);
            cb_place(s, CB_OBJ_BABA, cb_rand_range(&s->rng, 1, 6), 1);
            cb_place(s, CB_OBJ_FLAG, fx, fy);
            break;
        }
        case CB_TASK_BREAK_STOP: {
            /* Iconic Baba Level 1: vertical wall divides board; FLAG IS WIN on right;
             * WALL IS STOP sits on left — break WALL IS STOP to walk right through the wall! */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU, 0, 0);
            cb_place_rule_h(s, CB_TXT_FLAG, CB_TXT_IS, CB_TXT_WIN, 5, 0);
            int wx = cb_rand_range(&s->rng, 4, 5);
            for (int y = 1; y < 8; y++) cb_place(s, CB_OBJ_WALL, wx, y);
            int sy = cb_rand_range(&s->rng, 2, 5);
            cb_place_rule_h(s, CB_TXT_WALL, CB_TXT_IS, CB_TXT_STOP, 1, sy);
            cb_place(s, CB_OBJ_BABA, cb_rand_range(&s->rng, 1, 3), (sy == 2) ? 4 : 2);
            cb_place(s, CB_OBJ_FLAG, 7, cb_rand_range(&s->rng, 2, 7));
            break;
        }
        case CB_TASK_PUSH_ROCK: {
            /* Corridor walled off with 1-tile doorway plugged by ROCK (ROCK IS PUSH). */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU, 0, 0);
            cb_place_rule_h(s, CB_TXT_FLAG, CB_TXT_IS, CB_TXT_WIN, 5, 0);
            cb_place_rule_h(s, CB_TXT_WALL, CB_TXT_IS, CB_TXT_STOP, 0, 7);
            cb_place_rule_h(s, CB_TXT_ROCK, CB_TXT_IS, CB_TXT_PUSH, 5, 7);
            int gap_y = cb_rand_range(&s->rng, 2, 5);
            for (int y = 1; y < 7; y++) {
                if (y != gap_y) cb_place(s, CB_OBJ_WALL, 4, y);
            }
            cb_place(s, CB_OBJ_ROCK, 4, gap_y);
            int bx = cb_rand_range(&s->rng, 1, 2);
            int by = cb_rand_range(&s->rng, 2, 5);
            cb_place(s, CB_OBJ_BABA, bx, by);
            int fx = cb_rand_range(&s->rng, 6, 7);
            int fy = cb_rand_range(&s->rng, 2, 5);
            cb_place(s, CB_OBJ_FLAG, fx, fy);
            break;
        }
        case CB_TASK_MAKE_BRIDGE: {
            /* WATER moat divides board (WATER IS SINK); push ROCK into WATER to open path! */
            cb_place_rule_h(s, CB_TXT_BABA,  CB_TXT_IS, CB_TXT_YOU,  0, 0);
            cb_place_rule_h(s, CB_TXT_FLAG,  CB_TXT_IS, CB_TXT_WIN,  5, 0);
            cb_place_rule_h(s, CB_TXT_WATER, CB_TXT_IS, CB_TXT_SINK, 0, 7);
            cb_place_rule_h(s, CB_TXT_ROCK,  CB_TXT_IS, CB_TXT_PUSH, 5, 7);
            int mx = cb_rand_range(&s->rng, 4, 5);
            for (int y = 1; y < 7; y++) cb_place(s, CB_OBJ_WATER, mx, y);
            int ry = cb_rand_range(&s->rng, 2, 5);
            cb_place(s, CB_OBJ_ROCK, mx - 2, ry);
            cb_place(s, CB_OBJ_BABA, 1, cb_rand_range(&s->rng, 2, 5));
            cb_place(s, CB_OBJ_FLAG, 7, cb_rand_range(&s->rng, 2, 5));
            break;
        }
        case CB_TASK_SWAP_YOU: {
            /* ROCK + FLAG are trapped inside a sealed WALL room; push ROCK IS YOU outside! */
            cb_place_rule_h(s, CB_TXT_WALL, CB_TXT_IS, CB_TXT_STOP, 0, 7);
            cb_place_rule_h(s, CB_TXT_FLAG, CB_TXT_IS, CB_TXT_WIN,  5, 7);
            /* Sealed right room: x in [5..7], y in [1..5] walled at x=4, y=0, y=6 */
            for (int y = 0; y <= 6; y++) cb_place(s, CB_OBJ_WALL, 4, y);
            for (int x = 5; x <= 7; x++) { cb_place(s, CB_OBJ_WALL, x, 0); cb_place(s, CB_OBJ_WALL, x, 6); }
            cb_place(s, CB_OBJ_ROCK, 5, cb_rand_range(&s->rng, 2, 4));
            cb_place(s, CB_OBJ_FLAG, 7, cb_rand_range(&s->rng, 2, 4));
            /* Outside: BABA IS YOU at y=2, ROCK block nearby at y=4 */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU, 1, 2);
            cb_place(s, CB_TXT_ROCK, 1, 4);
            cb_place(s, CB_OBJ_BABA, 2, 5);
            break;
        }
        case CB_TASK_TRANSFORM_WIN: {
            /* FLAG IS WIN is active, NO FLAG on board — push ROCK IS FLAG to turn rocks into flags! */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU, 0, 0);
            cb_place_rule_h(s, CB_TXT_FLAG, CB_TXT_IS, CB_TXT_WIN, 5, 0);
            int ry = cb_rand_range(&s->rng, 2, 4);
            cb_place(s, CB_TXT_ROCK, 1, ry);
            cb_place(s, CB_TXT_IS,   2, ry);
            cb_place(s, CB_TXT_FLAG, 3, ry + 1);
            int rx = cb_rand_range(&s->rng, 5, 7);
            int ry2 = cb_rand_range(&s->rng, 3, 6);
            cb_place(s, CB_OBJ_BABA, cb_rand_range(&s->rng, 1, 3), 6);
            cb_place(s, CB_OBJ_ROCK, rx, ry2);
            break;
        }
        case CB_TASK_SELF_WIN: {
            /* Meta-puzzle: FLAG is unreachable; push WIN next to BABA IS (or push BABA IS WIN)! */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU, 1, 2);
            cb_place(s, CB_TXT_IS,  2, 4);
            cb_place(s, CB_TXT_WIN, 3, 4);
            /* Second BABA noun block sitting 1 tile off from IS WIN */
            cb_place(s, CB_TXT_BABA, 1, 5);
            int bx = cb_rand_range(&s->rng, 4, 6);
            int by = cb_rand_range(&s->rng, 2, 5);
            cb_place(s, CB_OBJ_BABA, bx, by);
            break;
        }
        case CB_TASK_DEFEAT_DODGE: {
            /* WATER IS DEFEAT forms a wall with a gap OR can be dismantled! */
            cb_place_rule_h(s, CB_TXT_BABA,  CB_TXT_IS, CB_TXT_YOU,    0, 0);
            cb_place_rule_h(s, CB_TXT_FLAG,  CB_TXT_IS, CB_TXT_WIN,    5, 0);
            cb_place_rule_h(s, CB_TXT_WATER, CB_TXT_IS, CB_TXT_DEFEAT, 1, 6);
            int gap = cb_rand_range(&s->rng, 1, 5);
            for (int y = 1; y < 7; y++) {
                if (y != gap) cb_place(s, CB_OBJ_WATER, 4, y);
            }
            int bx = cb_rand_range(&s->rng, 1, 2);
            int by = cb_rand_range(&s->rng, 2, 5);
            cb_place(s, CB_OBJ_BABA, bx, by);
            cb_place(s, CB_OBJ_FLAG, 7, cb_rand_range(&s->rng, 1, 5));
            break;
        }
        case CB_TASK_SOKOBAN: {
            /* Pure 2-box Sokoban inside the bitboard engine: push BOTH ROCKs onto FLAG goals! */
            s->sokoban_mode = 1;
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU,  0, 0);
            cb_place_rule_h(s, CB_TXT_ROCK, CB_TXT_IS, CB_TXT_PUSH, 5, 0);
            cb_place_rule_h(s, CB_TXT_WALL, CB_TXT_IS, CB_TXT_STOP, 0, 7);
            /* Outer wall box on rows 1..6 */
            for (int x = 0; x < 8; x++) { cb_place(s, CB_OBJ_WALL, x, 1); cb_place(s, CB_OBJ_WALL, x, 6); }
            for (int y = 1; y <= 6; y++) { cb_place(s, CB_OBJ_WALL, 0, y); cb_place(s, CB_OBJ_WALL, 7, y); }
            int y1 = cb_rand_range(&s->rng, 2, 3);
            int y2 = cb_rand_range(&s->rng, 4, 5);
            cb_place(s, CB_OBJ_BABA, 1, y1);
            cb_place(s, CB_OBJ_ROCK, 3, y1);
            cb_place(s, CB_OBJ_ROCK, 3, y2);
            cb_place(s, CB_OBJ_FLAG, 5, y1);
            cb_place(s, CB_OBJ_FLAG, 5, y2);
            break;
        }
        case CB_TASK_DOUBLE_RULE: {
            /* WATER IS DEFEAT blocks column 4 AND FLAG IS WIN is broken -> dismantle DEFEAT + assemble WIN! */
            cb_place_rule_h(s, CB_TXT_BABA,  CB_TXT_IS, CB_TXT_YOU,    0, 0);
            cb_place_rule_h(s, CB_TXT_WATER, CB_TXT_IS, CB_TXT_DEFEAT, 1, 2);
            for (int y = 1; y < 8; y++) cb_place(s, CB_OBJ_WATER, 4, y);
            cb_place(s, CB_TXT_FLAG, 1, 5);
            cb_place(s, CB_TXT_IS,   2, 5);
            cb_place(s, CB_TXT_WIN,  3, 6);
            cb_place(s, CB_OBJ_BABA, 1, 4);
            cb_place(s, CB_OBJ_FLAG, 6, cb_rand_range(&s->rng, 2, 6));
            break;
        }
        case CB_TASK_WALL_IS_YOU: {
            /* WALL runs across the right edge touching FLAG (FLAG IS WIN).
             * Push WALL IS YOU to immediately win when WALL becomes YOU on FLAG! */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU, 1, 2);
            cb_place_rule_h(s, CB_TXT_FLAG, CB_TXT_IS, CB_TXT_WIN, 5, 0);
            cb_place(s, CB_OBJ_WALL, 7, 4);
            cb_place(s, CB_OBJ_FLAG, 7, 4); /* Wall & Flag share cell (7,4)! */
            cb_place(s, CB_TXT_WALL, 1, 4);
            cb_place(s, CB_OBJ_BABA, cb_rand_range(&s->rng, 2, 4), 5);
            break;
        }
        case CB_TASK_CORRIDOR_REWRITE:
        default: {
            /* BOX sits next to BABA; BOX and WIN are separated -> push IS between BOX and WIN! */
            cb_place_rule_h(s, CB_TXT_BABA, CB_TXT_IS, CB_TXT_YOU,  0, 0);
            cb_place_rule_h(s, CB_TXT_WALL, CB_TXT_IS, CB_TXT_STOP, 5, 0);
            int ry = cb_rand_range(&s->rng, 3, 5);
            cb_place(s, CB_TXT_BOX, 2, ry);
            cb_place(s, CB_TXT_WIN, 4, ry);
            cb_place(s, CB_TXT_IS,  3, ry - 1);
            int box_x = cb_rand_range(&s->rng, 5, 7);
            int box_y = cb_rand_range(&s->rng, 4, 7);
            cb_place(s, CB_OBJ_BABA, cb_rand_range(&s->rng, 1, 5), 1);
            cb_place(s, CB_OBJ_BOX,  box_x, box_y);
            break;
        }
    }

    cb_parse_rules(s);
    uint64_t you_bb = cb_prop_bb(s, CB_PROP_YOU);
    uint64_t win_bb = s->sokoban_mode ? s->bb[CB_OBJ_FLAG] : cb_prop_bb(s, CB_PROP_WIN);
    s->prev_dist = (uint8_t)cb_min_dist(you_bb, win_bb);
}

#endif /* CB_GEN_H */
