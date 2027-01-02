#ifndef PUF_CHIP_RENDER_H
#define PUF_CHIP_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cchip_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cchip_ep_pos(const CChipState* st, uint8_t ep, int ox, int oy, int cell, int* px, int* py, int* ok) {
    if (ep < st->num_macros && st->mac_x[ep] < CCHIP_W && st->mac_y[ep] < CCHIP_H) {
        *px = ox + st->mac_x[ep] * cell + (st->mac_w[ep] * cell) / 2;
        *py = oy + st->mac_y[ep] * cell + (st->mac_h[ep] * cell) / 2;
        *ok = 1;
        return;
    }
    int grid = CCHIP_W * cell;
    if (ep == 16) { *px = ox + grid / 2; *py = oy; *ok = 1; return; }
    if (ep == 17) { *px = ox + grid;     *py = oy + grid / 2; *ok = 1; return; }
    if (ep == 18) { *px = ox + grid / 2; *py = oy + grid; *ok = 1; return; }
    if (ep == 19) { *px = ox;            *py = oy + grid / 2; *ok = 1; return; }
    *ok = 0;
}

static inline void cchip_render_state(const CChipState* st) {
    const int CELL = 88;
    const int GRID = CCHIP_W * CELL;
    const int HUD_H = 58;
    const int WIN_W = GRID + 64;
    const int WIN_H = GRID + HUD_H + 44;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - AlphaChip VLSI Macro Floorplanning (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cchip_rgba(14, 18, 24, 255));
    int ox = 32, oy = HUD_H + 20;

    /* RUDY Congestion Heatmap Background */
    for (int y = 0; y < CCHIP_H; y++) {
        for (int x = 0; x < CCHIP_W; x++) {
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            int cg = (int)st->cong[y * CCHIP_W + x];
            int r = 24 + (cg * 18 > 190 ? 190 : cg * 18);
            int g = 32 + (cg * 5 > 70 ? 70 : cg * 5);
            int b = 44;
            DrawRectangle(px, py, CELL, CELL, cchip_rgba(r, g, b, 255));
            DrawRectangleLines(px, py, CELL, CELL, cchip_rgba(52, 66, 86, 255));
        }
    }
    DrawRectangleLinesEx((Rectangle){(float)(ox - 3), (float)(oy - 3), (float)(GRID + 6), (float)(GRID + 6)}, 3.0f, cchip_rgba(130, 178, 224, 255));

    /* Boundary HBM I/O Ports */
    DrawText("IO-N", ox + GRID / 2 - 16, oy - 18, 13, cchip_rgba(255, 214, 86, 255));
    DrawText("IO-S", ox + GRID / 2 - 16, oy + GRID + 5, 13, cchip_rgba(255, 214, 86, 255));
    DrawText("W", ox - 16, oy + GRID / 2 - 6, 13, cchip_rgba(255, 214, 86, 255));
    DrawText("E", ox + GRID + 8, oy + GRID / 2 - 6, 13, cchip_rgba(255, 214, 86, 255));

    /* Placed Macros */
    for (int m = 0; m < st->num_macros && m < CCHIP_MAX_MACROS; m++) {
        if (st->mac_x[m] >= CCHIP_W || st->mac_y[m] >= CCHIP_H) continue;
        int px = ox + st->mac_x[m] * CELL + 5;
        int py = oy + st->mac_y[m] * CELL + 5;
        int pw = st->mac_w[m] * CELL - 10;
        int ph = st->mac_h[m] * CELL - 10;
        Color mc = (st->mac_w[m] > 1 || st->mac_h[m] > 1) ? cchip_rgba(54, 136, 214, 235) : cchip_rgba(72, 186, 146, 235);
        DrawRectangle(px, py, pw, ph, mc);
        DrawRectangleLinesEx((Rectangle){(float)px, (float)py, (float)pw, (float)ph}, 2.0f, cchip_rgba(225, 245, 255, 255));
        char mb[16];
        snprintf(mb, sizeof(mb), "M%d (%ux%u)", m, (unsigned)st->mac_w[m], (unsigned)st->mac_h[m]);
        DrawText(mb, px + 6, py + 8, 13, cchip_rgba(12, 18, 26, 255));
    }

    /* Fly-line Nets */
    for (int k = 0; k < st->num_nets && k < CCHIP_MAX_NETS; k++) {
        int ax, ay, bx, by, oka, okb;
        cchip_ep_pos(st, st->net_a[k], ox, oy, CELL, &ax, &ay, &oka);
        cchip_ep_pos(st, st->net_b[k], ox, oy, CELL, &bx, &by, &okb);
        if (oka && okb) {
            DrawLineEx((Vector2){(float)ax, (float)ay}, (Vector2){(float)bx, (float)by},
                       1.0f + 0.6f * (float)st->net_w[k], cchip_rgba(255, 224, 96, 165));
        }
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cchip_rgba(10, 14, 20, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "ALPHACHIP [Scen %u]  Placed:%u/%u  HPWL:%u  MaxCong:%u  Ret:%.2f",
             (unsigned)st->active_scen, (unsigned)st->cur_macro, (unsigned)st->num_macros,
             (unsigned)st->total_hpwl, (unsigned)st->max_cong, (float)st->ep_return_milli * 0.001f);
    DrawText(hud, 14, 18, 16, cchip_rgba(225, 242, 255, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cchip_render_state(const CChipState* st) { (void)st; }
#endif

#endif /* PUF_CHIP_RENDER_H */
