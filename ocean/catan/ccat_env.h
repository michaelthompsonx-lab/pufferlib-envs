#ifndef CCAT_ENV_H
#define CCAT_ENV_H

#include "ccat_types.h"

#ifdef CCAT_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Settlers of Catan Engine (c_catan)
//   - 19-hex island with authentic resource distribution & 2..12 dice pips
//   - 24 prime intersections (each adjacent to 3 hexes) with Settlements & Cities
//   - Exact Catan costs: Road (W+B), Settlement (W+B+S+Wh), City (2Wh+3O), DevCard (S+Wh+O)
//   - Longest Road (5+ roads -> +2 VP), Largest Army (3+ knights -> +2 VP), 7-Robber,
//     Bank/Port trading, Competitive Opponent AI, Exact GPU Legal Action Masking
// ============================================================================

// Each of the 24 buildable intersections borders 3 distinct hexes (0..18)
CCAT_HD void ccat_node_hexes(int v, int* h0, int* h1, int* h2) {
    static const uint8_t H[CCAT_NODES][3] = {
        {0,1,4},   {1,2,5},   {0,3,4},   {1,4,5},   {2,5,6},   {3,4,8},
        {4,5,9},   {5,6,10},  {3,7,8},   {4,8,9},   {5,9,10},  {6,10,11},
        {7,8,12},  {8,9,13},  {9,10,14}, {10,11,15},{8,12,13}, {9,13,14},
        {10,14,15},{12,13,16},{13,14,17},{14,15,18},{13,16,17},{14,17,18}
    };
    *h0 = H[v][0]; *h1 = H[v][1]; *h2 = H[v][2];
}

CCAT_HD int ccat_pips(uint8_t num) {
    if (num < 2 || num > 12 || num == 7) return 0;
    int d = (int)num - 7; if (d < 0) d = -d;
    return 6 - d;
}

CCAT_HD int ccat_total_res(const CCatState* s, int p) {
    return (int)s->res[p][0] + s->res[p][1] + s->res[p][2] + s->res[p][3] + s->res[p][4];
}

CCAT_HD int ccat_trade_rate(const CCatState* s, int p) {
    return (s->active_scen == CCAT_SCEN_RICH_PORTS) ? 2 : 3;
}

CCAT_HD void ccat_recalc_vp(CCatState* s) {
    for (int p = 0; p < s->num_players; ++p) {
        int pts = (int)s->dev_vp[p];
        for (int v = 0; v < CCAT_NODES; ++v) {
            if (s->node_owner[v] == (uint8_t)(p + 1)) pts += s->node_level[v];
        }
        if (s->longest_road_owner == (uint8_t)(p + 1)) pts += 2;
        if (s->largest_army_owner == (uint8_t)(p + 1)) pts += 2;
        s->vp[p] = (uint8_t)pts;
    }
}

CCAT_HD void ccat_update_awards(CCatState* s, int p) {
    if (s->roads[p] >= 5) {
        int cur = s->longest_road_owner;
        if (cur == 0 || s->roads[p] > s->roads[cur - 1]) s->longest_road_owner = (uint8_t)(p + 1);
    }
    if (s->knights[p] >= 3) {
        int cur = s->largest_army_owner;
        if (cur == 0 || s->knights[p] > s->knights[cur - 1]) s->largest_army_owner = (uint8_t)(p + 1);
    }
    ccat_recalc_vp(s);
}

CCAT_HD void ccat_roll_and_produce(CCatState* s) {
    int d1 = 1 + (int)(ccat_xorshift32(&s->rng) % 6u);
    int d2 = 1 + (int)(ccat_xorshift32(&s->rng) % 6u);
    uint8_t roll = (uint8_t)(d1 + d2);
    s->last_roll = roll;
    if (roll == 7) {
        // Discard half if > 7 cards
        for (int p = 0; p < s->num_players; ++p) {
            int tot = ccat_total_res(s, p);
            if (tot > 7) {
                int drop = tot / 2;
                for (int r = 0; r < CCAT_RESOURCES && drop > 0; ++r) {
                    int take = (s->res[p][r] < drop) ? s->res[p][r] : drop;
                    s->res[p][r] -= (uint8_t)take;
                    drop -= take;
                }
            }
        }
        return;
    }
    for (int v = 0; v < CCAT_NODES; ++v) {
        uint8_t own = s->node_owner[v];
        if (own == 0) continue;
        int p = (int)own - 1;
        int h[3]; ccat_node_hexes(v, &h[0], &h[1], &h[2]);
        for (int k = 0; k < 3; ++k) {
            int hx = h[k];
            if (hx == s->robber_hex) continue;
            if (s->hex_num[hx] == roll && s->hex_res[hx] < CCAT_RESOURCES) {
                int gain = s->node_level[v];
                int nr = (int)s->res[p][s->hex_res[hx]] + gain;
                s->res[p][s->hex_res[hx]] = (uint8_t)(nr > 15 ? 15 : nr);
            }
        }
    }
}

CCAT_HD uint64_t ccat_compute_legal(const CCatState* s) {
    uint64_t m = (1ull << 35); // End Turn always legal
    const uint8_t* r = s->res[0];
    int can_settle = (r[0] >= 1 && r[1] >= 1 && r[2] >= 1 && r[3] >= 1 && s->roads[0] >= 1);
    int can_city   = (r[3] >= 2 && r[4] >= 3);
    for (int v = 0; v < CCAT_NODES; ++v) {
        if (s->node_owner[v] == 0 && can_settle) m |= (1ull << v);
        if (s->node_owner[v] == 1 && s->node_level[v] == 1 && can_city) m |= (1ull << v);
    }
    if (r[0] >= 1 && r[1] >= 1 && s->roads[0] < 15) m |= (1ull << 24); // Build Road
    if (r[2] >= 1 && r[3] >= 1 && r[4] >= 1)        m |= (1ull << 25); // Buy Dev Card
    if (s->dev_knight[0] > 0)                       m |= (1ull << 26); // Play Knight
    int rate = ccat_trade_rate(s, 0);
    int has_surplus = 0;
    for (int i = 0; i < CCAT_RESOURCES; ++i) if (r[i] >= rate) has_surplus = 1;
    if (has_surplus) {
        for (int i = 0; i < CCAT_RESOURCES; ++i) m |= (1ull << (27 + i));
    }
    return m;
}

// Greedy competitive AI opponent turn
CCAT_HD void ccat_ai_turn(CCatState* s, int p) {
    uint8_t* r = s->res[p];
    // 1. Upgrade city if possible
    if (r[3] >= 2 && r[4] >= 3) {
        for (int v = 0; v < CCAT_NODES; ++v) {
            if (s->node_owner[v] == (uint8_t)(p + 1) && s->node_level[v] == 1) {
                r[3] -= 2; r[4] -= 3; s->node_level[v] = 2; ccat_recalc_vp(s); break;
            }
        }
    }
    // 2. Build settlement on highest-pip open node
    if (r[0] >= 1 && r[1] >= 1 && r[2] >= 1 && r[3] >= 1) {
        int best_v = -1, best_p = -1;
        for (int v = 0; v < CCAT_NODES; ++v) {
            if (s->node_owner[v] != 0) continue;
            int h0, h1, h2; ccat_node_hexes(v, &h0, &h1, &h2);
            int sc = ccat_pips(s->hex_num[h0]) + ccat_pips(s->hex_num[h1]) + ccat_pips(s->hex_num[h2]);
            if (sc > best_p) { best_p = sc; best_v = v; }
        }
        if (best_v >= 0) {
            r[0]--; r[1]--; r[2]--; r[3]--;
            s->node_owner[best_v] = (uint8_t)(p + 1);
            s->node_level[best_v] = 1;
            ccat_recalc_vp(s);
        }
    }
    // 3. Build road or dev card or bank trade
    if (r[0] >= 1 && r[1] >= 1 && s->roads[p] < 10) {
        r[0]--; r[1]--; s->roads[p]++; ccat_update_awards(s, p);
    } else if (r[2] >= 1 && r[3] >= 1 && r[4] >= 1) {
        r[2]--; r[3]--; r[4]--;
        if ((ccat_xorshift32(&s->rng) & 3u) == 0u) s->dev_vp[p]++;
        else { s->knights[p]++; ccat_update_awards(s, p); }
        ccat_recalc_vp(s);
    } else {
        int rate = ccat_trade_rate(s, p);
        for (int i = 0; i < CCAT_RESOURCES; ++i) {
            if (r[i] >= rate) {
                int min_r = 0;
                for (int j = 1; j < CCAT_RESOURCES; ++j) if (r[j] < r[min_r]) min_r = j;
                r[i] -= (uint8_t)rate; r[min_r]++; break;
            }
        }
    }
}

CCAT_HD_NOINLINE void ccat_reset(CCatState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CCatState));
    s->rng = seed ? seed : 0xCA7A0001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CCAT_SCEN_ALL) ? scenario : CCAT_SCEN_STANDARD_2P);
    s->active_scen = (s->scenario == CCAT_SCEN_ALL) ? (uint8_t)(ccat_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_ticks = CCAT_MAX_TURNS;
    s->num_players = (s->active_scen == CCAT_SCEN_STANDARD_4P) ? 4 : 2;

    // Authentic 19-hex Catan tile deck (4 Wood, 3 Brick, 4 Sheep, 4 Wheat, 3 Ore, 1 Desert)
    uint8_t res_deck[19] = {0,0,0,0, 1,1,1, 2,2,2,2, 3,3,3,3, 4,4,4, 5};
    if (s->active_scen == CCAT_SCEN_FAST_CITIES) { res_deck[0] = 4; res_deck[7] = 3; }
    for (int i = 18; i > 0; --i) {
        int j = (int)(ccat_xorshift32(&s->rng) % (uint32_t)(i + 1));
        uint8_t tmp = res_deck[i]; res_deck[i] = res_deck[j]; res_deck[j] = tmp;
    }
    static const uint8_t NUMS[18] = {5,2,6,3,8,10,9,12,11,4,8,10,9,4,5,6,3,11};
    int ni = 0;
    for (int h = 0; h < CCAT_HEXES; ++h) {
        s->hex_res[h] = res_deck[h];
        if (res_deck[h] == 5) { s->hex_num[h] = 0; s->robber_hex = (uint8_t)h; }
        else { s->hex_num[h] = NUMS[ni++]; }
    }

    // Authentic initial snake draft: each player starts with 2 settlements + 2 roads + starting hand!
    for (int p = 0; p < s->num_players; ++p) {
        for (int s_idx = 0; s_idx < 2; ++s_idx) {
            int v = (int)(ccat_xorshift32(&s->rng) % CCAT_NODES);
            while (s->node_owner[v] != 0) v = (v + 1) % CCAT_NODES;
            s->node_owner[v] = (uint8_t)(p + 1);
            s->node_level[v] = 1;
            int h0, h1, h2; ccat_node_hexes(v, &h0, &h1, &h2);
            if (s_idx == 1) {
                if (s->hex_res[h0] < 5) s->res[p][s->hex_res[h0]]++;
                if (s->hex_res[h1] < 5) s->res[p][s->hex_res[h1]]++;
                if (s->hex_res[h2] < 5) s->res[p][s->hex_res[h2]]++;
            }
        }
        s->roads[p] = 2;
        s->res[p][0]++; s->res[p][1]++; // Starter road/trade flexibility
    }
    ccat_recalc_vp(s);
    ccat_roll_and_produce(s);
    s->legal_mask = ccat_compute_legal(s);
}

CCAT_HD_NOINLINE float ccat_step(CCatState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CCAT_NUM_ACTIONS) action = 35;
    if (!((s->legal_mask >> action) & 1ull)) action = 35;

    int32_t r_milli = -5;
    uint8_t* r = s->res[0];
    int prev_vp = s->vp[0];

    if (action < CCAT_NODES) {
        if (s->node_owner[action] == 0 && r[0] >= 1 && r[1] >= 1 && r[2] >= 1 && r[3] >= 1) {
            r[0]--; r[1]--; r[2]--; r[3]--;
            s->node_owner[action] = 1; s->node_level[action] = 1;
            ccat_recalc_vp(s);
            r_milli += 600; s->score += 15;
        } else if (s->node_owner[action] == 1 && s->node_level[action] == 1 && r[3] >= 2 && r[4] >= 3) {
            r[3] -= 2; r[4] -= 3;
            s->node_level[action] = 2;
            ccat_recalc_vp(s);
            r_milli += 800; s->score += 20;
        }
        s->actions_this_turn++;
    } else if (action == 24 && r[0] >= 1 && r[1] >= 1) {
        r[0]--; r[1]--; s->roads[0]++;
        ccat_update_awards(s, 0);
        r_milli += 200; s->score += 5;
        s->actions_this_turn++;
    } else if (action == 25 && r[2] >= 1 && r[3] >= 1 && r[4] >= 1) {
        r[2]--; r[3]--; r[4]--;
        uint32_t draw = ccat_xorshift32(&s->rng) % 5u;
        if (draw == 0u)      { s->dev_vp[0]++; ccat_recalc_vp(s); r_milli += 600; }
        else if (draw == 1u) { s->roads[0] += 2; ccat_update_awards(s, 0); r_milli += 350; }
        else                 { s->dev_knight[0]++; r_milli += 250; }
        s->score += 8;
        s->actions_this_turn++;
    } else if (action == 26 && s->dev_knight[0] > 0) {
        s->dev_knight[0]--; s->knights[0]++;
        // Move robber onto an opponent's best hex & steal 1 resource
        for (int v = 0; v < CCAT_NODES; ++v) {
            if (s->node_owner[v] >= 2) {
                int h0, h1, h2; ccat_node_hexes(v, &h0, &h1, &h2);
                s->robber_hex = (uint8_t)h0;
                int op = s->node_owner[v] - 1;
                for (int ri = 0; ri < CCAT_RESOURCES; ++ri) {
                    if (s->res[op][ri] > 0) { s->res[op][ri]--; r[ri]++; break; }
                }
                break;
            }
        }
        ccat_update_awards(s, 0);
        r_milli += 300;
        s->actions_this_turn++;
    } else if (action >= 27 && action <= 31) {
        int want = action - 27;
        int rate = ccat_trade_rate(s, 0);
        int best_give = -1, best_amt = rate - 1;
        for (int i = 0; i < CCAT_RESOURCES; ++i) {
            if (i != want && r[i] > best_amt) { best_amt = r[i]; best_give = i; }
        }
        if (best_give >= 0) {
            r[best_give] -= (uint8_t)rate;
            if (r[want] < 15) r[want]++;
            r_milli += 40;
        }
        s->actions_this_turn++;
    } else {
        s->actions_this_turn = 10; // Force end turn
    }

    if (s->vp[0] > prev_vp) r_milli += (s->vp[0] - prev_vp) * 400;

    // Check P1 immediate 10 VP win!
    if (s->vp[0] >= 10) {
        s->won = 1; s->terminal = 1; r_milli += 4000; s->score += 100;
    } else if (action == 35 || s->actions_this_turn >= 4) {
        // End P1 turn -> Opponents take their turns + next dice roll!
        s->actions_this_turn = 0;
        for (int op = 1; op < s->num_players; ++op) {
            ccat_roll_and_produce(s);
            ccat_ai_turn(s, op);
            if (s->vp[op] >= 10) {
                s->won = 0; s->terminal = 1; r_milli -= 3000; break;
            }
        }
        if (!s->terminal) {
            s->turn++;
            if (s->turn >= s->max_ticks) {
                s->terminal = 1;
                int max_op = 0;
                for (int op = 1; op < s->num_players; ++op) if (s->vp[op] > max_op) max_op = s->vp[op];
                s->won = (s->vp[0] > max_op) ? 1 : 0;
                r_milli += (s->vp[0] - max_op) * 300;
            } else {
                ccat_roll_and_produce(s);
            }
        }
    }

    s->legal_mask = ccat_compute_legal(s);
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// 192-float Settlers of Catan observation
CCAT_HD_NOINLINE void ccat_write_obs_f32(const CCatState* s, float* out) {
    int k = 0;
    // 24 nodes * 3 (owner, level, pip value) = 72 floats
    for (int v = 0; v < CCAT_NODES; ++v) {
        int h0, h1, h2; ccat_node_hexes(v, &h0, &h1, &h2);
        int pips = ccat_pips(s->hex_num[h0]) + ccat_pips(s->hex_num[h1]) + ccat_pips(s->hex_num[h2]);
        out[k++] = (float)s->node_owner[v] / 4.0f;
        out[k++] = (float)s->node_level[v] / 2.0f;
        out[k++] = (float)pips / 15.0f;
    }
    // 19 hexes * 2 (resource, pip) = 38 floats -> 110
    for (int h = 0; h < CCAT_HEXES; ++h) {
        out[k++] = (float)s->hex_res[h] / 5.0f;
        out[k++] = (h == s->robber_hex) ? -1.0f : ((float)ccat_pips(s->hex_num[h]) / 5.0f);
    }
    // Player 0 resources & state + opponent VPs (28 floats -> 138)
    for (int i = 0; i < CCAT_RESOURCES; ++i) out[k++] = (float)s->res[0][i] / 10.0f;
    for (int p = 0; p < 4; ++p) out[k++] = (float)s->vp[p] / 10.0f;
    for (int p = 0; p < 4; ++p) out[k++] = (float)s->roads[p] / 10.0f;
    for (int p = 0; p < 4; ++p) out[k++] = (float)s->knights[p] / 5.0f;
    out[k++] = (float)s->dev_knight[0] / 3.0f;
    out[k++] = (float)s->dev_vp[0] / 3.0f;
    out[k++] = (s->longest_road_owner == 1) ? 1.0f : 0.0f;
    out[k++] = (s->largest_army_owner == 1) ? 1.0f : 0.0f;
    out[k++] = (float)s->last_roll / 12.0f;
    out[k++] = (float)s->turn / (float)CCAT_MAX_TURNS;
    out[k++] = (float)s->actions_this_turn / 4.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    // 36 legal action mask bits -> 174
    for (int a = 0; a < CCAT_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1ull) ? 1.0f : 0.0f;
    while (k < CCAT_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CCAT_GPU_BUILD
CCAT_HD void ccat_write_obs_bf16(const CCatState* s, __nv_bfloat16* out) {
    float tmp[CCAT_OBS_SIZE];
    ccat_write_obs_f32(s, tmp);
    for (int i = 0; i < CCAT_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CCAT_ENV_H
