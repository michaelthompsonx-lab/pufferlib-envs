#ifndef PUF_ARC_RENDER_H
#define PUF_ARC_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color carc_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color carc_color(uint8_t idx) {
    static const unsigned char pal[6][3] = {
        {18, 20, 26},    /* 0: black */
        {42, 134, 248},  /* 1: blue */
        {242, 68, 72},   /* 2: red */
        {56, 208, 92},   /* 3: green */
        {250, 214, 48},  /* 4: yellow */
        {184, 88, 245}   /* 5: purple */
    };
    int k = (idx < 6) ? (int)idx : 0;
    return carc_rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}

static inline void carc_draw_grid(const uint8_t* g, int ox, int oy, int cell, const char* title, int show_cursor, int cx, int cy) {
    DrawText(title, ox, oy - 24, 16, carc_rgba(220, 230, 245, 255));
    for (int y = 0; y < CARC_G; y++) {
        for (int x = 0; x < CARC_G; x++) {
            int px = ox + x * cell;
            int py = oy + y * cell;
            DrawRectangle(px, py, cell, cell, carc_color(g[y * CARC_G + x]));
            DrawRectangleLines(px, py, cell, cell, carc_rgba(52, 58, 72, 255));
        }
    }
    if (show_cursor) {
        int px = ox + cx * cell;
        int py = oy + cy * cell;
        DrawRectangleLinesEx((Rectangle){(float)(px + 2), (float)(py + 2), (float)(cell - 4), (float)(cell - 4)}, 3.0f, carc_rgba(255, 255, 255, 255));
    }
}

static inline void carc_render_state(const CArcState* st) {
    const int CELL = 32;
    const int GRID_PX = CARC_G * CELL;
    const int GAP = 56;
    const int HUD_H = 58;
    const int WIN_W = GRID_PX * 2 + GAP + 64;
    const int WIN_H = HUD_H + GRID_PX * 2 + 96;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - ARC-AGI Abstract Grid Reasoning (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(carc_rgba(16, 18, 24, 255));

    int lx = 32;
    int rx = lx + GRID_PX + GAP;
    int ty = HUD_H + 34;
    int by = ty + GRID_PX + 46;

    carc_draw_grid(st->demo_in,  lx, ty, CELL, "DEMO INPUT",  0, 0, 0);
    carc_draw_grid(st->demo_out, rx, ty, CELL, "DEMO OUTPUT", 0, 0, 0);
    DrawText("=>", lx + GRID_PX + 14, ty + GRID_PX / 2 - 12, 24, carc_rgba(170, 185, 210, 255));

    carc_draw_grid(st->canvas, lx, by, CELL, "AGENT CANVAS", 1, st->cx, st->cy);
    carc_draw_grid(st->target, rx, by, CELL, "TARGET SOLUTION", 0, 0, 0);
    DrawText("?=", lx + GRID_PX + 14, by + GRID_PX / 2 - 12, 24, carc_rgba(170, 185, 210, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, carc_rgba(11, 13, 18, 255));
    char hud[192];
    snprintf(hud, sizeof(hud), "ARC-AGI [%s]  Step:%u/%u  Match:%u/64  Ret:%.2f%s",
             carc_task_name(st->task_id), (unsigned)st->step_count, (unsigned)st->max_steps,
             (unsigned)st->prev_matched, (float)st->ep_return_milli * 0.001f,
             st->solved ? "  [SOLVED!]" : "");
    DrawText(hud, 16, 18, 17, st->solved ? carc_rgba(92, 255, 136, 255) : carc_rgba(232, 238, 248, 255));
    /* Brush swatch */
    DrawRectangle(WIN_W - 44, 14, 28, 28, carc_color(st->brush));
    DrawRectangleLines(WIN_W - 44, 14, 28, 28, carc_rgba(240, 240, 240, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void carc_render_state(const CArcState* st) { (void)st; }
#endif

#endif /* PUF_ARC_RENDER_H */
