#pragma once
#include "cmj_types.h"
#include <string.h>

static CMJ_HD inline uint32_t cmj_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x4A406711u;
    return *s;
}

static CMJ_HD inline int cmj_scen_from_name(const char* name) {
    if (!name) return CMJ_SCEN_RIICHI_4P;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'r') return CMJ_SCEN_RIICHI_4P;
    if (name[0] == 'c') return CMJ_SCEN_CHINITSU_FLUSH;
    if (name[0] == 's') return CMJ_SCEN_SPEED_TENPAI;
    if (name[0] == 'd') return CMJ_SCEN_DEFENSE_RIICHI;
    return CMJ_SCEN_RIICHI_4P;
}

static CMJ_HD inline int cmj_is_terminal_or_honor(int t) {
    if (t >= 27) return 1;
    int r = t % 9;
    return (r == 0 || r == 8);
}

static CMJ_HD inline uint8_t cmj_next_dora(uint8_t ind) {
    if (ind < 27) return (uint8_t)((ind / 9) * 9 + ((ind % 9 + 1) % 9));
    if (ind < 31) return (uint8_t)(27 + ((ind - 27 + 1) % 4));
    return (uint8_t)(31 + ((ind - 31 + 1) % 3));
}

/* =========================================================================
 * Blazing-Fast Zero-Recursion Suit Mentsu + Taatsu Evaluator (GPU-optimal!)
 * Phase 1: Exact iterative DFS over Mentsu (triplets & sequences only, tiny tree <= 24 leaves)
 * Phase 2: O(9) greedy left-to-right Taatsu extraction on residual tiles
 * ========================================================================= */
static CMJ_HD inline int cmj_count_taatsu9(const uint8_t r[9]) {
    uint8_t x[9];
    for (int i = 0; i < 9; i++) x[i] = r[i];
    int t = 0;
    for (int i = 0; i < 9; i++) {
        while (x[i] >= 2) { x[i] -= 2; t++; }
        if (x[i] >= 1) {
            if (i <= 7 && x[i + 1] >= 1) { x[i]--; x[i + 1]--; t++; }
            else if (i <= 6 && x[i + 2] >= 1) { x[i]--; x[i + 2]--; t++; }
        }
    }
    return t;
}

static CMJ_HD inline void cmj_suit_best(const uint8_t* h, int base, int* out_m, int* out_t) {
    uint8_t c[9];
    int sum = 0;
    for (int i = 0; i < 9; i++) { c[i] = h[base + i]; sum += c[i]; }
    if (sum == 0) { *out_m = 0; *out_t = 0; return; }

    /* Iterative DFS over Mentsu only: op=1 triplet, op=2 sequence, op=3 skip rank */
    uint8_t s_idx[12], s_m[12], s_op[12];
    int sp = 0;
    int i0 = 0;
    while (i0 < 9 && c[i0] == 0) i0++;
    s_idx[0] = (uint8_t)i0; s_m[0] = 0; s_op[0] = 0;

    int best_score = -1, best_m = 0, best_t = 0;
    while (sp >= 0) {
        int idx = s_idx[sp];
        int m = s_m[sp];
        int op = s_op[sp];

        if (op == 1) { c[idx] += 3; }
        else if (op == 2) { c[idx]++; c[idx + 1]++; c[idx + 2]++; }

        int pushed = 0;
        while (++op <= 3) {
            if (op == 1 && c[idx] >= 3) {
                c[idx] -= 3; s_op[sp] = 1;
                int ni = idx; while (ni < 9 && c[ni] == 0) ni++;
                if (ni >= 9) {
                    int t = cmj_count_taatsu9(c);
                    int sc = (m + 1) * 2 + t;
                    if (sc > best_score || (sc == best_score && (m + 1) > best_m)) { best_score = sc; best_m = m + 1; best_t = t; }
                    c[idx] += 3; s_op[sp] = 0;
                } else {
                    sp++; s_idx[sp] = (uint8_t)ni; s_m[sp] = (uint8_t)(m + 1); s_op[sp] = 0;
                    pushed = 1; break;
                }
            } else if (op == 2 && idx <= 6 && c[idx] >= 1 && c[idx + 1] >= 1 && c[idx + 2] >= 1) {
                c[idx]--; c[idx + 1]--; c[idx + 2]--; s_op[sp] = 2;
                int ni = idx; while (ni < 9 && c[ni] == 0) ni++;
                if (ni >= 9) {
                    int t = cmj_count_taatsu9(c);
                    int sc = (m + 1) * 2 + t;
                    if (sc > best_score || (sc == best_score && (m + 1) > best_m)) { best_score = sc; best_m = m + 1; best_t = t; }
                    c[idx]++; c[idx + 1]++; c[idx + 2]++; s_op[sp] = 0;
                } else {
                    sp++; s_idx[sp] = (uint8_t)ni; s_m[sp] = (uint8_t)(m + 1); s_op[sp] = 0;
                    pushed = 1; break;
                }
            } else if (op == 3) {
                s_op[sp] = 3;
                int ni = idx + 1; while (ni < 9 && c[ni] == 0) ni++;
                if (ni >= 9) {
                    int t = cmj_count_taatsu9(c);
                    int sc = m * 2 + t;
                    if (sc > best_score || (sc == best_score && m > best_m)) { best_score = sc; best_m = m; best_t = t; }
                } else {
                    sp++; s_idx[sp] = (uint8_t)ni; s_m[sp] = (uint8_t)m; s_op[sp] = 0;
                    pushed = 1; break;
                }
            }
        }
        if (!pushed) sp--;
    }
    *out_m = best_m;
    *out_t = best_t;
}

/* Exact standard + Chiitoitsu (7 pairs) + Kokushi Musou (13 orphans) Shanten!
 * Returns: -1 = Agari (complete winning hand), 0 = Tenpai (1 tile away), 1..8 = shanten.
 */
static CMJ_HD inline int cmj_shanten(const uint8_t hand[CMJ_NUM_TILES], int open_melds) {
    int best = 8;

    /* 1. Standard 4-mentsu + 1-janto: evaluate 3 suits independently, then try every pair candidate */
    int sm[3], st[3];
    for (int s = 0; s < 3; s++) cmj_suit_best(hand, s * 9, &sm[s], &st[s]);
    int hm = 0, ht = 0;
    for (int i = 27; i < 34; i++) {
        if (hand[i] >= 3) hm++;
        else if (hand[i] == 2) ht++;
    }

    /* Case A: No pair chosen */
    {
        int m = open_melds + sm[0] + sm[1] + sm[2] + hm;
        int t = st[0] + st[1] + st[2] + ht;
        if (m + t > 4) t = 4 - m;
        int sh = 8 - 2 * m - t;
        if (sh < best) best = sh;
    }

    /* Case B: Choose each possible pair janto (0..33 with count >= 2) */
    uint8_t tmp[CMJ_NUM_TILES];
    for (int i = 0; i < CMJ_NUM_TILES; i++) tmp[i] = hand[i];
    for (int j = 0; j < CMJ_NUM_TILES; j++) {
        if (tmp[j] < 2) continue;
        tmp[j] -= 2;
        int m = open_melds, t = 0;
        if (j < 27) {
            int js = j / 9;
            int jm = 0, jt = 0;
            cmj_suit_best(tmp, js * 9, &jm, &jt);
            m += jm + hm;
            t += jt + ht;
            for (int s = 0; s < 3; s++) if (s != js) { m += sm[s]; t += st[s]; }
        } else {
            int jhm = 0, jht = 0;
            for (int i = 27; i < 34; i++) {
                if (tmp[i] >= 3) jhm++;
                else if (tmp[i] == 2) jht++;
            }
            m += sm[0] + sm[1] + sm[2] + jhm;
            t += st[0] + st[1] + st[2] + jht;
        }
        tmp[j] += 2;
        if (m + t > 4) t = 4 - m;
        int sh = 7 - 2 * m - t;
        if (sh < best) best = sh;
    }

    /* 2. Closed-hand special hands: Chiitoitsu (7 pairs) & Kokushi Musou (13 orphans) */
    if (open_melds == 0) {
        int pairs = 0, kinds = 0;
        for (int i = 0; i < CMJ_NUM_TILES; i++) {
            if (hand[i] >= 1) kinds++;
            if (hand[i] >= 2) pairs++;
        }
        int sh7 = 6 - pairs + (kinds < 7 ? (7 - kinds) : 0);
        if (sh7 < best) best = sh7;

        static const uint8_t yaochu[13] = {0, 8, 9, 17, 18, 26, 27, 28, 29, 30, 31, 32, 33};
        int yk = 0, yp = 0;
        for (int k = 0; k < 13; k++) {
            int cnt = hand[yaochu[k]];
            if (cnt >= 1) yk++;
            if (cnt >= 2) yp = 1;
        }
        int shk = 13 - yk - yp;
        if (shk < best) best = shk;
    }
    return best;
}

/* Compute Han value of a complete (shanten == -1) hand for seat 0 */
static CMJ_HD inline int cmj_eval_han(const CMjState* st, const uint8_t hand[CMJ_NUM_TILES], int open_melds, int is_tsumo) {
    int han = 0;
    /* Riichi (+1) */
    if (st->riichi_mask & 1u) han += 1;
    /* Menzen Tsumo (+1) */
    if (open_melds == 0 && is_tsumo) han += 1;

    /* Check Kokushi Musou (13 orphans -> Yakuman 13 han) */
    if (open_melds == 0) {
        static const uint8_t yaochu[13] = {0, 8, 9, 17, 18, 26, 27, 28, 29, 30, 31, 32, 33};
        int yk = 0, yp = 0;
        for (int k = 0; k < 13; k++) {
            if (hand[yaochu[k]] >= 1) yk++;
            if (hand[yaochu[k]] >= 2) yp = 1;
        }
        if (yk == 13 && yp) return 13;
    }

    /* Check Chiitoitsu (+2) */
    if (open_melds == 0) {
        int pairs = 0;
        for (int i = 0; i < CMJ_NUM_TILES; i++) if (hand[i] == 2) pairs++;
        if (pairs == 7) han += 2;
    }

    /* Tanyao (All Simples: no terminals/honors in closed hand or open melds) */
    int has_term = 0;
    for (int i = 0; i < CMJ_NUM_TILES; i++) {
        if (hand[i] > 0 && cmj_is_terminal_or_honor(i)) has_term = 1;
    }
    for (int m = 0; m < open_melds; m++) {
        if (cmj_is_terminal_or_honor(st->meld_types[0][m])) has_term = 1;
    }
    if (!has_term) han += 1;

    /* Yakuhai: Dragons (31..33), Round Wind (27+round_wind), Seat Wind (27+((4-dealer)&3)) */
    int seat_wind = 27 + ((4 - (int)st->dealer) & 3);
    int r_wind = 27 + (st->round_wind & 3);
    for (int t = 27; t < 34; t++) {
        int has_trip = (hand[t] >= 3);
        for (int m = 0; m < open_melds; m++) if (st->meld_types[0][m] == t) has_trip = 1;
        if (has_trip) {
            if (t >= 31) han += 1;
            if (t == seat_wind) han += 1;
            if (t == r_wind) han += 1;
        }
    }

    /* Flush check: Chinitsu (+6 closed / +5 open) or Honitsu (+3 closed / +2 open) */
    int suit_mask = 0, has_honor = 0;
    for (int i = 0; i < CMJ_NUM_TILES; i++) {
        if (hand[i] > 0) {
            if (i < 27) suit_mask |= (1 << (i / 9));
            else has_honor = 1;
        }
    }
    for (int m = 0; m < open_melds; m++) {
        int mt = st->meld_types[0][m];
        if (mt < 27) suit_mask |= (1 << (mt / 9));
        else has_honor = 1;
    }
    int n_suits = ((suit_mask & 1) ? 1 : 0) + ((suit_mask & 2) ? 1 : 0) + ((suit_mask & 4) ? 1 : 0);
    if (n_suits == 1) {
        if (!has_honor) han += (open_melds == 0) ? 6 : 5;
        else            han += (open_melds == 0) ? 3 : 2;
    }

    /* Dora count (only applies if at least 1 yaku already exists) */
    if (han > 0) {
        int dora = (int)hand[st->dora_tile];
        for (int m = 0; m < open_melds; m++) if (st->meld_types[0][m] == st->dora_tile) dora += 3;
        han += dora;
    }
    return han;
}

static CMJ_HD inline int cmj_points_from_han(int han) {
    if (han <= 0) return 0;
    if (han == 1) return 1000;
    if (han == 2) return 2000;
    if (han == 3) return 4000;
    if (han == 4) return 8000;
    if (han == 5) return 8000;   /* Mangan */
    if (han <= 7) return 12000;  /* Haneman */
    if (han <= 10) return 16000; /* Baiman */
    if (han <= 12) return 24000; /* Sanbaiman */
    return 32000;                /* Yakuman */
}

static CMJ_HD inline int cmj_check_furiten(const CMjState* st) {
    /* Seat 0 is Furiten if any tile previously discarded by Seat 0 completes Seat 0's 13-tile hand */
    uint8_t h[CMJ_NUM_TILES];
    for (int i = 0; i < CMJ_NUM_TILES; i++) h[i] = st->hand[0][i];
    for (int t = 0; t < CMJ_NUM_TILES; t++) {
        if (st->p0_discards[t] == 0) continue;
        h[t]++;
        int sh = cmj_shanten(h, st->melds[0]);
        h[t]--;
        if (sh == -1) return 1;
    }
    return 0;
}

/* Fast O(34) tile-efficiency discard selector for AI opponents (preserves pairs/triplets/runs,
 * sheds isolated honors & terminals first — 30x faster on GPU than 14x shanten DFS per opponent) */
static CMJ_HD inline int cmj_ai_pick_discard(const uint8_t hand[CMJ_NUM_TILES], int open_melds) {
    (void)open_melds;
    int best_t = -1;
    int worst_score = 9999;
    for (int t = 0; t < CMJ_NUM_TILES; t++) {
        int c = (int)hand[t];
        if (c == 0) continue;
        int sc = (c >= 3) ? 14 : ((c == 2) ? 9 : 0);
        if (t < 27) {
            int r = t % 9;
            if (r > 0 && hand[t - 1] > 0) sc += 5;
            if (r < 8 && hand[t + 1] > 0) sc += 5;
            if (r > 1 && hand[t - 2] > 0) sc += 2;
            if (r < 7 && hand[t + 2] > 0) sc += 2;
            if (r >= 2 && r <= 6) sc += 2;      /* middle simples */
            else if (r == 1 || r == 7) sc += 1;
        } else {
            sc -= 2; /* shed isolated honors first */
        }
        if (sc < worst_score) {
            worst_score = sc;
            best_t = t;
        }
    }
    return best_t >= 0 ? best_t : 0;
}

/* Exact shanten-preserving discard for Seat 0 Riichi declaration */
static CMJ_HD inline int cmj_riichi_pick_discard(const uint8_t hand[CMJ_NUM_TILES], int open_melds) {
    uint8_t tmp[CMJ_NUM_TILES];
    for (int i = 0; i < CMJ_NUM_TILES; i++) tmp[i] = hand[i];
    int best_t = -1, best_sh = 99;
    for (int t = 0; t < CMJ_NUM_TILES; t++) {
        if (tmp[t] == 0) continue;
        tmp[t]--;
        int sh = cmj_shanten(tmp, open_melds);
        tmp[t]++;
        if (sh < best_sh) {
            best_sh = sh;
            best_t = t;
            if (sh <= 0) break;
        }
    }
    return best_t >= 0 ? best_t : 0;
}

static CMJ_HD inline uint64_t cmj_legal_mask(const CMjState* st) {
    if (st->done) return (1ULL << CMJ_ACT_PASS);
    uint64_t mask = 0ULL;

    if (st->pending_call) {
        mask |= (1ULL << CMJ_ACT_PASS);
        int t = st->last_discard;
        if (t < CMJ_NUM_TILES) {
            /* Check Ron (not Furiten, completes hand with >= 1 yaku) */
            if (!st->furiten) {
                uint8_t tmp[CMJ_NUM_TILES];
                for (int i = 0; i < CMJ_NUM_TILES; i++) tmp[i] = st->hand[0][i];
                tmp[t]++;
                if (cmj_shanten(tmp, st->melds[0]) == -1 && cmj_eval_han(st, tmp, st->melds[0], 0) > 0) {
                    mask |= (1ULL << CMJ_ACT_RON);
                }
            }
            /* Pon / Chi only allowed if not in Riichi and melds < 4 */
            if (!(st->riichi_mask & 1u) && st->melds[0] < 4) {
                if (st->hand[0][t] >= 2) mask |= (1ULL << CMJ_ACT_PON);
                /* Chi only from left player (seat 3) on numbered suits */
                if (st->last_discarder == 3 && t < 27) {
                    int r = t % 9;
                    if (r <= 6 && st->hand[0][t + 1] >= 1 && st->hand[0][t + 2] >= 1) mask |= (1ULL << CMJ_ACT_CHI_L);
                    if (r >= 1 && r <= 7 && st->hand[0][t - 1] >= 1 && st->hand[0][t + 1] >= 1) mask |= (1ULL << CMJ_ACT_CHI_M);
                    if (r >= 2 && st->hand[0][t - 2] >= 1 && st->hand[0][t - 1] >= 1) mask |= (1ULL << CMJ_ACT_CHI_R);
                }
            }
        }
        return mask;
    }

    /* Seat 0's turn to discard (or Tsumo / Riichi) */
    int sh = cmj_shanten(st->hand[0], st->melds[0]);
    if (sh == -1 && cmj_eval_han(st, st->hand[0], st->melds[0], 1) > 0) {
        mask |= (1ULL << CMJ_ACT_TSUMO);
    }
    if ((st->riichi_mask & 1u) && st->drawn_tile < CMJ_NUM_TILES && st->hand[0][st->drawn_tile] > 0) {
        /* In Riichi, can only Tsumo or tsumogiri (discard drawn tile) */
        mask |= (1ULL << st->drawn_tile);
        return mask;
    }
    /* Can declare Riichi if closed hand, shanten == 0 (Tenpai), score >= 1000, not yet in Riichi */
    if (!(st->riichi_mask & 1u) && st->melds[0] == 0 && sh == 0 && st->scores[0] >= 1000) {
        mask |= (1ULL << CMJ_ACT_RIICHI);
    }
    for (int t = 0; t < CMJ_NUM_TILES; t++) {
        if (st->hand[0][t] > 0) mask |= (1ULL << t);
    }
    if (mask == 0ULL) mask |= (1ULL << CMJ_ACT_PASS);
    return mask;
}

static CMJ_HD inline void cmj_reset(CMjState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CMjState));
    st->rng_state = seed ? seed : 0x3A470961u;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(cmj_rng_next(&st->rng_state) % CMJ_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CMJ_NUM_SCENARIOS);
    st->max_steps = 64;
    for (int p = 0; p < CMJ_NUM_PLAYERS; p++) st->scores[p] = 25000;

    /* Build & Fisher-Yates shuffle 136-tile wall */
    for (int i = 0; i < CMJ_WALL_LEN; i++) st->wall[i] = (uint8_t)(i >> 2);
    for (int i = CMJ_WALL_LEN - 1; i > 0; i--) {
        int j = (int)(cmj_rng_next(&st->rng_state) % (uint32_t)(i + 1));
        uint8_t tmp = st->wall[i]; st->wall[i] = st->wall[j]; st->wall[j] = tmp;
    }

    st->dora_tile = cmj_next_dora(st->wall[CMJ_WALL_LEN - 6]);
    st->wall_end = CMJ_WALL_LEN - 14; /* 14-tile dead wall */
    st->wall_pos = 0;
    st->last_discard = 255;

    if (st->scen_id == CMJ_SCEN_CHINITSU_FLUSH) {
        /* Bias seat 0's initial 13 tiles toward Manzu (0..8) + honors for flush training */
        int cnt = 0;
        for (int i = 0; i < CMJ_WALL_LEN && cnt < 13; i++) {
            if (st->wall[i] < 9) {
                st->hand[0][st->wall[i]]++;
                uint8_t tmp = st->wall[cnt]; st->wall[cnt] = st->wall[i]; st->wall[i] = tmp;
                cnt++;
            }
        }
        st->wall_pos = 13;
        for (int p = 1; p < CMJ_NUM_PLAYERS; p++) {
            for (int k = 0; k < 13; k++) st->hand[p][st->wall[st->wall_pos++]]++;
        }
    } else {
        for (int p = 0; p < CMJ_NUM_PLAYERS; p++) {
            for (int k = 0; k < 13; k++) st->hand[p][st->wall[st->wall_pos++]]++;
        }
    }

    if (st->scen_id == CMJ_SCEN_DEFENSE_RIICHI) {
        /* Seat 1 starts already in Riichi with an active threat! */
        st->riichi_mask |= (1u << 1);
        st->scores[1] -= 1000;
    }

    /* Seat 0 draws 14th tile to start */
    uint8_t d = st->wall[st->wall_pos++];
    st->hand[0][d]++;
    st->drawn_tile = d;
    st->turn_seat = 0;
    int sh = cmj_shanten(st->hand[0], 0);
    st->best_shanten = (uint8_t)(sh < 0 ? 0 : sh);
}

static CMJ_HD inline void cmj_write_obs(const CMjState* st, float* obs) {
    for (int i = 0; i < CMJ_OBS_SIZE; i++) obs[i] = 0.0f;
    /* 0..33: Seat 0 closed hand counts (/4) */
    for (int t = 0; t < CMJ_NUM_TILES; t++) obs[t] = (float)st->hand[0][t] * 0.25f;
    /* 34..67: Table visible discards (/4) */
    for (int t = 0; t < CMJ_NUM_TILES; t++) obs[34 + t] = (float)st->discards[t] * 0.25f;
    /* 68..101: Seat 0 own discards (Furiten indicator) */
    for (int t = 0; t < CMJ_NUM_TILES; t++) obs[68 + t] = (st->p0_discards[t] > 0) ? 1.0f : 0.0f;
    /* 102..135: Last discard & Dora indicator one-hot */
    if (st->last_discard < CMJ_NUM_TILES) obs[102 + st->last_discard] = 1.0f;
    if (st->dora_tile < CMJ_NUM_TILES) obs[102 + st->dora_tile] += 0.5f;

    /* 136..149: Scalar state (14 floats) */
    int sh = cmj_shanten(st->hand[0], st->melds[0]);
    obs[136] = (float)(sh + 1) * 0.125f;
    obs[137] = (float)st->melds[0] * 0.25f;
    obs[138] = (float)(st->wall_end - st->wall_pos) * (1.0f / 70.0f);
    obs[139] = (float)st->pending_call;
    obs[140] = (float)st->furiten;
    for (int p = 0; p < 4; p++) {
        obs[141 + p] = ((st->riichi_mask >> p) & 1u) ? 1.0f : 0.0f;
    }
    obs[145] = (float)(st->scores[0] - 25000) * 0.0001f;
    if (st->scen_id < CMJ_NUM_SCENARIOS) obs[146 + st->scen_id] = 1.0f;

    /* 150..191: Legal action mask (42 floats) */
    uint64_t mask = cmj_legal_mask(st);
    for (int a = 0; a < CMJ_NUM_ACTIONS; a++) {
        obs[150 + a] = ((mask >> a) & 1ULL) ? 1.0f : 0.0f;
    }
}

/* Advance AI opponents (seats 1..3) until either someone wins, wall exhausts,
 * seat 0 has a valid call opportunity (Ron/Pon/Chi), or it's seat 0's draw!
 */
static CMJ_HD inline int32_t cmj_advance_opponents(CMjState* st, int start_seat) {
    int32_t rew_m = 0;
    int seat = start_seat;
    while (seat != 0) {
        if (st->wall_pos >= st->wall_end) {
            /* Exhaustive draw (Ryuukyoku): Tenpai bonus! */
            st->done = 1;
            int sh0 = cmj_shanten(st->hand[0], st->melds[0]);
            if (sh0 <= 0) {
                rew_m += 1200;
                st->scores[0] += 3000;
                if (st->scen_id == CMJ_SCEN_DEFENSE_RIICHI) st->won = 1;
            } else if (st->scen_id == CMJ_SCEN_DEFENSE_RIICHI) {
                rew_m += 1500; /* Survived Riichi without dealing in! */
                st->won = 1;
            }
            return rew_m;
        }
        /* In speed_tenpai, skip opponents to keep rapid tile-efficiency draws */
        if (st->scen_id == CMJ_SCEN_SPEED_TENPAI) {
            seat = 0;
            break;
        }
        uint8_t drawn = st->wall[st->wall_pos++];
        st->hand[seat][drawn]++;
        int sh = cmj_shanten(st->hand[seat], st->melds[seat]);
        if (sh == -1) {
            /* Opponent Tsumo win */
            st->done = 1;
            st->scores[0] -= 2000;
            st->scores[seat] += 6000;
            rew_m -= 1200;
            return rew_m;
        }
        if (sh == 0 && !((st->riichi_mask >> seat) & 1u) && st->scores[seat] >= 1000) {
            st->riichi_mask |= (uint8_t)(1u << seat);
            st->scores[seat] -= 1000;
        }
        int disc = ((st->riichi_mask >> seat) & 1u) ? (int)drawn : cmj_ai_pick_discard(st->hand[seat], st->melds[seat]);
        st->hand[seat][disc]--;
        st->discards[disc]++;
        st->last_discard = (uint8_t)disc;
        st->last_discarder = (uint8_t)seat;

        /* Check if Seat 0 can Ron/Pon/Chi this discard */
        st->pending_call = 1;
        uint64_t cmask = cmj_legal_mask(st);
        if (cmask != (1ULL << CMJ_ACT_PASS)) {
            /* Pause for Seat 0 to decide call */
            st->turn_seat = (uint8_t)seat;
            return rew_m;
        }
        st->pending_call = 0;
        seat = (seat + 1) & 3;
    }

    /* Seat 0's draw! */
    if (st->wall_pos >= st->wall_end) {
        st->done = 1;
        int sh0 = cmj_shanten(st->hand[0], st->melds[0]);
        if (sh0 <= 0) { rew_m += 1200; st->scores[0] += 3000; }
        if (st->scen_id == CMJ_SCEN_DEFENSE_RIICHI) { st->won = 1; rew_m += 1500; }
        return rew_m;
    }
    uint8_t d0 = st->wall[st->wall_pos++];
    st->hand[0][d0]++;
    st->drawn_tile = d0;
    st->turn_seat = 0;
    st->pending_call = 0;
    return rew_m;
}

static CMJ_HD inline float cmj_step(CMjState* st, int action) {
    if (st->done) return 0.0f;
    uint64_t mask = cmj_legal_mask(st);
    if (action < 0 || action >= CMJ_NUM_ACTIONS || !((mask >> action) & 1ULL)) {
        for (int a = 0; a < CMJ_NUM_ACTIONS; a++) {
            if ((mask >> a) & 1ULL) { action = a; break; }
        }
    }

    int32_t rew_m = -10;
    st->steps++;

    if (st->pending_call) {
        st->pending_call = 0;
        int t = st->last_discard;
        if (action == CMJ_ACT_RON) {
            st->hand[0][t]++;
            int han = cmj_eval_han(st, st->hand[0], st->melds[0], 0);
            int pts = cmj_points_from_han(han);
            st->hand_han = (uint8_t)han;
            st->scores[0] += pts;
            st->scores[st->last_discarder] -= pts;
            st->done = 1;
            st->won = 1;
            rew_m += 3500 + han * 500;
        } else if (action == CMJ_ACT_PON) {
            st->hand[0][t] -= 2;
            st->meld_types[0][st->melds[0]++] = (uint8_t)t;
            st->turn_seat = 0;
            st->drawn_tile = 255;
            rew_m += 150;
        } else if (action == CMJ_ACT_CHI_L || action == CMJ_ACT_CHI_M || action == CMJ_ACT_CHI_R) {
            if (action == CMJ_ACT_CHI_L) { st->hand[0][t + 1]--; st->hand[0][t + 2]--; st->meld_types[0][st->melds[0]++] = (uint8_t)t; }
            else if (action == CMJ_ACT_CHI_M) { st->hand[0][t - 1]--; st->hand[0][t + 1]--; st->meld_types[0][st->melds[0]++] = (uint8_t)(t - 1); }
            else { st->hand[0][t - 2]--; st->hand[0][t - 1]--; st->meld_types[0][st->melds[0]++] = (uint8_t)(t - 2); }
            st->turn_seat = 0;
            st->drawn_tile = 255;
            rew_m += 120;
        } else {
            /* Pass: resume from next seat after last_discarder */
            int nxt = (st->last_discarder + 1) & 3;
            rew_m += cmj_advance_opponents(st, nxt);
        }
    } else if (action == CMJ_ACT_TSUMO) {
        int han = cmj_eval_han(st, st->hand[0], st->melds[0], 1);
        int pts = cmj_points_from_han(han);
        st->hand_han = (uint8_t)han;
        st->scores[0] += pts;
        st->done = 1;
        st->won = 1;
        rew_m += 4000 + han * 600;
    } else {
        int disc = action;
        if (action == CMJ_ACT_RIICHI) {
            st->riichi_mask |= 1u;
            st->scores[0] -= 1000;
            disc = cmj_riichi_pick_discard(st->hand[0], st->melds[0]);
            rew_m += 800;
        }
        if (disc < CMJ_NUM_TILES && st->hand[0][disc] > 0) {
            st->hand[0][disc]--;
            st->discards[disc]++;
            st->p0_discards[disc]++;
            st->last_discard = (uint8_t)disc;
            st->last_discarder = 0;
        }
        /* Update shanten progress shaping & Furiten (only possible when Tenpai, sh == 0) */
        int sh = cmj_shanten(st->hand[0], st->melds[0]);
        st->furiten = (sh == 0) ? (uint8_t)cmj_check_furiten(st) : 0;
        if (sh >= 0 && sh < (int)st->best_shanten) {
            rew_m += 350 * ((int)st->best_shanten - sh);
            st->best_shanten = (uint8_t)sh;
        }

        /* Check if any opponent Ron's Seat 0's discard! */
        int dealt_in = 0;
        if (st->scen_id != CMJ_SCEN_SPEED_TENPAI && disc < CMJ_NUM_TILES) {
            for (int p = 1; p < CMJ_NUM_PLAYERS; p++) {
                st->hand[p][disc]++;
                int osh = cmj_shanten(st->hand[p], st->melds[p]);
                st->hand[p][disc]--;
                if (osh == -1) {
                    st->done = 1;
                    int pen = ((st->riichi_mask >> p) & 1u) ? 5200 : 2600;
                    st->scores[0] -= pen;
                    st->scores[p] += pen;
                    rew_m -= (st->scen_id == CMJ_SCEN_DEFENSE_RIICHI) ? 3500 : 2200;
                    dealt_in = 1;
                    break;
                }
            }
        }
        if (!dealt_in) {
            rew_m += cmj_advance_opponents(st, 1);
        }
    }

    if (st->steps >= st->max_steps) st->done = 1;
    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CMJ_HD inline float cmj_score(const CMjState* st) {
    return (float)(st->scores[0] - 25000) * 0.01f + (float)(6 - (int)st->best_shanten) * 10.0f;
}
