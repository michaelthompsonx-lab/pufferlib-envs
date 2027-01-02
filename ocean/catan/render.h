#ifndef PUF_CATAN_RENDER_H
#define PUF_CATAN_RENDER_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color ccat_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color ccat_res_col(uint8_t r) {
    switch (r) {
        case 0: return ccat_rgba(44, 128, 62, 255);   /* Wood */
        case 1: return ccat_rgba(186, 82, 54, 255);   /* Brick */
        case 2: return ccat_rgba(128, 206, 84, 255);  /* Sheep */
        case 3: return ccat_rgba(238, 198, 64, 255);  /* Wheat */
        case 4: return ccat_rgba(116, 124, 142, 255); /* Ore */
        default: return ccat_rgba(218, 196, 142, 255);/* Desert */
    }
}

static inline Color ccat_player_col(uint8_t own) {
    switch (own) {
        case 1: return ccat_rgba(68, 168, 255, 255);
        case 2: return ccat_rgba(242, 76, 76, 255);
        case 3: return ccat_rgba(248, 206, 54, 255);
        case 4: return ccat_rgba(196, 98, 245, 255);
        default: return ccat_rgba(88, 102, 118, 180);
    }
}

static inline void ccat_render_state(const CCatState* st) {
    const int WIN_W = 920;
    const int WIN_H = 620;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Settlers of Catan Island Strategy (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const int ROW_LEN[5] = {3, 4, 5, 4, 3};
    const float R = 48.0f;
    const float DX = R * 1.73205f;
    const float DY = R * 1.5f;
    const float CX = 310.0f;
    const float CY = (float)HUD_H + 280.0f;

    BeginDrawing();
    ClearBackground(ccat_rgba(24, 72, 118, 255));

    /* 19-Hex Island */
    int h = 0;
    for (int row = 0; row < 5; row++) {
        int cnt = ROW_LEN[row];
        float ry = CY + (float)(row - 2) * DY;
        float x0 = CX - 0.5f * (float)(cnt - 1) * DX;
        for (int c = 0; c < cnt && h < CCAT_HEXES; c++, h++) {
            float hx = x0 + (float)c * DX;
            DrawPoly((Vector2){hx, ry}, 6, R - 2.0f, 30.0f, ccat_res_col(st->hex_res[h]));
            DrawPolyLines((Vector2){hx, ry}, 6, R - 2.0f, 30.0f, ccat_rgba(240, 224, 182, 255));
            if (st->hex_num[h] > 0) {
                DrawCircle((int)hx, (int)ry, 15.0f, ccat_rgba(246, 238, 214, 240));
                char nb[8];
                snprintf(nb, sizeof(nb), "%u", (unsigned)st->hex_num[h]);
                Color nc = (st->hex_num[h] == 6 || st->hex_num[h] == 8) ? ccat_rgba(214, 38, 42, 255) : ccat_rgba(26, 28, 34, 255);
                int tw = MeasureText(nb, 16);
                DrawText(nb, (int)hx - tw / 2, (int)ry - 8, 16, nc);
            }
            if (h == (int)st->robber_hex) {
                DrawCircle((int)hx + 22, (int)ry - 18, 10.0f, ccat_rgba(22, 22, 28, 255));
                DrawText("R", (int)hx + 18, (int)ry - 24, 13, ccat_rgba(255, 86, 86, 255));
            }
        }
    }

    /* 24 Buildable Nodes arranged in two concentric rings around the island */
    for (int v = 0; v < CCAT_NODES; v++) {
        float ang = (float)v * (6.2831853f / 12.0f);
        float rad = (v < 12) ? 108.0f : 204.0f;
        int nx = (int)(CX + cosf(ang) * rad);
        int ny = (int)(CY + sinf(ang) * rad);
        uint8_t own = st->node_owner[v];
        uint8_t lvl = st->node_level[v];
        if (own == 0) {
            DrawCircle(nx, ny, 5.0f, ccat_rgba(220, 232, 242, 120));
        } else if (lvl >= 2) {
            DrawRectangle(nx - 10, ny - 10, 20, 20, ccat_player_col(own));
            DrawRectangleLines(nx - 10, ny - 10, 20, 20, ccat_rgba(255, 255, 255, 255));
            DrawText("C", nx - 4, ny - 6, 12, ccat_rgba(14, 18, 22, 255));
        } else {
            DrawCircle(nx, ny, 9.0f, ccat_player_col(own));
            DrawCircleLines(nx, ny, 9.0f, ccat_rgba(255, 255, 255, 240));
        }
    }

    /* Right Scoreboard */
    int sx = 620;
    DrawRectangle(sx, HUD_H + 14, 284, WIN_H - HUD_H - 28, ccat_rgba(16, 26, 40, 235));
    DrawRectangleLines(sx, HUD_H + 14, 284, WIN_H - HUD_H - 28, ccat_rgba(110, 152, 198, 255));
    DrawText("ISLAND SCOREBOARD", sx + 16, HUD_H + 26, 17, ccat_rgba(255, 222, 112, 255));
    int np = st->num_players > 4 ? 4 : st->num_players;
    for (int p = 0; p < np; p++) {
        int py = HUD_H + 62 + p * 116;
        Color pc = ccat_player_col((uint8_t)(p + 1));
        DrawRectangleLines(sx + 12, py, 260, 102, pc);
        char l1[64], l2[96], l3[64];
        snprintf(l1, sizeof(l1), "P%d %s   VP: %u / 10", p + 1, p == 0 ? "(AGENT)" : "(AI)", (unsigned)st->vp[p]);
        snprintf(l2, sizeof(l2), "W:%u B:%u S:%u Wh:%u O:%u",
                 (unsigned)st->res[p][0], (unsigned)st->res[p][1], (unsigned)st->res[p][2],
                 (unsigned)st->res[p][3], (unsigned)st->res[p][4]);
        snprintf(l3, sizeof(l3), "Roads:%u  Knights:%u  DevVP:%u",
                 (unsigned)st->roads[p], (unsigned)st->knights[p], (unsigned)st->dev_vp[p]);
        DrawText(l1, sx + 22, py + 10, 16, pc);
        DrawText(l2, sx + 22, py + 38, 14, ccat_rgba(232, 238, 246, 255));
        DrawText(l3, sx + 22, py + 66, 13, ccat_rgba(182, 202, 224, 255));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, ccat_rgba(12, 20, 32, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "CATAN [Scen %u]  Turn:%u  Last Roll:%u  VP:%u  Ret:%.2f%s",
             (unsigned)st->active_scen, (unsigned)st->turn, (unsigned)st->last_roll,
             (unsigned)st->vp[0], (float)st->ep_return_milli * 0.001f, st->won ? "  [10 VP WIN!]" : "");
    DrawText(hud, 16, 18, 18, st->won ? ccat_rgba(95, 250, 145, 255) : ccat_rgba(236, 244, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void ccat_render_state(const CCatState* st) { (void)st; }
#endif

#endif /* PUF_CATAN_RENDER_H */
