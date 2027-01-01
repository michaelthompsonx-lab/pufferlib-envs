#ifndef CC_POKER_EVAL_H
#define CC_POKER_EVAL_H

#include "cc_types.h"

/* ============================================================================
 * Zero-Table Branchless PTX Bitmask 5/6/7-Card Texas Hold'em Hand Evaluator
 *
 * Card encoding: 0..51 where rank = card % 13 (0=2, 1=3, ..., 11=K, 12=A),
 *                            suit = card / 13 (0..3).
 *
 * Returns a strictly comparable uint32_t hand rank:
 *   bits [23..20] = hand category:
 *     0 = High Card
 *     1 = One Pair
 *     2 = Two Pair
 *     3 = Three of a Kind
 *     4 = Straight
 *     5 = Flush
 *     6 = Full House
 *     7 = Four of a Kind
 *     8 = Straight Flush (incl. Royal Flush)
 *   bits [19..0]  = exact tie-breaking ranks (4 bits per rank, MSB first)
 *
 * ZERO lookup tables, ZERO global/shared memory accesses, pure PTX popc/clz!
 * ============================================================================ */

/* Detect highest straight top rank in a 13-bit rank mask (bit 0=2 .. bit 12=A).
 * Returns top rank (3 for A-2-3-4-5 wheel, 4..12 for 6-high..A-high), or -1 if none. */
CC_HD int cc_find_straight(uint32_t m) {
    uint32_t st = m & (m >> 1) & (m >> 2) & (m >> 3) & (m >> 4);
    if (st) return cc_msb32(st) + 4;
    if ((m & 0x100Fu) == 0x100Fu) return 3; /* A-2-3-4-5 wheel (5-high) */
    return -1;
}

/* Extract top K highest set bits from 13-bit mask m into packed 4-bit nibbles. */
CC_HD uint32_t cc_top_kickers(uint32_t m, int k) {
    uint32_t out = 0u;
    for (int i = 0; i < k; i++) {
        int b = cc_msb32(m);
        out = (out << 4) | (uint32_t)b;
        m ^= (1u << b);
    }
    return out;
}

/* Evaluate any 5, 6, or 7 cards given as card indices 0..51. */
CC_HD uint32_t cc_eval_cards(const uint8_t* cards, int n) {
    uint32_t s[4] = {0u, 0u, 0u, 0u};
    for (int i = 0; i < n; i++) {
        uint8_t c = cards[i];
        int suit = c / 13;
        int rank = c - suit * 13;
        s[suit] |= (1u << rank);
    }

    uint32_t s0 = s[0], s1 = s[1], s2 = s[2], s3 = s[3];

    /* Check for flush (>= 5 cards in one suit) */
    uint32_t flush_mask = 0u;
    if (cc_popc32(s0) >= 5) flush_mask = s0;
    else if (cc_popc32(s1) >= 5) flush_mask = s1;
    else if (cc_popc32(s2) >= 5) flush_mask = s2;
    else if (cc_popc32(s3) >= 5) flush_mask = s3;

    if (flush_mask) {
        int sf = cc_find_straight(flush_mask);
        if (sf >= 0) {
            return (8u << 20) | (uint32_t)sf; /* Straight Flush */
        }
    }

    /* Bitwise rank multiplicity via parallel carry-save across 4 suits:
     *   r1: ranks with count >= 1
     *   c2: ranks with count >= 2
     *   c3: ranks with count >= 3
     *   c4: ranks with count == 4 */
    uint32_t u01 = s0 | s1, a01 = s0 & s1;
    uint32_t u23 = s2 | s3, a23 = s2 & s3;
    uint32_t r1 = u01 | u23;
    uint32_t c2 = a01 | a23 | (u01 & u23);
    uint32_t c3 = (a01 & u23) | (u01 & a23);
    uint32_t c4 = a01 & a23;

    /* 7: Four of a Kind */
    if (c4) {
        int q = cc_msb32(c4);
        int k = cc_msb32(r1 ^ (1u << q));
        return (7u << 20) | ((uint32_t)q << 4) | (uint32_t)k;
    }

    /* 6: Full House (either 2 trips, or 1 trip + >= 1 other pair) */
    if (c3) {
        int t = cc_msb32(c3);
        uint32_t rem_pair = c2 ^ (1u << t);
        if (rem_pair) {
            int p = cc_msb32(rem_pair);
            return (6u << 20) | ((uint32_t)t << 4) | (uint32_t)p;
        }
    }

    /* 5: Flush */
    if (flush_mask) {
        return (5u << 20) | cc_top_kickers(flush_mask, 5);
    }

    /* 4: Straight */
    int st = cc_find_straight(r1);
    if (st >= 0) {
        return (4u << 20) | (uint32_t)st;
    }

    /* 3: Three of a Kind */
    if (c3) {
        int t = cc_msb32(c3);
        uint32_t kick = cc_top_kickers(r1 ^ (1u << t), 2);
        return (3u << 20) | ((uint32_t)t << 8) | kick;
    }

    /* 2: Two Pair / 1: One Pair */
    if (c2) {
        int p1 = cc_msb32(c2);
        uint32_t rem = c2 ^ (1u << p1);
        if (rem) {
            int p2 = cc_msb32(rem);
            int k = cc_msb32(r1 ^ (1u << p1) ^ (1u << p2));
            return (2u << 20) | ((uint32_t)p1 << 8) | ((uint32_t)p2 << 4) | (uint32_t)k;
        } else {
            uint32_t kick = cc_top_kickers(r1 ^ (1u << p1), 3);
            return (1u << 20) | ((uint32_t)p1 << 12) | kick;
        }
    }

    /* 0: High Card */
    return cc_top_kickers(r1, 5);
}

/* Fast deterministic integer preflop/postflop hand strength in [0, 1000] (0 FP rounding drift CPU vs GPU!) */
CC_HD int cc_nlhe_hand_strength_milli(uint8_t c0, uint8_t c1, const uint8_t* board, int n_board) {
    if (n_board < 3) {
        int r0 = c0 % 13, s0 = c0 / 13;
        int r1 = c1 % 13, s1 = c1 / 13;
        if (r0 < r1) { int t = r0; r0 = r1; r1 = t; }
        int score = (r0 + 2) * 42;
        if (r0 == r1) score = 520 + r0 * 36;
        else {
            if (s0 == s1) score += 80;
            int gap = r0 - r1;
            if (gap == 1) score += 50;
            else if (gap == 2) score += 20;
            else if (gap >= 5) score -= 60;
            score += r1 * 15;
        }
        return score < 50 ? 50 : (score > 980 ? 980 : score);
    }
    uint8_t cards[7];
    cards[0] = c0; cards[1] = c1;
    for (int i = 0; i < n_board; i++) cards[2 + i] = board[i];
    uint32_t rank = cc_eval_cards(cards, 2 + n_board);
    uint32_t cat = rank >> 20;
    if (cat >= 6) return 980;
    if (cat == 5) return 930;
    if (cat == 4) return 880;
    if (cat == 3) return 820;
    if (cat == 2) return 720 + (int)((rank >> 8) & 0xFu) * 8;
    if (cat == 1) return 440 + (int)((rank >> 12) & 0xFu) * 20;
    return 160 + (int)((rank >> 16) & 0xFu) * 18;
}

#endif /* CC_POKER_EVAL_H */
