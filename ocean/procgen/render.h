#ifndef PUF_PROCGEN_RENDER_H
#define PUF_PROCGEN_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cpg_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cpg_render_state(const CProcgenState* st) {
    const int CELL = 48;
    const int HUD_H = 58;
    const int WIN_W = CPG_W * CELL + 24;
    const int WIN_H = CPG_H * CELL + HUD_H + 16;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Procgen 16-Game Procedural Suite (C/CUDA)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cpg_rgba(16, 18, 28, 255));
    int ox = 12, oy = HUD_H;

    /* 13x13 Procedural Tile Map */
    for (int y = 0; y < CPG_H; y++) {
        for (int x = 0; x < CPG_W; x++) {
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            uint8_t t = st->grid[y * CPG_W + x];
            Color bg = cpg_rgba(24, 28, 42, 255);
            if (t == CPG_T_WALL) bg = cpg_rgba(88, 96, 122, 255);
            else if (t == CPG_T_HAZARD) bg = cpg_rgba(218, 56, 46, 255);
            else if (t == CPG_T_DIRT) bg = cpg_rgba(128, 86, 52, 255);
            else if (t == CPG_T_DOOR_R) bg = cpg_rgba(186, 44, 52, 255);
            else if (t == CPG_T_DOOR_G) bg = cpg_rgba(44, 158, 76, 255);
            DrawRectangle(px, py, CELL, CELL, bg);

            if (t == CPG_T_WALL) {
                DrawRectangleLines(px + 2, py + 2, CELL - 4, CELL - 4, cpg_rgba(130, 140, 170, 255));
            } else if (t == CPG_T_PLAT) {
                DrawRectangle(px + 2, py + 4, CELL - 4, 10, cpg_rgba(136, 186, 112, 255));
            } else if (t == CPG_T_GOAL) {
                DrawPoly((Vector2){(float)(px + CELL / 2), (float)(py + CELL / 2)}, 5, 16.0f, 0.0f, cpg_rgba(255, 218, 52, 255));
            } else if (t == CPG_T_KEY_R) {
                DrawCircle(px + CELL / 2, py + CELL / 2, 10.0f, cpg_rgba(255, 72, 82, 255));
                DrawText("K", px + CELL / 2 - 4, py + CELL / 2 - 6, 12, cpg_rgba(255, 255, 255, 255));
            } else if (t == CPG_T_KEY_G) {
                DrawCircle(px + CELL / 2, py + CELL / 2, 10.0f, cpg_rgba(72, 232, 108, 255));
                DrawText("K", px + CELL / 2 - 4, py + CELL / 2 - 6, 12, cpg_rgba(20, 24, 20, 255));
            } else {
                DrawRectangleLines(px, py, CELL, CELL, cpg_rgba(32, 38, 54, 255));
            }
        }
    }

    /* Fixed-point Entities */
    float fp_scale = (float)CELL / (float)CPG_FP;
    for (int i = 0; i < CPG_MAX_ENTS; i++) {
        const CPGEnt* e = &st->ents[i];
        if (!e->alive || e->type == CPG_E_NONE) continue;
        int ex = ox + (int)((float)e->x * fp_scale);
        int ey = oy + (int)((float)e->y * fp_scale);
        if (e->type == CPG_E_BOSS) {
            DrawCircle(ex, ey, 24.0f, cpg_rgba(218, 52, 148, 255));
            DrawCircleLines(ex, ey, 24.0f, cpg_rgba(255, 195, 235, 255));
            char hb[16];
            snprintf(hb, sizeof(hb), "B:%u", (unsigned)e->hp);
            DrawText(hb, ex - 14, ey - 7, 13, cpg_rgba(255, 255, 255, 255));
        } else if (e->type == CPG_E_ENEMY) {
            DrawCircle(ex, ey, 14.0f, cpg_rgba(242, 82, 74, 255));
            DrawCircleLines(ex, ey, 14.0f, cpg_rgba(255, 190, 180, 255));
        } else if (e->type == CPG_E_GOOD) {
            DrawPoly((Vector2){(float)ex, (float)ey}, 4, 11.0f, 0.0f, cpg_rgba(78, 236, 152, 255));
        } else if (e->type == CPG_E_BAD) {
            DrawRectangle(ex - 11, ey - 11, 22, 22, cpg_rgba(198, 108, 48, 255));
        } else if (e->type == CPG_E_BULLET_P) {
            DrawCircle(ex, ey, 5.0f, cpg_rgba(92, 240, 255, 255));
        } else if (e->type == CPG_E_BULLET_E) {
            DrawCircle(ex, ey, 5.0f, cpg_rgba(255, 128, 64, 255));
        }
    }

    /* Player */
    int plx = ox + (int)((float)st->px * fp_scale);
    int ply = oy + (int)((float)st->py * fp_scale);
    float prad = 13.0f + (float)(st->player_size > 10 ? 10 : st->player_size) * 0.6f;
    DrawCircle(plx, ply, prad, st->invuln ? cpg_rgba(255, 255, 255, 220) : cpg_rgba(68, 186, 255, 255));
    DrawCircleLines(plx, ply, prad, cpg_rgba(230, 248, 255, 255));
    DrawCircle(plx + st->face_x * 10, ply + st->face_y * 10, 4.0f, cpg_rgba(255, 240, 105, 255));

    /* HUD */
    DrawRectangle(0, 0, WIN_W, HUD_H, cpg_rgba(10, 12, 20, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "PROCGEN [%s]  Tick:%u/%u  HP:%u  Score:%u  Keys:%u  Ret:%.2f%s",
             cpg_game_name(st->game_id), (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->player_hp, (unsigned)st->score_pts, (unsigned)st->keys_mask,
             (float)st->ep_return_milli * 0.001f, st->won ? "  [CLEAR!]" : "");
    DrawText(hud, 14, 18, 16, st->won ? cpg_rgba(95, 250, 145, 255) : cpg_rgba(225, 236, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cpg_render_state(const CProcgenState* st) { (void)st; }
#endif

#endif /* PUF_PROCGEN_RENDER_H */
