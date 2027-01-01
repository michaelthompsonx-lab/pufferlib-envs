#ifndef CS_ENV_H
#define CS_ENV_H

#include "cs_types.h"

/* ============================================================================
 * Pure-C / CUDA SMACv2 (StarCraft II Multi-Unit Tactical Micro Engine)
 *
 * Decentralized CTDE parameter-sharing execution:
 *   - Each RL step receives an action for active alive ally `s->cur_ally`
 *     with exact egocentric sight-range observation & exact legal action mask.
 *   - Once the last alive ally submits its command for the tick, ALL allies
 *     and built-in SC2 enemy AI units execute movement, focus-fire attacks,
 *     splash damage, Medivac healing, and Protoss shield regeneration
 *     simultaneously!
 * ============================================================================ */

CS_HD float cs_dist2(float ax, float ay, float bx, float by) {
    float dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}

CS_HD void cs_init_unit(CSUnit* u, uint8_t type, float x, float y) {
    CSUnitStats st = cs_unit_stats(type);
    u->x = cs_clampf(x, 1.0f, CS_MAP_SIZE - 1.0f);
    u->y = cs_clampf(y, 1.0f, CS_MAP_SIZE - 1.0f);
    u->hp = st.max_hp;
    u->shield = st.max_shield;
    u->type = type;
    u->alive = 1;
    u->cd = 0;
    u->hit_timer = 10;
    u->pending_act = CS_ACT_STOP;
}

/* Compute exact legal action bitmask for active ally `u_idx` */
CS_HD uint32_t cs_compute_legal_mask(const CSmacState* s, int u_idx) {
    if (s->terminal || u_idx < 0 || u_idx >= (int)s->n_allies || !s->ally[u_idx].alive) {
        return 1u << CS_ACT_NOOP;
    }
    const CSUnit* u = &s->ally[u_idx];
    CSUnitStats st = cs_unit_stats(u->type);
    uint32_t mask = (1u << CS_ACT_STOP);
    if (u->y + st.speed < CS_MAP_SIZE - 0.5f) mask |= (1u << CS_ACT_NORTH);
    if (u->y - st.speed > 0.5f)               mask |= (1u << CS_ACT_SOUTH);
    if (u->x + st.speed < CS_MAP_SIZE - 0.5f) mask |= (1u << CS_ACT_EAST);
    if (u->x - st.speed > 0.5f)               mask |= (1u << CS_ACT_WEST);

    float rng2 = st.range * st.range;
    if (u->cd == 0) {
        if (st.is_healer) {
            /* Medivac heals wounded non-Medivac allies in range */
            for (int j = 0; j < (int)s->n_allies; j++) {
                if (j == u_idx || !s->ally[j].alive) continue;
                CSUnitStats aj = cs_unit_stats(s->ally[j].type);
                if (aj.is_healer) continue;
                if (s->ally[j].hp < aj.max_hp && cs_dist2(u->x, u->y, s->ally[j].x, s->ally[j].y) <= rng2) {
                    mask |= (1u << (CS_ACT_ATK0 + j));
                }
            }
        } else {
            for (int e = 0; e < (int)s->n_enemies; e++) {
                if (!s->enemy[e].alive) continue;
                if (cs_dist2(u->x, u->y, s->enemy[e].x, s->enemy[e].y) <= rng2) {
                    mask |= (1u << (CS_ACT_ATK0 + e));
                }
            }
        }
    }
    return mask;
}

CS_HD int cs_next_alive_ally(const CSmacState* s, int start) {
    for (int i = start; i < (int)s->n_allies; i++) {
        if (s->ally[i].alive) return i;
    }
    return -1;
}

/* Apply damage to target unit with SC2 shields & armor; returns total HP+shield damage dealt */
CS_HD float cs_apply_damage(CSUnit* tgt, float raw_dmg, float bonus_armored, int* killed_out) {
    if (!tgt->alive) return 0.0f;
    CSUnitStats tst = cs_unit_stats(tgt->type);
    float dmg = raw_dmg + (tst.is_armored ? bonus_armored : 0.0f);
    float dealt = 0.0f;
    tgt->hit_timer = 0;

    if (tgt->shield > 0.0f) {
        float s_dmg = (dmg < tgt->shield) ? dmg : tgt->shield;
        tgt->shield -= s_dmg;
        dealt += s_dmg;
        dmg -= s_dmg;
    }
    if (dmg > 0.0f) {
        float eff = dmg - tst.armor;
        if (eff < 0.5f) eff = 0.5f;
        float h_dmg = (eff < tgt->hp) ? eff : tgt->hp;
        tgt->hp -= h_dmg;
        dealt += h_dmg;
        if (tgt->hp <= 0.0f) {
            tgt->hp = 0.0f;
            tgt->alive = 0;
            if (killed_out) *killed_out = 1;
        }
    }
    return dealt;
}

/* Reset battle with procedural SMACv2 unit compositions & spawn geometries (reflect + surround) */
CS_HD void cs_reset(CSmacState* s, int requested_scen, uint32_t seed) {
    uint32_t rng = seed ? seed : 0x5A5A1234u;
    memset(s, 0, sizeof(CSmacState));
    s->rng = rng;

    int scen = requested_scen;
    if (scen == CS_SCEN_ALL || scen < 0 || scen >= CS_NUM_SCENARIOS) {
        scen = (int)(cs_xorshift32(&s->rng) % (uint32_t)CS_NUM_SCENARIOS);
    }
    s->scen_id = (uint8_t)scen;

    uint8_t a_types[CS_MAX_UNITS];
    uint8_t e_types[CS_MAX_UNITS];
    int na = 5, ne = 5;

    if (scen == CS_SCEN_TERRAN_5V5 || scen == CS_SCEN_TERRAN_10V10) {
        na = ne = (scen == CS_SCEN_TERRAN_10V10) ? 10 : 5;
        for (int i = 0; i < na; i++) {
            uint32_t r = cs_xorshift32(&s->rng) % 100u;
            uint8_t ut = (r < 55u) ? CS_U_MARINE : ((r < 85u) ? CS_U_MARAUDER : CS_U_MEDIVAC);
            if (i == 0 && ut == CS_U_MEDIVAC) ut = CS_U_MARINE; /* Ensure at least 1 combatant */
            a_types[i] = e_types[i] = ut;
        }
    } else if (scen == CS_SCEN_PROTOSS_5V5) {
        na = ne = 5;
        for (int i = 0; i < na; i++) {
            uint32_t r = cs_xorshift32(&s->rng) % 100u;
            uint8_t ut = (r < 45u) ? CS_U_STALKER : ((r < 90u) ? CS_U_ZEALOT : CS_U_COLOSSUS);
            a_types[i] = e_types[i] = ut;
        }
    } else if (scen == CS_SCEN_ZERG_5V5) {
        na = ne = 5;
        for (int i = 0; i < na; i++) {
            uint32_t r = cs_xorshift32(&s->rng) % 100u;
            uint8_t ut = (r < 45u) ? CS_U_ZERGLING : ((r < 55u) ? CS_U_BANELING : CS_U_HYDRALISK);
            a_types[i] = e_types[i] = ut;
        }
    } else if (scen == CS_SCEN_MMM) {
        na = ne = 10;
        a_types[0] = e_types[0] = CS_U_MEDIVAC;
        a_types[1] = e_types[1] = CS_U_MARAUDER;
        a_types[2] = e_types[2] = CS_U_MARAUDER;
        for (int i = 3; i < 10; i++) a_types[i] = e_types[i] = CS_U_MARINE;
    } else { /* CS_SCEN_8M_VS_9M */
        na = 8; ne = 9;
        for (int i = 0; i < 8; i++) a_types[i] = CS_U_MARINE;
        for (int i = 0; i < 9; i++) e_types[i] = CS_U_MARINE;
    }

    s->n_allies = (uint8_t)na;
    s->n_enemies = (uint8_t)ne;
    s->allies_alive = (uint8_t)na;
    s->enemies_alive = (uint8_t)ne;

    /* Procedural SMACv2 spawn geometry: reflect (70%) or surround (30%) */
    int surround = (scen <= CS_SCEN_ZERG_5V5 && (cs_xorshift32(&s->rng) % 10u) < 3u) ? 1 : 0;
    float mid = CS_MAP_SIZE * 0.5f;
    float sep = 5.5f + cs_randf(&s->rng) * 2.5f;
    float ang = cs_randf(&s->rng) * 6.2831853f;
    float ca = cosf(ang), sa = sinf(ang);

    for (int i = 0; i < na; i++) {
        float jx = (cs_randf(&s->rng) - 0.5f) * 3.0f;
        float jy = (cs_randf(&s->rng) - 0.5f) * 3.0f;
        float x = surround ? (mid + jx) : (mid - sep * ca + jx);
        float y = surround ? (mid + jy) : (mid - sep * sa + jy);
        cs_init_unit(&s->ally[i], a_types[i], x, y);
    }

    float e_hp_sum = 0.0f;
    for (int i = 0; i < ne; i++) {
        float jx = (cs_randf(&s->rng) - 0.5f) * 3.0f;
        float jy = (cs_randf(&s->rng) - 0.5f) * 3.0f;
        float x, y;
        if (surround) {
            float eang = (float)i * (6.2831853f / (float)ne) + ang;
            x = mid + (sep + 1.5f) * cosf(eang) + jx * 0.4f;
            y = mid + (sep + 1.5f) * sinf(eang) + jy * 0.4f;
        } else {
            x = mid + sep * ca + jx;
            y = mid + sep * sa + jy;
        }
        cs_init_unit(&s->enemy[i], e_types[i], x, y);
        CSUnitStats st = cs_unit_stats(e_types[i]);
        e_hp_sum += st.max_hp + st.max_shield;
    }

    s->total_enemy_hp0 = (e_hp_sum > 1.0f) ? e_hp_sum : 1.0f;
    s->cur_ally = 0;
    s->legal_mask = cs_compute_legal_mask(s, 0);
}

/* Execute one full simultaneous physics/combat tick after all alive allies queued their actions */
CS_HD float cs_resolve_tick(CSmacState* s) {
    float dmg_dealt = 0.0f;
    int enemies_killed = 0;

    /* 1. Allies execute queued actions */
    for (int i = 0; i < (int)s->n_allies; i++) {
        CSUnit* u = &s->ally[i];
        if (!u->alive) continue;
        CSUnitStats st = cs_unit_stats(u->type);
        int act = u->pending_act;

        if (act == CS_ACT_NORTH)      u->y = cs_clampf(u->y + st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
        else if (act == CS_ACT_SOUTH) u->y = cs_clampf(u->y - st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
        else if (act == CS_ACT_EAST)  u->x = cs_clampf(u->x + st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
        else if (act == CS_ACT_WEST)  u->x = cs_clampf(u->x - st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
        else if (act >= CS_ACT_ATK0 && u->cd == 0) {
            int tid = act - CS_ACT_ATK0;
            float rng2 = st.range * st.range;
            if (st.is_healer) {
                if (tid < (int)s->n_allies && s->ally[tid].alive && tid != i) {
                    CSUnitStats tst = cs_unit_stats(s->ally[tid].type);
                    if (!tst.is_healer && cs_dist2(u->x, u->y, s->ally[tid].x, s->ally[tid].y) <= rng2) {
                        s->ally[tid].hp = cs_clampf(s->ally[tid].hp + st.dmg, 0.0f, tst.max_hp);
                        u->cd = st.cooldown;
                    }
                }
            } else {
                if (tid < (int)s->n_enemies && s->enemy[tid].alive &&
                    cs_dist2(u->x, u->y, s->enemy[tid].x, s->enemy[tid].y) <= rng2) {
                    u->cd = st.cooldown;
                    if (st.splash_r > 0.0f) {
                        float sr2 = st.splash_r * st.splash_r;
                        float tx = s->enemy[tid].x, ty = s->enemy[tid].y;
                        for (int e = 0; e < (int)s->n_enemies; e++) {
                            if (s->enemy[e].alive && cs_dist2(tx, ty, s->enemy[e].x, s->enemy[e].y) <= sr2) {
                                int k = 0;
                                dmg_dealt += cs_apply_damage(&s->enemy[e], st.dmg, st.bonus_armored, &k);
                                enemies_killed += k;
                            }
                        }
                        if (st.is_suicide) { u->hp = 0.0f; u->alive = 0; }
                    } else {
                        int k = 0;
                        dmg_dealt += cs_apply_damage(&s->enemy[tid], st.dmg, st.bonus_armored, &k);
                        enemies_killed += k;
                    }
                }
            }
        }
    }

    /* 2. Built-in SC2 Enemy AI (focus lowest-HP in range, heal wounded, or advance toward nearest ally) */
    for (int e = 0; e < (int)s->n_enemies; e++) {
        CSUnit* u = &s->enemy[e];
        if (!u->alive) continue;
        CSUnitStats st = cs_unit_stats(u->type);
        float rng2 = st.range * st.range;

        if (st.is_healer) {
            int best = -1; float best_hp = 1e9f;
            for (int j = 0; j < (int)s->n_enemies; j++) {
                if (j == e || !s->enemy[j].alive) continue;
                CSUnitStats jst = cs_unit_stats(s->enemy[j].type);
                if (!jst.is_healer && s->enemy[j].hp < jst.max_hp && s->enemy[j].hp < best_hp) {
                    best_hp = s->enemy[j].hp; best = j;
                }
            }
            if (best >= 0) {
                float d2 = cs_dist2(u->x, u->y, s->enemy[best].x, s->enemy[best].y);
                if (d2 <= rng2 && u->cd == 0) {
                    CSUnitStats bst = cs_unit_stats(s->enemy[best].type);
                    s->enemy[best].hp = cs_clampf(s->enemy[best].hp + st.dmg, 0.0f, bst.max_hp);
                    u->cd = st.cooldown;
                } else if (d2 > 1e-4f) {
                    float invd = 1.0f / sqrtf(d2);
                    u->x = cs_clampf(u->x + (s->enemy[best].x - u->x) * invd * st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
                    u->y = cs_clampf(u->y + (s->enemy[best].y - u->y) * invd * st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
                }
            }
            continue;
        }

        /* Find lowest-HP ally in attack range, or nearest alive ally to move toward */
        int in_rng = -1; float min_hp = 1e9f;
        int nearest = -1; float min_d2 = 1e9f;
        for (int a = 0; a < (int)s->n_allies; a++) {
            if (!s->ally[a].alive) continue;
            float d2 = cs_dist2(u->x, u->y, s->ally[a].x, s->ally[a].y);
            if (d2 < min_d2) { min_d2 = d2; nearest = a; }
            if (d2 <= rng2) {
                float hp_tot = s->ally[a].hp + s->ally[a].shield;
                if (hp_tot < min_hp) { min_hp = hp_tot; in_rng = a; }
            }
        }
        if (in_rng >= 0) {
            if (u->cd == 0) {
                u->cd = st.cooldown;
                if (st.splash_r > 0.0f) {
                    float sr2 = st.splash_r * st.splash_r;
                    float tx = s->ally[in_rng].x, ty = s->ally[in_rng].y;
                    for (int a = 0; a < (int)s->n_allies; a++) {
                        if (s->ally[a].alive && cs_dist2(tx, ty, s->ally[a].x, s->ally[a].y) <= sr2) {
                            cs_apply_damage(&s->ally[a], st.dmg, st.bonus_armored, NULL);
                        }
                    }
                    if (st.is_suicide) { u->hp = 0.0f; u->alive = 0; }
                } else {
                    cs_apply_damage(&s->ally[in_rng], st.dmg, st.bonus_armored, NULL);
                }
            }
        } else if (nearest >= 0 && min_d2 > 1e-4f) {
            float invd = 1.0f / sqrtf(min_d2);
            u->x = cs_clampf(u->x + (s->ally[nearest].x - u->x) * invd * st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
            u->y = cs_clampf(u->y + (s->ally[nearest].y - u->y) * invd * st.speed, 0.5f, CS_MAP_SIZE - 0.5f);
        }
    }

    /* 3. Tick cooldowns, Protoss shield regen, and alive counts */
    int aa = 0, ea = 0;
    for (int i = 0; i < (int)s->n_allies; i++) {
        CSUnit* u = &s->ally[i];
        if (!u->alive) continue;
        aa++;
        if (u->cd > 0) u->cd--;
        if (u->hit_timer < 20) u->hit_timer++;
        CSUnitStats st = cs_unit_stats(u->type);
        if (st.max_shield > 0.0f && u->hit_timer >= 10 && u->shield < st.max_shield) {
            u->shield = cs_clampf(u->shield + 1.0f, 0.0f, st.max_shield);
        }
    }
    for (int i = 0; i < (int)s->n_enemies; i++) {
        CSUnit* u = &s->enemy[i];
        if (!u->alive) continue;
        ea++;
        if (u->cd > 0) u->cd--;
        if (u->hit_timer < 20) u->hit_timer++;
        CSUnitStats st = cs_unit_stats(u->type);
        if (st.max_shield > 0.0f && u->hit_timer >= 10 && u->shield < st.max_shield) {
            u->shield = cs_clampf(u->shield + 1.0f, 0.0f, st.max_shield);
        }
    }
    s->allies_alive = (uint8_t)aa;
    s->enemies_alive = (uint8_t)ea;
    s->tick++;

    /* SMACv2 scaled team reward (~[0, 20] scale, normalized by 20.0 -> [0, 1] per battle!) */
    float raw_r = dmg_dealt + (float)enemies_killed * 10.0f;
    if (ea == 0 && aa > 0) {
        s->terminal = 1;
        s->battle_won = 1;
        raw_r += 200.0f;
    } else if (aa == 0 || s->tick >= CS_MAX_TICKS) {
        s->terminal = 1;
        s->battle_won = 0;
    }
    float max_raw = s->total_enemy_hp0 + (float)s->n_enemies * 10.0f + 200.0f;
    return raw_r / max_raw;
}

/* Decentralized step: submit action for active ally `s->cur_ally` */
CS_HD float cs_step(CSmacState* s, int action) {
    if (s->terminal) return 0.0f;
    s->decision_steps++;

    uint32_t mask = s->legal_mask;
    if (action < 0 || action >= CS_NUM_ACTIONS || !(mask & (1u << action))) {
        action = mask ? cs_ctz32(mask) : CS_ACT_STOP;
    }
    s->ally[s->cur_ally].pending_act = (uint8_t)action;

    int next = cs_next_alive_ally(s, (int)s->cur_ally + 1);
    float reward = 0.0f;
    if (next < 0) {
        /* All alive allies have chosen commands -> resolve simultaneous SC2 physics/combat tick! */
        reward = cs_resolve_tick(s);
        s->ep_return += reward;
        if (!s->terminal) {
            int first = cs_next_alive_ally(s, 0);
            if (first < 0) {
                s->terminal = 1;
                s->legal_mask = 1u << CS_ACT_NOOP;
            } else {
                s->cur_ally = (uint8_t)first;
                s->legal_mask = cs_compute_legal_mask(s, first);
            }
        } else {
            s->legal_mask = 1u << CS_ACT_NOOP;
        }
    } else {
        s->cur_ally = (uint8_t)next;
        s->legal_mask = cs_compute_legal_mask(s, next);
    }
    return reward;
}

/* Write 160-float egocentric SMACv2 observation for active ally `s->cur_ally` */
CS_HD void cs_write_obs_f32(const CSmacState* s, float* obs) {
    for (int i = 0; i < CS_OBS_SIZE; i++) obs[i] = 0.0f;
    int idx = s->cur_ally;
    if (idx >= (int)s->n_allies) return;
    const CSUnit* me = &s->ally[idx];
    CSUnitStats mst = cs_unit_stats(me->type);
    const float inv_sight = 1.0f / CS_SIGHT_RANGE;

    /* [0..11]: Self features */
    obs[0] = me->hp / mst.max_hp;
    obs[1] = (mst.max_shield > 0.0f) ? (me->shield / mst.max_shield) : 0.0f;
    obs[2] = (me->cd == 0) ? 1.0f : 0.0f;
    obs[3] = (float)me->cd * 0.1f;
    obs[4] = me->x * (1.0f / CS_MAP_SIZE);
    obs[5] = me->y * (1.0f / CS_MAP_SIZE);
    obs[6] = mst.range * inv_sight;
    obs[7] = (float)mst.is_healer;
    obs[8] = (float)mst.is_armored;
    obs[9] = (float)me->type * (1.0f / (float)CS_NUM_UTYPES);
    obs[10]= (float)idx * 0.1f;
    obs[11]= (float)s->tick * (1.0f / (float)CS_MAX_TICKS);

    /* [12..65]: Up to 9 other allies x 6 features (visible, dist, dx, dy, hp, type) */
    int slot = 0;
    for (int j = 0; j < (int)s->n_allies && slot < 9; j++) {
        if (j == idx) continue;
        const CSUnit* al = &s->ally[j];
        if (al->alive) {
            float dx = al->x - me->x, dy = al->y - me->y;
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= CS_SIGHT_RANGE) {
                CSUnitStats ast = cs_unit_stats(al->type);
                int off = 12 + slot * 6;
                obs[off + 0] = 1.0f;
                obs[off + 1] = d * inv_sight;
                obs[off + 2] = dx * inv_sight;
                obs[off + 3] = dy * inv_sight;
                obs[off + 4] = al->hp / ast.max_hp;
                obs[off + 5] = (float)al->type * (1.0f / (float)CS_NUM_UTYPES);
            }
        }
        slot++;
    }

    /* [66..135]: 10 enemies x 7 features (in_range, dist, dx, dy, hp, shield, type) */
    for (int e = 0; e < (int)s->n_enemies && e < 10; e++) {
        const CSUnit* en = &s->enemy[e];
        if (!en->alive) continue;
        float dx = en->x - me->x, dy = en->y - me->y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d <= CS_SIGHT_RANGE) {
            CSUnitStats est = cs_unit_stats(en->type);
            int off = 66 + e * 7;
            obs[off + 0] = (d <= mst.range) ? 1.0f : 0.0f;
            obs[off + 1] = d * inv_sight;
            obs[off + 2] = dx * inv_sight;
            obs[off + 3] = dy * inv_sight;
            obs[off + 4] = en->hp / est.max_hp;
            obs[off + 5] = (est.max_shield > 0.0f) ? (en->shield / est.max_shield) : 0.0f;
            obs[off + 6] = (float)en->type * (1.0f / (float)CS_NUM_UTYPES);
        }
    }

    /* [136..151]: Legal action mask (16) */
    for (int a = 0; a < CS_NUM_ACTIONS; a++) {
        obs[136 + a] = (s->legal_mask & (1u << a)) ? 1.0f : 0.0f;
    }

    /* [152..159]: Global battle summary */
    obs[152] = (float)s->allies_alive * 0.1f;
    obs[153] = (float)s->enemies_alive * 0.1f;
    if (s->scen_id < CS_NUM_SCENARIOS) obs[154 + s->scen_id] = 1.0f;
}

#if defined(__CUDACC__) && defined(CS_GPU_BUILD)
#include <cuda_bf16.h>
__device__ __forceinline__ void cs_write_obs_bf16(const CSmacState* s, __nv_bfloat16* dst) {
    float tmp[CS_OBS_SIZE];
    cs_write_obs_f32(s, tmp);
    __nv_bfloat162* d2 = reinterpret_cast<__nv_bfloat162*>(dst);
    #pragma unroll 8
    for (int i = 0; i < CS_OBS_SIZE / 2; i++) {
        d2[i] = __floats2bfloat162_rn(tmp[i * 2], tmp[i * 2 + 1]);
    }
}
#endif

#endif /* CS_ENV_H */
