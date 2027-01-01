#pragma once
#include "cchem_types.h"
#include <string.h>

static CCHEM_HD inline uint32_t cchem_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0xC4E31001u;
    return *s;
}

static CCHEM_HD inline int cchem_scen_from_name(const char* name) {
    if (!name) return CCHEM_SCEN_QED_DRUG;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'q') return CCHEM_SCEN_QED_DRUG;
    if (name[0] == 'l') return CCHEM_SCEN_LOGP_OPT;
    if (name[0] == 't') return CCHEM_SCEN_TPSA_TARGET;
    if (name[0] == 's') return CCHEM_SCEN_SCAFFOLD_MATCH;
    return CCHEM_SCEN_QED_DRUG;
}

static CCHEM_HD inline int cchem_max_valency(int el) {
    static const uint8_t mv[6] = {4, 3, 2, 1, 2, 1};
    return (el >= 0 && el < 6) ? (int)mv[el] : 1;
}

static CCHEM_HD inline int cchem_used_valency(const CChemState* st, int i) {
    int sum = 0;
    for (int j = 0; j < st->num_atoms; j++) sum += (int)st->bond[i][j];
    return sum;
}

static CCHEM_HD inline int cchem_degree(const CChemState* st, int i) {
    int d = 0;
    for (int j = 0; j < st->num_atoms; j++) if (st->bond[i][j]) d++;
    return d;
}

static CCHEM_HD inline int cchem_free_valency(const CChemState* st, int i) {
    int f = cchem_max_valency(st->atom_type[i]) - cchem_used_valency(st, i);
    return f > 0 ? f : 0;
}

/* Count 5- and 6-membered rings via exact shortest cycle check across edges (u,v) */
static CCHEM_HD inline void cchem_count_rings(const CChemState* st, int* out_r5, int* out_r6, int* out_arom) {
    int n = st->num_atoms;
    int r5 = 0, r6 = 0, arom = 0;
    uint16_t in_ring6 = 0u;
    /* For each edge (u,v), run BFS without using direct edge (u,v) to find shortest alt path length */
    for (int u = 0; u < n; u++) {
        for (int v = u + 1; v < n; v++) {
            if (!st->bond[u][v]) continue;
            int8_t dist[CCHEM_MAX_ATOMS];
            uint8_t q[CCHEM_MAX_ATOMS];
            for (int k = 0; k < n; k++) dist[k] = -1;
            int qh = 0, qt = 0;
            dist[u] = 0;
            q[qt++] = (uint8_t)u;
            while (qh < qt) {
                int cur = q[qh++];
                if (dist[cur] >= 5) continue;
                for (int nxt = 0; nxt < n; nxt++) {
                    if (!st->bond[cur][nxt]) continue;
                    if ((cur == u && nxt == v) || (cur == v && nxt == u)) continue;
                    if (dist[nxt] < 0) {
                        dist[nxt] = (int8_t)(dist[cur] + 1);
                        q[qt++] = (uint8_t)nxt;
                    }
                }
            }
            if (dist[v] == 4) r5++;       /* 5-ring (each edge contributes -> divide by 5) */
            else if (dist[v] == 5) {      /* 6-ring */
                r6++;
                in_ring6 |= (uint16_t)((1u << u) | (1u << v));
            }
        }
    }
    int c5 = (r5 + 2) / 5;
    int c6 = (r6 + 2) / 6;
    /* Check aromatic-like conjugation in 6-rings (at least 3 double bonds among ring6 atoms) */
    if (c6 > 0) {
        int dbl = 0;
        for (int u = 0; u < n; u++) {
            if (!((in_ring6 >> u) & 1u)) continue;
            for (int v = u + 1; v < n; v++) {
                if (!((in_ring6 >> v) & 1u)) continue;
                if (st->bond[u][v] == 2) dbl++;
            }
        }
        if (dbl >= 3) arom = 1;
    }
    *out_r5 = c5;
    *out_r6 = c6;
    *out_arom = arom;
}

typedef struct CChemProps {
    int mw_x10;       /* Molecular weight * 10 */
    int logp_x100;    /* Wildman-Crippen-inspired LogP * 100 */
    int tpsa_x10;     /* Topological Polar Surface Area * 10 (A^2 * 10) */
    int hbd;          /* H-bond donors (NH, OH) */
    int hba;          /* H-bond acceptors (N, O) */
    int rot_bonds;    /* Single bonds between heavy atoms with deg>=2 */
    int r5, r6, arom;
    int has_carbonyl; /* C=O */
    int has_fluoro;
    int has_hetero_ring;
    int score_x1000;
} CChemProps;

static CCHEM_HD inline void cchem_eval_props(const CChemState* st, CChemProps* p) {
    /* Atomic weights * 10: C=120, N=140, O=160, F=190, S=321, Cl=355; H=10 */
    static const int16_t aw[6] = {120, 140, 160, 190, 321, 355};
    /* Base Crippen-like LogP contributions * 100 */
    static const int16_t lp[6] = {45, -75, -65, 35, 65, 85};
    int n = st->num_atoms;
    p->mw_x10 = 0;
    p->logp_x100 = 0;
    p->tpsa_x10 = 0;
    p->hbd = 0;
    p->hba = 0;
    p->rot_bonds = 0;
    p->has_carbonyl = 0;
    p->has_fluoro = 0;
    p->has_hetero_ring = 0;

    cchem_count_rings(st, &p->r5, &p->r6, &p->arom);

    for (int i = 0; i < n; i++) {
        int el = st->atom_type[i];
        int impl_h = cchem_free_valency(st, i);
        p->mw_x10 += (int)aw[el] + impl_h * 10;
        p->logp_x100 += (int)lp[el];
        if (el == CCHEM_EL_F) p->has_fluoro = 1;
        if (el == CCHEM_EL_N) {
            p->hba++;
            if (impl_h > 0) p->hbd++;
            p->tpsa_x10 += (impl_h == 0) ? 120 : (impl_h == 1 ? 150 : 260);
        } else if (el == CCHEM_EL_O) {
            p->hba++;
            if (impl_h > 0) p->hbd++;
            p->tpsa_x10 += (impl_h > 0) ? 202 : 171;
        } else if (el == CCHEM_EL_S) {
            p->tpsa_x10 += 100;
        }
    }

    int total_bonds = 0;
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            int b = st->bond[i][j];
            if (!b) continue;
            total_bonds++;
            if (b == 2) {
                p->logp_x100 += 10;
                if ((st->atom_type[i] == CCHEM_EL_C && st->atom_type[j] == CCHEM_EL_O) ||
                    (st->atom_type[i] == CCHEM_EL_O && st->atom_type[j] == CCHEM_EL_C)) {
                    p->has_carbonyl = 1;
                }
            } else if (b == 3) {
                p->logp_x100 -= 25; /* Strained triple bond penalty */
            } else if (b == 1 && cchem_degree(st, i) >= 2 && cchem_degree(st, j) >= 2) {
                p->rot_bonds++;
            }
        }
    }
    if (p->arom) p->logp_x100 += 45;
    int cyc = total_bonds - n + 1;
    if (cyc < 0) cyc = 0;
    if (p->r5 + p->r6 > 0) {
        for (int i = 0; i < n; i++) {
            if ((st->atom_type[i] == CCHEM_EL_N || st->atom_type[i] == CCHEM_EL_O || st->atom_type[i] == CCHEM_EL_S) &&
                cchem_degree(st, i) >= 2) {
                p->has_hetero_ring = 1;
            }
        }
    }

    /* Compute scenario-specific deterministic integer score in [0..1000+] */
    int sc = st->scen_id;
    int score = 0;
    if (sc == CCHEM_SCEN_QED_DRUG) {
        /* Target drug-like window: MW 120..220 (1200..2200), LogP 1.0..3.0 (100..300),
         * TPSA 35..80 (350..800), HBD 1..2, HBA 2..4, 1 aromatic/6-ring, low rot bonds */
        int d_mw = p->mw_x10 - 1650; if (d_mw < 0) d_mw = -d_mw;
        int s_mw = 250 - d_mw / 4; if (s_mw < 0) s_mw = 0;

        int d_lp = p->logp_x100 - 200; if (d_lp < 0) d_lp = -d_lp;
        int s_lp = 250 - d_lp; if (s_lp < 0) s_lp = 0;

        int d_tp = p->tpsa_x10 - 520; if (d_tp < 0) d_tp = -d_tp;
        int s_tp = 220 - d_tp / 3; if (s_tp < 0) s_tp = 0;

        int s_ring = (p->r6 >= 1 ? 140 : (p->r5 >= 1 ? 90 : 0)) + (p->arom ? 90 : 0);
        int s_hb = ((p->hbd >= 1 && p->hbd <= 3) ? 40 : 0) + ((p->hba >= 2 && p->hba <= 5) ? 40 : 0);
        int pen = (p->rot_bonds > 5) ? (p->rot_bonds - 5) * 25 : 0;
        score = s_mw + s_lp + s_tp + s_ring + s_hb - pen;
    } else if (sc == CCHEM_SCEN_LOGP_OPT) {
        /* Penalized LogP: reward high LogP + ring stability - excessive branching/strain */
        int pen = (cyc > 2) ? (cyc - 2) * 120 : 0;
        score = p->logp_x100 * 2 + p->r6 * 140 + p->arom * 120 - pen;
    } else if (sc == CCHEM_SCEN_TPSA_TARGET) {
        /* CNS BBB-permeable target: TPSA ~ 60 A^2 (600), HBD = 1, HBA = 2..3, LogP 1.5..2.8, MW >= 130 */
        int d_tp = p->tpsa_x10 - 600; if (d_tp < 0) d_tp = -d_tp;
        int s_tp = 350 - d_tp / 2; if (s_tp < 0) s_tp = 0;
        int d_lp = p->logp_x100 - 210; if (d_lp < 0) d_lp = -d_lp;
        int s_lp = 250 - d_lp; if (s_lp < 0) s_lp = 0;
        int s_h = (p->hbd == 1 ? 150 : (p->hbd == 2 ? 90 : 0)) + ((p->hba >= 2 && p->hba <= 3) ? 120 : 0);
        int s_r = (p->r6 >= 1 ? 130 : (p->r5 >= 1 ? 80 : 0));
        score = s_tp + s_lp + s_h + s_r;
    } else {
        /* Scaffold Match: hit target pharmacophore features for st->target_type */
        int tt = st->target_type & 3;
        score = n * 25;
        if (tt == 0) { /* Fluorobenzene-like */
            score += (p->r6 >= 1 ? 250 : 0) + (p->arom ? 250 : 0) + (p->has_fluoro ? 220 : 0);
        } else if (tt == 1) { /* Hydroxyl-pyridine-like */
            score += (p->r6 >= 1 ? 220 : 0) + (p->has_hetero_ring ? 240 : 0) + (p->hbd >= 1 ? 200 : 0) + (p->arom ? 120 : 0);
        } else if (tt == 2) { /* Ring + Carbonyl + Amine/Amide */
            score += ((p->r5 + p->r6) >= 1 ? 220 : 0) + (p->has_carbonyl ? 260 : 0) + (p->hbd >= 1 ? 180 : 0) + (p->hba >= 2 ? 120 : 0);
        } else { /* Sulfur-heterocycle + halogen */
            int has_s = 0, has_cl = 0;
            for (int i = 0; i < n; i++) {
                if (st->atom_type[i] == CCHEM_EL_S) has_s = 1;
                if (st->atom_type[i] == CCHEM_EL_CL) has_cl = 1;
            }
            score += ((p->r5 + p->r6) >= 1 ? 220 : 0) + (has_s ? 240 : 0) + (has_cl ? 220 : 0) + (p->has_hetero_ring ? 140 : 0);
        }
    }
    if (score < 0) score = 0;
    p->score_x1000 = score;
}

static CCHEM_HD inline uint32_t cchem_legal_mask(const CChemState* st) {
    if (st->done) return (1u << 31);
    uint32_t mask = (1u << 31); /* 31 = wait always legal */
    int n = st->num_atoms;
    int f = st->focus;
    int pf = st->prev_focus;
    int fv_f = cchem_free_valency(st, f);
    int uv_f = cchem_used_valency(st, f);

    /* 0..13: Select focus atom */
    for (int i = 0; i < n; i++) {
        if (i != f) mask |= (1u << i);
    }
    /* 14..19: Attach new heavy atom {C,N,O,F,S,Cl} to focus */
    if (n < CCHEM_MAX_ATOMS && fv_f >= 1) {
        for (int el = 0; el < CCHEM_NUM_ELEMENTS; el++) {
            mask |= (1u << (14 + el));
        }
    }
    /* 20: Upgrade bond (focus, prev_focus) */
    if (pf != f && pf < n && st->bond[f][pf] >= 1 && st->bond[f][pf] < 3 &&
        fv_f >= 1 && cchem_free_valency(st, pf) >= 1) {
        mask |= (1u << 20);
    }
    /* 21: Ring closure single bond (focus, prev_focus) */
    if (pf != f && pf < n && st->bond[f][pf] == 0 &&
        fv_f >= 1 && cchem_free_valency(st, pf) >= 1) {
        mask |= (1u << 21);
    }
    /* 22: Remove leaf atom focus (preserves graph connectivity!) */
    if (n > 2 && cchem_degree(st, f) == 1) {
        mask |= (1u << 22);
    }
    /* 23..28: Mutate element of focus */
    for (int el = 0; el < CCHEM_NUM_ELEMENTS; el++) {
        if (el != st->atom_type[f] && uv_f <= cchem_max_valency(el)) {
            mask |= (1u << (23 + el));
        }
    }
    /* 29: Downgrade bond (focus, prev_focus) */
    if (pf != f && pf < n && st->bond[f][pf] >= 2) {
        mask |= (1u << 29);
    }
    /* 30: Commit / synthesize molecule */
    if (n >= 4) {
        mask |= (1u << 30);
    }
    return mask;
}

static CCHEM_HD inline void cchem_reset(CChemState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CChemState));
    st->rng_state = seed ? seed : 0xC4E3CAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(cchem_rng_next(&st->rng_state) % CCHEM_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CCHEM_NUM_SCENARIOS);
    st->max_steps = 36;
    st->target_type = (uint8_t)(cchem_rng_next(&st->rng_state) & 3u);

    /* Start from ethane seed (C-C) so focus=1, prev_focus=0 immediately valid */
    st->num_atoms = 2;
    st->atom_type[0] = CCHEM_EL_C;
    st->atom_type[1] = CCHEM_EL_C;
    st->bond[0][1] = 1;
    st->bond[1][0] = 1;
    st->focus = 1;
    st->prev_focus = 0;

    CChemProps p;
    cchem_eval_props(st, &p);
    st->cur_score_x1000 = p.score_x1000;
    st->best_score_x1000 = p.score_x1000;
    st->rings5 = (uint8_t)p.r5;
    st->rings6 = (uint8_t)p.r6;
}

static CCHEM_HD inline void cchem_write_obs(const CChemState* st, float* obs) {
    for (int i = 0; i < CCHEM_OBS_SIZE; i++) obs[i] = 0.0f;
    int n = st->num_atoms;
    /* Per-atom features: 14 * 10 = 140 floats (0..139) */
    for (int i = 0; i < CCHEM_MAX_ATOMS; i++) {
        int b = i * 10;
        if (i < n) {
            obs[b + st->atom_type[i]] = 1.0f; /* 0..5 element one-hot */
            obs[b + 6] = (float)cchem_free_valency(st, i) * 0.25f;
            obs[b + 7] = (float)cchem_degree(st, i) * 0.25f;
            obs[b + 8] = (i == st->focus) ? 1.0f : 0.0f;
            obs[b + 9] = (i == st->prev_focus) ? 1.0f : ((st->bond[st->focus][i] > 0) ? 0.5f : 0.0f);
        }
    }
    /* Global molecular descriptors: 20 floats (140..159) */
    CChemProps p;
    cchem_eval_props(st, &p);
    obs[140] = (float)n / (float)CCHEM_MAX_ATOMS;
    obs[141] = (float)p.mw_x10 * (1.0f / 3000.0f);
    obs[142] = (float)p.logp_x100 * (1.0f / 500.0f);
    obs[143] = (float)p.tpsa_x10 * (1.0f / 1200.0f);
    obs[144] = (float)p.hbd * 0.2f;
    obs[145] = (float)p.hba * 0.2f;
    obs[146] = (float)p.r5 * 0.5f;
    obs[147] = (float)p.r6 * 0.5f;
    obs[148] = (float)p.arom;
    obs[149] = (float)p.score_x1000 * 0.001f;
    obs[150] = (float)st->best_score_x1000 * 0.001f;
    obs[151] = (float)st->steps / (float)st->max_steps;
    if (st->scen_id < CCHEM_NUM_SCENARIOS) obs[152 + st->scen_id] = 1.0f;
    obs[156 + (st->target_type & 3)] = 1.0f;

    /* Legal action mask: 32 floats (160..191) */
    uint32_t mask = cchem_legal_mask(st);
    for (int a = 0; a < CCHEM_NUM_ACTIONS; a++) {
        obs[160 + a] = ((mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

static CCHEM_HD inline float cchem_step(CChemState* st, int action) {
    if (st->done) return 0.0f;
    uint32_t mask = cchem_legal_mask(st);
    if (action < 0 || action >= CCHEM_NUM_ACTIONS || !((mask >> action) & 1u)) {
        action = 31;
    }

    int prev_score = st->cur_score_x1000;
    int32_t rew_m = -10;
    st->steps++;

    if (action < 14) {
        st->prev_focus = st->focus;
        st->focus = (uint8_t)action;
    } else if (action >= 14 && action <= 19) {
        int el = action - 14;
        int nid = st->num_atoms;
        st->atom_type[nid] = (uint8_t)el;
        st->bond[st->focus][nid] = 1;
        st->bond[nid][st->focus] = 1;
        st->num_atoms++;
        st->prev_focus = st->focus;
        st->focus = (uint8_t)nid;
    } else if (action == 20) {
        st->bond[st->focus][st->prev_focus]++;
        st->bond[st->prev_focus][st->focus]++;
    } else if (action == 21) {
        st->bond[st->focus][st->prev_focus] = 1;
        st->bond[st->prev_focus][st->focus] = 1;
    } else if (action == 22) {
        /* Remove leaf atom st->focus by swapping last atom into its slot */
        int rm = st->focus;
        int last = st->num_atoms - 1;
        int parent = 0;
        for (int j = 0; j < st->num_atoms; j++) {
            if (st->bond[rm][j]) { parent = j; break; }
        }
        if (parent == last) parent = rm;
        if (rm != last) {
            st->atom_type[rm] = st->atom_type[last];
            for (int j = 0; j < st->num_atoms; j++) {
                uint8_t b = (j == rm) ? 0 : st->bond[last][j];
                st->bond[rm][j] = b;
                st->bond[j][rm] = b;
            }
            st->bond[rm][rm] = 0;
        }
        for (int j = 0; j < st->num_atoms; j++) {
            st->bond[last][j] = 0;
            st->bond[j][last] = 0;
        }
        st->atom_type[last] = 0;
        st->num_atoms--;
        st->focus = (uint8_t)parent;
        st->prev_focus = (uint8_t)(parent == 0 ? (st->num_atoms > 1 ? 1 : 0) : 0);
    } else if (action >= 23 && action <= 28) {
        st->atom_type[st->focus] = (uint8_t)(action - 23);
    } else if (action == 29) {
        st->bond[st->focus][st->prev_focus]--;
        st->bond[st->prev_focus][st->focus]--;
    } else if (action == 30) {
        st->done = 1;
    }

    CChemProps p;
    cchem_eval_props(st, &p);
    st->cur_score_x1000 = p.score_x1000;
    st->rings5 = (uint8_t)p.r5;
    st->rings6 = (uint8_t)p.r6;

    rew_m += 5 * (p.score_x1000 - prev_score);
    if (p.score_x1000 > st->best_score_x1000) {
        st->best_score_x1000 = p.score_x1000;
    }

    if (st->steps >= st->max_steps) st->done = 1;

    if (st->done) {
        int win_thresh = (st->scen_id == CCHEM_SCEN_LOGP_OPT) ? 950 : 760;
        if (st->cur_score_x1000 >= win_thresh) {
            st->won = 1;
            rew_m += 3000 + 5 * (st->cur_score_x1000 - win_thresh);
        }
    }

    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CCHEM_HD inline float cchem_score(const CChemState* st) {
    return (float)st->best_score_x1000 * 0.1f;
}
