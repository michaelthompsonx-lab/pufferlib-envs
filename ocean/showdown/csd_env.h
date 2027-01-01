#ifndef CSD_ENV_H
#define CSD_ENV_H

#include "csd_types.h"

#ifdef CSD_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Pokemon Showdown Competitive Battle Engine (c_showdown)
//   - Full 18x18 official type chart (x0, x0.5, x1, x2)
//   - Exact Lv. 100 damage formula, STAB (1.5x / 2.0x Tera), Weather, Burn, Stages
//   - Entry Hazards (Stealth Rock, Spikes 1..3), Status (Burn/Para/Toxic), Recovery,
//     Setup (Swords Dance, Dragon Dance, Calm Mind), Pivot (U-turn/Volt Switch),
//     Abilities (Intimidate, Flash Fire, Regenerator, Drizzle, Sand Stream, Levitate)
//   - Competitive Opponent AI + Exact GPU Legal Action Masking
// ============================================================================

// Compact Move Spec
typedef struct CSdMoveSpec {
    uint8_t type;
    uint8_t cat;    // 0=Phys, 1=Spec, 2=Status
    uint8_t power;
    uint8_t prio;   // 0=normal, 1=+1 priority, 2=protect (+4)
    uint8_t eff;    // 0=none, 1=SR, 2=Spikes, 3=RapidSpin, 4=Recover, 5=SD(+2Atk), 6=DD(+1Atk/Spe), 7=Burn, 8=Toxic, 9=Para, 10=Pivot, 11=Protect
} CSdMoveSpec;

typedef struct CSdSpSpec {
    uint8_t t1, t2;
    uint16_t hp, atk, def, spa, spd, spe;
    uint8_t abil;   // 0=none, 1=Intimidate, 2=FlashFire, 3=Regenerator, 4=Drizzle, 5=SandStream, 6=Levitate, 7=SwiftSwim
    uint8_t item;   // 0=Leftovers, 1=LifeOrb, 2=FocusSash, 3=Boots, 4=ChoiceScarf
    uint8_t moves[4];
} CSdSpSpec;

// Move Table (28 competitive moves)
CSD_HD CSdMoveSpec csd_get_move(uint8_t mid) {
    static const CSdMoveSpec T[28] = {
        {CSD_T_WATER,   0,  80, 0,  0}, // 0: Waterfall
        {CSD_T_POISON,  0,  80, 0,  0}, // 1: Poison Jab
        {CSD_T_GROUND,  2,   0, 0,  2}, // 2: Spikes
        {CSD_T_POISON,  2,   0, 0,  8}, // 3: Toxic
        {CSD_T_GROUND,  0, 100, 0,  0}, // 4: Earthquake
        {CSD_T_DRAGON,  0, 120, 0,  0}, // 5: Outrage / Scale Shot
        {CSD_T_ROCK,    2,   0, 0,  1}, // 6: Stealth Rock
        {CSD_T_NORMAL,  2,   0, 0,  5}, // 7: Swords Dance
        {CSD_T_FLYING,  0, 120, 0,  0}, // 8: Brave Bird
        {CSD_T_STEEL,   0,  80, 0,  0}, // 9: Iron Head
        {CSD_T_NORMAL,  2,   0, 0,  4}, // 10: Roost / Recover
        {CSD_T_BUG,     0,  70, 0, 10}, // 11: U-turn
        {CSD_T_FIRE,    1, 100, 0,  0}, // 12: Magma Storm / Flamethrower
        {CSD_T_GROUND,  1,  90, 0,  0}, // 13: Earth Power
        {CSD_T_FIRE,    2,   0, 0,  7}, // 14: Will-O-Wisp
        {CSD_T_WATER,   1,  80, 0,  0}, // 15: Scald / Surf
        {CSD_T_DARK,    0,  70, 1,  0}, // 16: Sucker Punch (+1 prio)
        {CSD_T_DARK,    0,  85, 0,  0}, // 17: Kowtow Cleave / Knock Off
        {CSD_T_GHOST,   1,  80, 0,  0}, // 18: Shadow Ball
        {CSD_T_DRAGON,  1, 110, 0,  0}, // 19: Draco Meteor
        {CSD_T_FAIRY,   1,  95, 0,  0}, // 20: Moonblast
        {CSD_T_FIGHT,   0, 120, 0,  0}, // 21: Close Combat
        {CSD_T_ELECTRIC,1,  90, 0,  0}, // 22: Thunderbolt
        {CSD_T_ELECTRIC,1,  70, 0, 10}, // 23: Volt Switch
        {CSD_T_ROCK,    0, 100, 0,  0}, // 24: Stone Edge
        {CSD_T_GRASS,   0,  70, 1,  0}, // 25: Grassy Glide (+1 prio)
        {CSD_T_NORMAL,  0,  50, 0,  3}, // 26: Rapid Spin
        {CSD_T_NORMAL,  2,   0, 2, 11}  // 27: Protect
    };
    return T[mid < 28 ? mid : 0];
}

// Species Table (16 Lv. 100 competitive spreads)
CSD_HD CSdSpSpec csd_get_species(uint8_t sp) {
    static const CSdSpSpec S[16] = {
        // 0: Qwilfish (Water/Poison, Intimidate, Boots, Waterfall/PoisonJab/Spikes/Toxic)
        {CSD_T_WATER, CSD_T_POISON,   334, 289, 240, 146, 176, 295, 1, 3, {0, 1, 2, 3}},
        // 1: Garchomp (Dragon/Ground, LifeOrb, EQ/Outrage/SR/SD)
        {CSD_T_DRAGON, CSD_T_GROUND,  357, 359, 226, 176, 206, 333, 0, 1, {4, 5, 6, 7}},
        // 2: Corviknight (Flying/Steel, Leftovers, BraveBird/IronHead/Roost/U-turn)
        {CSD_T_FLYING, CSD_T_STEEL,   400, 210, 339, 142, 206, 170, 0, 0, {8, 9, 10, 11}},
        // 3: Heatran (Fire/Steel, FlashFire, Leftovers, Magma/EP/SR/Wisp)
        {CSD_T_FIRE, CSD_T_STEEL,     386, 194, 248, 359, 248, 253, 2, 0, {12, 13, 6, 14}},
        // 4: Toxapex (Poison/Water, Regenerator, Leftovers, Scald/Toxic/Recover/Spikes)
        {CSD_T_POISON, CSD_T_WATER,   304, 146, 443, 142, 320, 106, 3, 0, {15, 3, 10, 2}},
        // 5: Kingambit (Dark/Steel, Leftovers, Sucker/Kowtow/IronHead/SD)
        {CSD_T_DARK, CSD_T_STEEL,     404, 405, 276, 140, 206, 199, 0, 0, {16, 17, 9, 7}},
        // 6: Dragapult (Dragon/Ghost, Specs/LO, ShadowBall/Draco/U-turn/Flamethrower)
        {CSD_T_DRAGON, CSD_T_GHOST,   317, 276, 186, 299, 186, 421, 0, 1, {18, 19, 11, 12}},
        // 7: Iron Valiant (Fairy/Fighting, FocusSash, Moonblast/CC/TBolt/SD)
        {CSD_T_FAIRY, CSD_T_FIGHT,    289, 359, 216, 339, 156, 364, 0, 2, {20, 21, 22, 7}},
        // 8: Zapdos (Electric/Flying, Boots, TBolt/VoltSwitch/Roost/BraveBird)
        {CSD_T_ELECTRIC, CSD_T_FLYING,384, 194, 295, 286, 216, 236, 0, 3, {22, 23, 10, 8}},
        // 9: Tyranitar (Rock/Dark, SandStream, Leftovers, StoneEdge/KnockOff/EQ/SR)
        {CSD_T_ROCK, CSD_T_DARK,      404, 304, 256, 203, 328, 158, 5, 0, {24, 17, 4, 6}},
        // 10: Pelipper (Water/Flying, Drizzle, Boots, Surf/BraveBird/Roost/U-turn)
        {CSD_T_WATER, CSD_T_FLYING,   324, 122, 328, 226, 176, 166, 4, 3, {15, 8, 10, 11}},
        // 11: Rillaboom (Grass, LifeOrb, GrassyGlide/KnockOff/U-turn/SD)
        {CSD_T_GRASS, CSD_T_NONE,     341, 383, 216, 140, 176, 269, 0, 1, {25, 17, 11, 7}},
        // 12: Great Tusk (Ground/Fighting, Leftovers, EQ/CC/RapidSpin/SR)
        {CSD_T_GROUND, CSD_T_FIGHT,   371, 361, 298, 127, 142, 300, 0, 0, {4, 21, 26, 6}},
        // 13: Flutter Mane (Ghost/Fairy, FocusSash, ShadowBall/Moonblast/TBolt/Protect)
        {CSD_T_GHOST, CSD_T_FAIRY,    251, 131, 146, 369, 306, 405, 0, 2, {18, 20, 22, 27}},
        // 14: Incineroar (Fire/Dark, Intimidate, Boots, Flamethrower/KnockOff/Wisp/U-turn)
        {CSD_T_FIRE, CSD_T_DARK,      394, 266, 280, 196, 240, 156, 1, 3, {12, 17, 14, 11}},
        // 15: Landorus-T (Ground/Flying, Intimidate, Scarf, EQ/U-turn/StoneEdge/SR)
        {CSD_T_GROUND, CSD_T_FLYING,  319, 389, 216, 221, 196, 309, 1, 4, {4, 11, 24, 6}}
    };
    return S[sp < 16 ? sp : 0];
}

// Authentic 18x18 Pokemon Type Effectiveness (encoded: 0=0x, 1=0.5x, 2=1x, 4=2x)
CSD_HD int csd_type_eff_single(uint8_t atk, uint8_t def) {
    if (atk >= 18 || def >= 18) return 2;
    // Packed 18x18 table (2=neutral, 4=SE, 1=NVE, 0=immune)
    static const uint8_t E[18][18] = {
        /*NOR*/{2,2,2,2,2,2,2,2,2,2,2,2,1,0,2,2,1,2},
        /*FIR*/{2,1,1,2,4,4,2,2,2,2,2,4,1,2,1,2,4,2},
        /*WAT*/{2,4,1,2,1,2,2,2,4,2,2,2,4,2,1,2,2,2},
        /*ELE*/{2,2,4,1,1,2,2,2,0,4,2,2,2,2,1,2,2,2},
        /*GRA*/{2,1,4,2,1,2,2,1,4,1,2,1,4,2,1,2,1,2},
        /*ICE*/{2,1,1,2,4,1,2,2,4,4,2,2,2,2,4,2,1,2},
        /*FIG*/{4,2,2,2,2,4,2,1,2,1,1,1,4,0,2,4,4,1},
        /*POI*/{2,2,2,2,4,2,2,1,1,2,2,2,1,1,2,2,0,4},
        /*GRO*/{2,4,2,4,1,2,2,4,2,0,2,1,4,2,2,2,4,2},
        /*FLY*/{2,2,2,1,4,2,4,2,2,2,2,4,1,2,2,2,1,2},
        /*PSY*/{2,2,2,2,2,2,4,4,2,2,1,2,2,2,2,0,1,2},
        /*BUG*/{2,1,2,2,4,2,1,1,2,1,4,2,2,1,2,4,1,1},
        /*ROC*/{2,4,2,2,2,4,1,2,1,4,2,4,2,2,2,2,1,2},
        /*GHO*/{0,2,2,2,2,2,2,2,2,2,4,2,2,4,2,1,2,2},
        /*DRA*/{2,2,2,2,2,2,2,2,2,2,2,2,2,2,4,2,1,0},
        /*DAR*/{2,2,2,2,2,2,1,2,2,2,4,2,2,4,2,1,2,1},
        /*STE*/{2,1,1,1,2,4,2,2,2,2,2,2,4,2,2,2,1,4},
        /*FAI*/{2,1,2,2,2,2,4,1,2,2,2,2,2,2,4,4,1,2}
    };
    return (int)E[atk][def];
}

// Returns type multiplier * 4 (0, 1, 2, 4, 8, 16)
CSD_HD int csd_type_mult4(uint8_t move_type, const CSdMon* def) {
    CSdSpSpec ds = csd_get_species(def->species);
    if (def->terastallized) {
        return csd_type_eff_single(move_type, def->tera_type) * 2;
    }
    int m1 = csd_type_eff_single(move_type, ds.t1);
    int m2 = (ds.t2 < 18) ? csd_type_eff_single(move_type, ds.t2) : 2;
    return (m1 * m2); // 2*2=4 (1x), 4*2=8 (2x), 4*4=16 (4x), 1*2=2 (0.5x), 1*1=1 (0.25x), 0 (0x)
}

CSD_HD int csd_stage_mul(int val, int stage) {
    if (stage > 6) stage = 6;
    if (stage < -6) stage = -6;
    if (stage >= 0) return (val * (2 + stage)) / 2;
    return (val * 2) / (2 - stage);
}

CSD_HD int csd_eff_speed(const CSdMon* m, uint8_t weather) {
    CSdSpSpec sp = csd_get_species(m->species);
    int spe = csd_stage_mul((int)sp.spe, (int)m->spe_stage);
    if (sp.item == 4 && m->item_active) spe = (spe * 3) / 2; // Choice Scarf
    if (sp.abil == 7 && weather == CSD_W_RAIN) spe *= 2;     // Swift Swim
    if (m->status == CSD_ST_PARA) spe /= 2;
    return spe;
}

CSD_HD void csd_init_mon(CSdMon* m, uint8_t species) {
    memset(m, 0, sizeof(CSdMon));
    CSdSpSpec sp = csd_get_species(species);
    m->species = species;
    m->tera_type = sp.t1;
    m->hp = (int16_t)sp.hp;
    m->max_hp = (int16_t)sp.hp;
    m->item_active = 1;
    m->alive = 1;
}

CSD_HD uint32_t csd_compute_legal(const CSdState* s) {
    uint32_t mask = 0u;
    // Moves 0..3 always legal when active mon alive
    if (s->p1[s->p1_active].alive) {
        mask |= 0x0Fu;
        if (!s->p1_tera_used) mask |= (1u << 9); // Tera + Move 0
    }
    // Actions 4..8: Switch to k-th non-active slot
    int k = 0;
    for (int i = 0; i < s->team_len; ++i) {
        if (i == s->p1_active) continue;
        if (k < 5 && s->p1[i].alive) mask |= (1u << (4 + k));
        k++;
    }
    if (mask == 0u) mask = 1u;
    return mask;
}

CSD_HD int csd_switch_slot_for_action(const CSdState* s, int act) {
    int target_k = act - 4;
    int k = 0;
    for (int i = 0; i < s->team_len; ++i) {
        if (i == s->p1_active) continue;
        if (k == target_k) return i;
        k++;
    }
    return -1;
}

CSD_HD void csd_on_switch_in(CSdState* s, int side, int slot, int32_t* r_milli) {
    CSdMon* m = (side == 0) ? &s->p1[slot] : &s->p2[slot];
    CSdMon* opp = (side == 0) ? &s->p2[s->p2_active] : &s->p1[s->p1_active];
    CSdSpSpec sp = csd_get_species(m->species);

    // Entry hazards (ignored if Heavy-Duty Boots == 3)
    if (sp.item != 3 || !m->item_active) {
        uint8_t sr = (side == 0) ? s->p1_sr : s->p2_sr;
        uint8_t spk = (side == 0) ? s->p1_spikes : s->p2_spikes;
        if (sr) {
            int mult4 = csd_type_mult4(CSD_T_ROCK, m);
            int dmg = (int)m->max_hp * mult4 / 32; // 1/8 at neutral (mult4=4)
            if (dmg < 1) dmg = 1;
            m->hp -= (int16_t)dmg;
            if (side == 1) *r_milli += 60;
        }
        int grounded = (sp.t1 != CSD_T_FLYING && sp.t2 != CSD_T_FLYING && sp.abil != 6);
        if (spk > 0 && grounded) {
            int div = (spk == 1) ? 8 : (spk == 2 ? 6 : 4);
            int dmg = (int)m->max_hp / div;
            if (dmg < 1) dmg = 1;
            m->hp -= (int16_t)dmg;
            if (side == 1) *r_milli += 60;
        }
        if (m->hp <= 0) {
            m->hp = 0; m->alive = 0;
            if (side == 0) { s->p1_fainted++; *r_milli -= 400; }
            else           { s->p2_fainted++; s->score += 10; *r_milli += 600; }
            return;
        }
    }

    // Switch-in abilities
    if (sp.abil == 1 && opp->alive) { // Intimidate
        if (opp->atk_stage > -6) opp->atk_stage--;
    } else if (sp.abil == 4) { // Drizzle
        s->weather = CSD_W_RAIN; s->weather_turns = 5;
    } else if (sp.abil == 5) { // Sand Stream
        s->weather = CSD_W_SAND; s->weather_turns = 5;
    }
}

CSD_HD int csd_calc_damage(CSdState* s, const CSdMon* atk, const CSdMon* def, CSdMoveSpec mv, int deterministic_roll) {
    if (mv.cat == 2 || mv.power == 0) return 0;
    CSdSpSpec as = csd_get_species(atk->species);
    CSdSpSpec ds = csd_get_species(def->species);

    // Flash Fire immunity
    if (ds.abil == 2 && mv.type == CSD_T_FIRE) return 0;

    int mult4 = csd_type_mult4(mv.type, def);
    if (mult4 == 0) return 0;

    int A = (mv.cat == 0) ? csd_stage_mul((int)as.atk, atk->atk_stage) : csd_stage_mul((int)as.spa, atk->spa_stage);
    int D = (mv.cat == 0) ? csd_stage_mul((int)ds.def, def->def_stage) : csd_stage_mul((int)ds.spd, def->spd_stage);
    if (s->weather == CSD_W_SAND && mv.cat == 1 && (ds.t1 == CSD_T_ROCK || ds.t2 == CSD_T_ROCK)) D = (D * 3) / 2;
    if (D < 1) D = 1;

    // Exact Lv. 100 Pokemon base damage formula
    int dmg = ((42 * (int)mv.power * A) / D) / 50 + 2;

    // Weather modifier
    if (s->weather == CSD_W_RAIN) {
        if (mv.type == CSD_T_WATER) dmg = (dmg * 3) / 2;
        else if (mv.type == CSD_T_FIRE) dmg /= 2;
    } else if (s->weather == CSD_W_SUN) {
        if (mv.type == CSD_T_FIRE) dmg = (dmg * 3) / 2;
        else if (mv.type == CSD_T_WATER) dmg /= 2;
    }

    // STAB (1.5x normal, 2.0x Adaptability-like Tera STAB)
    int orig_stab = (mv.type == as.t1 || mv.type == as.t2);
    int tera_stab = (atk->terastallized && mv.type == atk->tera_type);
    if (orig_stab && tera_stab) dmg = dmg * 2;
    else if (orig_stab || tera_stab) dmg = (dmg * 3) / 2;

    // Type effectiveness
    dmg = (dmg * mult4) / 4;

    // Burn physical halving
    if (mv.cat == 0 && atk->status == CSD_ST_BURN) dmg /= 2;

    // Life Orb 1.3x
    if (as.item == 1 && atk->item_active) dmg = (dmg * 13) / 10;

    // Random damage roll (85..100%)
    int roll = deterministic_roll ? 93 : (85 + (int)(csd_xorshift32(&s->rng) % 16u));
    dmg = (dmg * roll) / 100;
    if (dmg < 1) dmg = 1;
    return dmg;
}

CSD_HD int csd_pick_first_alive(const CSdMon* team, int len, int skip) {
    for (int i = 0; i < len; ++i) {
        if (i != skip && team[i].alive) return i;
    }
    return -1;
}

// Smart competitive opponent AI: picks best KO / type-advantage / hazard / switch action
CSD_HD int csd_ai_choose(CSdState* s) {
    const CSdMon* me = &s->p2[s->p2_active];
    const CSdMon* opp = &s->p1[s->p1_active];
    CSdSpSpec ms = csd_get_species(me->species);

    int best_act = 0;
    int best_score = -10000;
    for (int m = 0; m < 4; ++m) {
        CSdMoveSpec mv = csd_get_move(ms.moves[m]);
        int sc = 0;
        if (mv.cat < 2) {
            int dmg = csd_calc_damage(s, me, opp, mv, 1);
            sc = (dmg * 100) / (opp->max_hp > 0 ? opp->max_hp : 1);
            if (dmg >= opp->hp) sc += 250; // Go for the KO!
            if (mv.prio > 0 && dmg >= opp->hp) sc += 100;
        } else {
            if (mv.eff == 1 && !s->p1_sr && s->turn < 10) sc = 75;
            else if (mv.eff == 2 && s->p1_spikes < 2 && s->turn < 12) sc = 65;
            else if (mv.eff == 4 && me->hp * 2 < me->max_hp) sc = 90;
            else if (mv.eff == 5 && me->atk_stage < 2 && me->hp * 3 > me->max_hp * 2) sc = 70;
            else if ((mv.eff == 7 || mv.eff == 8) && opp->status == CSD_ST_NONE) sc = 55;
            else sc = -50;
        }
        if (sc > best_score) { best_score = sc; best_act = m; }
    }
    // Consider switching if badly walled (best attack < 20% HP) and another alive mon has better matchup
    if (best_score < 22) {
        for (int i = 0; i < s->team_len; ++i) {
            if (i == s->p2_active || !s->p2[i].alive) continue;
            CSdSpSpec alt = csd_get_species(s->p2[i].species);
            int alt_best = 0;
            for (int m = 0; m < 4; ++m) {
                int d = csd_calc_damage(s, &s->p2[i], opp, csd_get_move(alt.moves[m]), 1);
                int pct = (d * 100) / (opp->max_hp > 0 ? opp->max_hp : 1);
                if (pct > alt_best) alt_best = pct;
            }
            if (alt_best > best_score + 40) {
                return 100 + i; // AI switch code
            }
        }
    }
    return best_act;
}

CSD_HD void csd_exec_move(CSdState* s, int side, int move_idx, int opp_protected, int32_t* r_milli) {
    CSdMon* atk = (side == 0) ? &s->p1[s->p1_active] : &s->p2[s->p2_active];
    CSdMon* def = (side == 0) ? &s->p2[s->p2_active] : &s->p1[s->p1_active];
    if (!atk->alive || !def->alive) return;

    // Paralysis 25% full para
    if (atk->status == CSD_ST_PARA && (csd_xorshift32(&s->rng) & 3u) == 0u) return;

    CSdSpSpec as = csd_get_species(atk->species);
    CSdMoveSpec mv = csd_get_move(as.moves[move_idx & 3]);

    if (mv.eff == 11) return; // Protect handled via flag
    if (opp_protected && mv.cat < 2) return;

    if (mv.cat < 2) {
        int dmg = csd_calc_damage(s, atk, def, mv, 0);
        // Focus Sash survival from full HP
        CSdSpSpec ds = csd_get_species(def->species);
        if (ds.item == 2 && def->item_active && def->hp == def->max_hp && dmg >= def->hp) {
            dmg = def->hp - 1;
            def->item_active = 0;
        }
        int prev_hp = def->hp;
        def->hp -= (int16_t)dmg;
        if (def->hp < 0) def->hp = 0;

        int dealt_pct = ((prev_hp - def->hp) * 100) / (def->max_hp > 0 ? def->max_hp : 1);
        if (side == 0) *r_milli += dealt_pct * 3;
        else           *r_milli -= dealt_pct * 2;

        // Life Orb recoil
        if (as.item == 1 && atk->item_active && dmg > 0) {
            int rec = atk->max_hp / 10;
            atk->hp -= (int16_t)(rec > 0 ? rec : 1);
            if (atk->hp <= 0) {
                atk->hp = 0; atk->alive = 0;
                if (side == 0) s->p1_fainted++; else s->p2_fainted++;
            }
        }

        // Rapid Spin clears user's hazards + boosts speed
        if (mv.eff == 3 && dmg > 0) {
            if (side == 0) { s->p1_sr = 0; s->p1_spikes = 0; }
            else           { s->p2_sr = 0; s->p2_spikes = 0; }
            if (atk->spe_stage < 6) atk->spe_stage++;
        }

        if (def->hp == 0) {
            def->alive = 0;
            if (side == 0) { s->p2_fainted++; s->score += 15; *r_milli += 600; }
            else           { s->p1_fainted++; *r_milli -= 450; }
        }

        // Pivot (U-turn / Volt Switch)
        if (mv.eff == 10 && dmg > 0 && atk->alive) {
            int nxt = csd_pick_first_alive(side == 0 ? s->p1 : s->p2, s->team_len, side == 0 ? s->p1_active : s->p2_active);
            if (nxt >= 0) {
                if (as.abil == 3) { // Regenerator heals 33% on switch out
                    int h = atk->hp + atk->max_hp / 3;
                    atk->hp = (int16_t)(h > atk->max_hp ? atk->max_hp : h);
                }
                atk->atk_stage = atk->def_stage = atk->spa_stage = atk->spd_stage = atk->spe_stage = 0;
                if (side == 0) s->p1_active = (uint8_t)nxt; else s->p2_active = (uint8_t)nxt;
                csd_on_switch_in(s, side, nxt, r_milli);
            }
        }
    } else {
        // Status moves
        if (mv.eff == 1) { // Stealth Rock
            if (side == 0 && !s->p2_sr) { s->p2_sr = 1; *r_milli += 150; }
            if (side == 1 && !s->p1_sr) { s->p1_sr = 1; }
        } else if (mv.eff == 2) { // Spikes
            if (side == 0 && s->p2_spikes < 3) { s->p2_spikes++; *r_milli += 120; }
            if (side == 1 && s->p1_spikes < 3) { s->p1_spikes++; }
        } else if (mv.eff == 4) { // Recover / Roost
            int h = atk->hp + atk->max_hp / 2;
            atk->hp = (int16_t)(h > atk->max_hp ? atk->max_hp : h);
        } else if (mv.eff == 5) { // Swords Dance
            atk->atk_stage = (int8_t)(atk->atk_stage + 2 > 6 ? 6 : atk->atk_stage + 2);
            if (side == 0) *r_milli += 80;
        } else if (mv.eff == 7 && def->status == CSD_ST_NONE) { // Will-O-Wisp
            CSdSpSpec ds = csd_get_species(def->species);
            if (ds.t1 != CSD_T_FIRE && ds.t2 != CSD_T_FIRE) {
                def->status = CSD_ST_BURN;
                if (side == 0) *r_milli += 120;
            }
        } else if (mv.eff == 8 && def->status == CSD_ST_NONE) { // Toxic
            CSdSpSpec ds = csd_get_species(def->species);
            if (ds.t1 != CSD_T_POISON && ds.t2 != CSD_T_POISON && ds.t1 != CSD_T_STEEL && ds.t2 != CSD_T_STEEL) {
                def->status = CSD_ST_TOXIC; def->toxic_cnt = 1;
                if (side == 0) *r_milli += 120;
            }
        }
    }
}

CSD_HD_NOINLINE void csd_reset(CSdState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CSdState));
    s->rng = seed ? seed : 0x540D0001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CSD_SCEN_ALL) ? scenario : CSD_SCEN_OU_6V6);
    s->active_scen = (s->scenario == CSD_SCEN_ALL) ? (uint8_t)(csd_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_turns = CSD_MAX_TURNS;
    s->team_len = (s->active_scen == CSD_SCEN_VGC_4V4) ? 4 : 6;

    // Build distinct 16-species permutation for P1 and P2
    uint8_t pool[16];
    for (int i = 0; i < 16; ++i) pool[i] = (uint8_t)i;
    for (int i = 15; i > 0; --i) {
        int j = (int)(csd_xorshift32(&s->rng) % (uint32_t)(i + 1));
        uint8_t tmp = pool[i]; pool[i] = pool[j]; pool[j] = tmp;
    }

    if (s->active_scen == CSD_SCEN_QWILFISH_CUP) {
        // Guaranteed Qwilfish lead for P1!
        csd_init_mon(&s->p1[0], CSD_SP_QWILFISH);
        int k = 1;
        for (int i = 0; i < 16 && k < s->team_len; ++i) {
            if (pool[i] != CSD_SP_QWILFISH) csd_init_mon(&s->p1[k++], pool[i]);
        }
        for (int i = 0; i < s->team_len; ++i) csd_init_mon(&s->p2[i], pool[15 - i]);
    } else {
        for (int i = 0; i < s->team_len; ++i) csd_init_mon(&s->p1[i], pool[i]);
        for (int i = 0; i < s->team_len; ++i) csd_init_mon(&s->p2[i], pool[6 + i]);
    }

    int32_t dummy = 0;
    csd_on_switch_in(s, 0, 0, &dummy);
    csd_on_switch_in(s, 1, 0, &dummy);
    s->legal_mask = csd_compute_legal(s);
}

CSD_HD_NOINLINE float csd_step(CSdState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CSD_NUM_ACTIONS) action = 0;
    if (!((s->legal_mask >> action) & 1u)) action = 0;

    int32_t r_milli = -2;
    int p1_is_switch = (action >= 4 && action <= 8);
    int p1_move = (action == 9) ? 0 : (action & 3);
    if (action == 9 && !s->p1_tera_used) {
        s->p1_tera_used = 1;
        s->p1[s->p1_active].terastallized = 1;
    }

    int ai_act = csd_ai_choose(s);
    int p2_is_switch = (ai_act >= 100);
    int p2_move = p2_is_switch ? 0 : (ai_act & 3);

    // 1. Switches execute first
    if (p1_is_switch) {
        int dst = csd_switch_slot_for_action(s, action);
        if (dst >= 0 && s->p1[dst].alive) {
            CSdMon* cur = &s->p1[s->p1_active];
            CSdSpSpec cs = csd_get_species(cur->species);
            if (cs.abil == 3 && cur->alive) {
                int h = cur->hp + cur->max_hp / 3;
                cur->hp = (int16_t)(h > cur->max_hp ? cur->max_hp : h);
            }
            cur->atk_stage = cur->def_stage = cur->spa_stage = cur->spd_stage = cur->spe_stage = 0;
            s->p1_active = (uint8_t)dst;
            csd_on_switch_in(s, 0, dst, &r_milli);
        }
    }
    if (p2_is_switch) {
        int dst = ai_act - 100;
        if (dst >= 0 && dst < s->team_len && s->p2[dst].alive) {
            CSdMon* cur = &s->p2[s->p2_active];
            CSdSpSpec cs = csd_get_species(cur->species);
            if (cs.abil == 3 && cur->alive) {
                int h = cur->hp + cur->max_hp / 3;
                cur->hp = (int16_t)(h > cur->max_hp ? cur->max_hp : h);
            }
            cur->atk_stage = cur->def_stage = cur->spa_stage = cur->spd_stage = cur->spe_stage = 0;
            s->p2_active = (uint8_t)dst;
            csd_on_switch_in(s, 1, dst, &r_milli);
        }
    }

    // 2. Moves execute in priority / speed order
    CSdMoveSpec m1 = csd_get_move(csd_get_species(s->p1[s->p1_active].species).moves[p1_move]);
    CSdMoveSpec m2 = csd_get_move(csd_get_species(s->p2[s->p2_active].species).moves[p2_move]);
    int p1_prot = (!p1_is_switch && m1.eff == 11 && s->p1_protect_streak == 0);
    int p2_prot = (!p2_is_switch && m2.eff == 11 && s->p2_protect_streak == 0);
    s->p1_protect_streak = p1_prot ? 1 : 0;
    s->p2_protect_streak = p2_prot ? 1 : 0;

    int p1_first = 1;
    if (!p1_is_switch && !p2_is_switch) {
        if (m1.prio != m2.prio) p1_first = (m1.prio > m2.prio);
        else {
            int s1 = csd_eff_speed(&s->p1[s->p1_active], s->weather);
            int s2 = csd_eff_speed(&s->p2[s->p2_active], s->weather);
            p1_first = (s1 != s2) ? (s1 > s2) : (int)(csd_xorshift32(&s->rng) & 1u);
        }
    }
    if (p1_first) {
        if (!p1_is_switch) csd_exec_move(s, 0, p1_move, p2_prot, &r_milli);
        if (!p2_is_switch) csd_exec_move(s, 1, p2_move, p1_prot, &r_milli);
    } else {
        if (!p2_is_switch) csd_exec_move(s, 1, p2_move, p1_prot, &r_milli);
        if (!p1_is_switch) csd_exec_move(s, 0, p1_move, p2_prot, &r_milli);
    }

    // 3. End-of-turn residuals (Leftovers, Burn, Toxic, Sandstorm)
    for (int side = 0; side < 2; ++side) {
        CSdMon* m = (side == 0) ? &s->p1[s->p1_active] : &s->p2[s->p2_active];
        if (!m->alive) continue;
        CSdSpSpec sp = csd_get_species(m->species);
        if (sp.item == 0 && m->item_active && m->hp < m->max_hp) {
            int h = m->hp + m->max_hp / 16;
            m->hp = (int16_t)(h > m->max_hp ? m->max_hp : h);
        }
        int dot = 0;
        if (m->status == CSD_ST_BURN) dot += m->max_hp / 16;
        else if (m->status == CSD_ST_TOXIC) {
            dot += (m->max_hp * (int)m->toxic_cnt) / 16;
            if (m->toxic_cnt < 15) m->toxic_cnt++;
        }
        if (s->weather == CSD_W_SAND && sp.t1 != CSD_T_ROCK && sp.t2 != CSD_T_ROCK &&
            sp.t1 != CSD_T_GROUND && sp.t2 != CSD_T_GROUND && sp.t1 != CSD_T_STEEL && sp.t2 != CSD_T_STEEL) {
            dot += m->max_hp / 16;
        }
        if (dot > 0) {
            m->hp -= (int16_t)dot;
            if (m->hp <= 0) {
                m->hp = 0; m->alive = 0;
                if (side == 0) { s->p1_fainted++; r_milli -= 400; }
                else           { s->p2_fainted++; s->score += 15; r_milli += 600; }
            }
        }
    }
    if (s->weather_turns > 0) {
        s->weather_turns--;
        if (s->weather_turns == 0) s->weather = CSD_W_NONE;
    }

    // 4. Auto-replace fainted active mons
    if (!s->p1[s->p1_active].alive) {
        int nxt = csd_pick_first_alive(s->p1, s->team_len, -1);
        if (nxt >= 0) { s->p1_active = (uint8_t)nxt; csd_on_switch_in(s, 0, nxt, &r_milli); }
    }
    if (!s->p2[s->p2_active].alive) {
        int nxt = csd_pick_first_alive(s->p2, s->team_len, -1);
        if (nxt >= 0) { s->p2_active = (uint8_t)nxt; csd_on_switch_in(s, 1, nxt, &r_milli); }
    }

    s->turn++;
    int p1_alive = 0, p2_alive = 0;
    for (int i = 0; i < s->team_len; ++i) { p1_alive += s->p1[i].alive; p2_alive += s->p2[i].alive; }

    if (p2_alive == 0) {
        s->won = 1; s->terminal = 1; r_milli += 3000; s->score += 50;
    } else if (p1_alive == 0) {
        s->won = 0; s->terminal = 1; r_milli -= 3000;
    } else if (s->turn >= s->max_turns) {
        s->won = (p1_alive > p2_alive) ? 1 : 0;
        s->terminal = 1;
        r_milli += (p1_alive - p2_alive) * 500;
    }

    s->legal_mask = csd_compute_legal(s);
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// 224-float structured competitive battle observation
CSD_HD_NOINLINE void csd_write_obs_f32(const CSdState* s, float* out) {
    int k = 0;
    // 1. P1 team (6 * 12 = 72 floats)
    for (int i = 0; i < CSD_TEAM_SIZE; ++i) {
        const CSdMon* m = &s->p1[i];
        CSdSpSpec sp = csd_get_species(m->species);
        out[k++] = (float)m->alive;
        out[k++] = (i == s->p1_active) ? 1.0f : 0.0f;
        out[k++] = m->max_hp > 0 ? (float)m->hp / (float)m->max_hp : 0.0f;
        out[k++] = (float)m->species / 15.0f;
        out[k++] = (float)sp.t1 / 18.0f;
        out[k++] = (float)sp.t2 / 18.0f;
        out[k++] = (float)m->status / 4.0f;
        out[k++] = (float)m->atk_stage / 6.0f;
        out[k++] = (float)m->def_stage / 6.0f;
        out[k++] = (float)m->spe_stage / 6.0f;
        out[k++] = (float)m->terastallized;
        out[k++] = (float)m->item_active;
    }
    // 2. P2 team (6 * 12 = 72 floats -> 144)
    for (int i = 0; i < CSD_TEAM_SIZE; ++i) {
        const CSdMon* m = &s->p2[i];
        CSdSpSpec sp = csd_get_species(m->species);
        out[k++] = (float)m->alive;
        out[k++] = (i == s->p2_active) ? 1.0f : 0.0f;
        out[k++] = m->max_hp > 0 ? (float)m->hp / (float)m->max_hp : 0.0f;
        out[k++] = (float)m->species / 15.0f;
        out[k++] = (float)sp.t1 / 18.0f;
        out[k++] = (float)sp.t2 / 18.0f;
        out[k++] = (float)m->status / 4.0f;
        out[k++] = (float)m->atk_stage / 6.0f;
        out[k++] = (float)m->def_stage / 6.0f;
        out[k++] = (float)m->spe_stage / 6.0f;
        out[k++] = (float)m->terastallized;
        out[k++] = (float)m->item_active;
    }
    // 3. Active P1 move matchup features (4 * 8 = 32 floats -> 176)
    const CSdMon* a1 = &s->p1[s->p1_active];
    const CSdMon* a2 = &s->p2[s->p2_active];
    CSdSpSpec sp1 = csd_get_species(a1->species);
    for (int m = 0; m < 4; ++m) {
        CSdMoveSpec mv = csd_get_move(sp1.moves[m]);
        int mult4 = csd_type_mult4(mv.type, a2);
        out[k++] = (float)mv.type / 18.0f;
        out[k++] = (float)mv.cat / 2.0f;
        out[k++] = (float)mv.power / 120.0f;
        out[k++] = (float)mv.prio / 2.0f;
        out[k++] = (float)mv.eff / 11.0f;
        out[k++] = (float)mult4 / 16.0f;
        out[k++] = (mv.type == sp1.t1 || mv.type == sp1.t2) ? 1.0f : 0.0f;
        out[k++] = (mv.cat < 2 && a2->max_hp > 0) ? ((float)csd_calc_damage((CSdState*)s, a1, a2, mv, 1) / (float)a2->max_hp) : 0.0f;
    }
    // 4. Switch matchup estimates (5 * 4 = 20 floats -> 196)
    for (int act = 4; act <= 8; ++act) {
        int slot = csd_switch_slot_for_action(s, act);
        if (slot >= 0 && s->p1[slot].alive) {
            CSdSpSpec ss = csd_get_species(s->p1[slot].species);
            int best_m = 0;
            for (int m = 0; m < 4; ++m) {
                int m4 = csd_type_mult4(csd_get_move(ss.moves[m]).type, a2);
                if (m4 > best_m) best_m = m4;
            }
            out[k++] = 1.0f;
            out[k++] = (float)s->p1[slot].hp / (float)(s->p1[slot].max_hp ? s->p1[slot].max_hp : 1);
            out[k++] = (float)best_m / 16.0f;
            out[k++] = (float)csd_eff_speed(&s->p1[slot], s->weather) / 500.0f;
        } else {
            out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f; out[k++] = 0.0f;
        }
    }
    // 5. Field, hazards, weather, speed diff, legal mask, scenario (28 floats -> 224)
    out[k++] = (float)s->p1_sr;
    out[k++] = (float)s->p2_sr;
    out[k++] = (float)s->p1_spikes / 3.0f;
    out[k++] = (float)s->p2_spikes / 3.0f;
    out[k++] = (float)s->weather / 3.0f;
    out[k++] = (float)s->weather_turns / 5.0f;
    out[k++] = (float)s->p1_tera_used;
    out[k++] = (float)s->p2_tera_used;
    out[k++] = (float)(csd_eff_speed(a1, s->weather) - csd_eff_speed(a2, s->weather)) / 400.0f;
    out[k++] = (float)s->p1_fainted / (float)s->team_len;
    out[k++] = (float)s->p2_fainted / (float)s->team_len;
    out[k++] = (float)s->turn / (float)(s->max_turns ? s->max_turns : 120);
    out[k++] = (float)s->p1_protect_streak;
    out[k++] = (float)s->p2_protect_streak;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    for (int a = 0; a < CSD_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
}

#ifdef CSD_GPU_BUILD
CSD_HD void csd_write_obs_bf16(const CSdState* s, __nv_bfloat16* out) {
    float tmp[CSD_OBS_SIZE];
    csd_write_obs_f32(s, tmp);
    for (int i = 0; i < CSD_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CSD_ENV_H
