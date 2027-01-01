#ifndef CC_ENV_H
#define CC_ENV_H

#include "cc_types.h"
#include "cc_poker_eval.h"

/* ============================================================================
 * Pure-C / CUDA OpenSpiel & RLCard Card Game Suite:
 *   0. Kuhn Poker (exact OpenSpiel rules)
 *   1. Leduc Hold'em (exact OpenSpiel rules)
 *   2. Heads-Up No-Limit Texas Hold'em (52 cards, 100 BB, PTX 7-card bitmask eval)
 *   3. 2-Player Cooperative Hanabi (exact DeepMind HLE / OpenSpiel rules)
 * ============================================================================ */

CC_HD void cc_push_hist(CCardsState* s, uint8_t p, uint8_t act) {
    uint8_t entry = (uint8_t)(((p & 1u) << 5) | (act & 31u));
    if (s->hist_len < 12) {
        s->hist[s->hist_len++] = entry;
    } else {
        for (int i = 0; i < 11; i++) s->hist[i] = s->hist[i + 1];
        s->hist[11] = entry;
    }
}

CC_HD void cc_shuffle(uint8_t* arr, int n, uint32_t* rng) {
    for (int i = n - 1; i > 0; i--) {
        uint32_t j = cc_xorshift32(rng) % (uint32_t)(i + 1);
        uint8_t tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
    }
}

/* Compute exact legal action bitmask for s->cur_player */
CC_HD uint32_t cc_compute_legal_mask(const CCardsState* s) {
    if (s->terminal) return 0u;
    int p = s->cur_player;
    int opp = 1 - p;

    if (s->game_id == CC_GAME_KUHN) {
        return 0x3u; /* Pass/Fold (0) and Bet/Call (1) are always legal */
    }
    if (s->game_id == CC_GAME_LEDUC) {
        uint32_t mask = (1u << CC_LEDUC_CHECKCALL);
        if (s->street_bet[opp] > s->street_bet[p]) {
            mask |= (1u << CC_LEDUC_FOLD);
        }
        if (s->raises_round < 2) {
            mask |= (1u << CC_LEDUC_RAISE);
        }
        return mask;
    }
    if (s->game_id == CC_GAME_NLHE) {
        uint32_t mask = (1u << CC_NLHE_CHECKCALL);
        int to_call = (int)s->street_bet[opp] - (int)s->street_bet[p];
        if (to_call > 0) {
            mask |= (1u << CC_NLHE_FOLD);
        }
        /* Can raise if we have chips strictly beyond to_call AND opponent has chips left */
        if (s->stack[p] > to_call && s->stack[opp] > 0 && s->raises_round < 4) {
            mask |= (1u << CC_NLHE_ALLIN);
            int min_extra = to_call + (int)s->min_raise;
            if (s->stack[p] > min_extra) {
                mask |= (1u << CC_NLHE_BET_SMALL);
                mask |= (1u << CC_NLHE_BET_MED);
                mask |= (1u << CC_NLHE_BET_POT);
            }
        }
        return mask;
    }
    /* CC_GAME_HANABI */
    uint32_t mask = 0u;
    for (int i = 0; i < CC_HAN_HAND_SIZE; i++) {
        if (s->hand[p][i] != 255) {
            mask |= (1u << (CC_HAN_PLAY_BASE + i));
            if (s->info_tokens < CC_HAN_MAX_INFO) {
                mask |= (1u << (CC_HAN_DISCARD_BASE + i));
            }
        }
    }
    if (s->info_tokens > 0) {
        uint8_t opp_cols = 0, opp_rnks = 0;
        for (int i = 0; i < CC_HAN_HAND_SIZE; i++) {
            uint8_t c = s->hand[opp][i];
            if (c != 255) {
                opp_cols |= (uint8_t)(1u << (c / 5));
                opp_rnks |= (uint8_t)(1u << (c % 5));
            }
        }
        for (int c = 0; c < 5; c++) {
            if (opp_cols & (1u << c)) mask |= (1u << (CC_HAN_HINT_COL_BASE + c));
        }
        for (int r = 0; r < 5; r++) {
            if (opp_rnks & (1u << r)) mask |= (1u << (CC_HAN_HINT_RNK_BASE + r));
        }
    }
    return mask;
}

/* Built-in strong parametric poker opponent bot (used when self_play == 0) */
CC_HD int cc_poker_bot_action(CCardsState* s) {
    uint32_t mask = s->legal_mask;
    int p = s->cur_player;
    int opp = 1 - p;
    float u = cc_randf(&s->rng);

    if (s->game_id == CC_GAME_KUHN) {
        /* Near-Nash Kuhn strategy (alpha = 1/6) */
        int card = s->deck[p]; /* 0=J, 1=Q, 2=K */
        int facing_bet = (s->street_bet[opp] > s->street_bet[p]);
        if (!facing_bet) {
            if (card == 2) return (u < 0.75f) ? CC_KUHN_BET : CC_KUHN_PASS;
            if (card == 0) return (u < 0.25f) ? CC_KUHN_BET : CC_KUHN_PASS;
            return CC_KUHN_PASS;
        } else {
            if (card == 2) return CC_KUHN_BET;
            if (card == 1) return (u < 0.34f) ? CC_KUHN_BET : CC_KUHN_PASS;
            return CC_KUHN_PASS;
        }
    }
    if (s->game_id == CC_GAME_LEDUC) {
        int my_rank = s->deck[p] / 2; /* 0=J, 1=Q, 2=K */
        int pair = (s->round == 1 && my_rank == (s->deck[2] / 2));
        float str = pair ? 0.95f : (0.20f + 0.32f * (float)my_rank);
        int facing = (s->street_bet[opp] > s->street_bet[p]);
        if (str > 0.75f && (mask & (1u << CC_LEDUC_RAISE)) && u < 0.80f) return CC_LEDUC_RAISE;
        if (!facing) {
            if (str > 0.50f && (mask & (1u << CC_LEDUC_RAISE)) && u < 0.45f) return CC_LEDUC_RAISE;
            if (str < 0.25f && (mask & (1u << CC_LEDUC_RAISE)) && u < 0.15f) return CC_LEDUC_RAISE;
            return CC_LEDUC_CHECKCALL;
        } else {
            if (str > 0.45f || u < 0.20f) return CC_LEDUC_CHECKCALL;
            return (mask & (1u << CC_LEDUC_FOLD)) ? CC_LEDUC_FOLD : CC_LEDUC_CHECKCALL;
        }
    }
    /* CC_GAME_NLHE: hand-strength-aware TAG bot (100% integer comparisons -> bit-exact CPU == GPU!) */
    int n_board = (s->round == 0) ? 0 : (s->round + 2);
    int str = cc_nlhe_hand_strength_milli(s->deck[p * 2], s->deck[p * 2 + 1], &s->deck[4], n_board);
    int u1000 = (int)(cc_xorshift32(&s->rng) % 1000u);
    int to_call = (int)s->street_bet[opp] - (int)s->street_bet[p];

    if (to_call == 0) {
        if (str > 760 && (mask & (1u << CC_NLHE_BET_POT)) && u1000 < 600) return CC_NLHE_BET_POT;
        if (str > 580 && (mask & (1u << CC_NLHE_BET_MED)) && u1000 < 550) return CC_NLHE_BET_MED;
        if ((str > 480 || u1000 < 120) && (mask & (1u << CC_NLHE_BET_SMALL)) && u1000 < 350) return CC_NLHE_BET_SMALL;
        return CC_NLHE_CHECKCALL;
    } else {
        int denom = (int)s->pot + to_call;
        if (str > 860 && (mask & (1u << CC_NLHE_ALLIN)) && u1000 < 350) return CC_NLHE_ALLIN;
        if (str > 740 && (mask & (1u << CC_NLHE_BET_MED)) && u1000 < 450) return CC_NLHE_BET_MED;
        if (str * denom >= (to_call * 1000 + 80 * denom) || u1000 < 100) return CC_NLHE_CHECKCALL;
        return (mask & (1u << CC_NLHE_FOLD)) ? CC_NLHE_FOLD : CC_NLHE_CHECKCALL;
    }
}

/* Compute poker showdown payoff for player 0 (player 1 gets -payoff). */
CC_HD int cc_poker_showdown_p0(const CCardsState* s) {
    if (s->game_id == CC_GAME_KUHN) {
        int win = (s->deck[0] > s->deck[1]) ? 0 : 1;
        return (win == 0) ? (int)s->contrib[1] : -(int)s->contrib[0];
    }
    if (s->game_id == CC_GAME_LEDUC) {
        int r0 = s->deck[0] / 2, r1 = s->deck[1] / 2, rb = s->deck[2] / 2;
        int sc0 = (r0 == rb ? 10 : 0) + r0;
        int sc1 = (r1 == rb ? 10 : 0) + r1;
        if (sc0 == sc1) return 0;
        return (sc0 > sc1) ? (int)s->contrib[1] : -(int)s->contrib[0];
    }
    /* CC_GAME_NLHE: PTX 7-card bitmask evaluator! */
    uint8_t c0[7] = { s->deck[0], s->deck[1], s->deck[4], s->deck[5], s->deck[6], s->deck[7], s->deck[8] };
    uint8_t c1[7] = { s->deck[2], s->deck[3], s->deck[4], s->deck[5], s->deck[6], s->deck[7], s->deck[8] };
    uint32_t v0 = cc_eval_cards(c0, 7);
    uint32_t v1 = cc_eval_cards(c1, 7);
    if (v0 == v1) return 0;
    return (v0 > v1) ? (int)s->contrib[1] : -(int)s->contrib[0];
}

/* Execute ONE atomic move for s->cur_player (pure OpenSpiel 2-player transition).
 * Returns immediate reward for the active/hero perspective (poker: normalized payoff at terminal;
 * Hanabi: +1 per valid play, -score on 0 lives matching DeepMind HLE). */
CC_HD float cc_apply_move(CCardsState* s, int action, float* p0_payoff_out) {
    uint32_t mask = s->legal_mask;
    if (action < 0 || action >= CC_NUM_ACTIONS || !(mask & (1u << action))) {
        /* Project illegal action deterministically to lowest legal action */
        action = mask ? cc_ctz32(mask) : 0;
    }

    int p = s->cur_player;
    int opp = 1 - p;
    s->last_action = (uint8_t)action;
    cc_push_hist(s, (uint8_t)p, (uint8_t)action);

    if (s->game_id == CC_GAME_KUHN) {
        if (action == CC_KUHN_BET) {
            if (s->street_bet[opp] > s->street_bet[p]) {
                /* Call -> Showdown */
                s->street_bet[p] += 1; s->contrib[p] += 1; s->pot += 1;
                s->terminal = 1;
                int pay0 = cc_poker_showdown_p0(s);
                if (p0_payoff_out) *p0_payoff_out = (float)pay0;
                return 0.0f;
            } else {
                /* Bet */
                s->street_bet[p] += 1; s->contrib[p] += 1; s->pot += 1;
                s->acted_round++;
                s->cur_player = (uint8_t)opp;
                s->legal_mask = cc_compute_legal_mask(s);
                return 0.0f;
            }
        } else {
            /* Pass or Fold */
            if (s->street_bet[opp] > s->street_bet[p]) {
                /* Fold */
                s->terminal = 1;
                int pay0 = (p == 0) ? -(int)s->contrib[0] : (int)s->contrib[1];
                if (p0_payoff_out) *p0_payoff_out = (float)pay0;
                return 0.0f;
            } else if (s->acted_round >= 1) {
                /* Check-Check -> Showdown */
                s->terminal = 1;
                int pay0 = cc_poker_showdown_p0(s);
                if (p0_payoff_out) *p0_payoff_out = (float)pay0;
                return 0.0f;
            } else {
                s->acted_round++;
                s->cur_player = (uint8_t)opp;
                s->legal_mask = cc_compute_legal_mask(s);
                return 0.0f;
            }
        }
    }

    if (s->game_id == CC_GAME_LEDUC) {
        int bet_sz = (s->round == 0) ? 2 : 4;
        if (action == CC_LEDUC_FOLD) {
            s->terminal = 1;
            int pay0 = (p == 0) ? -(int)s->contrib[0] : (int)s->contrib[1];
            if (p0_payoff_out) *p0_payoff_out = (float)pay0;
            return 0.0f;
        }
        int round_over = 0;
        if (action == CC_LEDUC_CHECKCALL) {
            int to_call = (int)s->street_bet[opp] - (int)s->street_bet[p];
            if (to_call > 0) {
                s->street_bet[p] += (int16_t)to_call;
                s->contrib[p]    += (int16_t)to_call;
                s->pot           += (int16_t)to_call;
                round_over = 1;
            } else if (s->acted_round >= 1) {
                round_over = 1;
            } else {
                s->acted_round++;
                s->cur_player = (uint8_t)opp;
            }
        } else { /* CC_LEDUC_RAISE */
            int to_call = (int)s->street_bet[opp] - (int)s->street_bet[p];
            int add = to_call + bet_sz;
            s->street_bet[p] += (int16_t)add;
            s->contrib[p]    += (int16_t)add;
            s->pot           += (int16_t)add;
            s->raises_round++;
            s->acted_round++;
            s->cur_player = (uint8_t)opp;
        }
        if (round_over) {
            if (s->round == 0) {
                s->round = 1;
                s->street_bet[0] = 0; s->street_bet[1] = 0;
                s->raises_round = 0; s->acted_round = 0;
                s->cur_player = 0;
            } else {
                s->terminal = 1;
                int pay0 = cc_poker_showdown_p0(s);
                if (p0_payoff_out) *p0_payoff_out = (float)pay0;
                return 0.0f;
            }
        }
        s->legal_mask = cc_compute_legal_mask(s);
        return 0.0f;
    }

    if (s->game_id == CC_GAME_NLHE) {
        if (action == CC_NLHE_FOLD) {
            s->terminal = 1;
            int pay0 = (p == 0) ? -(int)s->contrib[0] : (int)s->contrib[1];
            if (p0_payoff_out) *p0_payoff_out = (float)pay0;
            return 0.0f;
        }
        int to_call = (int)s->street_bet[opp] - (int)s->street_bet[p];
        int round_over = 0;
        if (action == CC_NLHE_CHECKCALL) {
            int pay = (to_call < (int)s->stack[p]) ? to_call : (int)s->stack[p];
            s->street_bet[p] += (int16_t)pay;
            s->contrib[p]    += (int16_t)pay;
            s->stack[p]      -= (int16_t)pay;
            s->pot           += (int16_t)pay;
            /* Street closes on call after facing bet (except preflop SB limp -> BB gets option),
             * or on check-check (acted_round >= 1). */
            if (s->acted_round >= 1) {
                round_over = 1;
            } else {
                s->acted_round++;
                s->cur_player = (uint8_t)opp;
            }
        } else {
            int eff_pot = (int)s->pot + to_call;
            int raise_amt = (int)s->min_raise;
            if (action == CC_NLHE_BET_SMALL) {
                int r = eff_pot / 3;
                if (r > raise_amt) raise_amt = r;
            } else if (action == CC_NLHE_BET_MED) {
                int r = (eff_pot * 2) / 3;
                if (r > raise_amt) raise_amt = r;
            } else if (action == CC_NLHE_BET_POT) {
                int r = eff_pot;
                if (r > raise_amt) raise_amt = r;
            } else { /* ALL-IN */
                raise_amt = (int)s->stack[p] - to_call;
            }
            int add = to_call + raise_amt;
            int max_add = (int)s->stack[p];
            if (max_add > to_call + (int)s->stack[opp]) max_add = to_call + (int)s->stack[opp];
            if (add > max_add) add = max_add;
            if (add < to_call) add = to_call;
            int actual_raise = add - to_call;
            if (actual_raise > (int)s->min_raise) s->min_raise = (int16_t)actual_raise;
            s->street_bet[p] += (int16_t)add;
            s->contrib[p]    += (int16_t)add;
            s->stack[p]      -= (int16_t)add;
            s->pot           += (int16_t)add;
            s->raises_round++;
            s->acted_round++;
            s->cur_player = (uint8_t)opp;
        }
        if (round_over) {
            /* If either player is all-in, fast-forward straight to River showdown! */
            if (s->round >= 3 || s->stack[0] == 0 || s->stack[1] == 0) {
                s->round = 3;
                s->terminal = 1;
                int pay0 = cc_poker_showdown_p0(s);
                if (p0_payoff_out) *p0_payoff_out = (float)pay0;
                return 0.0f;
            }
            s->round++;
            s->street_bet[0] = 0; s->street_bet[1] = 0;
            s->min_raise = CC_NLHE_BB;
            s->raises_round = 0; s->acted_round = 0;
            /* Postflop: BB (seat 1) acts first! */
            s->cur_player = 1;
        }
        s->legal_mask = cc_compute_legal_mask(s);
        return 0.0f;
    }

    /* CC_GAME_HANABI (2-player cooperative) */
    float reward = 0.0f;
    if (action < 5) {
        /* Discard slot */
        int slot = action;
        uint8_t card = s->hand[p][slot];
        if (card < 25) s->discard_cnt[card]++;
        if (s->info_tokens < CC_HAN_MAX_INFO) s->info_tokens++;
        /* Shift remaining cards down & draw if deck has cards */
        for (int i = slot; i < CC_HAN_HAND_SIZE - 1; i++) {
            s->hand[p][i]     = s->hand[p][i + 1];
            s->know_col[p][i] = s->know_col[p][i + 1];
            s->know_rnk[p][i] = s->know_rnk[p][i + 1];
        }
        if (s->deck_pos < CC_HAN_DECK_SIZE) {
            s->hand[p][CC_HAN_HAND_SIZE - 1]     = s->deck[s->deck_pos++];
            s->know_col[p][CC_HAN_HAND_SIZE - 1] = 0x1Fu;
            s->know_rnk[p][CC_HAN_HAND_SIZE - 1] = 0x1Fu;
            if (s->deck_pos == CC_HAN_DECK_SIZE) s->final_turns = 2;
        } else {
            s->hand[p][CC_HAN_HAND_SIZE - 1]     = 255;
            s->know_col[p][CC_HAN_HAND_SIZE - 1] = 0;
            s->know_rnk[p][CC_HAN_HAND_SIZE - 1] = 0;
        }
    } else if (action < 10) {
        /* Play slot */
        int slot = action - 5;
        uint8_t card = s->hand[p][slot];
        int col = card / 5;
        int rnk = card % 5;
        if (card < 25 && s->fireworks[col] == (uint8_t)rnk) {
            s->fireworks[col]++;
            s->score++;
            reward = 1.0f;
            if (rnk == 4 && s->info_tokens < CC_HAN_MAX_INFO) {
                s->info_tokens++; /* Bonus info token on completing a 5! */
            }
        } else {
            if (card < 25) s->discard_cnt[card]++;
            if (s->life_tokens > 0) s->life_tokens--;
            if (s->life_tokens == 0) {
                /* Official HLE rule: bombing out zeroes the entire score */
                reward = -(float)s->score;
                s->score = 0;
            }
        }
        for (int i = slot; i < CC_HAN_HAND_SIZE - 1; i++) {
            s->hand[p][i]     = s->hand[p][i + 1];
            s->know_col[p][i] = s->know_col[p][i + 1];
            s->know_rnk[p][i] = s->know_rnk[p][i + 1];
        }
        if (s->deck_pos < CC_HAN_DECK_SIZE) {
            s->hand[p][CC_HAN_HAND_SIZE - 1]     = s->deck[s->deck_pos++];
            s->know_col[p][CC_HAN_HAND_SIZE - 1] = 0x1Fu;
            s->know_rnk[p][CC_HAN_HAND_SIZE - 1] = 0x1Fu;
            if (s->deck_pos == CC_HAN_DECK_SIZE) s->final_turns = 2;
        } else {
            s->hand[p][CC_HAN_HAND_SIZE - 1]     = 255;
            s->know_col[p][CC_HAN_HAND_SIZE - 1] = 0;
            s->know_rnk[p][CC_HAN_HAND_SIZE - 1] = 0;
        }
    } else if (action < 15) {
        /* Hint Color to partner */
        int col = action - 10;
        uint8_t bit = (uint8_t)(1u << col);
        if (s->info_tokens > 0) s->info_tokens--;
        for (int i = 0; i < CC_HAN_HAND_SIZE; i++) {
            uint8_t c = s->hand[opp][i];
            if (c != 255) {
                if ((c / 5) == col) s->know_col[opp][i] = bit;
                else s->know_col[opp][i] &= (uint8_t)(~bit);
            }
        }
    } else {
        /* Hint Rank to partner */
        int rnk = action - 15;
        uint8_t bit = (uint8_t)(1u << rnk);
        if (s->info_tokens > 0) s->info_tokens--;
        for (int i = 0; i < CC_HAN_HAND_SIZE; i++) {
            uint8_t c = s->hand[opp][i];
            if (c != 255) {
                if ((c % 5) == rnk) s->know_rnk[opp][i] = bit;
                else s->know_rnk[opp][i] &= (uint8_t)(~bit);
            }
        }
    }

    if (s->final_turns != 255 && s->final_turns > 0) {
        s->final_turns--;
    }
    if (s->life_tokens == 0 || s->score == 25 || s->final_turns == 0 || s->step_count >= 120) {
        s->terminal = 1;
        s->success = (s->score >= 15) ? 1 : 0;
        s->legal_mask = 0u;
    } else {
        s->cur_player = (uint8_t)opp;
        s->legal_mask = cc_compute_legal_mask(s);
    }
    return reward;
}

/* Reset state for a new hand / episode (iterative, zero recursion) */
CC_HD void cc_reset(CCardsState* s, int game_id, uint32_t seed, int self_play) {
    uint32_t rng = seed ? seed : 0x9e3779b9u;
    for (int attempt = 0; attempt < 16; attempt++) {
        memset(s, 0, sizeof(CCardsState));
        s->rng = rng;
        s->game_id = (uint8_t)((game_id >= 0 && game_id < CC_NUM_GAMES) ? game_id : CC_GAME_NLHE);
        s->self_play = (uint8_t)(self_play ? 1 : 0);
        s->last_action = 255;
        s->final_turns = 255;

        if (s->game_id == CC_GAME_KUHN) {
            s->deck[0] = 0; s->deck[1] = 1; s->deck[2] = 2;
            cc_shuffle(s->deck, 3, &s->rng);
            s->contrib[0] = 1; s->contrib[1] = 1;
            s->pot = 2;
            s->cur_player = 0;
            s->hero_seat = (uint8_t)(cc_xorshift32(&s->rng) & 1u);
        } else if (s->game_id == CC_GAME_LEDUC) {
            for (int i = 0; i < 6; i++) s->deck[i] = (uint8_t)i;
            cc_shuffle(s->deck, 6, &s->rng);
            s->contrib[0] = 1; s->contrib[1] = 1;
            s->pot = 2;
            s->cur_player = 0;
            s->hero_seat = (uint8_t)(cc_xorshift32(&s->rng) & 1u);
        } else if (s->game_id == CC_GAME_NLHE) {
            for (int i = 0; i < 52; i++) s->deck[i] = (uint8_t)i;
            /* Partial Fisher-Yates: we only ever need the first 9 cards (4 hole + 5 board)! */
            for (int i = 0; i < 9; i++) {
                uint32_t j = (uint32_t)i + (cc_xorshift32(&s->rng) % (uint32_t)(52 - i));
                uint8_t tmp = s->deck[i];
                s->deck[i] = s->deck[j];
                s->deck[j] = tmp;
            }
            s->stack[0] = CC_NLHE_STACK - CC_NLHE_SB; /* Seat 0 = Button / SB */
            s->stack[1] = CC_NLHE_STACK - CC_NLHE_BB; /* Seat 1 = BB */
            s->contrib[0] = CC_NLHE_SB; s->contrib[1] = CC_NLHE_BB;
            s->street_bet[0] = CC_NLHE_SB; s->street_bet[1] = CC_NLHE_BB;
            s->pot = CC_NLHE_SB + CC_NLHE_BB;
            s->min_raise = CC_NLHE_BB;
            s->cur_player = 0; /* Preflop SB/Button acts first */
            s->hero_seat = (uint8_t)(cc_xorshift32(&s->rng) & 1u);
        } else {
            /* CC_GAME_HANABI: 5 colors x [0,0,0, 1,1, 2,2, 3,3, 4] = 50 cards */
            static const uint8_t rank_copies[10] = { 0, 0, 0, 1, 1, 2, 2, 3, 3, 4 };
            int pos = 0;
            for (int c = 0; c < 5; c++) {
                for (int k = 0; k < 10; k++) {
                    s->deck[pos++] = (uint8_t)(c * 5 + rank_copies[k]);
                }
            }
            cc_shuffle(s->deck, CC_HAN_DECK_SIZE, &s->rng);
            s->deck_pos = 0;
            for (int p = 0; p < 2; p++) {
                for (int i = 0; i < CC_HAN_HAND_SIZE; i++) {
                    s->hand[p][i] = s->deck[s->deck_pos++];
                    s->know_col[p][i] = 0x1Fu;
                    s->know_rnk[p][i] = 0x1Fu;
                }
            }
            s->info_tokens = CC_HAN_MAX_INFO;
            s->life_tokens = CC_HAN_MAX_LIFE;
            s->cur_player = 0;
            s->hero_seat = 0;
        }

        s->legal_mask = cc_compute_legal_mask(s);

        /* In poker hero-vs-bot mode, if bot acts first (hero_seat == 1), execute bot's opening move */
        if (s->game_id != CC_GAME_HANABI && !s->self_play) {
            while (!s->terminal && s->cur_player != s->hero_seat) {
                int bot_act = cc_poker_bot_action(s);
                float pay0 = 0.0f;
                cc_apply_move(s, bot_act, &pay0);
            }
        }
        if (!s->terminal) return;
        rng = cc_xorshift32(&s->rng);
    }
}

/* Step RL environment by 1 agent decision.
 * For poker (self_play == 0): executes Hero's move, then automatically plays Bot's response(s)
 * until it's Hero's turn again or hand terminates; returns Hero's net profit (normalized by BB/ante).
 * For Hanabi (or self_play == 1): executes cur_player's move and advances to next seat. */
CC_HD float cc_step(CCardsState* s, int action) {
    if (s->terminal) return 0.0f;
    s->step_count++;

    float pay0 = 0.0f;
    float reward = cc_apply_move(s, action, &pay0);

    if (s->game_id == CC_GAME_HANABI) {
        float r = reward * 0.04f; /* Scale 0..25 score cleanly to 0..1 episode return */
        s->ep_return += r;
        return r;
    }

    if (!s->self_play) {
        while (!s->terminal && s->cur_player != s->hero_seat) {
            int bot_act = cc_poker_bot_action(s);
            cc_apply_move(s, bot_act, &pay0);
        }
    }

    if (s->terminal) {
        float hero_pay = (s->hero_seat == 0) ? pay0 : -pay0;
        float norm = (s->game_id == CC_GAME_NLHE) ? (1.0f / 100.0f)
                   : (s->game_id == CC_GAME_LEDUC ? (1.0f / 13.0f) : 0.5f);
        reward = hero_pay * norm;
        s->success = (hero_pay > 0.0f) ? 1 : 0;
        s->score = (uint8_t)(hero_pay > 0.0f ? 1 : 0);
        s->ep_return += reward;
        return reward;
    }
    return 0.0f;
}

/* Write rich 192-float egocentric observation for s->cur_player (0-padded). */
CC_HD void cc_write_obs(const CCardsState* s, float* obs) {
    for (int i = 0; i < CC_OBS_SIZE; i++) obs[i] = 0.0f;
    int p = s->cur_player;
    int opp = 1 - p;

    if (s->game_id == CC_GAME_HANABI) {
        /* [0..49]: Partner's 5 visible cards (5 x [5 color + 5 rank]) */
        for (int i = 0; i < 5; i++) {
            uint8_t c = s->hand[opp][i];
            if (c < 25) {
                obs[i * 10 + (c / 5)] = 1.0f;
                obs[i * 10 + 5 + (c % 5)] = 1.0f;
            }
        }
        /* [50..99]: Own 5 cards knowledge bitmasks (5 x [5 possible colors + 5 possible ranks]) */
        for (int i = 0; i < 5; i++) {
            uint8_t kc = s->know_col[p][i];
            uint8_t kr = s->know_rnk[p][i];
            for (int b = 0; b < 5; b++) {
                obs[50 + i * 10 + b]     = (kc & (1u << b)) ? 1.0f : 0.0f;
                obs[50 + i * 10 + 5 + b] = (kr & (1u << b)) ? 1.0f : 0.0f;
            }
        }
        /* [100..129]: Fireworks 5 colors x 6 levels (0..5) one-hot */
        for (int c = 0; c < 5; c++) {
            int f = s->fireworks[c];
            if (f <= 5) obs[100 + c * 6 + f] = 1.0f;
        }
        /* [130..154]: Discard pile normalized counts (25 cards) */
        for (int i = 0; i < 25; i++) {
            int max_c = ((i % 5) == 0) ? 3 : (((i % 5) == 4) ? 1 : 2);
            obs[130 + i] = (float)s->discard_cnt[i] / (float)max_c;
        }
        /* [155..171]: Global tokens & deck & partner knowledge summary */
        obs[155] = (float)s->info_tokens / (float)CC_HAN_MAX_INFO;
        obs[156] = (float)s->life_tokens / (float)CC_HAN_MAX_LIFE;
        obs[157] = (float)(CC_HAN_DECK_SIZE - s->deck_pos) / (float)CC_HAN_DECK_SIZE;
        obs[158] = (float)s->score / 25.0f;
        obs[159] = (s->final_turns != 255) ? 1.0f : 0.0f;
        /* Partner's own known-exact flags (5 x 2) so agent avoids redundant hints! */
        for (int i = 0; i < 5; i++) {
            obs[160 + i * 2]     = (cc_popc32(s->know_col[opp][i]) == 1) ? 1.0f : 0.0f;
            obs[160 + i * 2 + 1] = (cc_popc32(s->know_rnk[opp][i]) == 1) ? 1.0f : 0.0f;
        }
        /* [172..191]: Exact 20-bit legal action mask */
        for (int a = 0; a < CC_NUM_ACTIONS; a++) {
            obs[172 + a] = (s->legal_mask & (1u << a)) ? 1.0f : 0.0f;
        }
        return;
    }

    if (s->game_id == CC_GAME_NLHE) {
        /* [0..51]: Own 2 hole cards one-hot */
        obs[s->deck[p * 2]] = 1.0f;
        obs[s->deck[p * 2 + 1]] = 1.0f;
        /* [52..103]: Revealed community board cards one-hot */
        int n_board = (s->round == 0) ? 0 : (s->round + 2);
        for (int i = 0; i < n_board; i++) {
            obs[52 + s->deck[4 + i]] = 1.0f;
        }
        /* [104..107]: Street one-hot */
        obs[104 + (s->round & 3)] = 1.0f;
        /* [108..119]: Stacks, pot, to-call, pot-odds, position, hand strength */
        int to_call = (int)s->street_bet[opp] - (int)s->street_bet[p];
        obs[108] = (float)s->pot / 200.0f;
        obs[109] = (float)s->stack[p] / 100.0f;
        obs[110] = (float)s->stack[opp] / 100.0f;
        obs[111] = (float)to_call / 100.0f;
        obs[112] = (to_call > 0) ? ((float)to_call / (float)(s->pot + to_call)) : 0.0f;
        obs[113] = (float)s->contrib[p] / 100.0f;
        obs[114] = (float)s->contrib[opp] / 100.0f;
        obs[115] = (float)p; /* 0 = Button/SB, 1 = BB */
        obs[116] = (float)s->raises_round / 4.0f;
        obs[117] = (float)s->min_raise / 100.0f;
        obs[118] = (float)cc_nlhe_hand_strength_milli(s->deck[p * 2], s->deck[p * 2 + 1], &s->deck[4], n_board) * 0.001f;
        /* [120..167]: Last 8 actions encoded as (who_is_me, action_onehot[6])? Pack 8 x 6 = 48 */
        int start = (s->hist_len > 8) ? (s->hist_len - 8) : 0;
        for (int i = start; i < s->hist_len; i++) {
            int slot = i - start;
            uint8_t h = s->hist[i];
            int act = h & 31;
            int actor = (h >> 5) & 1;
            if (act < 6) obs[120 + slot * 6 + act] = (actor == p) ? 1.0f : -1.0f;
        }
        /* [172..191]: Legal action mask */
        for (int a = 0; a < CC_NUM_ACTIONS; a++) {
            obs[172 + a] = (s->legal_mask & (1u << a)) ? 1.0f : 0.0f;
        }
        return;
    }

    /* CC_GAME_KUHN and CC_GAME_LEDUC */
    if (s->game_id == CC_GAME_KUHN) {
        obs[s->deck[p]] = 1.0f; /* 0..2: J/Q/K */
        obs[10] = (float)p;
        obs[11] = (float)s->pot / 4.0f;
        obs[12] = (float)(s->street_bet[opp] - s->street_bet[p]);
    } else {
        /* Leduc */
        obs[s->deck[p] / 2] = 1.0f; /* Private rank J/Q/K */
        if (s->round >= 1) {
            obs[3 + (s->deck[2] / 2)] = 1.0f; /* Public board rank */
            obs[6] = ((s->deck[p] / 2) == (s->deck[2] / 2)) ? 1.0f : 0.0f; /* Pair indicator */
        }
        obs[7] = (float)s->round;
        obs[10] = (float)p;
        obs[11] = (float)s->pot / 26.0f;
        obs[12] = (float)(s->street_bet[opp] - s->street_bet[p]) / 4.0f;
        obs[13] = (float)s->raises_round / 2.0f;
    }
    /* Betting history [20..55]: up to 12 actions x 3 */
    for (int i = 0; i < s->hist_len && i < 12; i++) {
        uint8_t h = s->hist[i];
        int act = h & 31;
        int actor = (h >> 5) & 1;
        if (act < 3) obs[20 + i * 3 + act] = (actor == p) ? 1.0f : -1.0f;
    }
    /* [172..191]: Legal action mask */
    for (int a = 0; a < CC_NUM_ACTIONS; a++) {
        obs[172 + a] = (s->legal_mask & (1u << a)) ? 1.0f : 0.0f;
    }
}

#if defined(__CUDACC__) && defined(CC_GPU_BUILD)
#include <cuda_bf16.h>
/* Zero-local-memory direct BF16 observation writer (24x uint4 zero clears + sparse writes!) */
__device__ __forceinline__ void cc_write_obs_bf16(const CCardsState* s, __nv_bfloat16* dst) {
    /* Zero all 192 bf16 values (384 bytes = 24 x uint4) */
    uint4 z = make_uint4(0u, 0u, 0u, 0u);
    uint4* dst4 = reinterpret_cast<uint4*>(dst);
    #pragma unroll
    for (int i = 0; i < 24; i++) dst4[i] = z;

    const __nv_bfloat16 one = __float2bfloat16_rn(1.0f);
    const __nv_bfloat16 neg = __float2bfloat16_rn(-1.0f);
    int p = s->cur_player;
    int opp = 1 - p;

    if (s->game_id == CC_GAME_HANABI) {
        for (int i = 0; i < 5; i++) {
            uint8_t c = s->hand[opp][i];
            if (c < 25) {
                dst[i * 10 + (c / 5)] = one;
                dst[i * 10 + 5 + (c % 5)] = one;
            }
            uint8_t kc = s->know_col[p][i];
            uint8_t kr = s->know_rnk[p][i];
            for (int b = 0; b < 5; b++) {
                if (kc & (1u << b)) dst[50 + i * 10 + b] = one;
                if (kr & (1u << b)) dst[50 + i * 10 + 5 + b] = one;
            }
        }
        for (int c = 0; c < 5; c++) {
            int f = s->fireworks[c];
            if (f <= 5) dst[100 + c * 6 + f] = one;
        }
        for (int i = 0; i < 25; i++) {
            uint8_t dc = s->discard_cnt[i];
            if (dc) {
                int max_c = ((i % 5) == 0) ? 3 : (((i % 5) == 4) ? 1 : 2);
                dst[130 + i] = __float2bfloat16_rn((float)dc / (float)max_c);
            }
        }
        dst[155] = __float2bfloat16_rn((float)s->info_tokens * (1.0f / (float)CC_HAN_MAX_INFO));
        dst[156] = __float2bfloat16_rn((float)s->life_tokens * (1.0f / (float)CC_HAN_MAX_LIFE));
        dst[157] = __float2bfloat16_rn((float)(CC_HAN_DECK_SIZE - s->deck_pos) * (1.0f / (float)CC_HAN_DECK_SIZE));
        dst[158] = __float2bfloat16_rn((float)s->score * 0.04f);
        if (s->final_turns != 255) dst[159] = one;
        for (int i = 0; i < 5; i++) {
            if (cc_popc32(s->know_col[opp][i]) == 1) dst[160 + i * 2] = one;
            if (cc_popc32(s->know_rnk[opp][i]) == 1) dst[160 + i * 2 + 1] = one;
        }
    } else if (s->game_id == CC_GAME_NLHE) {
        dst[s->deck[p * 2]] = one;
        dst[s->deck[p * 2 + 1]] = one;
        int n_board = (s->round == 0) ? 0 : (s->round + 2);
        for (int i = 0; i < n_board; i++) dst[52 + s->deck[4 + i]] = one;
        dst[104 + (s->round & 3)] = one;
        int to_call = (int)s->street_bet[opp] - (int)s->street_bet[p];
        dst[108] = __float2bfloat16_rn((float)s->pot * 0.005f);
        dst[109] = __float2bfloat16_rn((float)s->stack[p] * 0.01f);
        dst[110] = __float2bfloat16_rn((float)s->stack[opp] * 0.01f);
        dst[111] = __float2bfloat16_rn((float)to_call * 0.01f);
        if (to_call > 0) dst[112] = __float2bfloat16_rn((float)to_call / (float)(s->pot + to_call));
        dst[113] = __float2bfloat16_rn((float)s->contrib[p] * 0.01f);
        dst[114] = __float2bfloat16_rn((float)s->contrib[opp] * 0.01f);
        if (p) dst[115] = one;
        dst[116] = __float2bfloat16_rn((float)s->raises_round * 0.25f);
        dst[117] = __float2bfloat16_rn((float)s->min_raise * 0.01f);
        dst[118] = __float2bfloat16_rn((float)cc_nlhe_hand_strength_milli(s->deck[p * 2], s->deck[p * 2 + 1], &s->deck[4], n_board) * 0.001f);
        int start = (s->hist_len > 8) ? (s->hist_len - 8) : 0;
        for (int i = start; i < s->hist_len; i++) {
            int slot = i - start;
            uint8_t h = s->hist[i];
            int act = h & 31, actor = (h >> 5) & 1;
            if (act < 6) dst[120 + slot * 6 + act] = (actor == p) ? one : neg;
        }
    } else {
        if (s->game_id == CC_GAME_KUHN) {
            dst[s->deck[p]] = one;
            if (p) dst[10] = one;
            dst[11] = __float2bfloat16_rn((float)s->pot * 0.25f);
            dst[12] = __float2bfloat16_rn((float)(s->street_bet[opp] - s->street_bet[p]));
        } else {
            dst[s->deck[p] / 2] = one;
            if (s->round >= 1) {
                dst[3 + (s->deck[2] / 2)] = one;
                if ((s->deck[p] / 2) == (s->deck[2] / 2)) dst[6] = one;
                dst[7] = one;
            }
            if (p) dst[10] = one;
            dst[11] = __float2bfloat16_rn((float)s->pot * (1.0f / 26.0f));
            dst[12] = __float2bfloat16_rn((float)(s->street_bet[opp] - s->street_bet[p]) * 0.25f);
            dst[13] = __float2bfloat16_rn((float)s->raises_round * 0.5f);
        }
        for (int i = 0; i < s->hist_len && i < 12; i++) {
            uint8_t h = s->hist[i];
            int act = h & 31, actor = (h >> 5) & 1;
            if (act < 3) dst[20 + i * 3 + act] = (actor == p) ? one : neg;
        }
    }
    uint32_t m = s->legal_mask;
    while (m) {
        int a = cc_ctz32(m);
        dst[172 + a] = one;
        m &= (m - 1u);
    }
}
#endif

#endif /* CC_ENV_H */
