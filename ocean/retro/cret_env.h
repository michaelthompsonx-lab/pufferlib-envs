#ifndef CRET_ENV_H
#define CRET_ENV_H

#include "cret_types.h"

/* ============================================================================
 * Pure-C / CUDA NES & Game Boy Retro Classics Suite
 *   0: mario   - Super Mario Bros scrolling platformer (inertia, stomps, pipes, Flagpole)
 *   1: tetris  - Game Boy / NES 10x20 bitboard Tetris (7-bag, SRS kicks, Hold, HardDrop)
 *   2: zelda   - Legend of Zelda 3x3 dungeon crawler (Sword/Beam, Keys, Enemies, Triforce)
 *   3: pokemon - Pokemon Red Kanto exploration + Gen-1 Type-Chart Gym Battles
 *
 * ZERO copyrighted ROMs required, 100% integer math -> BIT-EXACT CPU == GPU!
 * ============================================================================ */

/* ---- TETRIS 10x20 BITBOARD HELPERS ---- */
/* 7 Tetrominoes x 4 rotations encoded as 4x4 bitmasks (16 bits each) */
CRET_HD uint16_t cret_tet_shape(int piece, int rot) {
    const uint16_t shapes[7][4] = {
        {0x0F00, 0x2222, 0x00F0, 0x4444}, /* I */
        {0x6600, 0x6600, 0x6600, 0x6600}, /* O */
        {0x4E00, 0x4640, 0x0E40, 0x4C40}, /* T */
        {0x6C00, 0x4620, 0x06C0, 0x8C40}, /* S */
        {0xC600, 0x2640, 0x0C60, 0x4C80}, /* Z */
        {0x8E00, 0x6440, 0x0E20, 0x44C0}, /* J */
        {0x2E00, 0x4460, 0x0E80, 0xC440}  /* L */
    };
    return shapes[piece % 7][rot & 3];
}

CRET_HD int cret_tet_fits(const uint16_t* rows, int piece, int rot, int px, int py) {
    uint16_t sh = cret_tet_shape(piece, rot);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (!(sh & (1u << (15 - (r * 4 + c))))) continue;
            int bx = px + c, by = py + r;
            if (bx < 0 || bx >= 10 || by >= 20) return 0;
            if (by >= 0 && (rows[by] & (1u << bx))) return 0;
        }
    }
    return 1;
}

CRET_HD void cret_tet_refill_bag(CRetroState* s) {
    for (int i = 0; i < 7; i++) s->u.t.bag[i] = (uint8_t)i;
    for (int i = 6; i > 0; i--) {
        int j = (int)(cret_xorshift32(&s->rng) % (uint32_t)(i + 1));
        uint8_t tmp = s->u.t.bag[i]; s->u.t.bag[i] = s->u.t.bag[j]; s->u.t.bag[j] = tmp;
    }
    s->u.t.bag_idx = 0;
}

CRET_HD uint8_t cret_tet_pop_bag(CRetroState* s) {
    if (s->u.t.bag_idx >= 7) cret_tet_refill_bag(s);
    return s->u.t.bag[s->u.t.bag_idx++];
}

CRET_HD void cret_tet_spawn(CRetroState* s) {
    s->u.t.cur_piece = s->u.t.next_piece;
    s->u.t.next_piece = cret_tet_pop_bag(s);
    s->u.t.cur_rot = 0;
    s->u.t.cur_x = 3;
    s->u.t.cur_y = 0;
    s->u.t.hold_used = 0;
    if (!cret_tet_fits(s->u.t.rows, s->u.t.cur_piece, 0, 3, 0)) {
        s->terminal = 1;
    }
}

CRET_HD int32_t cret_tet_lock(CRetroState* s) {
    uint16_t sh = cret_tet_shape(s->u.t.cur_piece, s->u.t.cur_rot);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (!(sh & (1u << (15 - (r * 4 + c))))) continue;
            int bx = s->u.t.cur_x + c, by = s->u.t.cur_y + r;
            if (by >= 0 && by < 20 && bx >= 0 && bx < 10) s->u.t.rows[by] |= (uint16_t)(1u << bx);
        }
    }
    /* Clear full 10-bit rows (0x03FF) */
    int cleared = 0;
    int dst = 19;
    for (int r = 19; r >= 0; r--) {
        if (s->u.t.rows[r] == 0x03FFu) {
            cleared++;
        } else {
            s->u.t.rows[dst--] = s->u.t.rows[r];
        }
    }
    while (dst >= 0) s->u.t.rows[dst--] = 0u;

    int32_t r_milli = 20; /* Small placement survival bonus */
    if (cleared > 0) {
        const int pts[5] = {0, 40, 100, 300, 1200};
        s->score += (uint32_t)(pts[cleared] * (s->level + 1));
        s->u.t.lines_cleared = (uint8_t)(s->u.t.lines_cleared + cleared);
        if (cleared == 4) s->u.t.tetris_cnt++;
        s->level = (uint8_t)(s->u.t.lines_cleared / 10);
        r_milli += cleared * cleared * 500; /* Quadratic line-clear reward (Tetris = +8.0!) */
        if (s->u.t.lines_cleared >= 40) { s->won = 1; s->terminal = 1; r_milli += 5000; }
    }
    if (!s->terminal) cret_tet_spawn(s);
    if (s->terminal && !s->won) r_milli -= 2000;
    return r_milli;
}

/* ---- ZELDA ROOM SPAWNER ---- */
CRET_HD void cret_zelda_enter_room(CRetroState* s) {
    int rid = (int)s->u.z.room_y * 3 + (int)s->u.z.room_x;
    s->u.z.balive = 0;
    int cleared = (s->u.z.rooms_cleared >> rid) & 1;
    int n_en = cleared ? 0 : ((rid == 8) ? 3 : ((rid == 0) ? 0 : 2));
    for (int i = 0; i < 4; i++) {
        if (i < n_en) {
            s->u.z.ealive[i] = 1;
            s->u.z.ehp[i] = (rid == 8 && i == 0) ? 5 : 2; /* Dungeon Boss in room (2,2)! */
            s->u.z.ex[i] = (uint8_t)(3 + (i * 2) % 5);
            s->u.z.ey[i] = (uint8_t)(2 + ((i + rid) * 2) % 5);
        } else {
            s->u.z.ealive[i] = 0;
        }
    }
}

/* ---- POKEMON GEN-1 TYPE EFFECTIVENESS (x2 -> 200, x1 -> 100, x0.5 -> 50) ---- */
CRET_HD int cret_poke_eff(int atk_t, int def_t) {
    /* 0=Fire, 1=Water, 2=Grass, 3=Electric */
    if (atk_t == 0 && def_t == 2) return 200;
    if (atk_t == 1 && def_t == 0) return 200;
    if (atk_t == 2 && def_t == 1) return 200;
    if (atk_t == 3 && def_t == 1) return 200;
    if (atk_t == 0 && def_t == 1) return 50;
    if (atk_t == 1 && def_t == 2) return 50;
    if (atk_t == 2 && def_t == 0) return 50;
    if (atk_t == 3 && def_t == 2) return 50;
    return 100;
}

/* ---- RESET ---- */
CRET_HD void cret_reset(CRetroState* s, int requested_game, uint32_t seed) {
    uint32_t rng = seed ? seed : 0x4E455331u;
    memset(s, 0, sizeof(CRetroState));
    s->rng = rng;

    int gid = requested_game;
    if (gid == CRET_GAME_ALL || gid < 0 || gid >= CRET_NUM_GAMES) {
        gid = (int)(cret_xorshift32(&s->rng) % (uint32_t)CRET_NUM_GAMES);
    }
    s->game_id = (uint8_t)gid;
    s->max_ticks = CRET_MAX_TICKS;

    if (gid == CRET_MARIO) {
        for (int x = 0; x < 128; x++) s->u.m.ground_h[x] = 2;
        /* Procedural pits, warp pipes, and ?-blocks along the 128-tile level */
        for (int k = 0; k < 5; k++) {
            int px = 16 + k * 21 + (int)(cret_xorshift32(&s->rng) % 5u);
            s->u.m.ground_h[px] = 0; s->u.m.ground_h[px + 1] = 0; /* Pit */
            int pipe = px - 6;
            s->u.m.ground_h[pipe] = 4; s->u.m.ground_h[pipe + 1] = 4; /* Pipe */
        }
        for (int k = 0; k < 16; k++) s->u.m.qblock[k] = (uint8_t)(8 + k * 7);
        for (int i = 0; i < 8; i++) {
            int gx = 18 + i * 13;
            s->u.m.ex[i] = (int16_t)(gx * 16);
            s->u.m.ey[i] = (int16_t)(s->u.m.ground_h[gx] * 16);
            s->u.m.evx[i] = -2;
            s->u.m.ealive[i] = 1;
        }
        s->u.m.px = 32; s->u.m.py = 32; s->u.m.max_x = 32;
        s->u.m.grounded = 1; s->u.m.power = 1;
    } else if (gid == CRET_TETRIS) {
        s->u.t.hold_piece = 255;
        cret_tet_refill_bag(s);
        s->u.t.next_piece = cret_tet_pop_bag(s);
        cret_tet_spawn(s);
    } else if (gid == CRET_ZELDA) {
        s->u.z.room_x = 0; s->u.z.room_y = 0;
        s->u.z.px = 4; s->u.z.py = 4;
        s->u.z.hp = 6; s->u.z.max_hp = 6;
        s->u.z.pdir = 3;
        cret_zelda_enter_room(s);
    } else {
        /* Pokemon Red */
        s->u.p.px = 1; s->u.p.py = 1;
        s->u.p.mon_type = (uint8_t)(cret_xorshift32(&s->rng) & 3u);
        s->u.p.mon_lvl = 8;
        s->u.p.mon_max_hp = 36;
        s->u.p.mon_hp = 36;
        s->u.p.potions = 3;
        s->u.p.pokeballs = 5;
        s->u.p.visited_mask[0] |= 2u;
    }
}

/* ---- STEP ---- */
CRET_HD float cret_step(CRetroState* s, int act) {
    if (s->terminal) return 0.0f;
    if (act < 0 || act >= CRET_NUM_ACTIONS) act = 0;

    int32_t r_milli = -2;

    if (s->game_id == CRET_MARIO) {
        int move_r = (act == 4 || act == 7 || act == 9 || act == 10);
        int move_l = (act == 3 || act == 8);
        int jump   = (act == 1 || act == 5 || act == 7 || act == 8 || act == 10);
        int fire   = (act == 6 || act == 9 || act == 10);

        if (move_r) s->u.m.vx = (int16_t)cret_clamp(s->u.m.vx + 2, -6, 8);
        else if (move_l) s->u.m.vx = (int16_t)cret_clamp(s->u.m.vx - 2, -6, 8);
        else s->u.m.vx = (int16_t)(s->u.m.vx / 2);

        if (jump && s->u.m.grounded) { s->u.m.vy = 14; s->u.m.grounded = 0; }
        s->u.m.vy = (int16_t)cret_clamp(s->u.m.vy - 2, -12, 14);

        int nx = cret_clamp(s->u.m.px + s->u.m.vx, 0, 126 * 16);
        int ncol = nx / 16;
        int col_h = s->u.m.ground_h[ncol] * 16;
        /* Wall collision against pipes */
        if (s->u.m.py < col_h && col_h > 0) { s->u.m.vx = 0; }
        else { s->u.m.px = (int16_t)nx; }

        int ny = s->u.m.py + s->u.m.vy;
        int cur_col = s->u.m.px / 16;
        int gh = s->u.m.ground_h[cur_col] * 16;
        if (gh > 0 && ny <= gh && s->u.m.vy <= 0) {
            s->u.m.py = (int16_t)gh; s->u.m.vy = 0; s->u.m.grounded = 1;
        } else {
            s->u.m.py = (int16_t)ny; s->u.m.grounded = 0;
        }

        /* Hit ?-Blocks from below! */
        if (s->u.m.vy > 0 && s->u.m.py >= 64 && s->u.m.py <= 88) {
            for (int k = 0; k < 16; k++) {
                if (!(s->u.m.qblock[k] & 0x80u) && cret_abs((int)s->u.m.qblock[k] - cur_col) <= 0) {
                    s->u.m.qblock[k] |= 0x80u;
                    s->u.m.coins++;
                    s->score += 200;
                    if (s->u.m.power < 2) s->u.m.power++;
                    r_milli += 350;
                }
            }
        }

        /* Fireball */
        if (fire && s->u.m.power == 2 && !s->u.m.falive) {
            s->u.m.falive = 1; s->u.m.fx = (int16_t)(s->u.m.px + 12); s->u.m.fy = (int16_t)(s->u.m.py + 8); s->u.m.fvx = 10;
        }
        if (s->u.m.falive) {
            s->u.m.fx = (int16_t)(s->u.m.fx + s->u.m.fvx);
            if (s->u.m.fx > s->u.m.px + 180 || s->u.m.fx >= 126 * 16) s->u.m.falive = 0;
        }

        /* Progress reward */
        if (s->u.m.px > s->u.m.max_x) {
            r_milli += (s->u.m.px - s->u.m.max_x) * 4;
            s->u.m.max_x = s->u.m.px;
        }

        /* Pit death */
        if (s->u.m.py < -8) { s->terminal = 1; r_milli -= 2000; }

        /* Enemies (Goombas/Koopas) */
        if (s->u.m.invuln > 0) s->u.m.invuln--;
        for (int i = 0; i < 8 && !s->terminal; i++) {
            if (!s->u.m.ealive[i]) continue;
            s->u.m.ex[i] = (int16_t)(s->u.m.ex[i] + s->u.m.evx[i]);
            int ec = cret_clamp(s->u.m.ex[i] / 16, 1, 125);
            if (s->u.m.ground_h[ec] == 0 || s->u.m.ground_h[ec] >= 4) s->u.m.evx[i] = (int8_t)(-s->u.m.evx[i]);
            if (s->u.m.falive && cret_abs(s->u.m.fx - s->u.m.ex[i]) <= 14 && cret_abs(s->u.m.fy - s->u.m.ey[i]) <= 18) {
                s->u.m.ealive[i] = 0; s->u.m.falive = 0; s->score += 200; r_milli += 400; continue;
            }
            if (cret_abs(s->u.m.px - s->u.m.ex[i]) <= 12 && cret_abs(s->u.m.py - s->u.m.ey[i]) <= 14) {
                if (s->u.m.vy < 0 && s->u.m.py > s->u.m.ey[i]) {
                    s->u.m.ealive[i] = 0; s->u.m.vy = 10; s->score += 100; r_milli += 400; /* Stomp! */
                } else if (s->u.m.invuln == 0) {
                    if (s->u.m.power > 0) { s->u.m.power--; s->u.m.invuln = 20; r_milli -= 400; }
                    else { s->terminal = 1; r_milli -= 2000; }
                }
            }
        }

        /* Flagpole Goal at col 120! */
        if (s->u.m.px >= 120 * 16) {
            s->terminal = 1; s->won = 1;
            s->score += 2000 + (uint32_t)(s->u.m.py * 10);
            r_milli += 6000;
        }
    } else if (s->game_id == CRET_TETRIS) {
        /* 3=LEFT, 4=RIGHT, 5/1=ROT_CW, 6=ROT_CCW, 2=SOFT_DROP, 7/10=HARD_DROP, 11=HOLD */
        if (act == 3 || act == 8) {
            if (cret_tet_fits(s->u.t.rows, s->u.t.cur_piece, s->u.t.cur_rot, s->u.t.cur_x - 1, s->u.t.cur_y)) s->u.t.cur_x--;
        } else if (act == 4 || act == 9) {
            if (cret_tet_fits(s->u.t.rows, s->u.t.cur_piece, s->u.t.cur_rot, s->u.t.cur_x + 1, s->u.t.cur_y)) s->u.t.cur_x++;
        } else if (act == 1 || act == 5) {
            int nr = (s->u.t.cur_rot + 1) & 3;
            const int kicks[3] = {0, -1, 1};
            for (int k = 0; k < 3; k++) {
                if (cret_tet_fits(s->u.t.rows, s->u.t.cur_piece, nr, s->u.t.cur_x + kicks[k], s->u.t.cur_y)) {
                    s->u.t.cur_rot = (uint8_t)nr; s->u.t.cur_x = (int8_t)(s->u.t.cur_x + kicks[k]); break;
                }
            }
        } else if (act == 6) {
            int nr = (s->u.t.cur_rot + 3) & 3;
            if (cret_tet_fits(s->u.t.rows, s->u.t.cur_piece, nr, s->u.t.cur_x, s->u.t.cur_y)) s->u.t.cur_rot = (uint8_t)nr;
        } else if (act == 11 && !s->u.t.hold_used) {
            if (s->u.t.hold_piece == 255) { s->u.t.hold_piece = s->u.t.cur_piece; cret_tet_spawn(s); }
            else { uint8_t tmp = s->u.t.cur_piece; s->u.t.cur_piece = s->u.t.hold_piece; s->u.t.hold_piece = tmp; s->u.t.cur_x = 3; s->u.t.cur_y = 0; s->u.t.cur_rot = 0; }
            s->u.t.hold_used = 1;
        } else if (act == 7 || act == 10) {
            /* Hard drop! */
            while (cret_tet_fits(s->u.t.rows, s->u.t.cur_piece, s->u.t.cur_rot, s->u.t.cur_x, s->u.t.cur_y + 1)) s->u.t.cur_y++;
            r_milli += cret_tet_lock(s);
            goto finish_tick;
        }
        /* Gravity / Soft drop */
        s->u.t.grav_cnt++;
        int grav_lim = (act == 2) ? 1 : (s->level >= 4 ? 1 : (4 - (int)s->level / 2));
        if (s->u.t.grav_cnt >= grav_lim) {
            s->u.t.grav_cnt = 0;
            if (cret_tet_fits(s->u.t.rows, s->u.t.cur_piece, s->u.t.cur_rot, s->u.t.cur_x, s->u.t.cur_y + 1)) {
                s->u.t.cur_y++;
            } else {
                r_milli += cret_tet_lock(s);
            }
        }
    } else if (s->game_id == CRET_ZELDA) {
        if (s->u.z.sword_cd > 0) s->u.z.sword_cd--;
        const int dx[4] = {0, 0, -1, 1};
        const int dy[4] = {-1, 1, 0, 0};
        if (act >= 1 && act <= 4) {
            int d = act - 1;
            s->u.z.pdir = (uint8_t)d;
            int nx = (int)s->u.z.px + dx[d], ny = (int)s->u.z.py + dy[d];
            /* Room transitions through center doorways */
            if (nx == 0 && ny == 4 && s->u.z.room_x > 0) { s->u.z.room_x--; s->u.z.px = 7; cret_zelda_enter_room(s); r_milli += 100; }
            else if (nx == 8 && ny == 4 && s->u.z.room_x < 2) {
                if (!(s->u.z.room_x == 1 && s->u.z.room_y == 2 && !s->u.z.boss_unlocked && s->u.z.keys == 0)) {
                    if (s->u.z.room_x == 1 && s->u.z.room_y == 2 && !s->u.z.boss_unlocked) { s->u.z.keys--; s->u.z.boss_unlocked = 1; r_milli += 600; }
                    s->u.z.room_x++; s->u.z.px = 1; cret_zelda_enter_room(s); r_milli += 100;
                }
            } else if (ny == 0 && nx == 4 && s->u.z.room_y > 0) { s->u.z.room_y--; s->u.z.py = 7; cret_zelda_enter_room(s); r_milli += 100; }
            else if (ny == 8 && nx == 4 && s->u.z.room_y < 2) {
                if (!(s->u.z.room_x == 2 && s->u.z.room_y == 1 && !s->u.z.boss_unlocked && s->u.z.keys == 0)) {
                    if (s->u.z.room_x == 2 && s->u.z.room_y == 1 && !s->u.z.boss_unlocked) { s->u.z.keys--; s->u.z.boss_unlocked = 1; r_milli += 600; }
                    s->u.z.room_y++; s->u.z.py = 1; cret_zelda_enter_room(s); r_milli += 100;
                }
            } else if (nx >= 1 && nx <= 7 && ny >= 1 && ny <= 7) {
                s->u.z.px = (uint8_t)nx; s->u.z.py = (uint8_t)ny;
            }
        } else if ((act == 5 || act == 6 || act >= 7) && s->u.z.sword_cd == 0) {
            /* Sword thrust (+ full-HP beam!) */
            s->u.z.sword_cd = 2;
            int sx = (int)s->u.z.px + dx[s->u.z.pdir], sy = (int)s->u.z.py + dy[s->u.z.pdir];
            for (int i = 0; i < 4; i++) {
                if (s->u.z.ealive[i] && cret_abs((int)s->u.z.ex[i] - sx) <= 1 && cret_abs((int)s->u.z.ey[i] - sy) <= 1) {
                    if (s->u.z.ehp[i] <= 1) { s->u.z.ealive[i] = 0; s->score += 100; s->u.z.rupees++; r_milli += 450; }
                    else { s->u.z.ehp[i]--; r_milli += 150; }
                }
            }
            if (s->u.z.hp == s->u.z.max_hp && !s->u.z.balive) {
                s->u.z.balive = 1; s->u.z.bx = (uint8_t)cret_clamp(sx, 1, 7); s->u.z.by = (uint8_t)cret_clamp(sy, 1, 7); s->u.z.bdir = s->u.z.pdir;
            }
        }
        /* Sword beam update */
        if (s->u.z.balive) {
            int bx = (int)s->u.z.bx + dx[s->u.z.bdir], by = (int)s->u.z.by + dy[s->u.z.bdir];
            if (bx < 1 || bx > 7 || by < 1 || by > 7) s->u.z.balive = 0;
            else {
                s->u.z.bx = (uint8_t)bx; s->u.z.by = (uint8_t)by;
                for (int i = 0; i < 4; i++) {
                    if (s->u.z.ealive[i] && s->u.z.ex[i] == s->u.z.bx && s->u.z.ey[i] == s->u.z.by) {
                        s->u.z.balive = 0;
                        if (s->u.z.ehp[i] <= 1) { s->u.z.ealive[i] = 0; s->score += 100; r_milli += 450; }
                        else { s->u.z.ehp[i]--; r_milli += 150; }
                        break;
                    }
                }
            }
        }
        /* Check room cleared -> drop Key or Triforce! */
        int rid = (int)s->u.z.room_y * 3 + (int)s->u.z.room_x;
        int any_en = 0;
        for (int i = 0; i < 4; i++) if (s->u.z.ealive[i]) any_en = 1;
        if (!any_en && !(s->u.z.rooms_cleared & (1u << rid)) && rid > 0) {
            s->u.z.rooms_cleared |= (uint8_t)(1u << rid);
            if (rid == 8) { s->terminal = 1; s->won = 1; s->score += 2000; r_milli += 6000; }
            else { s->u.z.keys++; r_milli += 800; }
        }
        /* Enemies move & damage player */
        if (!s->terminal && (s->tick & 1u) == 0u) {
            for (int i = 0; i < 4; i++) {
                if (!s->u.z.ealive[i]) continue;
                int ed = (int)(cret_xorshift32(&s->rng) & 3u);
                int nx = cret_clamp((int)s->u.z.ex[i] + dx[ed], 1, 7);
                int ny = cret_clamp((int)s->u.z.ey[i] + dy[ed], 1, 7);
                s->u.z.ex[i] = (uint8_t)nx; s->u.z.ey[i] = (uint8_t)ny;
                if (nx == s->u.z.px && ny == s->u.z.py) {
                    if (s->u.z.hp <= 1) { s->u.z.hp = 0; s->terminal = 1; r_milli -= 2000; break; }
                    else { s->u.z.hp--; r_milli -= 300; }
                }
            }
        }
    } else {
        /* POKEMON RED: Overworld (16x16 Kanto) + Gen-1 Turn-Based Battles */
        if (!s->u.p.in_battle) {
            const int dx[4] = {0, 0, -1, 1};
            const int dy[4] = {-1, 1, 0, 0};
            if (act >= 1 && act <= 4) {
                int d = act - 1;
                s->u.p.px = (uint8_t)cret_clamp((int)s->u.p.px + dx[d], 0, 15);
                s->u.p.py = (uint8_t)cret_clamp((int)s->u.p.py + dy[d], 0, 15);
                int cell = (int)s->u.p.py * 16 + (int)s->u.p.px;
                if (!(s->u.p.visited_mask[cell >> 3] & (1u << (cell & 7)))) {
                    s->u.p.visited_mask[cell >> 3] |= (uint8_t)(1u << (cell & 7));
                    r_milli += 60; /* Exploration novelty bonus! */
                }
                s->u.p.steps_since_enc++;
                /* Pokemon Center at (1, 1) & (8, 8): full heal! */
                if ((s->u.p.px == 1 && s->u.p.py == 1) || (s->u.p.px == 8 && s->u.p.py == 8)) {
                    s->u.p.mon_hp = s->u.p.mon_max_hp;
                }
                /* 4 Kanto Gyms at corners/landmarks: (14,2), (2,14), (14,14), (12,8) */
                const int gx[4] = {14, 2, 12, 14};
                const int gy[4] = { 2,14,  8, 14};
                for (int g = 0; g < 4; g++) {
                    if (s->u.p.px == gx[g] && s->u.p.py == gy[g] && !(s->u.p.gyms_beaten & (1u << g))) {
                        s->u.p.in_battle = 2;
                        s->u.p.opp_gym_id = (uint8_t)g;
                        s->u.p.opp_type = (uint8_t)g;
                        s->u.p.opp_lvl = (uint8_t)(9 + g * 4);
                        s->u.p.opp_max_hp = (int16_t)(30 + s->u.p.opp_lvl * 3);
                        s->u.p.opp_hp = s->u.p.opp_max_hp;
                        break;
                    }
                }
                /* Tall-grass wild encounter */
                if (!s->u.p.in_battle && s->u.p.steps_since_enc >= 4 && ((s->u.p.px + s->u.p.py) & 1) == 0) {
                    if ((cret_xorshift32(&s->rng) % 100u) < 28u) {
                        s->u.p.in_battle = 1;
                        s->u.p.steps_since_enc = 0;
                        s->u.p.opp_type = (uint8_t)(cret_xorshift32(&s->rng) & 3u);
                        s->u.p.opp_lvl = (uint8_t)cret_clamp((int)s->u.p.mon_lvl - 2 + (int)(cret_xorshift32(&s->rng) % 4u), 3, 30);
                        s->u.p.opp_max_hp = (int16_t)(18 + s->u.p.opp_lvl * 2);
                        s->u.p.opp_hp = s->u.p.opp_max_hp;
                    }
                }
            }
        } else {
            /* TURN-BASED GEN-1 BATTLE: 5=Tackle(Normal), 6=STAB Elemental Move, 7=Coverage Move, 8=Potion, 9=Pokeball, 11=Run */
            int eff = 100;
            int power = 0;
            if (act == 11 && s->u.p.in_battle == 1) {
                s->u.p.in_battle = 0; /* Run from wild battle */
            } else if (act == 8 && s->u.p.potions > 0) {
                s->u.p.potions--;
                s->u.p.mon_hp = (int16_t)cret_clamp(s->u.p.mon_hp + 25, 0, s->u.p.mon_max_hp);
            } else if (act == 9 && s->u.p.in_battle == 1 && s->u.p.pokeballs > 0) {
                s->u.p.pokeballs--;
                int catch_p = 25 + (100 - (s->u.p.opp_hp * 100) / (s->u.p.opp_max_hp ? s->u.p.opp_max_hp : 1)) / 2;
                if ((int)(cret_xorshift32(&s->rng) % 100u) < catch_p) {
                    s->u.p.caught_cnt++; s->score += 300; r_milli += 700; s->u.p.in_battle = 0;
                }
            } else {
                /* Attack move: 6=STAB Elemental, 7=Counter Elemental, else Tackle */
                if (act == 6 || act == 10) { power = 14; eff = cret_poke_eff(s->u.p.mon_type, s->u.p.opp_type); }
                else if (act == 7) { power = 11; eff = cret_poke_eff((s->u.p.mon_type + 1) & 3, s->u.p.opp_type); }
                else { power = 9; eff = 100; }
                int dmg = ((power + s->u.p.mon_lvl) * eff) / 100;
                if (dmg < 2) dmg = 2;
                s->u.p.opp_hp = (int16_t)(s->u.p.opp_hp - dmg);
                r_milli += dmg * 10;
            }
            if (s->u.p.in_battle && s->u.p.opp_hp <= 0) {
                /* Victory! Grant XP + Gym Badge */
                s->u.p.mon_xp = (uint8_t)(s->u.p.mon_xp + 25 + s->u.p.opp_lvl * 3);
                while (s->u.p.mon_xp >= 60 && s->u.p.mon_lvl < 50) {
                    s->u.p.mon_xp -= 60; s->u.p.mon_lvl++;
                    s->u.p.mon_max_hp += 4; s->u.p.mon_hp += 4;
                    r_milli += 300;
                }
                if (s->u.p.in_battle == 2) {
                    s->u.p.gyms_beaten |= (uint8_t)(1u << s->u.p.opp_gym_id);
                    s->u.p.badges++;
                    s->score += 1000;
                    r_milli += 2000;
                    if (s->u.p.badges >= 4) { s->terminal = 1; s->won = 1; r_milli += 5000; }
                } else {
                    s->score += 150; r_milli += 400;
                }
                s->u.p.in_battle = 0;
            } else if (s->u.p.in_battle) {
                /* Opponent counter-attacks */
                int oeff = cret_poke_eff(s->u.p.opp_type, s->u.p.mon_type);
                int odmg = ((8 + s->u.p.opp_lvl) * oeff) / 110;
                if (odmg < 2) odmg = 2;
                s->u.p.mon_hp = (int16_t)(s->u.p.mon_hp - odmg);
                if (s->u.p.mon_hp <= 0) {
                    /* Blacked out -> respawn at Pallet Pokemon Center (-1.5 penalty) */
                    s->u.p.mon_hp = s->u.p.mon_max_hp;
                    s->u.p.px = 1; s->u.p.py = 1;
                    s->u.p.in_battle = 0;
                    r_milli -= 1500;
                }
            }
        }
    }

finish_tick:
    s->tick++;
    if (!s->terminal && s->tick >= s->max_ticks) s->terminal = 1;
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

CRET_HD void cret_write_obs_f32(const CRetroState* s, float* out) {
    for (int i = 0; i < CRET_OBS_SIZE; i++) out[i] = 0.0f;
    out[s->game_id & 3] = 1.0f;
    out[4] = (float)s->tick / (float)CRET_MAX_TICKS;
    out[5] = (float)s->score / 5000.0f;
    out[6] = (float)s->level / 10.0f;

    if (s->game_id == CRET_MARIO) {
        out[8]  = (float)s->u.m.px / (128.0f * 16.0f);
        out[9]  = (float)s->u.m.py / 128.0f;
        out[10] = (float)s->u.m.vx / 8.0f;
        out[11] = (float)s->u.m.vy / 14.0f;
        out[12] = (float)s->u.m.power * 0.5f;
        out[13] = (float)s->u.m.grounded;
        out[14] = (float)s->u.m.coins / 16.0f;
        /* Local 24-column terrain lookahead (-4..+19 cols from Mario!) */
        int c0 = s->u.m.px / 16;
        for (int k = 0; k < 24; k++) {
            int col = cret_clamp(c0 - 4 + k, 0, 127);
            out[16 + k] = (float)s->u.m.ground_h[col] * 0.25f;
        }
        /* 8 enemies relative pos */
        for (int i = 0; i < 8; i++) {
            if (!s->u.m.ealive[i]) continue;
            int b = 48 + i * 4;
            out[b + 0] = 1.0f;
            out[b + 1] = (float)(s->u.m.ex[i] - s->u.m.px) / 256.0f;
            out[b + 2] = (float)(s->u.m.ey[i] - s->u.m.py) / 128.0f;
            out[b + 3] = (float)s->u.m.evx[i] * 0.25f;
        }
    } else if (s->game_id == CRET_TETRIS) {
        /* Compact bottom 16 rows x 10 cols = 160 floats (indices 16..175!) */
        for (int r = 0; r < 16; r++) {
            uint16_t row = s->u.t.rows[r + 4];
            for (int c = 0; c < 10; c++) out[16 + r * 10 + c] = ((row >> c) & 1u) ? 1.0f : 0.0f;
        }
        out[176 + (s->u.t.cur_piece % 7)] = 1.0f;
        out[183] = (float)s->u.t.cur_x / 10.0f;
        out[184] = (float)s->u.t.cur_y / 20.0f;
        out[185] = (float)s->u.t.cur_rot * 0.25f;
        out[186] = (float)s->u.t.next_piece / 7.0f;
        out[187] = (s->u.t.hold_piece < 7) ? ((float)(s->u.t.hold_piece + 1) / 7.0f) : 0.0f;
        out[188] = (float)s->u.t.lines_cleared / 40.0f;
    } else if (s->game_id == CRET_ZELDA) {
        out[8]  = (float)s->u.z.room_x * 0.5f;
        out[9]  = (float)s->u.z.room_y * 0.5f;
        out[10] = (float)s->u.z.px / 8.0f;
        out[11] = (float)s->u.z.py / 8.0f;
        out[12 + (s->u.z.pdir & 3)] = 1.0f;
        out[16] = (float)s->u.z.hp / 12.0f;
        out[17] = (float)s->u.z.keys / 4.0f;
        out[18] = (float)s->u.z.boss_unlocked;
        for (int r = 0; r < 9; r++) out[20 + r] = ((s->u.z.rooms_cleared >> r) & 1u) ? 1.0f : 0.0f;
        for (int i = 0; i < 4; i++) {
            if (!s->u.z.ealive[i]) continue;
            int b = 32 + i * 4;
            out[b + 0] = 1.0f;
            out[b + 1] = (float)((int)s->u.z.ex[i] - (int)s->u.z.px) / 8.0f;
            out[b + 2] = (float)((int)s->u.z.ey[i] - (int)s->u.z.py) / 8.0f;
            out[b + 3] = (float)s->u.z.ehp[i] / 5.0f;
        }
    } else {
        /* Pokemon Red */
        out[8]  = (float)s->u.p.px / 15.0f;
        out[9]  = (float)s->u.p.py / 15.0f;
        out[10] = (float)s->u.p.in_battle * 0.5f;
        out[11] = (float)s->u.p.badges * 0.25f;
        out[12 + (s->u.p.mon_type & 3)] = 1.0f;
        out[16] = (float)s->u.p.mon_lvl / 50.0f;
        out[17] = (float)s->u.p.mon_hp / (float)(s->u.p.mon_max_hp ? s->u.p.mon_max_hp : 1);
        out[18] = (float)s->u.p.potions / 3.0f;
        out[19] = (float)s->u.p.pokeballs / 5.0f;
        out[20] = (float)s->u.p.caught_cnt / 10.0f;
        out[21 + (s->u.p.opp_type & 3)] = s->u.p.in_battle ? 1.0f : 0.0f;
        out[25] = s->u.p.in_battle ? ((float)s->u.p.opp_hp / (float)(s->u.p.opp_max_hp ? s->u.p.opp_max_hp : 1)) : 0.0f;
        out[26] = s->u.p.in_battle ? ((float)s->u.p.opp_lvl / 50.0f) : 0.0f;
        for (int g = 0; g < 4; g++) out[28 + g] = ((s->u.p.gyms_beaten >> g) & 1u) ? 1.0f : 0.0f;
        /* Relative vectors to the 4 Kanto Gyms */
        const int gx[4] = {14, 2, 12, 14};
        const int gy[4] = { 2,14,  8, 14};
        for (int g = 0; g < 4; g++) {
            out[32 + g * 2]     = (float)(gx[g] - (int)s->u.p.px) / 15.0f;
            out[32 + g * 2 + 1] = (float)(gy[g] - (int)s->u.p.py) / 15.0f;
        }
    }
}

#ifdef CRET_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void cret_write_obs_bf16(const CRetroState* s, __nv_bfloat16* out) {
    float tmp[CRET_OBS_SIZE];
    cret_write_obs_f32(s, tmp);
    for (int i = 0; i < CRET_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CRET_ENV_H */
