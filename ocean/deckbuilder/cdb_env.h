#ifndef CDB_ENV_H
#define CDB_ENV_H

#include "cdb_types.h"

/* ============================================================================
 * Pure-C / CUDA Deckbuilding Roguelike Suite: Balatro & Slay the Spire
 *
 * 1. Balatro (Poker Deckbuilder):
 *    - Exact PTX bitmask 1..5-card poker evaluator (High Card -> Straight Flush)
 *    - Authentic Chips x Mult scoring + Planet Hand Levels + 16 Balatro Jokers
 *      (Suit Mult, Hand-type Mult, Chip Jokers, Scaling Green, Multiplicative xMult!)
 *    - Shop Phase (Buy Jokers / Planets, Sell, Reroll) + Ante 1..8 Blind scaling!
 *
 * 2. Slay the Spire (Ironclad Act Climb):
 *    - Authentic Draw/Hand/Discard/Exhaust cycle, 3 Energy, 16 Ironclad Cards
 *    - Block, Strength, Vulnerable (1.5x), Weak (0.75x), Metallicize, Demon Form
 *    - Telegraphed Enemy Intents + Post-Combat 3-Card Draft + Rest/Smith Sites!
 *
 * 100% integer math -> BIT-EXACT CPU == GPU parity!
 * ============================================================================ */

/* ---- Balatro PTX Bitmask 1..5-Card Hand Category Evaluator ---- */
CDB_HD int cdb_find_straight5(uint32_t m) {
    uint32_t st = m & (m >> 1) & (m >> 2) & (m >> 3) & (m >> 4);
    if (st) return 1;
    if ((m & 0x100Fu) == 0x100Fu) return 1; /* A-2-3-4-5 wheel */
    return 0;
}

/* Returns hand category 0..8 AND writes bitmask of scoring card positions */
CDB_HD int cdb_bal_eval_hand(const uint8_t* cards, int n, uint8_t* scoring_mask) {
    uint32_t s[4] = {0u, 0u, 0u, 0u};
    for (int i = 0; i < n; i++) {
        int suit = cards[i] / 13;
        int rank = cards[i] - suit * 13;
        s[suit] |= (1u << rank);
    }
    uint32_t u01 = s[0] | s[1], a01 = s[0] & s[1];
    uint32_t u23 = s[2] | s[3], a23 = s[2] & s[3];
    uint32_t r1 = u01 | u23;
    uint32_t c2 = a01 | a23 | (u01 & u23);
    uint32_t c3 = (a01 & u23) | (u01 & a23);
    uint32_t c4 = a01 & a23;

    int is_flush = (n == 5) && (cdb_popc32(s[0]) == 5 || cdb_popc32(s[1]) == 5 ||
                                cdb_popc32(s[2]) == 5 || cdb_popc32(s[3]) == 5);
    int is_straight = (n == 5) && cdb_find_straight5(r1);

    int cat = 0;
    uint32_t score_ranks = 0u;
    if (is_flush && is_straight) { cat = 8; score_ranks = r1; }
    else if (c4) { cat = 7; score_ranks = c4; }
    else if (c3 && (c2 ^ c3)) { cat = 6; score_ranks = r1; }
    else if (is_flush) { cat = 5; score_ranks = r1; }
    else if (is_straight) { cat = 4; score_ranks = r1; }
    else if (c3) { cat = 3; score_ranks = c3; }
    else if (cdb_popc32(c2) >= 2) { cat = 2; score_ranks = c2; }
    else if (c2) { cat = 1; score_ranks = c2; }
    else {
        cat = 0;
        score_ranks = r1 ? (1u << cdb_msb32(r1)) : 0u;
    }

    uint8_t sm = 0u;
    for (int i = 0; i < n; i++) {
        int rank = cards[i] % 13;
        if (score_ranks & (1u << rank)) sm |= (uint8_t)(1u << i);
    }
    *scoring_mask = sm;
    return cat;
}

CDB_HD int cdb_bal_card_chips(uint8_t card) {
    int rank = card % 13; /* 0=2 .. 8=10, 9=J, 10=Q, 11=K, 12=A */
    if (rank <= 8) return rank + 2;
    if (rank <= 11) return 10;
    return 11;
}

CDB_HD int32_t cdb_bal_blind_target(int ante, int blind_idx, int hard) {
    const int32_t base_ante[9] = {0, 300, 800, 2000, 5000, 11000, 20000, 35000, 50000};
    int a = ante < 1 ? 1 : (ante > 8 ? 8 : ante);
    int32_t b = base_ante[a];
    if (hard) b = (b * 13) / 10;
    if (blind_idx == 1) return (b * 3) / 2;
    if (blind_idx == 2) return b * 2;
    return b;
}

CDB_HD void cdb_bal_start_blind(CDeckBuilderState* s) {
    s->phase = 0;
    s->selected_mask = 0;
    s->hands_left = 4;
    s->discards_left = 3;
    s->chips_scored = 0;
    s->last_hand_cat = 255;
    s->chips_target = cdb_bal_blind_target(s->ante, s->blind_idx, s->task_id == CDB_TASK_BALATRO_HARD);
    /* Fisher-Yates shuffle 52-card deck */
    for (int i = 0; i < 52; i++) s->deck[i] = (uint8_t)i;
    for (int i = 51; i > 0; i--) {
        int j = (int)(cdb_xorshift32(&s->rng) % (uint32_t)(i + 1));
        uint8_t t = s->deck[i]; s->deck[i] = s->deck[j]; s->deck[j] = t;
    }
    s->deck_pos = 0;
    s->hand_size = CDB_BAL_MAX_HAND;
    for (int i = 0; i < CDB_BAL_MAX_HAND; i++) s->hand[i] = s->deck[s->deck_pos++];
}

CDB_HD void cdb_bal_roll_shop(CDeckBuilderState* s) {
    s->shop_bought = 0;
    for (int i = 0; i < 3; i++) {
        uint32_t r = cdb_xorshift32(&s->rng);
        if (i < 2) s->shop_items[i] = (uint8_t)(1 + (r % (uint32_t)CDB_BAL_NUM_JOKERS)); /* Joker 1..16 */
        else s->shop_items[i] = (uint8_t)(17 + (r % 9u)); /* Planet 17..25 */
    }
}

/* ---- Slay the Spire Ironclad Helpers ---- */
/* Card IDs 0..15:
 *  0: Strike (1E, 6 dmg)           1: Defend (1E, 5 blk)
 *  2: Bash (2E, 8 dmg, 2 Vuln)     3: Pommel Strike (1E, 9 dmg, draw 1)
 *  4: Shrug It Off (1E, 8 blk, d1) 5: Iron Wave (1E, 5 dmg, 5 blk)
 *  6: Twin Strike (1E, 5x2 dmg)    7: Heavy Blade (2E, 14 dmg + 3xStr)
 *  8: Body Slam (1E, dmg=Block)    9: Inflame (1E, +2 Str, Exhaust)
 * 10: Metallicize (1E, +3 blk/t)  11: Clothesline (2E, 12 dmg, 2 Weak)
 * 12: Flame Barrier (2E, 12 blk, +4 thorns) 13: Bloodletting (0E, +2E, -3HP)
 * 14: Bludgeon (3E, 32 dmg)       15: Demon Form (3E, +2 Str/turn)
 */
CDB_HD int cdb_sts_card_cost(uint8_t id) {
    const int costs[16] = {1,1,2,1, 1,1,1,2, 1,1,1,2, 2,0,3,3};
    return costs[id & 15];
}

CDB_HD void cdb_sts_draw_cards(CDeckBuilderState* s, int count) {
    for (int k = 0; k < count; k++) {
        if (s->hand_size >= CDB_STS_MAX_HAND) break;
        /* Count draw pile */
        int n_draw = 0;
        for (int i = 0; i < s->sts_deck_len; i++) if (s->sts_pile[i] == 0) n_draw++;
        if (n_draw == 0) {
            /* Reshuffle discard -> draw */
            for (int i = 0; i < s->sts_deck_len; i++) if (s->sts_pile[i] == 2) { s->sts_pile[i] = 0; n_draw++; }
            if (n_draw == 0) break;
        }
        int pick = (int)(cdb_xorshift32(&s->rng) % (uint32_t)n_draw);
        int seen = 0;
        for (int i = 0; i < s->sts_deck_len; i++) {
            if (s->sts_pile[i] == 0) {
                if (seen == pick) {
                    s->sts_pile[i] = 1;
                    s->hand[s->hand_size++] = (uint8_t)i; /* store deck index in hand[]! */
                    break;
                }
                seen++;
            }
        }
    }
}

CDB_HD void cdb_sts_roll_intent(CDeckBuilderState* s) {
    int f = (int)s->sts_floor;
    int is_boss = (f == s->sts_max_floors);
    int is_elite = (!is_boss && (f == 4 || f == 8));
    uint32_t r = cdb_xorshift32(&s->rng) % 100u;
    int base = 7 + f * 2 + (is_elite ? 4 : 0) + (is_boss ? 6 : 0);
    if (r < 40u) {
        s->enemy_intent = 0; /* Single Attack */
        s->enemy_val = (uint8_t)base;
    } else if (r < 60u) {
        s->enemy_intent = 1; /* Multi-Attack (2x) */
        s->enemy_val = (uint8_t)(base / 2 + 1);
    } else if (r < 80u) {
        s->enemy_intent = 2; /* Attack + Block */
        s->enemy_val = (uint8_t)((base * 2) / 3);
    } else if (r < 90u) {
        s->enemy_intent = 3; /* Buff Strength (+2 or +3) */
        s->enemy_val = (uint8_t)(is_boss ? 3 : 2);
    } else {
        s->enemy_intent = 4; /* Debuff Weak/Vuln + light hit */
        s->enemy_val = (uint8_t)(base / 2);
    }
}

CDB_HD void cdb_sts_start_floor(CDeckBuilderState* s) {
    s->phase = 0;
    s->sts_is_rest = 0;
    s->sts_block = 0;
    s->sts_strength = 0;
    s->sts_vulnerable = 0;
    s->sts_weak = 0;
    s->sts_metallicize = 0;
    s->sts_demon_form = 0;
    s->sts_flame_barrier = 0;
    s->sts_energy = s->sts_max_energy;
    s->hand_size = 0;
    for (int i = 0; i < s->sts_deck_len; i++) s->sts_pile[i] = 0; /* All in Draw Pile */

    int f = (int)s->sts_floor;
    int is_boss = (f == s->sts_max_floors);
    int is_elite = (!is_boss && (f == 4 || f == 8));
    s->enemy_max_hp = (int16_t)(38 + f * 12 + (is_elite ? 30 : 0) + (is_boss ? 75 : 0));
    s->enemy_hp = s->enemy_max_hp;
    s->enemy_block = 0;
    s->enemy_str = 0;
    s->enemy_vuln = 0;
    s->enemy_weak = 0;
    s->enemy_turn = 0;
    cdb_sts_roll_intent(s);
    cdb_sts_draw_cards(s, 5);
}

CDB_HD uint32_t cdb_compute_legal_mask(const CDeckBuilderState* s) {
    if (s->terminal) return 1u;
    if (s->task_id == CDB_TASK_BALATRO || s->task_id == CDB_TASK_BALATRO_HARD) {
        if (s->phase == 0) {
            uint32_t m = 0u;
            int nsel = cdb_popc32(s->selected_mask);
            for (int i = 0; i < s->hand_size; i++) {
                /* Can toggle off if selected, or toggle on if < 5 selected */
                if ((s->selected_mask & (1u << i)) || nsel < 5) m |= (1u << i);
            }
            if (nsel > 0 && s->hands_left > 0) m |= (1u << 8);    /* Play */
            if (nsel > 0 && s->discards_left > 0) m |= (1u << 9); /* Discard */
            return m ? m : (1u << 8);
        } else {
            /* Shop Phase: 10..12 = Buy slot 0..2, 13 = Sell Joker 0, 14 = Reroll ($5), 15 = Next Blind */
            uint32_t m = (1u << 15);
            for (int i = 0; i < 3; i++) {
                if (!(s->shop_bought & (1u << i))) {
                    int price = (s->shop_items[i] <= CDB_BAL_NUM_JOKERS) ? 5 : 3;
                    int room = (s->shop_items[i] > CDB_BAL_NUM_JOKERS) || (s->n_jokers < CDB_BAL_MAX_JOKERS);
                    if (s->money >= price && room) m |= (1u << (10 + i));
                }
            }
            if (s->n_jokers > 0) m |= (1u << 13);
            if (s->money >= 5) m |= (1u << 14);
            return m;
        }
    } else {
        /* Slay the Spire */
        if (s->phase == 0) {
            uint32_t m = (1u << 10); /* End Turn always legal */
            for (int i = 0; i < s->hand_size; i++) {
                uint8_t cid = s->deck[s->hand[i]];
                if (cdb_sts_card_cost(cid) <= (int)s->sts_energy) m |= (1u << i);
            }
            if (s->sts_potions > 0 && s->sts_hp < s->sts_max_hp) m |= (1u << 11);
            return m;
        } else {
            /* Reward/Rest phase: 12..14 = pick card 0..2 (or Rest/Smith), 15 = Skip */
            uint32_t m = (1u << 15);
            if (s->sts_is_rest) {
                m |= (1u << 12) | (1u << 13); /* 12=Rest (+30% HP), 13=Train (+1 max energy / potion) */
            } else if (s->sts_deck_len < CDB_STS_MAX_DECK) {
                m |= (1u << 12) | (1u << 13) | (1u << 14);
            }
            return m;
        }
    }
}

CDB_HD void cdb_reset(CDeckBuilderState* s, int requested_task, uint32_t seed) {
    uint32_t rng = seed ? seed : 0xBA1A7057u;
    memset(s, 0, sizeof(CDeckBuilderState));
    s->rng = rng;

    int tid = requested_task;
    if (tid == CDB_TASK_ALL || tid < 0 || tid >= CDB_NUM_TASKS) {
        tid = (int)(cdb_xorshift32(&s->rng) % (uint32_t)CDB_NUM_TASKS);
    }
    s->task_id = (uint8_t)tid;
    s->max_steps = CDB_MAX_STEPS;

    if (tid == CDB_TASK_BALATRO || tid == CDB_TASK_BALATRO_HARD) {
        s->ante = 1;
        s->blind_idx = 0;
        s->money = 6;
        for (int i = 0; i < 9; i++) s->hand_levels[i] = 1;
        cdb_bal_start_blind(s);
    } else {
        /* Ironclad Starter Deck: 5 Strike, 4 Defend, 1 Bash (10 cards) */
        for (int i = 0; i < 5; i++) s->deck[i] = 0;
        for (int i = 5; i < 9; i++) s->deck[i] = 1;
        s->deck[9] = 2;
        s->sts_deck_len = 10;
        s->sts_floor = 1;
        s->sts_max_floors = (tid == CDB_TASK_STS_BOSS) ? 10 : 6;
        s->sts_max_hp = 80;
        s->sts_hp = 80;
        s->sts_max_energy = 3;
        s->sts_potions = 2;
        cdb_sts_start_floor(s);
    }
    s->legal_mask = cdb_compute_legal_mask(s);
}

/* ---- Balatro Step ---- */
CDB_HD int32_t cdb_bal_step(CDeckBuilderState* s, int act) {
    int32_t r_milli = 0;
    int max_ante = (s->task_id == CDB_TASK_BALATRO_HARD) ? 8 : 4;

    if (s->phase == 0) {
        if (act < 8 && act < s->hand_size) {
            s->selected_mask ^= (uint8_t)(1u << act);
        } else if (act == 8) {
            /* PLAY SELECTED HAND */
            uint8_t played[5];
            int np = 0;
            for (int i = 0; i < s->hand_size && np < 5; i++) {
                if (s->selected_mask & (1u << i)) played[np++] = s->hand[i];
            }
            if (np == 0 && s->hand_size > 0) { played[0] = s->hand[0]; np = 1; s->selected_mask = 1u; }

            uint8_t sm = 0u;
            int cat = cdb_bal_eval_hand(played, np, &sm);
            const int32_t base_chips[9] = {5, 10, 20, 30, 30, 35, 40, 60, 100};
            const int32_t base_mult[9]  = {1,  2,  2,  3,  4,  4,  4,  7,   8};
            const int32_t lvl_chips[9]  = {10,15, 20, 20, 30, 15, 25, 30,  40};
            const int32_t lvl_mult[9]   = {1,  1,  1,  2,  3,  2,  2,  3,   4};

            int lvl = (int)s->hand_levels[cat] - 1;
            int32_t chips = base_chips[cat] + lvl * lvl_chips[cat];
            int32_t mult  = base_mult[cat]  + lvl * lvl_mult[cat];

            /* Card chips & suit/face counts */
            int suit_cnt[4] = {0, 0, 0, 0};
            int face_cnt = 0;
            for (int i = 0; i < np; i++) {
                if (!(sm & (1u << i))) continue;
                chips += cdb_bal_card_chips(played[i]);
                suit_cnt[played[i] / 13]++;
                int rk = played[i] % 13;
                if (rk >= 9 && rk <= 11) face_cnt++;
            }

            /* Apply Active Jokers left-to-right! */
            for (int j = 0; j < s->n_jokers; j++) {
                int jid = s->jokers[j];
                if (jid == 1) mult += 4;                                    /* Classic Joker */
                else if (jid >= 2 && jid <= 5) mult += suit_cnt[jid - 2] * 3; /* Suit Sin Jokers */
                else if (jid == 6 && cat >= 1) mult += 8;                   /* Jolly Joker (Pair+) */
                else if (jid == 7 && cat >= 3) mult += 12;                  /* Zany Joker (Trips+) */
                else if (jid == 8 && (cat == 4 || cat == 8)) mult += 12;    /* Crazy Joker (Straight) */
                else if (jid == 9 && (cat == 5 || cat == 8)) mult += 10;    /* Droll Joker (Flush) */
                else if (jid == 10) chips += (int32_t)s->discards_left * 35;/* Banner */
                else if (jid == 11) chips += (int32_t)(52 - s->deck_pos) * 2;/* Blue Joker */
                else if (jid == 12) chips += face_cnt * 30;                 /* Scary Face */
                else if (jid == 13) { s->green_mult++; mult += s->green_mult; } /* Green Joker */
                else if (jid == 14) mult = (mult * 3) / 2;                  /* Steel x1.5 Mult */
                else if (jid == 15 && cat == s->last_hand_cat) mult *= 3;   /* Card Sharp x3 Mult */
                else if (jid == 16) mult *= 2;                              /* Ramen x2 Mult */
            }
            s->last_hand_cat = (uint8_t)cat;

            int32_t gained = chips * mult;
            int32_t prev_pct = (s->chips_scored * 1000) / (s->chips_target ? s->chips_target : 1);
            s->chips_scored += gained;
            int32_t new_pct = (s->chips_scored * 1000) / (s->chips_target ? s->chips_target : 1);
            if (new_pct > 1000) new_pct = 1000;
            r_milli += (new_pct - prev_pct); /* Dense progress up to +1.0 per blind */

            s->hands_left--;
            /* Replace played cards from deck */
            uint8_t nhand[CDB_BAL_MAX_HAND];
            int nh = 0;
            for (int i = 0; i < s->hand_size; i++) {
                if (!(s->selected_mask & (1u << i))) nhand[nh++] = s->hand[i];
            }
            while (nh < CDB_BAL_MAX_HAND && s->deck_pos < 52) nhand[nh++] = s->deck[s->deck_pos++];
            s->hand_size = (uint8_t)nh;
            for (int i = 0; i < nh; i++) s->hand[i] = nhand[i];
            s->selected_mask = 0;

            if (s->chips_scored >= s->chips_target) {
                /* BLIND CLEARED! */
                s->total_score++;
                int interest = s->money / 5;
                if (interest > 5) interest = 5;
                s->money += 3 + (int)s->blind_idx + (int)s->hands_left + interest;
                r_milli += 1500 + (int32_t)s->ante * 300;
                if (s->blind_idx == 2 && s->ante >= max_ante) {
                    s->terminal = 1;
                    s->won = 1;
                    r_milli += 5000;
                } else {
                    s->phase = 1; /* Enter Shop! */
                    cdb_bal_roll_shop(s);
                }
            } else if (s->hands_left == 0) {
                s->terminal = 1;
                s->won = 0;
                r_milli -= 1500;
            }
        } else if (act == 9 && s->discards_left > 0) {
            /* DISCARD SELECTED CARDS */
            s->discards_left--;
            uint8_t nhand[CDB_BAL_MAX_HAND];
            int nh = 0;
            for (int i = 0; i < s->hand_size; i++) {
                if (!(s->selected_mask & (1u << i))) nhand[nh++] = s->hand[i];
            }
            while (nh < CDB_BAL_MAX_HAND && s->deck_pos < 52) nhand[nh++] = s->deck[s->deck_pos++];
            s->hand_size = (uint8_t)nh;
            for (int i = 0; i < nh; i++) s->hand[i] = nhand[i];
            s->selected_mask = 0;
        }
    } else {
        /* SHOP PHASE */
        if (act >= 10 && act <= 12) {
            int slot = act - 10;
            uint8_t item = s->shop_items[slot];
            int price = (item <= CDB_BAL_NUM_JOKERS) ? 5 : 3;
            if (!(s->shop_bought & (1u << slot)) && s->money >= price) {
                if (item <= CDB_BAL_NUM_JOKERS && s->n_jokers < CDB_BAL_MAX_JOKERS) {
                    s->jokers[s->n_jokers++] = item;
                    s->money -= price;
                    s->shop_bought |= (uint8_t)(1u << slot);
                    r_milli += 150;
                } else if (item > CDB_BAL_NUM_JOKERS) {
                    int cat = (int)(item - 17);
                    if (cat >= 0 && cat < 9 && s->hand_levels[cat] < 10) s->hand_levels[cat]++;
                    s->money -= price;
                    s->shop_bought |= (uint8_t)(1u << slot);
                    r_milli += 100;
                }
            }
        } else if (act == 13 && s->n_jokers > 0) {
            /* Sell leftmost Joker for $3 */
            for (int i = 1; i < s->n_jokers; i++) s->jokers[i - 1] = s->jokers[i];
            s->jokers[--s->n_jokers] = 0;
            s->money += 3;
        } else if (act == 14 && s->money >= 5) {
            s->money -= 5;
            cdb_bal_roll_shop(s);
        } else if (act == 15) {
            /* Advance to Next Blind */
            s->blind_idx++;
            if (s->blind_idx >= 3) { s->blind_idx = 0; s->ante++; }
            cdb_bal_start_blind(s);
        }
    }
    return r_milli;
}

/* ---- Slay the Spire Step ---- */
CDB_HD int32_t cdb_sts_deal_enemy(CDeckBuilderState* s, int base_dmg, int str_mult) {
    int dmg = base_dmg + (int)s->sts_strength * str_mult;
    if (dmg < 0) dmg = 0;
    if (s->sts_weak > 0) dmg = (dmg * 3) / 4;
    if (s->enemy_vuln > 0) dmg = (dmg * 3) / 2;
    int blk = (int)s->enemy_block;
    if (blk >= dmg) { s->enemy_block = (int16_t)(blk - dmg); return 0; }
    dmg -= blk;
    s->enemy_block = 0;
    int dealt = dmg > s->enemy_hp ? s->enemy_hp : dmg;
    s->enemy_hp = (int16_t)(s->enemy_hp - dealt);
    return dealt * 12; /* Shaped combat damage reward */
}

CDB_HD int32_t cdb_sts_deal_player(CDeckBuilderState* s, int base_dmg) {
    int dmg = base_dmg + (int)s->enemy_str;
    if (dmg < 0) dmg = 0;
    if (s->enemy_weak > 0) dmg = (dmg * 3) / 4;
    if (s->sts_vulnerable > 0) dmg = (dmg * 3) / 2;
    /* Flame barrier thorns! */
    if (s->sts_flame_barrier > 0 && s->enemy_hp > 0) {
        int th = s->sts_flame_barrier;
        s->enemy_hp = (int16_t)(s->enemy_hp > th ? s->enemy_hp - th : 0);
    }
    int blk = (int)s->sts_block;
    if (blk >= dmg) { s->sts_block = (int16_t)(blk - dmg); return 0; }
    dmg -= blk;
    s->sts_block = 0;
    int lost = dmg > s->sts_hp ? s->sts_hp : dmg;
    s->sts_hp = (int16_t)(s->sts_hp - lost);
    return -(lost * 18);
}

CDB_HD int32_t cdb_sts_step(CDeckBuilderState* s, int act) {
    int32_t r_milli = 0;

    if (s->phase == 0) {
        if (act < 10 && act < s->hand_size) {
            uint8_t deck_idx = s->hand[act];
            uint8_t cid = s->deck[deck_idx];
            int cost = cdb_sts_card_cost(cid);
            if (cost <= (int)s->sts_energy) {
                s->sts_energy = (uint8_t)(s->sts_energy - cost);
                /* Remove from hand, move to discard (or exhaust for powers) */
                int exhaust = (cid == 9 || cid == 10 || cid == 15);
                s->sts_pile[deck_idx] = exhaust ? 3 : 2;
                for (int i = act + 1; i < s->hand_size; i++) s->hand[i - 1] = s->hand[i];
                s->hand_size--;

                /* Card effects */
                if (cid == 0) r_milli += cdb_sts_deal_enemy(s, 6, 1);
                else if (cid == 1) s->sts_block = (int16_t)(s->sts_block + 5);
                else if (cid == 2) { r_milli += cdb_sts_deal_enemy(s, 8, 1); s->enemy_vuln += 2; }
                else if (cid == 3) { r_milli += cdb_sts_deal_enemy(s, 9, 1); cdb_sts_draw_cards(s, 1); }
                else if (cid == 4) { s->sts_block = (int16_t)(s->sts_block + 8); cdb_sts_draw_cards(s, 1); }
                else if (cid == 5) { r_milli += cdb_sts_deal_enemy(s, 5, 1); s->sts_block = (int16_t)(s->sts_block + 5); }
                else if (cid == 6) { r_milli += cdb_sts_deal_enemy(s, 5, 1); if (s->enemy_hp > 0) r_milli += cdb_sts_deal_enemy(s, 5, 1); }
                else if (cid == 7) r_milli += cdb_sts_deal_enemy(s, 14, 3);
                else if (cid == 8) r_milli += cdb_sts_deal_enemy(s, s->sts_block, 1);
                else if (cid == 9) s->sts_strength = (int8_t)(s->sts_strength + 2);
                else if (cid == 10) s->sts_metallicize = (uint8_t)(s->sts_metallicize + 3);
                else if (cid == 11) { r_milli += cdb_sts_deal_enemy(s, 12, 1); s->enemy_weak += 2; }
                else if (cid == 12) { s->sts_block = (int16_t)(s->sts_block + 12); s->sts_flame_barrier += 4; }
                else if (cid == 13) { s->sts_energy += 2; s->sts_hp = (int16_t)(s->sts_hp > 3 ? s->sts_hp - 3 : 1); }
                else if (cid == 14) r_milli += cdb_sts_deal_enemy(s, 32, 1);
                else if (cid == 15) s->sts_demon_form = (uint8_t)(s->sts_demon_form + 2);
            }
        } else if (act == 11 && s->sts_potions > 0) {
            /* Healing/Power Potion */
            s->sts_potions--;
            int heal = 20;
            s->sts_hp = (int16_t)(s->sts_hp + heal > s->sts_max_hp ? s->sts_max_hp : s->sts_hp + heal);
            s->sts_strength = (int8_t)(s->sts_strength + 1);
        } else if (act == 10) {
            /* END TURN: Metallicize -> Discard Hand -> Enemy Turn -> Start Next Turn */
            s->sts_block = (int16_t)(s->sts_block + s->sts_metallicize);
            for (int i = 0; i < s->hand_size; i++) s->sts_pile[s->hand[i]] = 2;
            s->hand_size = 0;

            /* Enemy executes telegraphed intent */
            s->enemy_block = 0;
            if (s->enemy_intent == 0) r_milli += cdb_sts_deal_player(s, s->enemy_val);
            else if (s->enemy_intent == 1) {
                r_milli += cdb_sts_deal_player(s, s->enemy_val);
                if (s->sts_hp > 0 && s->enemy_hp > 0) r_milli += cdb_sts_deal_player(s, s->enemy_val);
            } else if (s->enemy_intent == 2) {
                r_milli += cdb_sts_deal_player(s, s->enemy_val);
                s->enemy_block = (int16_t)(s->enemy_block + s->enemy_val);
            } else if (s->enemy_intent == 3) {
                s->enemy_str = (int8_t)(s->enemy_str + s->enemy_val);
            } else {
                r_milli += cdb_sts_deal_player(s, s->enemy_val);
                s->sts_weak += 1;
                s->sts_vulnerable += 1;
            }

            if (s->sts_hp <= 0) {
                s->terminal = 1;
                s->won = 0;
                r_milli -= 2000;
                return r_milli;
            }

            /* Tick buffs/debuffs & start next player turn */
            if (s->sts_vulnerable > 0) s->sts_vulnerable--;
            if (s->sts_weak > 0) s->sts_weak--;
            if (s->enemy_vuln > 0) s->enemy_vuln--;
            if (s->enemy_weak > 0) s->enemy_weak--;
            s->sts_block = 0;
            s->sts_flame_barrier = 0;
            s->sts_strength = (int8_t)(s->sts_strength + s->sts_demon_form);
            s->sts_energy = s->sts_max_energy;
            s->enemy_turn++;
            cdb_sts_roll_intent(s);
            cdb_sts_draw_cards(s, 5);
        }

        /* Check Enemy Defeated */
        if (s->enemy_hp <= 0 && !s->terminal) {
            s->total_score++;
            /* Ironclad Burning Blood relic: heal +6 HP after every combat! */
            s->sts_hp = (int16_t)(s->sts_hp + 6 > s->sts_max_hp ? s->sts_max_hp : s->sts_hp + 6);
            r_milli += 1500 + (int32_t)s->sts_floor * 200;
            if (s->sts_floor >= s->sts_max_floors) {
                s->terminal = 1;
                s->won = 1;
                r_milli += 5000;
            } else {
                s->phase = 1;
                s->sts_is_rest = (s->sts_floor == 3 || s->sts_floor == 7) ? 1 : 0;
                for (int i = 0; i < 3; i++) {
                    s->sts_rewards[i] = (uint8_t)(3 + (cdb_xorshift32(&s->rng) % 13u)); /* Draftable cards 3..15 */
                }
            }
        }
    } else {
        /* REWARD / REST SITE PHASE */
        if (s->sts_is_rest) {
            if (act == 12) {
                int heal = (s->sts_max_hp * 3) / 10;
                s->sts_hp = (int16_t)(s->sts_hp + heal > s->sts_max_hp ? s->sts_max_hp : s->sts_hp + heal);
            } else if (act == 13) {
                if (s->sts_potions < 3) s->sts_potions++;
                else s->sts_max_hp = (int16_t)(s->sts_max_hp + 6);
            }
        } else if (act >= 12 && act <= 14 && s->sts_deck_len < CDB_STS_MAX_DECK) {
            s->deck[s->sts_deck_len++] = s->sts_rewards[act - 12];
        }
        s->sts_floor++;
        cdb_sts_start_floor(s);
    }
    return r_milli;
}

CDB_HD float cdb_step(CDeckBuilderState* s, int action) {
    if (s->terminal) return 0.0f;
    uint32_t mask = s->legal_mask;
    if (action < 0 || action >= CDB_NUM_ACTIONS || !(mask & (1u << action))) {
        action = mask ? cdb_ctz32(mask) : 0;
    }

    int32_t r_milli = 0;
    if (s->task_id == CDB_TASK_BALATRO || s->task_id == CDB_TASK_BALATRO_HARD) {
        r_milli = cdb_bal_step(s, action);
    } else {
        r_milli = cdb_sts_step(s, action);
    }

    s->step_count++;
    if (!s->terminal && s->step_count >= s->max_steps) {
        s->terminal = 1;
        s->won = 0;
    }
    s->ep_return_milli += r_milli;
    s->legal_mask = cdb_compute_legal_mask(s);
    return (float)r_milli * 0.001f;
}

CDB_HD void cdb_write_obs_f32(const CDeckBuilderState* s, float* out) {
    for (int i = 0; i < CDB_OBS_SIZE; i++) out[i] = 0.0f;

    out[0 + (s->task_id & 3)] = 1.0f;
    out[4] = (float)s->phase;
    out[5] = (float)s->step_count / (float)CDB_MAX_STEPS;

    if (s->task_id == CDB_TASK_BALATRO || s->task_id == CDB_TASK_BALATRO_HARD) {
        out[6]  = (float)s->ante / 8.0f;
        out[7]  = (float)s->blind_idx / 2.0f;
        out[8]  = (float)s->hands_left / 4.0f;
        out[9]  = (float)s->discards_left / 3.0f;
        out[10] = (float)s->chips_scored / (float)(s->chips_target ? s->chips_target : 1);
        if (out[10] > 2.0f) out[10] = 2.0f;
        out[11] = (float)s->chips_target / 50000.0f;
        out[12] = (float)s->money / 50.0f;
        out[13] = (float)s->n_jokers / 5.0f;
        out[14] = (float)s->green_mult / 20.0f;
        /* 8 hand cards x 8 features = 64 floats (indices 16..79) */
        for (int i = 0; i < s->hand_size && i < 8; i++) {
            int b = 16 + i * 8;
            uint8_t c = s->hand[i];
            int rank = c % 13, suit = c / 13;
            out[b + 0] = 1.0f;
            out[b + 1] = (float)rank / 12.0f;
            out[b + 2 + suit] = 1.0f;
            out[b + 6] = ((s->selected_mask >> i) & 1u) ? 1.0f : 0.0f;
            out[b + 7] = (float)cdb_bal_card_chips(c) / 11.0f;
        }
        /* Active jokers (5 x 16 = 80? compact: 16-dim multi-hot at 80..95) */
        for (int j = 0; j < s->n_jokers; j++) {
            int jid = (int)s->jokers[j] - 1;
            if (jid >= 0 && jid < 16) out[80 + jid] += 1.0f;
        }
        /* Hand levels (9 floats at 96..104) */
        for (int c = 0; c < 9; c++) out[96 + c] = (float)s->hand_levels[c] * 0.1f;
        /* Shop offers (3 x 2 = 6 floats at 105..110) */
        for (int i = 0; i < 3; i++) {
            out[105 + i * 2]     = ((s->shop_bought >> i) & 1u) ? 0.0f : 1.0f;
            out[105 + i * 2 + 1] = (float)s->shop_items[i] / 25.0f;
        }
    } else {
        /* Slay the Spire Observation */
        out[6]  = (float)s->sts_floor / 10.0f;
        out[7]  = (float)s->sts_hp / (float)(s->sts_max_hp ? s->sts_max_hp : 1);
        out[8]  = (float)s->sts_block / 40.0f;
        out[9]  = (float)s->sts_energy / 5.0f;
        out[10] = (float)s->sts_strength / 10.0f;
        out[11] = (float)s->sts_vulnerable / 5.0f;
        out[12] = (float)s->sts_weak / 5.0f;
        out[13] = (float)s->sts_metallicize / 9.0f;
        out[14] = (float)s->sts_demon_form / 6.0f;
        out[15] = (float)s->sts_potions / 3.0f;
        /* Enemy stats (16..27) */
        out[16] = (float)s->enemy_hp / (float)(s->enemy_max_hp ? s->enemy_max_hp : 1);
        out[17] = (float)s->enemy_block / 40.0f;
        out[18] = (float)s->enemy_str / 10.0f;
        out[19] = (float)s->enemy_vuln / 5.0f;
        out[20] = (float)s->enemy_weak / 5.0f;
        out[21 + (s->enemy_intent % 5)] = 1.0f;
        out[26] = (float)s->enemy_val / 35.0f;
        out[27] = (float)s->sts_is_rest;
        /* Hand cards: up to 10 cards x 16 one-hot = 160 floats (indices 32..191) */
        for (int i = 0; i < s->hand_size && i < 10; i++) {
            uint8_t cid = s->deck[s->hand[i]] & 15;
            out[32 + i * 16 + cid] = 1.0f;
        }
        /* Reward offers (3 floats at 192..194) */
        for (int i = 0; i < 3; i++) out[192 + i] = (float)s->sts_rewards[i] / 16.0f;
    }

    /* Legal Action Mask (16 floats at 208..223) */
    for (int a = 0; a < CDB_NUM_ACTIONS; a++) {
        out[208 + a] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

#ifdef CDB_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void cdb_write_obs_bf16(const CDeckBuilderState* s, __nv_bfloat16* out) {
    float tmp[CDB_OBS_SIZE];
    cdb_write_obs_f32(s, tmp);
    for (int i = 0; i < CDB_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CDB_ENV_H */
