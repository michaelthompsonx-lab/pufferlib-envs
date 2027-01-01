#ifndef CDIP_ENV_H
#define CDIP_ENV_H

#include "cdip_types.h"

#ifdef CDIP_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA No-Press Diplomacy Engine (Simultaneous Order Adjudicator)
//   Provinces (22):
//     0:LON(SC,E)  1:ENG(Sea)   2:NTH(Sea)   3:PAR(SC,F)  4:MAR(SC,F)
//     5:BEL(SC,N)  6:SPA(SC,N)  7:BER(SC,G)  8:MUN(SC,G)  9:KIE(SC,G)
//    10:ROM(SC,I) 11:VEN(SC,I) 12:WMS(Sea)  13:ION(Sea)  14:VIE(SC,A)
//    15:BUD(SC,A) 16:SER(SC,N) 17:WAR(SC,R) 18:MOS(SC,R) 19:SEV(SC,R)
//    20:CON(SC,T) 21:BLA(Sea)
//   14 Supply Centers (SC bitmask): {0,3,4,5,6,7,8,9,10,11,14,15,16,17,18,19,20} -> wait: 17 SCs! Solo win = 9 SCs!
//   4 Sea zones: {1(ENG), 2(NTH), 12(WMS), 13(ION), 21(BLA)} -> 5 seas, 17 coastal/land SCs!
// ============================================================================

CDIP_HD uint32_t cdip_adj_mask(int p) {
    static const uint32_t ADJ[CDIP_PROVS] = {
        /* 0 LON */ (1u<<1)|(1u<<2),
        /* 1 ENG */ (1u<<0)|(1u<<2)|(1u<<3)|(1u<<5)|(1u<<6),
        /* 2 NTH */ (1u<<0)|(1u<<1)|(1u<<5)|(1u<<9),
        /* 3 PAR */ (1u<<1)|(1u<<4)|(1u<<5)|(1u<<6)|(1u<<8),
        /* 4 MAR */ (1u<<3)|(1u<<6)|(1u<<8)|(1u<<11)|(1u<<12),
        /* 5 BEL */ (1u<<1)|(1u<<2)|(1u<<3)|(1u<<8)|(1u<<9),
        /* 6 SPA */ (1u<<1)|(1u<<3)|(1u<<4)|(1u<<12),
        /* 7 BER */ (1u<<8)|(1u<<9)|(1u<<14)|(1u<<17),
        /* 8 MUN */ (1u<<3)|(1u<<4)|(1u<<5)|(1u<<7)|(1u<<9)|(1u<<11)|(1u<<14),
        /* 9 KIE */ (1u<<2)|(1u<<5)|(1u<<7)|(1u<<8),
        /*10 ROM */ (1u<<11)|(1u<<12)|(1u<<13),
        /*11 VEN */ (1u<<4)|(1u<<8)|(1u<<10)|(1u<<13)|(1u<<14),
        /*12 WMS */ (1u<<4)|(1u<<6)|(1u<<10)|(1u<<13),
        /*13 ION */ (1u<<10)|(1u<<11)|(1u<<12)|(1u<<16)|(1u<<20),
        /*14 VIE */ (1u<<7)|(1u<<8)|(1u<<11)|(1u<<15)|(1u<<17),
        /*15 BUD */ (1u<<14)|(1u<<16)|(1u<<17)|(1u<<19),
        /*16 SER */ (1u<<13)|(1u<<15)|(1u<<19)|(1u<<20),
        /*17 WAR */ (1u<<7)|(1u<<14)|(1u<<15)|(1u<<18)|(1u<<19),
        /*18 MOS */ (1u<<17)|(1u<<19),
        /*19 SEV */ (1u<<15)|(1u<<16)|(1u<<17)|(1u<<18)|(1u<<21),
        /*20 CON */ (1u<<13)|(1u<<16)|(1u<<21),
        /*21 BLA */ (1u<<19)|(1u<<20)
    };
    return (p >= 0 && p < CDIP_PROVS) ? ADJ[p] : 0u;
}

CDIP_HD int cdip_is_sea(int p) {
    return (p == 1 || p == 2 || p == 12 || p == 13 || p == 21);
}

CDIP_HD int cdip_is_sc(int p) {
    return !cdip_is_sea(p); // 17 Supply Centers; Solo Win = 9 SCs!
}

CDIP_HD int cdip_can_enter(int unit_type, int prov) {
    if (unit_type == 1) return !cdip_is_sea(prov); // Army cannot enter pure sea without convoy
    // Fleet can enter sea zones or coastal provinces (all except MUN(8), VIE(14), BUD(15), WAR(17), MOS(18))
    if (prov == 8 || prov == 14 || prov == 15 || prov == 17 || prov == 18) return 0;
    return 1;
}

CDIP_HD void cdip_recount(CDipState* s) {
    for (int p = 0; p < CDIP_POWERS; ++p) { s->sc_count[p] = 0; s->unit_count[p] = 0; }
    for (int i = 0; i < CDIP_PROVS; ++i) {
        if (s->sc_owner[i] > 0 && s->sc_owner[i] <= CDIP_POWERS) s->sc_count[s->sc_owner[i] - 1]++;
        if (s->unit_owner[i] > 0 && s->unit_owner[i] <= CDIP_POWERS) s->unit_count[s->unit_owner[i] - 1]++;
    }
}

CDIP_HD uint32_t cdip_compute_legal(const CDipState* s) {
    uint32_t m = (1u << 31); // Hold/Consolidate always legal
    uint8_t me = (uint8_t)(s->agent_power + 1);
    for (int u = 0; u < CDIP_PROVS; ++u) {
        if (s->unit_owner[u] != me) continue;
        uint32_t adj = cdip_adj_mask(u);
        for (int dst = 0; dst < CDIP_PROVS; ++dst) {
            if (((adj >> dst) & 1u) && cdip_can_enter(s->unit_type[u], dst)) {
                m |= (1u << dst);
            }
        }
    }
    // Support-Attack (22..27) and Support-Hold (28..30) legal if we have >= 2 units
    if (s->unit_count[s->agent_power] >= 2) {
        m |= (0x3Fu << 22) | (0x07u << 28);
    }
    return m;
}

// Order types for simultaneous adjudication:
//   0=Hold, 1=Move(dst), 2=SupportHold(tgt), 3=SupportMove(src->dst)
CDIP_HD void cdip_adjudicate_simultaneous(CDipState* s, const uint8_t* ord_type, const uint8_t* ord_dst, const uint8_t* ord_sup_src) {
    uint8_t cut[CDIP_PROVS];
    uint8_t str[CDIP_PROVS];
    for (int i = 0; i < CDIP_PROVS; ++i) { cut[i] = 0; str[i] = (s->unit_owner[i] ? 1 : 0); }

    // Pass 1: Detect Support Cuts (an attack on a supporting unit from a province other than the supported destination cuts support!)
    for (int i = 0; i < CDIP_PROVS; ++i) {
        if (!s->unit_owner[i] || ord_type[i] != 1) continue;
        int d = ord_dst[i];
        if (d < CDIP_PROVS && s->unit_owner[d] && s->unit_owner[d] != s->unit_owner[i]) {
            if (ord_type[d] == 2 || (ord_type[d] == 3 && ord_dst[d] != i)) {
                cut[d] = 1;
            }
        }
    }

    // Pass 2: Accumulate uncut Support strengths!
    for (int i = 0; i < CDIP_PROVS; ++i) {
        if (!s->unit_owner[i] || cut[i]) continue;
        if (ord_type[i] == 2) {
            int tgt = ord_dst[i];
            if (tgt < CDIP_PROVS && s->unit_owner[tgt] && ord_type[tgt] != 1) str[tgt]++;
        } else if (ord_type[i] == 3) {
            int src = ord_sup_src[i], dst = ord_dst[i];
            if (src < CDIP_PROVS && s->unit_owner[src] && ord_type[src] == 1 && ord_dst[src] == dst) str[src]++;
        }
    }

    // Pass 3: Resolve Simultaneous Moves, Head-to-Head Battles & Multi-Unit Standoff Bounces!
    uint8_t next_own[CDIP_PROVS];
    uint8_t next_typ[CDIP_PROVS];
    uint8_t moved[CDIP_PROVS];
    for (int i = 0; i < CDIP_PROVS; ++i) {
        next_own[i] = s->unit_owner[i];
        next_typ[i] = s->unit_type[i];
        moved[i] = 0;
    }

    for (int dst = 0; dst < CDIP_PROVS; ++dst) {
        int best_src = -1, best_str = 0, tie = 0;
        for (int src = 0; src < CDIP_PROVS; ++src) {
            if (!s->unit_owner[src] || ord_type[src] != 1 || ord_dst[src] != dst) continue;
            int st = (int)str[src];
            // Head-to-head swap check: if defender is moving directly into src, must exceed defender strength
            if (s->unit_owner[dst] && ord_type[dst] == 1 && ord_dst[dst] == src && st <= (int)str[dst]) continue;
            if (st > best_str) { best_str = st; best_src = src; tie = 0; }
            else if (st == best_str) { tie = 1; }
        }
        if (best_src < 0 || tie) continue; // Standoff bounce!

        // Check defender strength if dst is occupied and not vacating
        int def_str = 0;
        if (s->unit_owner[dst]) {
            if (s->unit_owner[dst] == s->unit_owner[best_src]) continue; // Never self-dislodge!
            def_str = (int)str[dst];
        }
        if (best_str > def_str) {
            // Successful move / dislodgement!
            next_own[dst] = s->unit_owner[best_src];
            next_typ[dst] = s->unit_type[best_src];
            moved[best_src] = 1;
        }
    }

    // Clear vacated origins (unless another successful mover entered them)
    for (int i = 0; i < CDIP_PROVS; ++i) {
        if (moved[i] && next_own[i] == s->unit_owner[i]) {
            next_own[i] = 0;
            next_typ[i] = 0;
        }
    }
    for (int i = 0; i < CDIP_PROVS; ++i) {
        s->unit_owner[i] = next_own[i];
        s->unit_type[i] = next_typ[i];
    }
}

CDIP_HD_NOINLINE void cdip_reset(CDipState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CDipState));
    s->rng = seed ? seed : 0xD1901901u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CDIP_SCEN_ALL) ? scenario : CDIP_SCEN_EUROPE_7P);
    s->active_scen = (s->scenario == CDIP_SCEN_ALL) ? (uint8_t)(cdip_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_turns = CDIP_MAX_TURNS;

    s->agent_power = (s->active_scen == CDIP_SCEN_ITALY_MED) ? 3 :
                     (s->active_scen == CDIP_SCEN_RUSSIA_EAST) ? 5 : 0; // 0=France, 3=Italy, 5=Russia

    // Authentic 1901 European Diplomacy Starting Positions
    // Power IDs: 1=France, 2=England, 3=Germany, 4=Italy, 5=Austria, 6=Russia, 7=Turkey
    s->sc_owner[3] = 1;  s->unit_owner[3] = 1;  s->unit_type[3] = 1;  // F PAR (A)
    s->sc_owner[4] = 1;  s->unit_owner[4] = 1;  s->unit_type[4] = 2;  // F MAR (F)
    s->sc_owner[0] = 2;  s->unit_owner[0] = 2;  s->unit_type[0] = 2;  // E LON (F)
    s->unit_owner[2] = 2; s->unit_type[2] = 2;                        // E NTH (F)
    s->sc_owner[7] = 3;  s->unit_owner[7] = 3;  s->unit_type[7] = 1;  // G BER (A)
    s->sc_owner[8] = 3;  s->unit_owner[8] = 3;  s->unit_type[8] = 1;  // G MUN (A)
    s->sc_owner[9] = 3;  s->unit_owner[9] = 3;  s->unit_type[9] = 2;  // G KIE (F)
    if (s->active_scen != CDIP_SCEN_FRANCE_DUEL) {
        s->sc_owner[10] = 4; s->unit_owner[10] = 4; s->unit_type[10] = 2; // I ROM (F)
        s->sc_owner[11] = 4; s->unit_owner[11] = 4; s->unit_type[11] = 1; // I VEN (A)
        s->sc_owner[14] = 5; s->unit_owner[14] = 5; s->unit_type[14] = 1; // A VIE (A)
        s->sc_owner[15] = 5; s->unit_owner[15] = 5; s->unit_type[15] = 1; // A BUD (A)
        s->sc_owner[17] = 6; s->unit_owner[17] = 6; s->unit_type[17] = 1; // R WAR (A)
        s->sc_owner[18] = 6; s->unit_owner[18] = 6; s->unit_type[18] = 1; // R MOS (A)
        s->sc_owner[19] = 6; s->unit_owner[19] = 6; s->unit_type[19] = 2; // R SEV (F)
        s->sc_owner[20] = 7; s->unit_owner[20] = 7; s->unit_type[20] = 2; // T CON (F)
    }
    cdip_recount(s);
    s->prev_sc = s->sc_count[s->agent_power];
    s->legal_mask = cdip_compute_legal(s);
}

CDIP_HD_NOINLINE float cdip_step(CDipState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CDIP_NUM_ACTIONS) action = 31;

    uint8_t ord_type[CDIP_PROVS];
    uint8_t ord_dst[CDIP_PROVS];
    uint8_t ord_sup_src[CDIP_PROVS];
    for (int i = 0; i < CDIP_PROVS; ++i) { ord_type[i] = 0; ord_dst[i] = (uint8_t)i; ord_sup_src[i] = (uint8_t)i; }

    uint8_t me = (uint8_t)(s->agent_power + 1);

    // 1. Decode Agent's Coordinated Fleet/Army Orders
    if (action < CDIP_PROVS) {
        // Coordinated attack/move toward target province `action` with automatic flanking support!
        int main_src = -1;
        for (int u = 0; u < CDIP_PROVS; ++u) {
            if (s->unit_owner[u] != me) continue;
            if (((cdip_adj_mask(u) >> action) & 1u) && cdip_can_enter(s->unit_type[u], action)) {
                if (main_src < 0) {
                    main_src = u;
                    ord_type[u] = 1; ord_dst[u] = (uint8_t)action;
                } else {
                    // Second adjacent friendly unit automatically gives Support-Move!
                    ord_type[u] = 3; ord_dst[u] = (uint8_t)action; ord_sup_src[u] = (uint8_t)main_src;
                }
            }
        }
        // Other owned units advance toward closest non-owned SC
        for (int u = 0; u < CDIP_PROVS; ++u) {
            if (s->unit_owner[u] != me || ord_type[u] != 0) continue;
            uint32_t adj = cdip_adj_mask(u);
            for (int d = 0; d < CDIP_PROVS; ++d) {
                if (((adj >> d) & 1u) && cdip_is_sc(d) && s->sc_owner[d] != me && cdip_can_enter(s->unit_type[u], d) && d != action) {
                    ord_type[u] = 1; ord_dst[u] = (uint8_t)d; break;
                }
            }
        }
    } else if (action < 28) {
        // Support-Attack key contested border SC
        static const uint8_t HOT_SCS[6] = { 5, 6, 8, 11, 16, 17 }; // BEL, SPA, MUN, VEN, SER, WAR
        int tgt = HOT_SCS[action - 22];
        int main_src = -1;
        for (int u = 0; u < CDIP_PROVS; ++u) {
            if (s->unit_owner[u] != me) continue;
            if (((cdip_adj_mask(u) >> tgt) & 1u) && cdip_can_enter(s->unit_type[u], tgt)) {
                if (main_src < 0) { main_src = u; ord_type[u] = 1; ord_dst[u] = (uint8_t)tgt; }
                else { ord_type[u] = 3; ord_dst[u] = (uint8_t)tgt; ord_sup_src[u] = (uint8_t)main_src; }
            }
        }
    } else if (action < 31) {
        // Defensive Support-Hold chain across own SCs
        int anchor = -1;
        for (int u = 0; u < CDIP_PROVS; ++u) {
            if (s->unit_owner[u] == me && cdip_is_sc(u)) { anchor = u; break; }
        }
        if (anchor >= 0) {
            for (int u = 0; u < CDIP_PROVS; ++u) {
                if (s->unit_owner[u] == me && u != anchor && ((cdip_adj_mask(u) >> anchor) & 1u)) {
                    ord_type[u] = 2; ord_dst[u] = (uint8_t)anchor;
                }
            }
        }
    }

    // 2. Competitive Scripted AI Orders for the other 6 Great Powers
    for (int p = 1; p <= CDIP_POWERS; ++p) {
        if (p == me) continue;
        int main_atk_src = -1, main_atk_dst = -1;
        for (int u = 0; u < CDIP_PROVS; ++u) {
            if (s->unit_owner[u] != p) continue;
            uint32_t adj = cdip_adj_mask(u);
            // If we can support a fellow power's attack, 50% chance to give Support-Move!
            if (main_atk_src >= 0 && ((adj >> main_atk_dst) & 1u) && (cdip_xorshift32(&s->rng) & 1u)) {
                ord_type[u] = 3; ord_dst[u] = (uint8_t)main_atk_dst; ord_sup_src[u] = (uint8_t)main_atk_src;
                continue;
            }
            int best_d = -1, best_sc = -1;
            for (int d = 0; d < CDIP_PROVS; ++d) {
                if (!((adj >> d) & 1u) || !cdip_can_enter(s->unit_type[u], d)) continue;
                int val = (int)(cdip_xorshift32(&s->rng) & 7u);
                if (cdip_is_sc(d) && s->sc_owner[d] != p) val += 14;
                if (s->unit_owner[d] == 0) val += 6;
                if (s->unit_owner[d] == me) val += 4;
                if (val > best_sc) { best_sc = val; best_d = d; }
            }
            if (best_d >= 0 && (cdip_xorshift32(&s->rng) & 3u) != 0u) {
                ord_type[u] = 1; ord_dst[u] = (uint8_t)best_d;
                if (main_atk_src < 0) { main_atk_src = u; main_atk_dst = best_d; }
            }
        }
    }

    // 3. Simultaneous Adjudication!
    cdip_adjudicate_simultaneous(s, ord_type, ord_dst, ord_sup_src);

    // 4. Fall Supply Center Capture + Winter Builds / Disbands
    if (s->season == 1) {
        for (int i = 0; i < CDIP_PROVS; ++i) {
            if (cdip_is_sc(i) && s->unit_owner[i] > 0) s->sc_owner[i] = s->unit_owner[i];
        }
        cdip_recount(s);
        // Winter Builds: if sc_count > unit_count, spawn on open owned SC; if <, disband excess
        for (int p = 0; p < CDIP_POWERS; ++p) {
            uint8_t pid = (uint8_t)(p + 1);
            while (s->unit_count[p] < s->sc_count[p]) {
                int built = 0;
                for (int i = 0; i < CDIP_PROVS; ++i) {
                    if (s->sc_owner[i] == pid && s->unit_owner[i] == 0) {
                        s->unit_owner[i] = pid;
                        s->unit_type[i] = (i == 0 || i == 4 || i == 9 || i == 10 || i == 19 || i == 20) ? 2 : 1;
                        s->unit_count[p]++;
                        built = 1;
                        break;
                    }
                }
                if (!built) break;
            }
            while (s->unit_count[p] > s->sc_count[p]) {
                int rem = 0;
                for (int i = CDIP_PROVS - 1; i >= 0; --i) {
                    if (s->unit_owner[i] == pid) {
                        s->unit_owner[i] = 0; s->unit_type[i] = 0; s->unit_count[p]--; rem = 1; break;
                    }
                }
                if (!rem) break;
            }
        }
        s->season = 0; s->year++;
    } else {
        cdip_recount(s);
        s->season = 1;
    }

    // 5. Reward & Termination (Solo Victory at 9 SCs, or 5 SCs in France Duel!)
    int win_sc = (s->active_scen == CDIP_SCEN_FRANCE_DUEL) ? 5 : 9;
    int cur_sc = (int)s->sc_count[s->agent_power];
    int32_t rm = (cur_sc - (int)s->prev_sc) * 600 + cur_sc * 10 - 15;
    s->prev_sc = (uint8_t)cur_sc;
    s->score = (uint32_t)(cur_sc * 100 + s->unit_count[s->agent_power] * 25);

    s->turn++;
    if (cur_sc >= win_sc) {
        s->terminal = 1; s->won = 1; rm += 5000; s->score += 500;
    } else if (cur_sc == 0 || s->unit_count[s->agent_power] == 0) {
        s->terminal = 1; s->won = 0; rm -= 3000;
    } else if (s->turn >= s->max_turns) {
        s->terminal = 1;
        int max_other = 0;
        for (int p = 0; p < CDIP_POWERS; ++p) if (p != s->agent_power && s->sc_count[p] > max_other) max_other = s->sc_count[p];
        if (cur_sc > max_other) { s->won = 1; rm += 2500; }
    }

    s->legal_mask = cdip_compute_legal(s);
    s->ep_return_milli += rm;
    return (float)rm * 0.001f;
}

CDIP_HD_NOINLINE void cdip_write_obs_f32(const CDipState* s, float* out) {
    int k = 0;
    uint8_t me = (uint8_t)(s->agent_power + 1);
    // 22 provinces x 5 features = 110 floats (my_unit, enemy_unit, unit_type, my_sc, enemy_sc)
    for (int i = 0; i < CDIP_PROVS; ++i) {
        out[k++] = (s->unit_owner[i] == me) ? 1.0f : 0.0f;
        out[k++] = (s->unit_owner[i] > 0 && s->unit_owner[i] != me) ? ((float)s->unit_owner[i] / 7.0f) : 0.0f;
        out[k++] = (float)s->unit_type[i] * 0.5f;
        out[k++] = (s->sc_owner[i] == me) ? 1.0f : 0.0f;
        out[k++] = (s->sc_owner[i] > 0 && s->sc_owner[i] != me) ? ((float)s->sc_owner[i] / 7.0f) : 0.0f;
    }
    // 7 powers SC + unit counts = 14 floats -> 124
    for (int p = 0; p < CDIP_POWERS; ++p) out[k++] = (float)s->sc_count[p] / 17.0f;
    for (int p = 0; p < CDIP_POWERS; ++p) out[k++] = (float)s->unit_count[p] / 17.0f;
    // 32 legal mask bits -> 156
    for (int a = 0; a < CDIP_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
    // Metadata -> 192
    out[k++] = (float)s->season;
    out[k++] = (float)s->turn / (float)CDIP_MAX_TURNS;
    out[k++] = (float)s->agent_power / 6.0f;
    out[k++] = (float)s->sc_count[s->agent_power] / 9.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    while (k < CDIP_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CDIP_GPU_BUILD
CDIP_HD void cdip_write_obs_bf16(const CDipState* s, __nv_bfloat16* out) {
    float tmp[CDIP_OBS_SIZE];
    cdip_write_obs_f32(s, tmp);
    for (int i = 0; i < CDIP_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CDIP_ENV_H
