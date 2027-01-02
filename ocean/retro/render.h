#ifndef PUF_RETRO_RENDER_H
#define PUF_RETRO_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cret_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cret_render_state(const CRetroState* st) {
    const int WIN_W = 768;
    const int WIN_H = 560;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Retro Classics Suite (Mario/Tetris/Zelda/Pokemon)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cret_rgba(18, 20, 30, 255));

    if (st->game_id == CRET_MARIO) {
        DrawRectangle(0, HUD_H, WIN_W, WIN_H - HUD_H, cret_rgba(98, 168, 248, 255));
        int tile = 32;
        int cam_x = (int)st->u.m.px - 128;
        if (cam_x < 0) cam_x = 0;
        int base_y = WIN_H - 24;
        for (int col = 0; col < 128; col++) {
            int sx = (col * 16 - cam_x) * 2;
            if (sx < -tile || sx > WIN_W + tile) continue;
            int gh = st->u.m.ground_h[col];
            if (gh > 0) {
                int hpx = gh * tile;
                DrawRectangle(sx, base_y - hpx, tile, hpx + 24, cret_rgba(176, 92, 42, 255));
                DrawRectangle(sx, base_y - hpx, tile, 8, cret_rgba(74, 196, 78, 255));
                DrawRectangleLines(sx, base_y - hpx, tile, hpx, cret_rgba(116, 56, 24, 255));
            }
        }
        /* ? blocks */
        for (int i = 0; i < 16; i++) {
            int qb = st->u.m.qblock[i];
            int hit = (qb & 0x80) != 0;
            int col = qb & 0x7F;
            if (col == 0) continue;
            int sx = (col * 16 - cam_x) * 2;
            if (sx < -tile || sx > WIN_W + tile) continue;
            int sy = base_y - 5 * tile;
            DrawRectangle(sx, sy, tile, tile, hit ? cret_rgba(128, 108, 86, 255) : cret_rgba(246, 194, 42, 255));
            DrawRectangleLines(sx, sy, tile, tile, cret_rgba(72, 44, 16, 255));
            if (!hit) DrawText("?", sx + 10, sy + 6, 20, cret_rgba(92, 48, 12, 255));
        }
        /* Flagpole at col 122 */
        int fx = (122 * 16 - cam_x) * 2;
        if (fx > -20 && fx < WIN_W + 20) {
            DrawRectangle(fx, base_y - 9 * tile, 6, 9 * tile, cret_rgba(235, 240, 245, 255));
            DrawTriangle((Vector2){(float)(fx + 6), (float)(base_y - 9 * tile)},
                         (Vector2){(float)(fx + 6), (float)(base_y - 8 * tile)},
                         (Vector2){(float)(fx + 38), (float)(base_y - 8 * tile - 16)},
                         cret_rgba(72, 224, 96, 255));
        }
        /* Enemies */
        for (int i = 0; i < 8; i++) {
            if (!st->u.m.ealive[i]) continue;
            int ex = ((int)st->u.m.ex[i] - cam_x) * 2;
            int ey = base_y - (int)st->u.m.ey[i] * 2;
            DrawCircle(ex, ey - 12, 13.0f, cret_rgba(162, 82, 36, 255));
            DrawCircle(ex - 4, ey - 15, 2.5f, cret_rgba(255, 255, 255, 255));
            DrawCircle(ex + 4, ey - 15, 2.5f, cret_rgba(255, 255, 255, 255));
        }
        /* Mario */
        int mx = ((int)st->u.m.px - cam_x) * 2;
        int my = base_y - (int)st->u.m.py * 2;
        int mh = st->u.m.power ? 42 : 28;
        Color mc = (st->u.m.power == 2) ? cret_rgba(252, 248, 240, 255) : cret_rgba(232, 46, 46, 255);
        DrawRectangle(mx - 12, my - mh, 24, mh, mc);
        DrawRectangle(mx - 12, my - mh, 24, 8, cret_rgba(232, 46, 46, 255));
    } else if (st->game_id == CRET_TETRIS) {
        const int CELL = 23;
        int ox = 250, oy = HUD_H + 22;
        DrawRectangle(ox - 4, oy - 4, 10 * CELL + 8, 20 * CELL + 8, cret_rgba(12, 14, 22, 255));
        DrawRectangleLines(ox - 4, oy - 4, 10 * CELL + 8, 20 * CELL + 8, cret_rgba(110, 132, 178, 255));
        for (int r = 0; r < 20; r++) {
            for (int c = 0; c < 10; c++) {
                int px = ox + c * CELL;
                int py = oy + r * CELL;
                if ((st->u.t.rows[r] >> c) & 1u) {
                    DrawRectangle(px + 1, py + 1, CELL - 2, CELL - 2, cret_rgba(72, 192, 248, 255));
                } else {
                    DrawRectangleLines(px, py, CELL, CELL, cret_rgba(26, 30, 44, 255));
                }
            }
        }
        /* Active piece cursor */
        int apx = ox + (int)st->u.t.cur_x * CELL;
        int apy = oy + (int)st->u.t.cur_y * CELL;
        DrawRectangle(apx, apy, CELL * 2, CELL * 2, cret_rgba(250, 212, 56, 220));
        char tb[128];
        snprintf(tb, sizeof(tb), "LINES: %u\nTETRIS: %u\nPIECE: %u\nNEXT: %u\nHOLD: %u",
                 (unsigned)st->u.t.lines_cleared, (unsigned)st->u.t.tetris_cnt,
                 (unsigned)st->u.t.cur_piece, (unsigned)st->u.t.next_piece, (unsigned)st->u.t.hold_piece);
        DrawText(tb, ox + 10 * CELL + 34, oy + 20, 20, cret_rgba(232, 240, 252, 255));
    } else if (st->game_id == CRET_ZELDA) {
        const int CELL = 48;
        int ox = 60, oy = HUD_H + 34;
        for (int y = 0; y < 9; y++) {
            for (int x = 0; x < 9; x++) {
                int wall = (x == 0 || x == 8 || y == 0 || y == 8);
                int door = (x == 4 || y == 4) && wall;
                Color bg = door ? cret_rgba(52, 46, 38, 255) :
                           (wall ? cret_rgba(78, 92, 118, 255) : cret_rgba(196, 172, 126, 255));
                DrawRectangle(ox + x * CELL, oy + y * CELL, CELL, CELL, bg);
                DrawRectangleLines(ox + x * CELL, oy + y * CELL, CELL, CELL, cret_rgba(110, 96, 72, 120));
            }
        }
        /* Enemies */
        for (int i = 0; i < 4; i++) {
            if (!st->u.z.ealive[i]) continue;
            int ex = ox + st->u.z.ex[i] * CELL + CELL / 2;
            int ey = oy + st->u.z.ey[i] * CELL + CELL / 2;
            DrawCircle(ex, ey, 16.0f, cret_rgba(224, 62, 62, 255));
        }
        /* Link */
        int lx = ox + st->u.z.px * CELL + CELL / 2;
        int ly = oy + st->u.z.py * CELL + CELL / 2;
        DrawCircle(lx, ly, 16.0f, cret_rgba(52, 198, 78, 255));
        DrawCircleLines(lx, ly, 16.0f, cret_rgba(255, 232, 92, 255));
        /* 3x3 Dungeon Minimap */
        int mx = 540, my = HUD_H + 54;
        DrawText("DUNGEON MAP", mx, my - 26, 16, cret_rgba(235, 240, 250, 255));
        for (int ry = 0; ry < 3; ry++) {
            for (int rx = 0; rx < 3; rx++) {
                int bit = (st->u.z.rooms_cleared >> (ry * 3 + rx)) & 1;
                Color rc = (rx == st->u.z.room_x && ry == st->u.z.room_y) ? cret_rgba(88, 224, 128, 255) :
                           (bit ? cret_rgba(74, 134, 186, 255) : cret_rgba(52, 58, 74, 255));
                DrawRectangle(mx + rx * 48, my + ry * 48, 42, 42, rc);
            }
        }
        char zb[128];
        snprintf(zb, sizeof(zb), "HP: %u/%u\nKEYS: %u\nRUPEES: %u",
                 (unsigned)st->u.z.hp, (unsigned)st->u.z.max_hp, (unsigned)st->u.z.keys, (unsigned)st->u.z.rupees);
        DrawText(zb, mx, my + 170, 20, cret_rgba(250, 224, 122, 255));
    } else {
        /* POKEMON RED */
        if (st->u.p.in_battle) {
            DrawRectangle(40, HUD_H + 24, WIN_W - 80, WIN_H - HUD_H - 48, cret_rgba(222, 234, 202, 255));
            static const char* TNM[4] = {"FIRE", "WATER", "GRASS", "ELEC"};
            char eb[96], pb[96];
            snprintf(eb, sizeof(eb), "%s FOE (%s) Lv%u  HP:%d/%d",
                     st->u.p.in_battle == 2 ? "GYM" : "WILD", TNM[st->u.p.opp_type & 3],
                     (unsigned)st->u.p.opp_lvl, (int)st->u.p.opp_hp, (int)st->u.p.opp_max_hp);
            DrawText(eb, 76, HUD_H + 54, 20, cret_rgba(28, 36, 26, 255));
            float ehf = st->u.p.opp_max_hp > 0 ? (float)st->u.p.opp_hp / (float)st->u.p.opp_max_hp : 0.0f;
            DrawRectangle(76, HUD_H + 86, 260, 16, cret_rgba(68, 76, 62, 255));
            DrawRectangle(76, HUD_H + 86, (int)(260.0f * ehf), 16, cret_rgba(218, 68, 62, 255));
            DrawCircle(560, HUD_H + 130, 48.0f, cret_rgba(218, 76, 86, 255));

            DrawCircle(210, HUD_H + 300, 52.0f, cret_rgba(64, 152, 238, 255));
            snprintf(pb, sizeof(pb), "HERO MON (%s) Lv%u  HP:%d/%d",
                     TNM[st->u.p.mon_type & 3], (unsigned)st->u.p.mon_lvl, (int)st->u.p.mon_hp, (int)st->u.p.mon_max_hp);
            DrawText(pb, 360, HUD_H + 290, 20, cret_rgba(28, 36, 26, 255));
            float phf = st->u.p.mon_max_hp > 0 ? (float)st->u.p.mon_hp / (float)st->u.p.mon_max_hp : 0.0f;
            DrawRectangle(360, HUD_H + 322, 260, 16, cret_rgba(68, 76, 62, 255));
            DrawRectangle(360, HUD_H + 322, (int)(260.0f * phf), 16, cret_rgba(62, 198, 92, 255));
        } else {
            const int CELL = 28;
            int ox = 60, oy = HUD_H + 24;
            for (int y = 0; y < 16; y++) {
                for (int x = 0; x < 16; x++) {
                    int idx = y * 16 + x;
                    int vis = (st->u.p.visited_mask[idx >> 3] >> (idx & 7)) & 1;
                    Color bg = vis ? cret_rgba(88, 162, 92, 255) : cret_rgba(52, 96, 56, 255);
                    DrawRectangle(ox + x * CELL, oy + y * CELL, CELL, CELL, bg);
                    DrawRectangleLines(ox + x * CELL, oy + y * CELL, CELL, CELL, cret_rgba(38, 72, 42, 255));
                }
            }
            int px = ox + st->u.p.px * CELL + CELL / 2;
            int py = oy + st->u.p.py * CELL + CELL / 2;
            DrawCircle(px, py, 10.0f, cret_rgba(236, 52, 52, 255));
            char info[128];
            snprintf(info, sizeof(info), "KANTO OVERWORLD\nBadges: %u/4\nLevel: %u\nHP: %d/%d\nCaught: %u",
                     (unsigned)st->u.p.badges, (unsigned)st->u.p.mon_lvl,
                     (int)st->u.p.mon_hp, (int)st->u.p.mon_max_hp, (unsigned)st->u.p.caught_cnt);
            DrawText(info, 540, HUD_H + 44, 18, cret_rgba(232, 245, 232, 255));
        }
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cret_rgba(12, 14, 22, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "RETRO [%s]  Tick:%u/%u  Score:%u  Ret:%.2f%s",
             cret_game_name(st->game_id), (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->score, (float)st->ep_return_milli * 0.001f, st->won ? "  [WIN!]" : "");
    DrawText(hud, 16, 18, 18, st->won ? cret_rgba(95, 250, 145, 255) : cret_rgba(232, 240, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cret_render_state(const CRetroState* st) { (void)st; }
#endif

#endif /* PUF_RETRO_RENDER_H */
