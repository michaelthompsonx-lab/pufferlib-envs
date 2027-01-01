#ifndef CB_RULES_H
#define CB_RULES_H

#include "cb_types.h"

/* ============================================================================
 * Pure 64-Bit Bitboard Rule Parser & Simultaneous Push-Chain Movement Engine
 *
 * Parses ALL horizontal & vertical `NOUN IS PROP` and `NOUN1 IS NOUN2` rules
 * across the entire 8x8 board in pure 64-bit bitwise operations (zero cell loops!).
 * ============================================================================ */

CB_HD void cb_parse_rules(CBabaState* s) {
    uint64_t is_bb = s->bb[CB_TXT_IS];
    uint64_t h_is  = is_bb & CB_NOT_COL0 & CB_NOT_COL7; /* x in 1..6 */
    uint64_t v_is  = is_bb & CB_MID_ROWS;               /* y in 1..6 */
    uint64_t h_lhs_mask = h_is >> 1;
    uint64_t v_lhs_mask = v_is >> 8;

    for (int n = 0; n < CB_NUM_NOUNS; n++) s->prop[n] = 0;
    int rules = 0;

    /* 1. Detect NOUN IS PROP rules */
    for (int n = 0; n < CB_NUM_NOUNS; n++) {
        uint64_t lhs = s->bb[CB_TXT_BABA + n];
        uint64_t h_match = lhs & h_lhs_mask;
        uint64_t v_match = lhs & v_lhs_mask;
        if (!(h_match | v_match)) continue;
        uint64_t h_rhs_mask = h_match << 2;
        uint64_t v_rhs_mask = v_match << 16;
        for (int p = 0; p < CB_NUM_PROPS; p++) {
            uint64_t rhs = s->bb[CB_TXT_YOU + p];
            if ((h_rhs_mask & rhs) | (v_rhs_mask & rhs)) {
                s->prop[n] |= (uint8_t)(1u << p);
                rules++;
            }
        }
    }

    /* 2. Detect & apply NOUN1 IS NOUN2 object transformations (simultaneous!) */
    uint64_t add_bb[CB_NUM_NOUNS] = {0, 0, 0, 0, 0, 0};
    uint8_t transformed[CB_NUM_NOUNS] = {0, 0, 0, 0, 0, 0};
    for (int n1 = 0; n1 < CB_NUM_NOUNS; n1++) {
        uint64_t lhs = s->bb[CB_TXT_BABA + n1];
        uint64_t h_match = lhs & h_lhs_mask;
        uint64_t v_match = lhs & v_lhs_mask;
        if (!(h_match | v_match)) continue;
        uint64_t h_rhs_mask = h_match << 2;
        uint64_t v_rhs_mask = v_match << 16;
        /* Check self-lock (NOUN IS NOUN prevents transforming into something else) */
        if ((h_rhs_mask & lhs) | (v_rhs_mask & lhs)) {
            rules++;
            continue;
        }
        for (int n2 = 0; n2 < CB_NUM_NOUNS; n2++) {
            if (n2 == n1) continue;
            uint64_t rhs = s->bb[CB_TXT_BABA + n2];
            if ((h_rhs_mask & rhs) | (v_rhs_mask & rhs)) {
                add_bb[n2] |= s->bb[n1];
                transformed[n1] = 1;
                rules++;
            }
        }
    }
    for (int n = 0; n < CB_NUM_NOUNS; n++) {
        if (transformed[n]) s->bb[n] = 0;
    }
    for (int n = 0; n < CB_NUM_NOUNS; n++) {
        s->bb[n] |= add_bb[n];
    }

    s->n_rules = (uint8_t)rules;
}

/* Aggregate bitboards by property */
CB_HD uint64_t cb_prop_bb(const CBabaState* s, uint8_t prop_bit) {
    uint64_t m = 0;
    for (int n = 0; n < CB_NUM_NOUNS; n++) {
        if (s->prop[n] & prop_bit) m |= s->bb[n];
    }
    return m;
}

/* All text blocks (layers 6..18) are ALWAYS pushable in Baba Is You! */
CB_HD uint64_t cb_all_text_bb(const CBabaState* s) {
    uint64_t m = 0;
    for (int l = CB_TXT_BABA; l < CB_NUM_LAYERS; l++) m |= s->bb[l];
    return m;
}

/* Attempt to push chain starting at (x, y) in direction (dx, dy).
 * Moves all pushable layers along the chain by (+dx, +dy) if the chain ends at a non-STOP cell.
 * Returns 1 if movable/pushed, 0 if blocked by border or STOP. */
CB_HD int cb_try_push_chain(
    CBabaState* s, int x, int y, int dx, int dy,
    uint64_t stop_bb, uint64_t push_bb)
{
    int cx = x, cy = y;
    int len = 0;
    while (len < 8) {
        if (cx < 0 || cx >= 8 || cy < 0 || cy >= 8) return 0; /* Board edge blocks */
        uint64_t bit = cb_bit(cx, cy);
        if (push_bb & bit) {
            /* Pushable cell (takes precedence over STOP if also STOP, matching Baba Is You) */
            cx += dx; cy += dy;
            len++;
            continue;
        }
        if (stop_bb & bit) return 0; /* Blocked by STOP */
        break; /* Open cell found at (cx, cy)! */
    }
    if (len >= 8) return 0;

    /* Shift all pushable layers along the chain backwards from tail -> head */
    for (int step = len; step >= 1; step--) {
        int sx = x + (step - 1) * dx;
        int sy = y + (step - 1) * dy;
        int tx = x + step * dx;
        int ty = y + step * dy;
        uint64_t sbit = cb_bit(sx, sy);
        uint64_t tbit = cb_bit(tx, ty);
        /* Move pushable physical nouns */
        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            if ((s->prop[n] & CB_PROP_PUSH) && (s->bb[n] & sbit)) {
                s->bb[n] = (s->bb[n] & ~sbit) | tbit;
            }
        }
        /* Move text blocks (always PUSH) */
        for (int l = CB_TXT_BABA; l < CB_NUM_LAYERS; l++) {
            if (s->bb[l] & sbit) {
                s->bb[l] = (s->bb[l] & ~sbit) | tbit;
            }
        }
    }
    return 1;
}

/* Minimum Manhattan distance between any set bit in mask A and any set bit in mask B */
CB_HD int cb_min_dist(uint64_t a, uint64_t b) {
    if (!a || !b) return 14;
    int best = 14;
    uint64_t ta = a;
    while (ta) {
        int ia = cb_ctz64(ta);
        int ax = ia & 7, ay = ia >> 3;
        uint64_t tb = b;
        while (tb) {
            int ib = cb_ctz64(tb);
            int d = ((ax > (ib & 7)) ? (ax - (ib & 7)) : ((ib & 7) - ax))
                  + ((ay > (ib >> 3)) ? (ay - (ib >> 3)) : ((ib >> 3) - ay));
            if (d < best) best = d;
            tb &= (tb - 1u);
        }
        ta &= (ta - 1u);
    }
    return best;
}

#endif /* CB_RULES_H */
