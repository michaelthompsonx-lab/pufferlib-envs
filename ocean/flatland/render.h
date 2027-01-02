#ifndef PUF_FLATLAND_RENDER_H
#define PUF_FLATLAND_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cf_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color cf_train_color(int idx) {
    static const unsigned char pal[12][3] = {
        {245, 82, 82}, {68, 172, 255}, {92, 224, 118}, {250, 206, 62},
        {205, 112, 250}, {255, 142, 64}, {64, 226, 214}, {250, 112, 182},
        {172, 232, 88}, {132, 148, 255}, {255, 188, 132}, {152, 222, 255}
    };
    int k = idx % 12;
    return cf_rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}

static inline void cf_render_state(const CFlatlandState* st) {
    const int CELL = 42;
    const int HUD_H = 56;
    const int WIN_W = CF_W * CELL + 24;
    const int WIN_H = CF_H * CELL + HUD_H + 16;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Flatland Railway Scheduling (C/CUDA)");
        SetTargetFPS(24);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cf_rgba(22, 30, 26, 255));

    int ox = 12, oy = HUD_H;
    /* Draw grass background + 16-bit Flatland rail transitions */
    for (int y = 0; y < CF_H; y++) {
        for (int x = 0; x < CF_W; x++) {
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            uint16_t mask = st->grid[y * CF_W + x];
            Color bg = mask ? cf_rgba(36, 48, 40, 255) : cf_rgba(26, 36, 30, 255);
            DrawRectangle(px, py, CELL, CELL, bg);
            DrawRectangleLines(px, py, CELL, CELL, cf_rgba(40, 54, 46, 255));

            if (!mask) continue;
            float cx = (float)(px + CELL / 2);
            float cy = (float)(py + CELL / 2);
            Vector2 edge[4] = {
                {cx, (float)py},
                {(float)(px + CELL), cy},
                {cx, (float)(py + CELL)},
                {(float)px, cy}
            };
            int used_edges = 0;
            for (int in_d = 0; in_d < 4; in_d++) {
                for (int out_d = 0; out_d < 4; out_d++) {
                    if (cf_has_trans(mask, in_d, out_d)) {
                        int e_in = cf_opp(in_d);
                        int e_out = out_d;
                        used_edges |= (1 << e_in) | (1 << e_out);
                        DrawLineEx(edge[e_in], (Vector2){cx, cy}, 4.0f, cf_rgba(165, 172, 180, 255));
                        DrawLineEx((Vector2){cx, cy}, edge[e_out], 4.0f, cf_rgba(165, 172, 180, 255));
                    }
                }
            }
            if (used_edges) DrawCircle((int)cx, (int)cy, 3.0f, cf_rgba(195, 202, 212, 255));
        }
    }

    /* Target stations */
    for (int i = 0; i < st->n_trains; i++) {
        const CFTrain* tr = &st->trains[i];
        Color col = cf_train_color(i);
        int sx = ox + tr->tx * CELL + 5;
        int sy = oy + tr->ty * CELL + 5;
        DrawRectangleLinesEx((Rectangle){(float)sx, (float)sy, (float)(CELL - 10), (float)(CELL - 10)}, 3.0f, col);
        char num[8];
        snprintf(num, sizeof(num), "S%d", i);
        DrawText(num, sx + 4, sy + 2, 10, col);
    }

    /* Trains */
    for (int i = 0; i < st->n_trains; i++) {
        const CFTrain* tr = &st->trains[i];
        if (tr->arrived) continue;
        Color col = cf_train_color(i);
        int cx = ox + tr->x * CELL + CELL / 2;
        int cy = oy + tr->y * CELL + CELL / 2;
        if (i == (int)st->cur_train) {
            DrawCircleLines(cx, cy, 18.0f, cf_rgba(255, 245, 110, 255));
        }
        DrawCircle(cx, cy, 13.0f, col);
        DrawCircleLines(cx, cy, 13.0f, tr->malfunction ? cf_rgba(255, 45, 45, 255) : cf_rgba(255, 255, 255, 220));
        int hx = cx + cf_dx(tr->dir) * 10;
        int hy = cy + cf_dy(tr->dir) * 10;
        DrawLineEx((Vector2){(float)cx, (float)cy}, (Vector2){(float)hx, (float)hy}, 3.0f, cf_rgba(18, 22, 26, 255));
        char idb[8];
        snprintf(idb, sizeof(idb), "%d", i);
        DrawText(idb, cx - 4, cy - 6, 12, cf_rgba(14, 16, 20, 255));
        if (tr->malfunction > 0) {
            DrawText("!", cx + 8, cy - 16, 14, cf_rgba(255, 80, 60, 255));
        }
    }

    /* HUD */
    DrawRectangle(0, 0, WIN_W, HUD_H, cf_rgba(14, 20, 18, 255));
    char hud[192];
    snprintf(hud, sizeof(hud), "FLATLAND [%s]  Tick:%d/%d  Arrived:%u/%u  Ret:%.2f%s",
             cf_scen_name(st->scen_id), (int)st->tick, CF_MAX_TICKS,
             (unsigned)st->n_arrived, (unsigned)st->n_trains,
             st->ep_return, st->all_arrived ? "  [ALL ARRIVED!]" : "");
    DrawText(hud, 14, 18, 17, st->all_arrived ? cf_rgba(105, 255, 145, 255) : cf_rgba(230, 240, 236, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cf_render_state(const CFlatlandState* st) { (void)st; }
#endif

#endif /* PUF_FLATLAND_RENDER_H */
