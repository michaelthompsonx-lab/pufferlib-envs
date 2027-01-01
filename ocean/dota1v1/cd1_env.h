#ifndef CD1_ENV_H
#define CD1_ENV_H

#include "cd1_types.h"

/* ============================================================================
 * Pure-C / CUDA Dota 2 1v1 Solo Mid (OpenAI Five Shadow Fiend Mirror)
 *
 * Authentic TI7 1v1 Mid Mechanics in 100% Integer Fixed-Point Math:
 *   - 2 Shadow Fiends with Necromastery Souls (0..20, +2 dmg/soul), Levels 1..12
 *   - Shadowraze Q/W/E (200/450/700 range, 250 AoE, stacking +50 bonus dmg!)
 *   - Requiem of Souls Ultimate (Lv6+, scales with souls!)
 *   - Creep Waves (3 Melee + 1 Ranged / 30s), Last-Hitting & Denying (<50% HP)
 *   - Tier-1 Mid Towers with authentic Tower Aggro priority
 *   - River Low-Ground + 25% Uphill Miss Chance + Power/Water Runes
 *   - Win by 2 Hero Kills OR Enemy T1 Tower Destruction!
 *   - ZERO floating-point branching -> 100% BIT-EXACT CPU == GPU!
 * ============================================================================ */

CD1_HD int cd1_clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

CD1_HD int cd1_hero_attack_dmg(const CD1Hero* h) {
    /* Base 41 + 3*level + 2*souls + gold item scaling (Wraith Bands/Treads) */
    int base = 41 + (int)h->level * 3 + (int)h->souls * 2 + (int)(h->gold / 250) * 4;
    if (h->dd_timer > 0) base = (base * 18) / 10; /* Double Damage rune */
    return base;
}

CD1_HD int cd1_raze_dmg(const CD1Hero* h) {
    int rlvl = (h->level + 1) / 2;
    if (rlvl > 4) rlvl = 4;
    return 90 + (rlvl - 1) * 70; /* 90 / 160 / 230 / 300 */
}

CD1_HD void cd1_grant_xp(CD1Hero* h, int amount) {
    h->xp = (int16_t)(h->xp + amount);
    while (h->level < 12) {
        int need = (int)h->level * 240;
        if (h->xp < need) break;
        h->xp = (int16_t)(h->xp - need);
        h->level++;
        h->max_hp = (int16_t)(h->max_hp + 55);
        h->hp = (int16_t)(h->hp + 55);
        h->max_mp = (int16_t)(h->max_mp + 30);
        h->mp = (int16_t)(h->mp + 30);
    }
}

CD1_HD void cd1_spawn_wave(CDota1v1State* s) {
    for (int team = 0; team < 2; team++) {
        int base_slot = team * 8;
        int sx = (team == 0) ? -1150 : 1150;
        int spawned = 0;
        for (int k = 0; k < 8 && spawned < 4; k++) {
            CD1Creep* c = &s->creeps[base_slot + k];
            if (c->alive) continue;
            int is_r = (spawned == 3) ? 1 : 0;
            c->team = (uint8_t)team;
            c->is_ranged = (uint8_t)is_r;
            c->alive = 1;
            c->max_hp = is_r ? 300 : 550;
            c->hp = c->max_hp;
            c->atk_cd = 0;
            c->x = (int16_t)(sx + (team == 0 ? spawned * 35 : -spawned * 35));
            c->y = (int16_t)((spawned - 1) * 45);
            spawned++;
        }
    }
}

CD1_HD int cd1_find_best_creep(const CDota1v1State* s, int hero_idx, int target_team, int deny_only) {
    const CD1Hero* h = &s->hero[hero_idx];
    int best = -1;
    int best_hp = 99999;
    int32_t max_r2 = (int32_t)(CD1_HERO_RANGE + 40) * (CD1_HERO_RANGE + 40);
    int start = target_team * 8;
    for (int i = start; i < start + 8; i++) {
        const CD1Creep* c = &s->creeps[i];
        if (!c->alive) continue;
        if (deny_only && c->hp * 2 > c->max_hp) continue;
        if (cd1_dist2(h->x, h->y, c->x, c->y) <= max_r2) {
            if (c->hp < best_hp) { best_hp = c->hp; best = i; }
        }
    }
    return best;
}

CD1_HD uint32_t cd1_compute_legal_mask(const CDota1v1State* s) {
    if (s->terminal) return 1u;
    const CD1Hero* h = &s->hero[0];
    const CD1Hero* e = &s->hero[1];
    if (h->respawn_timer > 0) return 0xFFu; /* Dead: only wait/move no-op */

    uint32_t mask = 0xFFu; /* 0..7 movement always legal */
    if (h->atk_cd == 0) {
        if (cd1_find_best_creep(s, 0, 1, 0) >= 0) mask |= (1u << 8);
        if (cd1_find_best_creep(s, 0, 0, 1) >= 0) mask |= (1u << 9);
        if (e->respawn_timer == 0 && cd1_dist2(h->x, h->y, e->x, e->y) <= (int32_t)CD1_HERO_RANGE * CD1_HERO_RANGE) {
            mask |= (1u << 10);
        }
        if (s->tower_hp[1] > 0 && cd1_dist2(h->x, h->y, CD1_TOWER_X, 0) <= (int32_t)CD1_HERO_RANGE * CD1_HERO_RANGE) {
            mask |= (1u << 11);
        }
    }
    if (h->mp >= 75) {
        if (h->raze_cd[0] == 0) mask |= (1u << 12);
        if (h->raze_cd[1] == 0) mask |= (1u << 13);
        if (h->raze_cd[2] == 0) mask |= (1u << 14);
    }
    int can_ult = (h->level >= 6 && h->ult_cd == 0 && h->mp >= 150 && h->souls > 0);
    int can_heal = (h->salve_charges > 0 && h->salve_active == 0 && (h->hp < h->max_hp - 120 || h->mp < h->max_mp - 80));
    if (can_ult || can_heal) mask |= (1u << 15);
    return mask;
}

CD1_HD void cd1_reset(CDota1v1State* s, int requested_scen, uint32_t seed) {
    uint32_t rng = seed ? seed : 0xD07A5F01u;
    memset(s, 0, sizeof(CDota1v1State));
    s->rng = rng;

    int sid = requested_scen;
    if (sid == CD1_SCEN_ALL || sid < 0 || sid >= CD1_NUM_SCENS) {
        sid = (int)(cd1_xorshift32(&s->rng) % (uint32_t)CD1_NUM_SCENS);
    }
    s->scen_id = (uint8_t)sid;
    s->max_ticks = (sid == CD1_SCEN_SF_LASTHIT) ? 720 : CD1_MAX_TICKS;

    for (int t = 0; t < 2; t++) {
        CD1Hero* h = &s->hero[t];
        int jx = (int)(cd1_xorshift32(&s->rng) % 81u) - 40;
        int jy = (int)(cd1_xorshift32(&s->rng) % 121u) - 60;
        h->x = (int16_t)((t == 0 ? -420 : 420) + jx);
        h->y = (int16_t)jy;
        h->max_hp = 580;
        h->hp = 580;
        h->max_mp = 315;
        h->mp = 315;
        h->gold = 150;
        h->xp = 0;
        h->level = 1;
        h->facing_x = (t == 0) ? 100 : -100;
        h->facing_y = 0;
        h->salve_charges = 2;
        s->tower_hp[t] = CD1_TOWER_MAX_HP;
        s->tower_cd[t] = 0;
    }

    cd1_spawn_wave(s);
    /* Start wave right at mid-river clash (0:15 in real Dota 2!) */
    for (int i = 0; i < CD1_MAX_CREEPS; i++) {
        if (!s->creeps[i].alive) continue;
        s->creeps[i].x = (int16_t)(s->creeps[i].team == 0 ? (-110 - (i % 4) * 35) : (110 + (i % 4) * 35));
    }
    s->wave_timer = 110;
    s->legal_mask = cd1_compute_legal_mask(s);
}

/* Deal damage to a hero; returns reward millipoints delta for Radiant (hero 0) */
CD1_HD int32_t cd1_damage_hero(CDota1v1State* s, int victim_idx, int dmg, int killer_is_hero) {
    CD1Hero* v = &s->hero[victim_idx];
    CD1Hero* k = &s->hero[1 - victim_idx];
    if (v->respawn_timer > 0) return 0;
    v->hp = (int16_t)(v->hp - dmg);
    v->salve_active = 0; /* Hero/tower damage breaks Salve! */

    int32_t r_milli = (victim_idx == 1) ? (dmg * 2 / 3) : -(dmg * 2 / 3);
    if (v->hp <= 0) {
        v->hp = 0;
        v->deaths++;
        v->souls = (uint8_t)(v->souls / 2); /* Necromastery loses half souls on death! */
        v->respawn_timer = (uint8_t)(28 + v->level * 4);
        v->raze_stacks = 0;
        v->tower_aggro = 0;
        if (killer_is_hero) {
            k->kills++;
            k->gold = (int16_t)(k->gold + 280);
            cd1_grant_xp(k, 260);
            if (k->souls < 20) k->souls++;
        }
        r_milli += (victim_idx == 1) ? 3000 : -3000;
        if (k->kills >= 2 && s->scen_id != CD1_SCEN_SF_LASTHIT) {
            s->terminal = 1;
            s->won = (victim_idx == 1) ? 1 : 0;
            r_milli += (victim_idx == 1) ? 5000 : -5000;
        }
    }
    return r_milli;
}

/* Apply a hero's action (0..15); returns Radiant reward millipoints */
CD1_HD int32_t cd1_apply_hero_action(CDota1v1State* s, int hi, int act) {
    CD1Hero* h = &s->hero[hi];
    CD1Hero* e = &s->hero[1 - hi];
    if (h->respawn_timer > 0) return 0;

    int32_t r_milli = 0;
    const int ddx[8] = {  0,  71, 100,  71,   0, -71, -100, -71 };
    const int ddy[8] = { 100,  71,   0, -71, -100, -71,   0,  71 };

    if (act >= 0 && act <= 7) {
        int spd = (h->haste_timer > 0) ? (CD1_HERO_SPEED * 14 / 10) : CD1_HERO_SPEED;
        h->facing_x = (int16_t)ddx[act];
        h->facing_y = (int16_t)ddy[act];
        h->x = (int16_t)cd1_clamp(h->x + (ddx[act] * spd) / 100, CD1_X_MIN, CD1_X_MAX);
        h->y = (int16_t)cd1_clamp(h->y + (ddy[act] * spd) / 100, CD1_Y_MIN, CD1_Y_MAX);
        /* Pick up River Rune if within 130 units */
        if (s->rune_active > 0) {
            int ry = (int)s->rune_side * 380;
            if (cd1_dist2(h->x, h->y, 0, ry) <= 130 * 130) {
                if (s->rune_active == 1) {
                    h->hp = (int16_t)cd1_clamp(h->hp + 180, 0, h->max_hp);
                    h->mp = (int16_t)cd1_clamp(h->mp + 150, 0, h->max_mp);
                    if (h->salve_charges < 3) h->salve_charges++;
                } else if (s->rune_active == 2) {
                    h->dd_timer = 80; /* 20s Double Damage */
                } else {
                    h->haste_timer = 60; /* 15s Haste */
                }
                s->rune_active = 0;
                r_milli += (hi == 0) ? 250 : -150;
            }
        }
    } else if (act == 8 || act == 9) {
        /* 8 = Last-Hit enemy creep, 9 = Deny allied creep (<50% HP) */
        if (h->atk_cd == 0) {
            int target_team = (act == 8) ? (1 - hi) : hi;
            int ci = cd1_find_best_creep(s, hi, target_team, act == 9);
            if (ci >= 0) {
                CD1Creep* c = &s->creeps[ci];
                /* Update facing toward target */
                int vx = c->x - h->x, vy = c->y - h->y;
                if (vx != 0 || vy != 0) {
                    int ax = vx < 0 ? -vx : vx, ay = vy < 0 ? -vy : vy;
                    int m = (ax > ay ? ax : ay);
                    h->facing_x = (int16_t)((vx * 100) / m);
                    h->facing_y = (int16_t)((vy * 100) / m);
                }
                h->atk_cd = 4; /* 1.0s attack cooldown */
                /* Uphill 25% miss chance if attacking from river onto highground */
                int missed = 0;
                if (cd1_on_highground(h->x) == 0 && cd1_on_highground(c->x) != 0) {
                    if ((cd1_xorshift32(&s->rng) & 3u) == 0u) missed = 1;
                }
                if (!missed) {
                    int dmg = cd1_hero_attack_dmg(h);
                    c->hp = (int16_t)(c->hp - dmg);
                    if (c->hp <= 0) {
                        c->alive = 0;
                        if (h->souls < 20) h->souls++;
                        if (act == 8) {
                            h->cs++;
                            h->gold = (int16_t)(h->gold + (c->is_ranged ? 48 : 38));
                            cd1_grant_xp(h, c->is_ranged ? 69 : 57);
                            r_milli += (hi == 0) ? 180 : -80;
                        } else {
                            h->denies++;
                            /* Enemy gets only 50% XP if nearby */
                            if (e->respawn_timer == 0 && cd1_dist2(e->x, e->y, c->x, c->y) <= 1000 * 1000) {
                                cd1_grant_xp(e, 25);
                            }
                            r_milli += (hi == 0) ? 150 : -80;
                        }
                    }
                }
            }
        }
    } else if (act == 10) {
        /* Attack Enemy Hero */
        if (h->atk_cd == 0 && e->respawn_timer == 0 &&
            cd1_dist2(h->x, h->y, e->x, e->y) <= (int32_t)CD1_HERO_RANGE * CD1_HERO_RANGE) {
            int vx = e->x - h->x, vy = e->y - h->y;
            int ax = vx < 0 ? -vx : vx, ay = vy < 0 ? -vy : vy;
            int m = (ax > ay ? ax : ay);
            if (m > 0) { h->facing_x = (int16_t)((vx * 100) / m); h->facing_y = (int16_t)((vy * 100) / m); }
            h->atk_cd = 4;
            int missed = 0;
            if (cd1_on_highground(h->x) == 0 && cd1_on_highground(e->x) != 0) {
                if ((cd1_xorshift32(&s->rng) & 3u) == 0u) missed = 1;
            }
            if (!missed) {
                int dmg = (cd1_hero_attack_dmg(h) * 82) / 100; /* ~18% hero armor */
                r_milli += cd1_damage_hero(s, 1 - hi, dmg, 1);
            }
            /* Trigger enemy tower aggro if inside enemy tower range! */
            int etx = (hi == 0) ? CD1_TOWER_X : -CD1_TOWER_X;
            if (cd1_dist2(h->x, h->y, etx, 0) <= (int32_t)CD1_TOWER_RANGE * CD1_TOWER_RANGE) {
                h->tower_aggro = 12; /* 3s tower aggro */
            }
        }
    } else if (act == 11) {
        /* Attack Enemy Tier-1 Tower */
        int etx = (hi == 0) ? CD1_TOWER_X : -CD1_TOWER_X;
        if (h->atk_cd == 0 && s->tower_hp[1 - hi] > 0 &&
            cd1_dist2(h->x, h->y, etx, 0) <= (int32_t)CD1_HERO_RANGE * CD1_HERO_RANGE) {
            h->atk_cd = 4;
            int dmg = (cd1_hero_attack_dmg(h) * 50) / 100; /* Tower armor */
            s->tower_hp[1 - hi] = (int16_t)(s->tower_hp[1 - hi] - dmg);
            r_milli += (hi == 0) ? (dmg * 2) : -(dmg * 2);
            if (s->tower_hp[1 - hi] <= 0) {
                s->tower_hp[1 - hi] = 0;
                if (s->scen_id != CD1_SCEN_SF_LASTHIT) {
                    s->terminal = 1;
                    s->won = (hi == 0) ? 1 : 0;
                    r_milli += (hi == 0) ? 6000 : -6000;
                }
            }
        }
    } else if (act >= 12 && act <= 14) {
        /* Shadowraze Q (200), W (450), E (700) — radius 250, stacking +50 dmg! */
        int ri = act - 12;
        if (h->raze_cd[ri] == 0 && h->mp >= 75) {
            h->mp = (int16_t)(h->mp - 75);
            h->raze_cd[ri] = 40; /* 10s cooldown */
            const int ranges[3] = {200, 450, 700};
            int cx = h->x + (h->facing_x * ranges[ri]) / 100;
            int cy = h->y + (h->facing_y * ranges[ri]) / 100;
            int base_dmg = cd1_raze_dmg(h);
            const int32_t rad2 = 250 * 250;

            /* Hit enemy creeps */
            int start = (1 - hi) * 8;
            for (int i = start; i < start + 8; i++) {
                CD1Creep* c = &s->creeps[i];
                if (!c->alive) continue;
                if (cd1_dist2(cx, cy, c->x, c->y) <= rad2) {
                    c->hp = (int16_t)(c->hp - base_dmg);
                    if (c->hp <= 0) {
                        c->alive = 0;
                        h->cs++;
                        if (h->souls < 20) h->souls++;
                        h->gold = (int16_t)(h->gold + (c->is_ranged ? 48 : 38));
                        cd1_grant_xp(h, c->is_ranged ? 69 : 57);
                        r_milli += (hi == 0) ? 180 : -80;
                    }
                }
            }
            /* Hit enemy hero (25% magic resist + stacking +50 Shadowraze debuff!) */
            if (e->respawn_timer == 0 && cd1_dist2(cx, cy, e->x, e->y) <= rad2) {
                int bonus = (int)e->raze_stacks * 50;
                int mdmg = ((base_dmg + bonus) * 75) / 100;
                if (e->raze_stacks < 4) e->raze_stacks++;
                e->raze_stack_timer = 32; /* 8s */
                r_milli += cd1_damage_hero(s, 1 - hi, mdmg, 1);
            }
        }
    } else if (act == 15) {
        /* Requiem of Souls (if Lv6+ & ready & enemy close) OR Salve/Bottle Heal */
        if (h->level >= 6 && h->ult_cd == 0 && h->mp >= 150 && h->souls > 0 &&
            e->respawn_timer == 0 && cd1_dist2(h->x, h->y, e->x, e->y) <= 420 * 420) {
            h->mp = (int16_t)(h->mp - 150);
            h->ult_cd = 160; /* 40s */
            int dmg = (int)h->souls * 26; /* Up to 520 magic dmg point-blank! */
            r_milli += cd1_damage_hero(s, 1 - hi, dmg, 1);
        } else if (h->salve_charges > 0 && h->salve_active == 0) {
            h->salve_charges--;
            h->salve_active = 20; /* +20 HP & +8 MP per tick for 5s (+400 HP / +160 MP) */
        }
    }
    return r_milli;
}

/* Scripted Dire Shadow Fiend Bot (scales smoothly across sf_easy / sf_standard / sf_hard / sf_lasthit) */
CD1_HD int cd1_dire_bot_action(CDota1v1State* s) {
    CD1Hero* b = &s->hero[1];
    CD1Hero* p = &s->hero[0];
    if (b->respawn_timer > 0) return 0;

    int skill = (s->scen_id == CD1_SCEN_SF_EASY) ? 1 :
                ((s->scen_id == CD1_SCEN_SF_HARD) ? 3 :
                ((s->scen_id == CD1_SCEN_SF_LASTHIT) ? 0 : 2));

    /* Last-hit drill mode: Dire bot hangs back passively near tower */
    if (skill == 0) {
        return (b->x < 950) ? 2 : 0;
    }

    /* Retreat & Salve if low HP */
    if (b->hp < b->max_hp / 3) {
        if (b->salve_charges > 0 && b->salve_active == 0 && b->x > 850) return 15;
        return 2; /* Retreat East toward Dire tower */
    }
    /* Kite out of Radiant tower aggro! */
    if (b->tower_aggro > 0 || (b->x < -550 && s->tower_hp[0] > 0)) {
        return 2; /* Move East */
    }

    /* Opportunistic Shadowraze on enemy hero when skill >= 2 */
    if (skill >= 2 && b->mp >= 75 && p->respawn_timer == 0) {
        int dx = p->x - b->x, dy = p->y - b->y;
        int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy;
        /* Check if roughly facing player (dot > 0) */
        int32_t dot = (int32_t)dx * b->facing_x + (int32_t)dy * b->facing_y;
        if (dot > 0) {
            if (b->raze_cd[0] == 0 && d2 <= 280 * 280) return 12;
            if (b->raze_cd[1] == 0 && d2 >= 260 * 260 && d2 <= 560 * 560) return 13;
            if (b->raze_cd[2] == 0 && d2 >= 520 * 520 && d2 <= 820 * 820 && skill >= 3) return 14;
        }
    }

    /* Last-hit Radiant creep if in lethal range */
    int lh = cd1_find_best_creep(s, 1, 0, 0);
    int dmg = cd1_hero_attack_dmg(b);
    if (b->atk_cd == 0 && lh >= 0 && s->creeps[lh].hp <= dmg + (skill == 1 ? 60 : 10)) {
        return 8;
    }
    /* Deny Dire creep if skill >= 2 */
    if (skill >= 2 && b->atk_cd == 0) {
        int dn = cd1_find_best_creep(s, 1, 1, 1);
        if (dn >= 0 && s->creeps[dn].hp <= dmg + 10) return 9;
    }
    /* Harass player hero if in range & safe */
    if (b->atk_cd == 0 && p->respawn_timer == 0 &&
        cd1_dist2(b->x, b->y, p->x, p->y) <= (int32_t)CD1_HERO_RANGE * CD1_HERO_RANGE) {
        if (skill >= 2 || (cd1_xorshift32(&s->rng) & 1u)) return 10;
    }
    /* Attack Radiant tower if creeps are tanking */
    if (b->atk_cd == 0 && s->tower_hp[0] > 0 &&
        cd1_dist2(b->x, b->y, -CD1_TOWER_X, 0) <= (int32_t)CD1_HERO_RANGE * CD1_HERO_RANGE) {
        return 11;
    }

    /* Contest river rune on hard */
    if (skill >= 3 && s->rune_active > 0) {
        int ry = (int)s->rune_side * 380;
        if (b->x > 50) return (ry > b->y) ? 7 : 5;
        return (ry > b->y) ? 0 : 4;
    }

    /* Position slightly behind current creep meeting line */
    int front_x = 0;
    int found = 0;
    for (int i = 0; i < 8; i++) {
        if (s->creeps[i].alive) {
            if (!found || s->creeps[i].x > front_x) { front_x = s->creeps[i].x; found = 1; }
        }
    }
    int want_x = found ? cd1_clamp(front_x + 340, -700, 1100) : 250;
    if (b->x > want_x + 60) return 6; /* West */
    if (b->x < want_x - 60) return 2; /* East */
    if (b->y > 60) return 4;          /* South */
    if (b->y < -60) return 0;         /* North */
    return 6; /* Face West toward mid lane */
}

CD1_HD float cd1_step(CDota1v1State* s, int action) {
    if (s->terminal) return 0.0f;
    uint32_t mask = s->legal_mask;
    if (action < 0 || action >= CD1_NUM_ACTIONS || !(mask & (1u << action))) {
        action = mask ? cd1_ctz32(mask) : 0;
    }

    int32_t r_milli = -1; /* Tiny -0.001 tick urgency */

    /* 1. Execute Radiant (Learner) & Dire (Bot) hero actions */
    r_milli += cd1_apply_hero_action(s, 0, action);
    if (!s->terminal) {
        int bot_act = cd1_dire_bot_action(s);
        r_milli += cd1_apply_hero_action(s, 1, bot_act);
    }

    /* 2. Creeps AI: march down mid lane & attack nearest enemy creep/hero/tower */
    if (!s->terminal) {
        for (int i = 0; i < CD1_MAX_CREEPS; i++) {
            CD1Creep* c = &s->creeps[i];
            if (!c->alive) continue;
            if (c->atk_cd > 0) c->atk_cd--;
            int enemy_team = 1 - (int)c->team;
            int atk_r = c->is_ranged ? 420 : 120;
            int32_t atk_r2 = (int32_t)atk_r * atk_r;
            int dmg = c->is_ranged ? 24 : 21;

            /* Find nearest enemy creep */
            int tgt_c = -1;
            int32_t best_d2 = 999999999;
            int estart = enemy_team * 8;
            for (int j = estart; j < estart + 8; j++) {
                if (!s->creeps[j].alive) continue;
                int32_t d2 = cd1_dist2(c->x, c->y, s->creeps[j].x, s->creeps[j].y);
                if (d2 < best_d2) { best_d2 = d2; tgt_c = j; }
            }

            if (tgt_c >= 0 && best_d2 <= atk_r2) {
                if (c->atk_cd == 0) {
                    c->atk_cd = 4;
                    s->creeps[tgt_c].hp = (int16_t)(s->creeps[tgt_c].hp - dmg);
                    if (s->creeps[tgt_c].hp <= 0) {
                        s->creeps[tgt_c].alive = 0;
                        /* Passive XP to enemy hero within 1000 range */
                        CD1Hero* eh = &s->hero[c->team];
                        if (eh->respawn_timer == 0 && cd1_dist2(eh->x, eh->y, s->creeps[tgt_c].x, s->creeps[tgt_c].y) <= 1000 * 1000) {
                            cd1_grant_xp(eh, s->creeps[tgt_c].is_ranged ? 69 : 57);
                        }
                    }
                }
            } else {
                /* Check enemy tower in range */
                int etx = (c->team == 0) ? CD1_TOWER_X : -CD1_TOWER_X;
                if (s->tower_hp[enemy_team] > 0 && cd1_dist2(c->x, c->y, etx, 0) <= atk_r2) {
                    if (c->atk_cd == 0) {
                        c->atk_cd = 4;
                        int tdmg = dmg / 2;
                        s->tower_hp[enemy_team] = (int16_t)(s->tower_hp[enemy_team] - tdmg);
                        r_milli += (c->team == 0) ? tdmg : -tdmg;
                        if (s->tower_hp[enemy_team] <= 0) {
                            s->tower_hp[enemy_team] = 0;
                            if (s->scen_id != CD1_SCEN_SF_LASTHIT) {
                                s->terminal = 1;
                                s->won = (c->team == 0) ? 1 : 0;
                                r_milli += (c->team == 0) ? 6000 : -6000;
                                break;
                            }
                        }
                    }
                } else {
                    /* March toward enemy base (or nearest creep within 450) */
                    int tx = (tgt_c >= 0 && best_d2 <= 450 * 450) ? s->creeps[tgt_c].x : etx;
                    int ty = (tgt_c >= 0 && best_d2 <= 450 * 450) ? s->creeps[tgt_c].y : 0;
                    int step = 62;
                    if (tx > c->x + 10) c->x = (int16_t)(c->x + step);
                    else if (tx < c->x - 10) c->x = (int16_t)(c->x - step);
                    if (ty > c->y + 10) c->y = (int16_t)(c->y + step / 2);
                    else if (ty < c->y - 10) c->y = (int16_t)(c->y - step / 2);
                }
            }
        }
    }

    /* 3. Tier-1 Towers: prioritize aggro hero -> nearest enemy creep -> enemy hero */
    if (!s->terminal) {
        for (int t = 0; t < 2; t++) {
            if (s->tower_hp[t] <= 0) continue;
            if (s->tower_cd[t] > 0) { s->tower_cd[t]--; continue; }
            int tx = (t == 0) ? -CD1_TOWER_X : CD1_TOWER_X;
            int enemy = 1 - t;
            CD1Hero* eh = &s->hero[enemy];
            int32_t tr2 = (int32_t)CD1_TOWER_RANGE * CD1_TOWER_RANGE;

            if (eh->respawn_timer == 0 && eh->tower_aggro > 0 && cd1_dist2(tx, 0, eh->x, eh->y) <= tr2) {
                s->tower_cd[t] = 4;
                r_milli += cd1_damage_hero(s, enemy, (CD1_TOWER_DMG * 80) / 100, 0);
                continue;
            }
            /* Nearest enemy creep in tower range */
            int tgt_c = -1;
            int32_t best_d2 = tr2 + 1;
            int estart = enemy * 8;
            for (int j = estart; j < estart + 8; j++) {
                if (!s->creeps[j].alive) continue;
                int32_t d2 = cd1_dist2(tx, 0, s->creeps[j].x, s->creeps[j].y);
                if (d2 < best_d2) { best_d2 = d2; tgt_c = j; }
            }
            if (tgt_c >= 0) {
                s->tower_cd[t] = 4;
                s->creeps[tgt_c].hp = (int16_t)(s->creeps[tgt_c].hp - CD1_TOWER_DMG);
                if (s->creeps[tgt_c].hp <= 0) s->creeps[tgt_c].alive = 0;
            } else if (eh->respawn_timer == 0 && cd1_dist2(tx, 0, eh->x, eh->y) <= tr2) {
                s->tower_cd[t] = 4;
                r_milli += cd1_damage_hero(s, enemy, (CD1_TOWER_DMG * 80) / 100, 0);
            }
        }
    }

    /* 4. Tick cooldowns, regen, passive gold, creep wave spawns, river runes */
    for (int t = 0; t < 2; t++) {
        CD1Hero* h = &s->hero[t];
        if (h->atk_cd > 0) h->atk_cd--;
        for (int r = 0; r < 3; r++) if (h->raze_cd[r] > 0) h->raze_cd[r]--;
        if (h->ult_cd > 0) h->ult_cd--;
        if (h->dd_timer > 0) h->dd_timer--;
        if (h->haste_timer > 0) h->haste_timer--;
        if (h->tower_aggro > 0) h->tower_aggro--;
        if (h->raze_stack_timer > 0) {
            h->raze_stack_timer--;
            if (h->raze_stack_timer == 0) h->raze_stacks = 0;
        }
        if (h->respawn_timer > 0) {
            h->respawn_timer--;
            if (h->respawn_timer == 0) {
                h->x = (t == 0) ? -1450 : 1450;
                h->y = 0;
                h->hp = h->max_hp;
                h->mp = h->max_mp;
            }
        } else {
            /* Passive HP/MP regen + Salve + Fountain regen */
            int hreg = 1 + (h->salve_active > 0 ? 20 : 0) + ((t == 0 ? h->x < -1450 : h->x > 1450) ? 35 : 0);
            int mreg = 1 + (h->salve_active > 0 ? 8 : 0) + ((t == 0 ? h->x < -1450 : h->x > 1450) ? 25 : 0);
            if (h->salve_active > 0) h->salve_active--;
            h->hp = (int16_t)cd1_clamp(h->hp + hreg, 0, h->max_hp);
            h->mp = (int16_t)cd1_clamp(h->mp + mreg, 0, h->max_mp);
        }
        if ((s->tick & 3u) == 0u) h->gold = (int16_t)(h->gold + 2); /* Passive gold */
    }

    if (s->wave_timer > 0) s->wave_timer--;
    else {
        cd1_spawn_wave(s);
        s->wave_timer = 120;
    }

    /* Spawn River Rune every 240 ticks (60s) */
    if (s->tick > 0 && (s->tick % 240u) == 0u) {
        uint32_t rv = cd1_xorshift32(&s->rng);
        s->rune_active = (uint8_t)(1 + (rv % 3u));
        s->rune_side = ((rv >> 4) & 1u) ? 1 : -1;
    }

    s->tick++;
    if (!s->terminal && s->tick >= s->max_ticks) {
        s->terminal = 1;
        /* Tie-breaker on timeout: kills -> tower dmg -> CS+denies */
        if (s->scen_id == CD1_SCEN_SF_LASTHIT) {
            s->won = ((int)s->hero[0].cs + (int)s->hero[0].denies >= 25) ? 1 : 0;
        } else {
            int p_score = (int)s->hero[0].kills * 1000 + (CD1_TOWER_MAX_HP - s->tower_hp[1]) + ((int)s->hero[0].cs + (int)s->hero[0].denies) * 20;
            int e_score = (int)s->hero[1].kills * 1000 + (CD1_TOWER_MAX_HP - s->tower_hp[0]) + ((int)s->hero[1].cs + (int)s->hero[1].denies) * 20;
            s->won = (p_score > e_score) ? 1 : 0;
        }
    }

    s->ep_return_milli += r_milli;
    s->legal_mask = cd1_compute_legal_mask(s);
    return (float)r_milli * 0.001f;
}

CD1_HD void cd1_write_obs_f32(const CDota1v1State* s, float* out) {
    for (int i = 0; i < CD1_OBS_SIZE; i++) out[i] = 0.0f;

    const CD1Hero* h = &s->hero[0];
    const CD1Hero* e = &s->hero[1];

    /* [0..27] Self Hero Features (28) */
    out[0]  = (float)h->x / 1600.0f;
    out[1]  = (float)h->y / 600.0f;
    out[2]  = (float)h->hp / (float)h->max_hp;
    out[3]  = (float)h->mp / (float)h->max_mp;
    out[4]  = (float)h->facing_x * 0.01f;
    out[5]  = (float)h->facing_y * 0.01f;
    out[6]  = (float)h->level / 12.0f;
    out[7]  = (float)h->souls / 20.0f;
    out[8]  = (float)h->gold / 3000.0f;
    out[9]  = (float)h->cs / 40.0f;
    out[10] = (float)h->denies / 20.0f;
    out[11] = (float)h->kills * 0.5f;
    out[12] = (float)h->deaths * 0.5f;
    out[13] = (float)h->atk_cd * 0.25f;
    out[14] = (float)h->raze_cd[0] / 40.0f;
    out[15] = (float)h->raze_cd[1] / 40.0f;
    out[16] = (float)h->raze_cd[2] / 40.0f;
    out[17] = (float)h->ult_cd / 160.0f;
    out[18] = (float)h->raze_stacks * 0.25f;
    out[19] = (float)h->respawn_timer / 60.0f;
    out[20] = (float)h->salve_charges / 3.0f;
    out[21] = (h->salve_active > 0) ? 1.0f : 0.0f;
    out[22] = (h->dd_timer > 0) ? 1.0f : 0.0f;
    out[23] = (h->haste_timer > 0) ? 1.0f : 0.0f;
    out[24] = (h->tower_aggro > 0) ? 1.0f : 0.0f;
    out[25] = (float)cd1_on_highground(h->x);
    out[26] = (float)cd1_hero_attack_dmg(h) / 150.0f;
    out[27] = (float)s->tick / (float)CD1_MAX_TICKS;

    /* [28..47] Enemy Hero Relative Features (20) */
    out[28] = (float)(e->x - h->x) / 1600.0f;
    out[29] = (float)(e->y - h->y) / 600.0f;
    out[30] = (float)e->hp / (float)e->max_hp;
    out[31] = (float)e->mp / (float)e->max_mp;
    out[32] = (float)e->facing_x * 0.01f;
    out[33] = (float)e->facing_y * 0.01f;
    out[34] = (float)e->level / 12.0f;
    out[35] = (float)e->souls / 20.0f;
    out[36] = (float)e->kills * 0.5f;
    out[37] = (float)e->raze_stacks * 0.25f;
    out[38] = (e->respawn_timer > 0) ? 1.0f : 0.0f;
    out[39] = (e->dd_timer > 0) ? 1.0f : 0.0f;
    out[40] = (float)cd1_on_highground(e->x);
    out[41] = (float)s->tower_hp[0] / (float)CD1_TOWER_MAX_HP;
    out[42] = (float)s->tower_hp[1] / (float)CD1_TOWER_MAX_HP;
    out[43] = (float)(CD1_TOWER_X - h->x) / 1600.0f;
    out[44] = (float)(-CD1_TOWER_X - h->x) / 1600.0f;
    out[45] = (s->rune_active > 0) ? 1.0f : 0.0f;
    out[46] = (float)s->rune_active / 3.0f;
    out[47] = (s->rune_active > 0) ? (float)((int)s->rune_side * 380 - h->y) / 600.0f : 0.0f;

    /* [48..143] All 16 Lane Creeps x 6 features = 96 floats */
    int hdmg = cd1_hero_attack_dmg(h);
    for (int i = 0; i < CD1_MAX_CREEPS; i++) {
        int b = 48 + i * 6;
        const CD1Creep* c = &s->creeps[i];
        if (!c->alive) continue;
        out[b + 0] = 1.0f;
        out[b + 1] = (float)(c->x - h->x) / 1600.0f;
        out[b + 2] = (float)(c->y - h->y) / 600.0f;
        out[b + 3] = (float)c->hp / (float)c->max_hp;
        out[b + 4] = (c->team == 1) ? 1.0f : -1.0f;
        /* One-shot lethal indicator (crucial for last-hit/deny timing!) */
        int can_kill = (c->hp <= hdmg) && (c->team == 1 || c->hp * 2 <= c->max_hp);
        out[b + 5] = can_kill ? 1.0f : ((c->is_ranged) ? 0.5f : 0.0f);
    }

    /* [144..147] Scenario One-Hot */
    out[144 + (s->scen_id & 3)] = 1.0f;

    /* [148..163] Legal Action Mask (16 floats) */
    for (int a = 0; a < CD1_NUM_ACTIONS; a++) {
        out[148 + a] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
    }
}

#ifdef CD1_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void cd1_write_obs_bf16(const CDota1v1State* s, __nv_bfloat16* out) {
    float tmp[CD1_OBS_SIZE];
    cd1_write_obs_f32(s, tmp);
    for (int i = 0; i < CD1_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CD1_ENV_H */
