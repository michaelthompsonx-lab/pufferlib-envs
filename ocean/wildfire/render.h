#ifndef PUF_WILDFIRE_RENDER_H
#define PUF_WILDFIRE_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cwld_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cwld_render_state(const CWldState* st) {
    const int CELL = 44;
    const int GRID = CWLD_W * CELL;
    const int SIDE_W = 240;
    const int HUD_H = 58;
    const int WIN_W = GRID + SIDE_W + 28;
    const int WIN_H = GRID + HUD_H + 20;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Wildfire Suppression Dispatch (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cwld_rgba(16, 18, 22, 255));
    int ox = 14, oy = HUD_H + 6;

    for (int y = 0; y < CWLD_H; y++) {
        for (int x = 0; x < CWLD_W; x++) {
            int idx = y * CWLD_W + x;
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            uint8_t c = st->grid[idx];
            Color bg = cwld_rgba(44, 48, 42, 255);
            if (c == CWLD_GRASS) bg = cwld_rgba(78, 146, 68, 255);
            else if (c == CWLD_FOREST) bg = cwld_rgba(32, 98, 48, 255);
            else if (c == CWLD_BURNING) bg = cwld_rgba(246, 86, 32, 255);
            else if (c == CWLD_ASH) bg = cwld_rgba(42, 38, 38, 255);
            else if (c == CWLD_FIREBREAK) bg = cwld_rgba(148, 118, 78, 255);
            else if (c == CWLD_TOWN) bg = cwld_rgba(72, 146, 228, 255);

            DrawRectangle(px, py, CELL, CELL, bg);
            if (c == CWLD_BURNING) {
                DrawCircle(px + CELL / 2, py + CELL / 2, 12.0f, cwld_rgba(255, 214, 52, 240));
            } else if (c == CWLD_TOWN) {
                DrawRectangle(px + 10, py + 12, CELL - 20, CELL - 22, cwld_rgba(232, 240, 252, 255));
                DrawText("T", px + CELL / 2 - 4, py + 16, 14, cwld_rgba(24, 52, 96, 255));
            }
            if (st->wet[idx] > 0) {
                DrawRectangle(px + 2, py + 2, CELL - 4, CELL - 4, cwld_rgba(68, 188, 255, 95));
            }
            DrawRectangleLines(px, py, CELL, CELL, cwld_rgba(28, 32, 30, 120));
        }
    }

    /* 4x4 Tactical Sector Boundaries */
    for (int i = 0; i <= 4; i++) {
        int p = i * 3 * CELL;
        DrawLineEx((Vector2){(float)(ox + p), (float)oy}, (Vector2){(float)(ox + p), (float)(oy + GRID)}, 2.0f, cwld_rgba(230, 235, 245, 110));
        DrawLineEx((Vector2){(float)ox, (float)(oy + p)}, (Vector2){(float)(ox + GRID), (float)(oy + p)}, 2.0f, cwld_rgba(230, 235, 245, 110));
    }

    /* Right Panel: Wind Compass & Resources */
    int sx = ox + GRID + 14;
    DrawRectangle(sx, oy, SIDE_W - 14, GRID, cwld_rgba(20, 24, 30, 255));
    DrawRectangleLines(sx, oy, SIDE_W - 14, GRID, cwld_rgba(82, 96, 116, 255));
    DrawText("WIND VECTOR", sx + 48, oy + 16, 16, cwld_rgba(148, 222, 255, 255));
    int wcx = sx + 112, wcy = oy + 92;
    DrawCircleLines(wcx, wcy, 44.0f, cwld_rgba(110, 152, 198, 220));
    DrawLineEx((Vector2){(float)wcx, (float)wcy},
               (Vector2){(float)(wcx + st->wind_x * 34), (float)(wcy + st->wind_y * 34)},
               4.0f, cwld_rgba(255, 206, 72, 255));
    DrawCircle(wcx + st->wind_x * 34, wcy + st->wind_y * 34, 6.0f, cwld_rgba(255, 112, 62, 255));

    char stxt[224];
    snprintf(stxt, sizeof(stxt), "Towns Saved:\n  %u / %u\n\nBurning: %u\nBurned:  %u\nExtinguished: %u\n\nWater Drops: %u\nDozer Cuts:  %u\nBreaks Cut:  %u",
             (unsigned)st->town_alive, (unsigned)st->town_init,
             (unsigned)st->burning_cnt, (unsigned)st->burned_cnt, (unsigned)st->extinguished_cnt,
             (unsigned)st->water_drops, (unsigned)st->dozer_budget, (unsigned)st->breaks_cut);
    DrawText(stxt, sx + 18, oy + 160, 16, cwld_rgba(230, 238, 248, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, cwld_rgba(10, 12, 16, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "WILDFIRE [Scen %u]  Tick:%u/%u  Towns:%u/%u  Fire:%u  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->town_alive, (unsigned)st->town_init, (unsigned)st->burning_cnt,
             st->ep_return, st->won ? "  [CONTAINED!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? cwld_rgba(95, 250, 145, 255) : cwld_rgba(255, 224, 186, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cwld_render_state(const CWldState* st) { (void)st; }
#endif

#endif /* PUF_WILDFIRE_RENDER_H */
