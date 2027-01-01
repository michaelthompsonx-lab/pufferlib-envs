#pragma once
#include "csat_types.h"
#include <string.h>

static CSAT_HD inline uint32_t csat_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x9E3779B9u;
    return *s;
}

static CSAT_HD inline int csat_popc16(uint16_t x) {
#ifdef __CUDA_ARCH__
    return __popc((unsigned int)x);
#else
    int c = 0;
    while (x) { x &= (uint16_t)(x - 1u); c++; }
    return c;
#endif
}

static CSAT_HD inline int csat_ctz16(uint16_t x) {
#ifdef __CUDA_ARCH__
    return __ffs((int)x) - 1;
#else
    int i = 0;
    while (i < 16 && !((x >> i) & 1u)) i++;
    return i;
#endif
}

static CSAT_HD inline int csat_scen_from_name(const char* name) {
    if (!name) return CSAT_SCEN_3SAT;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 's' && name[1] == 'a' && name[2] == 't' && name[3] == '_') name += 4;
    if (name[0] == '3') return CSAT_SCEN_3SAT;
    if (name[0] == 'u') return CSAT_SCEN_UNSAT;
    if (name[0] == 'c') return CSAT_SCEN_COLORING;
    if (name[0] == 'm') return CSAT_SCEN_MAXSAT;
    return CSAT_SCEN_3SAT;
}

static CSAT_HD inline void csat_add_clause(CSatState* st, int idx, uint16_t pos, uint16_t neg, uint8_t w) {
    st->cl_pos[idx] = pos;
    st->cl_neg[idx] = neg;
    if (idx < CSAT_ORIG_CLAUSES) st->cl_weight[idx] = w;
}

static CSAT_HD inline void csat_assign(CSatState* st, int v, int val) {
    uint16_t bit = (uint16_t)(1u << v);
    if (val) st->val_true |= bit;
    else     st->val_false |= bit;
    if (st->trail_len < CSAT_MAX_VARS) {
        st->trail_var[st->trail_len] = (uint8_t)v;
        st->trail_lvl[st->trail_len] = st->dec_level;
        st->trail_len++;
    }
}

static CSAT_HD inline void csat_backtrack_to(CSatState* st, int target_lvl) {
    while (st->trail_len > 0 && st->trail_lvl[st->trail_len - 1] > target_lvl) {
        int v = st->trail_var[st->trail_len - 1];
        uint16_t bit = (uint16_t)(~(1u << v));
        st->val_true &= bit;
        st->val_false &= bit;
        st->trail_len--;
    }
    st->dec_level = (uint8_t)target_lvl;
}

/* Exact Bitmask Boolean Constraint Propagation (BCP).
 * Returns: 1 = conflict detected, 0 = consistent (no conflict).
 */
static CSAT_HD inline int csat_bcp(CSatState* st, int* out_props) {
    int props = 0;
    int total = (int)st->orig_clauses + (int)st->learned_clauses;
    if (total > CSAT_MAX_CLAUSES) total = CSAT_MAX_CLAUSES;
    for (int iter = 0; iter < CSAT_MAX_VARS; iter++) {
        int changed = 0;
        uint16_t assigned = (uint16_t)(st->val_true | st->val_false);
        uint16_t unassigned = (uint16_t)(~assigned);
        for (int c = 0; c < total; c++) {
            uint16_t p = st->cl_pos[c];
            uint16_t n = st->cl_neg[c];
            if ((p | n) == 0u) continue;
            if ((p & st->val_true) | (n & st->val_false)) continue;
            uint16_t up = (uint16_t)(p & unassigned);
            uint16_t un = (uint16_t)(n & unassigned);
            int cnt = csat_popc16(up) + csat_popc16(un);
            if (cnt == 0) {
                /* Bump VSIDS-like activity on conflicting clause literals */
                uint16_t lits = (uint16_t)(p | n);
                for (int v = 0; v < st->num_vars; v++) {
                    if ((lits >> v) & 1u) {
                        if (st->var_act[v] < 245) st->var_act[v] = (uint8_t)(st->var_act[v] + 10);
                    }
                }
                if (out_props) *out_props = props;
                return 1;
            }
            if (cnt == 1) {
                if (up) {
                    int v = csat_ctz16(up);
                    csat_assign(st, v, 1);
                } else {
                    int v = csat_ctz16(un);
                    csat_assign(st, v, 0);
                }
                assigned = (uint16_t)(st->val_true | st->val_false);
                unassigned = (uint16_t)(~assigned);
                props++;
                changed = 1;
            }
        }
        if (!changed) break;
    }
    if (out_props) *out_props = props;
    return 0;
}

static CSAT_HD inline void csat_learn_conflict_clause(CSatState* st) {
    if (st->dec_level == 0) return;
    uint16_t pos = 0u, neg = 0u;
    for (int l = 0; l < st->dec_level; l++) {
        int v = st->dec_var[l];
        if (st->dec_val[l]) neg |= (uint16_t)(1u << v);
        else                pos |= (uint16_t)(1u << v);
        if (st->var_act[v] < 248) st->var_act[v] = (uint8_t)(st->var_act[v] + 6);
    }
    int slot = CSAT_ORIG_CLAUSES + (int)st->learned_head;
    st->cl_pos[slot] = pos;
    st->cl_neg[slot] = neg;
    st->learned_head = (uint8_t)((st->learned_head + 1) % CSAT_LEARNED_MAX);
    if (st->learned_clauses < CSAT_LEARNED_MAX) st->learned_clauses++;
}

static CSAT_HD inline int csat_count_sat_orig(const CSatState* st, int* out_weighted, int* out_total_w) {
    int sat = 0, wsat = 0, wtot = 0;
    for (int c = 0; c < st->orig_clauses; c++) {
        int w = (int)st->cl_weight[c];
        wtot += w;
        if ((st->cl_pos[c] & st->val_true) | (st->cl_neg[c] & st->val_false)) {
            sat++;
            wsat += w;
        }
    }
    if (out_weighted) *out_weighted = wsat;
    if (out_total_w) *out_total_w = wtot;
    return sat;
}

static CSAT_HD inline uint32_t csat_legal_mask(const CSatState* st) {
    if (st->done) return 1u;
    uint16_t assigned = (uint16_t)(st->val_true | st->val_false);
    uint32_t mask = 0u;
    for (int v = 0; v < st->num_vars; v++) {
        if (!((assigned >> v) & 1u)) {
            mask |= (1u << v);
            mask |= (1u << (v + 16));
        }
    }
    if (mask == 0u) mask = 1u;
    return mask;
}

static CSAT_HD inline void csat_build_instance(CSatState* st) {
    int sc = st->scen_id;
    memset(st->cl_pos, 0, sizeof(st->cl_pos));
    memset(st->cl_neg, 0, sizeof(st->cl_neg));
    memset(st->cl_weight, 1, sizeof(st->cl_weight));
    st->learned_clauses = 0;
    st->learned_head = 0;

    if (sc == CSAT_SCEN_3SAT) {
        /* 15 variables, 60 clauses (ratio 4.0) with a planted satisfying assignment */
        st->num_vars = 15;
        st->orig_clauses = 60;
        st->max_steps = 64;
        uint16_t sol = (uint16_t)(csat_rng_next(&st->rng_state) & ((1u << 15) - 1u));
        st->planted_sol = sol;
        for (int c = 0; c < 60; c++) {
            int v0 = (int)(csat_rng_next(&st->rng_state) % 15u);
            int v1 = (v0 + 1 + (int)(csat_rng_next(&st->rng_state) % 14u)) % 15;
            int v2 = (v1 + 1 + (int)(csat_rng_next(&st->rng_state) % 13u)) % 15;
            if (v2 == v0) v2 = (v2 + 1) % 15;
            int s0 = (int)(csat_rng_next(&st->rng_state) & 1u);
            int s1 = (int)(csat_rng_next(&st->rng_state) & 1u);
            int s2 = (int)(csat_rng_next(&st->rng_state) & 1u);
            /* Ensure clause is satisfied by planted_sol */
            int ok = (((sol >> v0) & 1u) == (uint32_t)s0) ||
                     (((sol >> v1) & 1u) == (uint32_t)s1) ||
                     (((sol >> v2) & 1u) == (uint32_t)s2);
            if (!ok) {
                int pick = (int)(csat_rng_next(&st->rng_state) % 3u);
                if (pick == 0) s0 = (int)((sol >> v0) & 1u);
                else if (pick == 1) s1 = (int)((sol >> v1) & 1u);
                else s2 = (int)((sol >> v2) & 1u);
            }
            uint16_t pos = 0u, neg = 0u;
            if (s0) pos |= (uint16_t)(1u << v0); else neg |= (uint16_t)(1u << v0);
            if (s1) pos |= (uint16_t)(1u << v1); else neg |= (uint16_t)(1u << v1);
            if (s2) pos |= (uint16_t)(1u << v2); else neg |= (uint16_t)(1u << v2);
            csat_add_clause(st, c, pos, neg, 1);
        }
    } else if (sc == CSAT_SCEN_UNSAT) {
        /* Embedded Pigeonhole PHP(4,3) (12 vars) + 4 distractor variables = 16 vars.
         * Pigeonhole PHP(4,3): 4 pigeons into 3 holes: var(p,h) = p*3 + h (0..11).
         * Plus random clauses on distractor vars 12..15. Finding the UNSAT core quickly
         * (branching on PHP vars instead of distractors) minimizes conflicts!
         */
        st->num_vars = 16;
        st->max_steps = 64;
        st->planted_sol = 0;
        /* Permute variable indices so agent must read clause graph rather than fixed indices */
        uint8_t perm[16];
        for (int i = 0; i < 16; i++) perm[i] = (uint8_t)i;
        for (int i = 15; i > 0; i--) {
            int j = (int)(csat_rng_next(&st->rng_state) % (uint32_t)(i + 1));
            uint8_t tmp = perm[i]; perm[i] = perm[j]; perm[j] = tmp;
        }
        int ci = 0;
        /* Each of 4 pigeons must be in at least one of 3 holes (4 clauses of len 3) */
        for (int p = 0; p < 4; p++) {
            uint16_t pos = (uint16_t)((1u << perm[p*3 + 0]) | (1u << perm[p*3 + 1]) | (1u << perm[p*3 + 2]));
            csat_add_clause(st, ci++, pos, 0u, 1);
        }
        /* No two pigeons in the same hole (3 * C(4,2) = 18 binary clauses) */
        for (int h = 0; h < 3; h++) {
            for (int p1 = 0; p1 < 4; p1++) {
                for (int p2 = p1 + 1; p2 < 4; p2++) {
                    uint16_t neg = (uint16_t)((1u << perm[p1*3 + h]) | (1u << perm[p2*3 + h]));
                    csat_add_clause(st, ci++, 0u, neg, 1);
                }
            }
        }
        /* Add 24 satisfiable distractor 3-clauses involving distractors 12..15 */
        while (ci < 46) {
            int d0 = perm[12 + (int)(csat_rng_next(&st->rng_state) % 4u)];
            int d1 = perm[(int)(csat_rng_next(&st->rng_state) % 16u)];
            int d2 = perm[(int)(csat_rng_next(&st->rng_state) % 16u)];
            if (d1 == d0) d1 = perm[(d0 + 1) % 16];
            if (d2 == d0 || d2 == d1) d2 = perm[(d1 + 2) % 16];
            uint16_t pos = 0u, neg = 0u;
            /* Always keep distractor literal positive so distractors have a trivial solution */
            pos |= (uint16_t)(1u << d0);
            if (csat_rng_next(&st->rng_state) & 1u) pos |= (uint16_t)(1u << d1); else neg |= (uint16_t)(1u << d1);
            if (csat_rng_next(&st->rng_state) & 1u) pos |= (uint16_t)(1u << d2); else neg |= (uint16_t)(1u << d2);
            csat_add_clause(st, ci++, pos, neg, 1);
        }
        st->orig_clauses = (uint16_t)ci;
    } else if (sc == CSAT_SCEN_COLORING) {
        /* 3-Coloring of a 5-vertex graph (15 vars: v*3 + c).
         * Plant a valid 3-coloring, then add all valid edges (between differently colored vertices).
         */
        st->num_vars = 15;
        st->max_steps = 64;
        uint8_t col[5];
        for (int v = 0; v < 5; v++) col[v] = (uint8_t)(csat_rng_next(&st->rng_state) % 3u);
        /* Ensure all 3 colors appear */
        col[0] = 0; col[1] = 1; col[2] = 2;
        uint16_t sol = 0u;
        for (int v = 0; v < 5; v++) sol |= (uint16_t)(1u << (v * 3 + col[v]));
        st->planted_sol = sol;
        int ci = 0;
        /* At least one color per vertex (5 clauses) */
        for (int v = 0; v < 5; v++) {
            uint16_t pos = (uint16_t)((1u << (v*3)) | (1u << (v*3 + 1)) | (1u << (v*3 + 2)));
            csat_add_clause(st, ci++, pos, 0u, 1);
        }
        /* At most one color per vertex (15 clauses) */
        for (int v = 0; v < 5; v++) {
            for (int c1 = 0; c1 < 3; c1++) {
                for (int c2 = c1 + 1; c2 < 3; c2++) {
                    uint16_t neg = (uint16_t)((1u << (v*3 + c1)) | (1u << (v*3 + c2)));
                    csat_add_clause(st, ci++, 0u, neg, 1);
                }
            }
        }
        /* Adjacent vertices cannot share a color */
        for (int u = 0; u < 5; u++) {
            for (int v = u + 1; v < 5; v++) {
                if (col[u] != col[v] && (csat_rng_next(&st->rng_state) % 10u) < 8u && ci + 3 <= CSAT_ORIG_CLAUSES) {
                    for (int c = 0; c < 3; c++) {
                        uint16_t neg = (uint16_t)((1u << (u*3 + c)) | (1u << (v*3 + c)));
                        csat_add_clause(st, ci++, 0u, neg, 1);
                    }
                }
            }
        }
        st->orig_clauses = (uint16_t)ci;
    } else {
        /* CSAT_SCEN_MAXSAT: 14 variables, 64 weighted clauses (56 consistent + 8 conflicting soft) */
        st->num_vars = 14;
        st->orig_clauses = 64;
        st->max_steps = 48;
        uint16_t sol = (uint16_t)(csat_rng_next(&st->rng_state) & ((1u << 14) - 1u));
        st->planted_sol = sol;
        for (int c = 0; c < 64; c++) {
            int v0 = (int)(csat_rng_next(&st->rng_state) % 14u);
            int v1 = (v0 + 1 + (int)(csat_rng_next(&st->rng_state) % 13u)) % 14;
            int v2 = (v1 + 1 + (int)(csat_rng_next(&st->rng_state) % 12u)) % 14;
            if (v2 == v0) v2 = (v2 + 1) % 14;
            int s0 = (int)(csat_rng_next(&st->rng_state) & 1u);
            int s1 = (int)(csat_rng_next(&st->rng_state) & 1u);
            int s2 = (int)(csat_rng_next(&st->rng_state) & 1u);
            uint8_t w = (uint8_t)(1u + (csat_rng_next(&st->rng_state) % 4u));
            if (c < 56) {
                int ok = (((sol >> v0) & 1u) == (uint32_t)s0) ||
                         (((sol >> v1) & 1u) == (uint32_t)s1) ||
                         (((sol >> v2) & 1u) == (uint32_t)s2);
                if (!ok) s0 = (int)((sol >> v0) & 1u);
            } else {
                /* Deliberately falsified by planted_sol with lower weight */
                s0 = 1 - (int)((sol >> v0) & 1u);
                s1 = 1 - (int)((sol >> v1) & 1u);
                s2 = 1 - (int)((sol >> v2) & 1u);
                w = 1;
            }
            uint16_t pos = 0u, neg = 0u;
            if (s0) pos |= (uint16_t)(1u << v0); else neg |= (uint16_t)(1u << v0);
            if (s1) pos |= (uint16_t)(1u << v1); else neg |= (uint16_t)(1u << v1);
            if (s2) pos |= (uint16_t)(1u << v2); else neg |= (uint16_t)(1u << v2);
            csat_add_clause(st, c, pos, neg, w);
        }
    }
}

static CSAT_HD inline void csat_reset(CSatState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CSatState));
    st->rng_state = seed ? seed : 0x5A7C0DE1u;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(csat_rng_next(&st->rng_state) % CSAT_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CSAT_NUM_SCENARIOS);
    csat_build_instance(st);
    int props = 0;
    (void)csat_bcp(st, &props);
    st->propagations = (uint16_t)props;
    int wsat = 0, wtot = 0;
    st->best_sat_clauses = (uint16_t)csat_count_sat_orig(st, &wsat, &wtot);
}

static CSAT_HD inline void csat_write_obs(const CSatState* st, float* obs) {
    for (int i = 0; i < CSAT_OBS_SIZE; i++) obs[i] = 0.0f;
    uint16_t assigned = (uint16_t)(st->val_true | st->val_false);
    uint16_t unassigned = (uint16_t)(~assigned);
    int total = (int)st->orig_clauses + (int)st->learned_clauses;
    if (total > CSAT_MAX_CLAUSES) total = CSAT_MAX_CLAUSES;

    uint8_t pos_occ[CSAT_MAX_VARS];
    uint8_t neg_occ[CSAT_MAX_VARS];
    uint8_t bin_pos[CSAT_MAX_VARS];
    uint8_t bin_neg[CSAT_MAX_VARS];
    for (int v = 0; v < CSAT_MAX_VARS; v++) {
        pos_occ[v] = 0; neg_occ[v] = 0; bin_pos[v] = 0; bin_neg[v] = 0;
    }
    int sat_orig = 0, unsat_active = 0;
    for (int c = 0; c < total; c++) {
        uint16_t p = st->cl_pos[c];
        uint16_t n = st->cl_neg[c];
        if ((p | n) == 0u) continue;
        if ((p & st->val_true) | (n & st->val_false)) {
            if (c < st->orig_clauses) sat_orig++;
            continue;
        }
        unsat_active++;
        uint16_t up = (uint16_t)(p & unassigned);
        uint16_t un = (uint16_t)(n & unassigned);
        int cnt = csat_popc16(up) + csat_popc16(un);
        for (int v = 0; v < st->num_vars; v++) {
            uint16_t bit = (uint16_t)(1u << v);
            if (up & bit) { pos_occ[v]++; if (cnt <= 2) bin_pos[v]++; }
            if (un & bit) { neg_occ[v]++; if (cnt <= 2) bin_neg[v]++; }
        }
    }

    /* Per-variable features: 16 * 8 = 128 floats */
    for (int v = 0; v < CSAT_MAX_VARS; v++) {
        int base = v * 8;
        obs[base + 0] = (v < st->num_vars) ? 1.0f : 0.0f;
        obs[base + 1] = ((st->val_true >> v) & 1u) ? 1.0f : 0.0f;
        obs[base + 2] = ((st->val_false >> v) & 1u) ? 1.0f : 0.0f;
        obs[base + 3] = (float)pos_occ[v] * 0.05f;
        obs[base + 4] = (float)neg_occ[v] * 0.05f;
        obs[base + 5] = (float)bin_pos[v] * 0.125f;
        obs[base + 6] = (float)bin_neg[v] * 0.125f;
        obs[base + 7] = (float)st->var_act[v] * (1.0f / 255.0f);
    }

    /* Global solver state: 32 floats (128..159) */
    int n_ass = csat_popc16(assigned);
    obs[128] = (float)n_ass / (float)(st->num_vars ? st->num_vars : 1);
    obs[129] = (float)sat_orig / (float)(st->orig_clauses ? st->orig_clauses : 1);
    obs[130] = (float)unsat_active * 0.02f;
    obs[131] = (float)st->dec_level * 0.0625f;
    obs[132] = (float)st->conflicts * 0.03125f;
    obs[133] = (float)st->propagations * 0.015625f;
    obs[134] = (float)st->learned_clauses * (1.0f / 16.0f);
    obs[135] = (float)st->steps / (float)(st->max_steps ? st->max_steps : 1);
    obs[136] = (float)st->best_sat_clauses / (float)(st->orig_clauses ? st->orig_clauses : 1);
    if (st->scen_id < CSAT_NUM_SCENARIOS) obs[140 + st->scen_id] = 1.0f;

    /* Legal action mask: 32 floats (160..191) */
    uint32_t mask = csat_legal_mask(st);
    for (int a = 0; a < CSAT_NUM_ACTIONS; a++) {
        obs[160 + a] = ((mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

static CSAT_HD inline float csat_step(CSatState* st, int action) {
    if (st->done) return 0.0f;
    uint32_t mask = csat_legal_mask(st);
    if (action < 0 || action >= CSAT_NUM_ACTIONS || !((mask >> action) & 1u)) {
        for (int a = 0; a < CSAT_NUM_ACTIONS; a++) {
            if ((mask >> a) & 1u) { action = a; break; }
        }
    }

    int var = action & 15;
    int val = (action < 16) ? 1 : 0;
    int32_t rew_m = -20; /* -0.020 */
    st->steps++;

    if (st->scen_id == CSAT_SCEN_MAXSAT) {
        int prev_w = 0, tot_w = 1;
        csat_count_sat_orig(st, &prev_w, &tot_w);
        csat_assign(st, var, val);
        int cur_w = 0;
        int sat_c = csat_count_sat_orig(st, &cur_w, &tot_w);
        if (sat_c > st->best_sat_clauses) st->best_sat_clauses = (uint16_t)sat_c;
        int denom = tot_w ? tot_w : 1;
        rew_m += (4000 * (cur_w - prev_w)) / denom;
        uint16_t assigned = (uint16_t)(st->val_true | st->val_false);
        if (csat_popc16(assigned) >= st->num_vars || st->steps >= st->max_steps) {
            st->done = 1;
            int ratio_m = (1000 * cur_w) / denom;
            if (ratio_m >= 850) {
                st->won = 1;
                rew_m += 2000 + 2 * (ratio_m - 850);
            }
        }
        float reward = (float)rew_m * 0.001f;
        st->ep_return += reward;
        return reward;
    }

    int lvl = (int)st->dec_level;
    if (lvl < CSAT_MAX_VARS) {
        st->dec_var[lvl] = (uint8_t)var;
        st->dec_val[lvl] = (uint8_t)val;
        st->dec_flipped[lvl] = 0;
        st->dec_level = (uint8_t)(lvl + 1);
    }
    csat_assign(st, var, val);

    int props = 0;
    int conflict = csat_bcp(st, &props);
    st->propagations = (uint16_t)(st->propagations + props);

    if (conflict) {
        st->conflicts++;
        csat_learn_conflict_clause(st);
        rew_m += (st->scen_id == CSAT_SCEN_UNSAT) ? -40 : -100;

        int resolved = 0;
        while (st->dec_level > 0) {
            int top = (int)st->dec_level - 1;
            if (!st->dec_flipped[top]) {
                uint8_t bvar = st->dec_var[top];
                uint8_t bval = (uint8_t)(1u - st->dec_val[top]);
                csat_backtrack_to(st, top);
                st->dec_var[top] = bvar;
                st->dec_val[top] = bval;
                st->dec_flipped[top] = 1;
                st->dec_level = (uint8_t)(top + 1);
                csat_assign(st, bvar, bval);
                int bprops = 0;
                int bc = csat_bcp(st, &bprops);
                st->propagations = (uint16_t)(st->propagations + bprops);
                if (!bc) {
                    resolved = 1;
                    break;
                }
                st->conflicts++;
                csat_learn_conflict_clause(st);
            } else {
                csat_backtrack_to(st, top);
            }
        }
        if (!resolved) {
            st->done = 1;
            if (st->scen_id == CSAT_SCEN_UNSAT) {
                st->won = 1;
                int rem = (int)st->max_steps - (int)st->steps;
                if (rem < 0) rem = 0;
                rew_m += 4000 + (2000 * rem) / (int)(st->max_steps ? st->max_steps : 1);
            }
            float reward = (float)rew_m * 0.001f;
            st->ep_return += reward;
            return reward;
        }
    } else {
        rew_m += 30 * props;
    }

    int cur_sat = csat_count_sat_orig(st, NULL, NULL);
    if (cur_sat > st->best_sat_clauses) {
        rew_m += 60 * (cur_sat - (int)st->best_sat_clauses);
        st->best_sat_clauses = (uint16_t)cur_sat;
    }

    if (cur_sat >= st->orig_clauses) {
        st->done = 1;
        st->won = 1;
        int rem = (int)st->max_steps - (int)st->steps;
        if (rem < 0) rem = 0;
        rew_m += 4000 + (2000 * rem) / (int)(st->max_steps ? st->max_steps : 1);
    } else if (st->steps >= st->max_steps) {
        st->done = 1;
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CSAT_HD inline float csat_score(const CSatState* st) {
    if (st->scen_id == CSAT_SCEN_UNSAT) {
        return st->won ? (100.0f - (float)st->conflicts) : -(float)st->conflicts;
    }
    return 100.0f * (float)st->best_sat_clauses / (float)(st->orig_clauses ? st->orig_clauses : 1);
}
