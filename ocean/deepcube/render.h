#ifndef PUF_DEEPCUBE_RENDER_H
#define PUF_DEEPCUBE_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cd_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color cd_cube_col(uint8_t s) {
    static const unsigned char pal[6][3] = {
        {246, 246, 246}, /* 0: White (U) */
        {228, 52, 46},   /* 1: Red   (R) */
        {42, 186, 82},   /* 2: Green (F) */
        {248, 214, 42},  /* 3: Yellow(D) */
        {246, 128, 36},  /* 4: Orange(L) */
        {48, 112, 236}   /* 5: Blue  (B) */
    };
    int k = (s < 6) ? (int)s : 0;
    return cd_rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}

static inline void cd_draw_face(const uint8_t* st9, int ox, int oy, int cell, const char* lbl) {
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) {
            int px = ox + c * cell;
            int py = oy + r * cell;
            Rectangle rec = {(float)(px + 2), (float)(py + 2), (float)(cell - 4), (float)(cell - 4)};
            DrawRectangleRounded(rec, 0.16f, 4, cd_cube_col(st9[r * 3 + c]));
            DrawRectangleRoundedLines(rec, 0.16f, 4, cd_rgba(18, 20, 26, 255));
        }
    }
    DrawText(lbl, ox + cell + 14, oy + cell + 12, 16, cd_rgba(18, 20, 26, 190));
}

static inline void cd_render_state(const CDeepCubeState* st) {
    const int WIN_W = 720;
    const int WIN_H = 560;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - DeepCubeA Combinatorial Puzzles (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cd_rgba(16, 18, 26, 255));

    if (st->task_id == CD_TASK_PUZZLE15) {
        const int CELL = 104;
        int ox = (WIN_W - 4 * CELL) / 2;
        int oy = HUD_H + 34;
        for (int i = 0; i < 16; i++) {
            int r = i / 4, c = i % 4;
            int px = ox + c * CELL, py = oy + r * CELL;
            uint8_t val = st->stickers[i];
            if (val == 0) {
                DrawRectangle(px + 4, py + 4, CELL - 8, CELL - 8, cd_rgba(24, 28, 38, 255));
                continue;
            }
            int home = (val == (uint8_t)(i + 1));
            Rectangle rec = {(float)(px + 4), (float)(py + 4), (float)(CELL - 8), (float)(CELL - 8)};
            DrawRectangleRounded(rec, 0.14f, 4, home ? cd_rgba(58, 168, 108, 255) : cd_rgba(68, 112, 182, 255));
            DrawRectangleRoundedLines(rec, 0.14f, 4, cd_rgba(220, 232, 248, 220));
            char tb[8];
            snprintf(tb, sizeof(tb), "%u", (unsigned)val);
            int tw = MeasureText(tb, 34);
            DrawText(tb, px + (CELL - tw) / 2, py + (CELL - 34) / 2, 34, cd_rgba(248, 250, 255, 255));
        }
    } else if (st->task_id == CD_TASK_LIGHTSOUT) {
        const int CELL = 104;
        int ox = (WIN_W - 4 * CELL) / 2;
        int oy = HUD_H + 34;
        for (int i = 0; i < 16; i++) {
            int r = i / 4, c = i % 4;
            int px = ox + c * CELL, py = oy + r * CELL;
            int lit = (st->lights >> i) & 1u;
            Rectangle rec = {(float)(px + 6), (float)(py + 6), (float)(CELL - 12), (float)(CELL - 12)};
            DrawRectangleRounded(rec, 0.18f, 4, lit ? cd_rgba(255, 214, 52, 255) : cd_rgba(32, 38, 54, 255));
            DrawRectangleRoundedLines(rec, 0.18f, 4, lit ? cd_rgba(255, 248, 190, 255) : cd_rgba(74, 86, 112, 255));
        }
    } else {
        /* 3x3x3 Rubik's Cube Net: U(0..8), R(9..17), F(18..26), D(27..35), L(36..44), B(45..53) */
        const int CELL = 48;
        const int F = CELL * 3;
        int ox = (WIN_W - 4 * F) / 2;
        int oy = HUD_H + 28;
        cd_draw_face(&st->stickers[0],  ox + F,     oy,         CELL, "U");
        cd_draw_face(&st->stickers[36], ox,         oy + F,     CELL, "L");
        cd_draw_face(&st->stickers[18], ox + F,     oy + F,     CELL, "F");
        cd_draw_face(&st->stickers[9],  ox + F * 2, oy + F,     CELL, "R");
        cd_draw_face(&st->stickers[45], ox + F * 3, oy + F,     CELL, "B");
        cd_draw_face(&st->stickers[27], ox + F,     oy + F * 2, CELL, "D");
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cd_rgba(10, 12, 20, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "DEEPCUBEA [%s]  Step:%u/%u  Scramble:%u  Ret:%.2f%s",
             cd_task_name(st->task_id), (unsigned)st->step_count, (unsigned)st->max_steps,
             (unsigned)st->scramble_depth, st->ep_return, st->solved ? "  [SOLVED!]" : "");
    DrawText(hud, 16, 18, 17, st->solved ? cd_rgba(95, 250, 145, 255) : cd_rgba(232, 240, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cd_render_state(const CDeepCubeState* st) { (void)st; }
#endif

#endif /* PUF_DEEPCUBE_RENDER_H */
