#ifndef PUF_MAHJONG_RENDER_H
#define PUF_MAHJONG_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cmj_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cmj_draw_tile(int x, int y, int w, int h, int tile, int highlight) {
    DrawRectangleRounded((Rectangle){(float)x, (float)y, (float)w, (float)h}, 0.14f, 4, cmj_rgba(248, 244, 232, 255));
    DrawRectangleRoundedLines((Rectangle){(float)x, (float)y, (float)w, (float)h}, 0.14f, 4,
                              highlight ? cmj_rgba(255, 212, 48, 255) : cmj_rgba(44, 52, 46, 255));
    char t1[8] = "?";
    Color tc = cmj_rgba(28, 32, 36, 255);
    if (tile < 9) {
        snprintf(t1, sizeof(t1), "%dm", tile + 1);
        tc = cmj_rgba(208, 42, 46, 255);
    } else if (tile < 18) {
        snprintf(t1, sizeof(t1), "%dp", tile - 8);
        tc = cmj_rgba(42, 108, 218, 255);
    } else if (tile < 27) {
        snprintf(t1, sizeof(t1), "%ds", tile - 17);
        tc = cmj_rgba(38, 152, 72, 255);
    } else if (tile < 31) {
        static const char* W[4] = {"E", "S", "W", "N"};
        snprintf(t1, sizeof(t1), "%s", W[tile - 27]);
    } else if (tile < 34) {
        static const char* D[3] = {"Wh", "Gr", "Rd"};
        snprintf(t1, sizeof(t1), "%s", D[tile - 31]);
        tc = (tile == 32) ? cmj_rgba(38, 156, 72, 255) : ((tile == 33) ? cmj_rgba(212, 42, 46, 255) : cmj_rgba(88, 96, 114, 255));
    }
    int fs = (w >= 44) ? 18 : 13;
    int tw = MeasureText(t1, fs);
    DrawText(t1, x + (w - tw) / 2, y + (h - fs) / 2, fs, tc);
}

static inline void cmj_render_state(const CMjState* st) {
    const int WIN_W = 920;
    const int WIN_H = 580;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Riichi Mahjong 4-Player Table (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cmj_rgba(18, 76, 52, 255));
    DrawRectangleLinesEx((Rectangle){16.0f, (float)(HUD_H + 10), (float)(WIN_W - 32), (float)(WIN_H - HUD_H - 22)}, 4.0f, cmj_rgba(128, 96, 48, 255));

    /* 4 Seat Scoreboxes */
    static const char* SEAT[4] = {"SOUTH (P0)", "WEST (P1)", "NORTH (P2)", "EAST (P3)"};
    int sx[4] = {360, 700, 360, 36};
    int sy[4] = {HUD_H + 340, HUD_H + 170, HUD_H + 28, HUD_H + 170};
    for (int p = 0; p < 4; p++) {
        int riichi = (st->riichi_mask >> p) & 1;
        DrawRectangleRounded((Rectangle){(float)sx[p], (float)sy[p], 190.0f, 66.0f}, 0.14f, 4, cmj_rgba(14, 46, 34, 235));
        DrawRectangleRoundedLines((Rectangle){(float)sx[p], (float)sy[p], 190.0f, 66.0f}, 0.14f, 4,
                                  riichi ? cmj_rgba(255, 212, 54, 255) : cmj_rgba(88, 152, 118, 255));
        char sb[64];
        snprintf(sb, sizeof(sb), "%s%s", SEAT[p], riichi ? " [R]" : "");
        DrawText(sb, sx[p] + 12, sy[p] + 10, 14, cmj_rgba(232, 245, 236, 255));
        char sc[48];
        snprintf(sc, sizeof(sc), "%d pts  M:%u", (int)st->scores[p], (unsigned)st->melds[p]);
        DrawText(sc, sx[p] + 12, sy[p] + 34, 15, cmj_rgba(255, 226, 118, 255));
    }

    /* Center Table Info: Dora + Wall + Last Discard */
    DrawRectangleRounded((Rectangle){272.0f, (float)(HUD_H + 120), 380.0f, 188.0f}, 0.12f, 4, cmj_rgba(12, 54, 38, 240));
    DrawText("DORA", 292, HUD_H + 134, 14, cmj_rgba(255, 218, 92, 255));
    cmj_draw_tile(292, HUD_H + 156, 44, 62, st->dora_tile % CMJ_NUM_TILES, 1);
    DrawText("LAST", 364, HUD_H + 134, 14, cmj_rgba(220, 235, 228, 255));
    if (st->last_discard < CMJ_NUM_TILES) {
        cmj_draw_tile(364, HUD_H + 156, 44, 62, st->last_discard, 0);
    }
    char mid[128];
    int wrem = (st->wall_end > st->wall_pos) ? ((int)st->wall_end - (int)st->wall_pos) : 0;
    snprintf(mid, sizeof(mid), "Wall Left: %d\nShanten: %u\nHan: %u%s",
             wrem, (unsigned)st->best_shanten, (unsigned)st->hand_han,
             st->furiten ? "\n[FURITEN]" : "");
    DrawText(mid, 440, HUD_H + 146, 18, cmj_rgba(235, 245, 238, 255));

    /* P0 Hand Tiles */
    int tx = 44;
    int ty = HUD_H + 422;
    for (int t = 0; t < CMJ_NUM_TILES; t++) {
        for (int c = 0; c < st->hand[0][t]; c++) {
            cmj_draw_tile(tx, ty, 52, 74, t, (t == (int)st->drawn_tile));
            tx += 56;
            if (tx > WIN_W - 80) break;
        }
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cmj_rgba(10, 34, 24, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "RIICHI MAHJONG [Scen %u]  Step:%u/%u  P0:%d  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->steps, (unsigned)st->max_steps,
             (int)st->scores[0], st->ep_return, st->won ? "  [AGARI!]" : "");
    DrawText(hud, 16, 18, 18, st->won ? cmj_rgba(95, 250, 145, 255) : cmj_rgba(235, 245, 238, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cmj_render_state(const CMjState* st) { (void)st; }
#endif

#endif /* PUF_MAHJONG_RENDER_H */
