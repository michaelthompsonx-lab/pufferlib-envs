#ifndef PUF_OVERCOOKED_RENDER_H
#define PUF_OVERCOOKED_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color co_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void co_draw_item(uint8_t item, int cx, int cy) {
    if (item == CO_I_ONION) {
        DrawCircle(cx, cy, 13.0f, co_rgba(235, 192, 74, 255));
        DrawCircleLines(cx, cy, 13.0f, co_rgba(165, 118, 28, 255));
        DrawLine(cx, cy - 13, cx, cy - 20, co_rgba(102, 198, 86, 255));
    } else if (item == CO_I_DISH) {
        DrawCircle(cx, cy, 14.0f, co_rgba(242, 244, 248, 255));
        DrawCircleLines(cx, cy, 10.0f, co_rgba(182, 192, 210, 255));
    } else if (item == CO_I_SOUP) {
        DrawCircle(cx, cy, 15.0f, co_rgba(242, 244, 248, 255));
        DrawCircle(cx, cy, 11.0f, co_rgba(242, 138, 42, 255));
        DrawCircle(cx - 3, cy - 2, 2.5f, co_rgba(255, 224, 128, 255));
    }
}

static inline void co_render_state(const COvercookedState* st) {
    const int CELL = 88;
    const int HUD_H = 60;
    const int WIN_W = CO_W * CELL + 32;
    const int WIN_H = CO_H * CELL + HUD_H + 24;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Overcooked-AI Cooperative Kitchen (C/CUDA)");
        SetTargetFPS(24);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(co_rgba(32, 26, 24, 255));
    int ox = 16, oy = HUD_H + 8;

    for (int y = 0; y < CO_H; y++) {
        for (int x = 0; x < CO_W; x++) {
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            uint8_t t = st->tiles[y * CO_W + x];
            uint8_t it = st->items[y * CO_W + x];

            if (t == CO_T_WALL) {
                DrawRectangle(px, py, CELL, CELL, co_rgba(24, 20, 20, 255));
            } else if (t == CO_T_EMPTY) {
                Color fl = ((x + y) & 1) ? co_rgba(232, 218, 194, 255) : co_rgba(218, 202, 176, 255);
                DrawRectangle(px, py, CELL, CELL, fl);
            } else {
                Color cb = co_rgba(146, 102, 62, 255);
                if (t == CO_T_ONION) cb = co_rgba(176, 134, 52, 255);
                else if (t == CO_T_DISH) cb = co_rgba(122, 138, 158, 255);
                else if (t == CO_T_POT) cb = co_rgba(74, 78, 86, 255);
                else if (t == CO_T_SERVE) cb = co_rgba(72, 158, 104, 255);
                DrawRectangle(px + 2, py + 2, CELL - 4, CELL - 4, cb);
                DrawRectangleLines(px + 2, py + 2, CELL - 4, CELL - 4, co_rgba(64, 44, 28, 255));

                if (t == CO_T_ONION) {
                    co_draw_item(CO_I_ONION, px + CELL / 2, py + CELL / 2);
                    DrawText("ONION", px + 20, py + CELL - 18, 12, co_rgba(255, 245, 210, 255));
                } else if (t == CO_T_DISH) {
                    co_draw_item(CO_I_DISH, px + CELL / 2, py + CELL / 2);
                    DrawText("DISH", px + 26, py + CELL - 18, 12, co_rgba(245, 248, 255, 255));
                } else if (t == CO_T_SERVE) {
                    DrawText("SERVE", px + 18, py + CELL / 2 - 8, 16, co_rgba(245, 255, 238, 255));
                }
            }

            if (it != CO_I_NONE && t == CO_T_COUNTER) {
                co_draw_item(it, px + CELL / 2, py + CELL / 2);
            }
        }
    }

    /* Pots with onions + cooking progress bar */
    for (int p = 0; p < st->n_pots && p < CO_MAX_POTS; p++) {
        int px = ox + st->pot_x[p] * CELL;
        int py = oy + st->pot_y[p] * CELL;
        DrawCircle(px + CELL / 2, py + CELL / 2, 26.0f, co_rgba(38, 40, 46, 255));
        DrawCircleLines(px + CELL / 2, py + CELL / 2, 26.0f, co_rgba(160, 168, 182, 255));
        if (st->pot_onions[p] > 0) {
            Color soup = (st->pot_timer[p] >= CO_COOK_TIME) ? co_rgba(255, 162, 42, 255) : co_rgba(205, 146, 56, 255);
            DrawCircle(px + CELL / 2, py + CELL / 2, 20.0f, soup);
            char ob[16];
            snprintf(ob, sizeof(ob), "%u/3", (unsigned)st->pot_onions[p]);
            DrawText(ob, px + CELL / 2 - 12, py + CELL / 2 - 8, 14, co_rgba(20, 16, 12, 255));
        }
        if (st->pot_timer[p] > 0) {
            float frac = (float)st->pot_timer[p] / (float)CO_COOK_TIME;
            if (frac > 1.0f) frac = 1.0f;
            DrawRectangle(px + 10, py + CELL - 16, CELL - 20, 8, co_rgba(26, 26, 30, 255));
            DrawRectangle(px + 10, py + CELL - 16, (int)((CELL - 20) * frac), 8,
                          (st->pot_timer[p] >= CO_COOK_TIME) ? co_rgba(88, 245, 118, 255) : co_rgba(255, 198, 56, 255));
        }
    }

    /* Two Chefs */
    Color hat_col[2] = {co_rgba(62, 152, 255, 255), co_rgba(245, 86, 112, 255)};
    for (int c = 0; c < 2; c++) {
        int cx = ox + st->chef_x[c] * CELL + CELL / 2;
        int cy = oy + st->chef_y[c] * CELL + CELL / 2;
        DrawCircle(cx, cy, 24.0f, hat_col[c]);
        DrawCircle(cx, cy, 17.0f, co_rgba(248, 248, 252, 255));
        DrawCircleLines(cx, cy, 24.0f, co_rgba(24, 24, 30, 255));
        int dx = co_dx(st->chef_dir[c]);
        int dy = co_dy(st->chef_dir[c]);
        DrawCircle(cx + dx * 18, cy + dy * 18, 5.0f, hat_col[c]);
        if (st->chef_held[c] != CO_I_NONE) {
            co_draw_item(st->chef_held[c], cx + dx * 24, cy + dy * 24);
        }
        char cl[8];
        snprintf(cl, sizeof(cl), "C%d", c + 1);
        DrawText(cl, cx - 9, cy - 7, 14, hat_col[c]);
    }

    /* HUD */
    DrawRectangle(0, 0, WIN_W, HUD_H, co_rgba(20, 16, 16, 255));
    char hud[192];
    snprintf(hud, sizeof(hud), "OVERCOOKED-AI [%s]  Tick:%u/%d  Soups Served:%u  Ret:%.1f",
             co_layout_name(st->layout_id), (unsigned)st->tick, CO_MAX_TICKS,
             (unsigned)st->soups_delivered, st->ep_return);
    DrawText(hud, 16, 18, 18, co_rgba(255, 232, 185, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void co_render_state(const COvercookedState* st) { (void)st; }
#endif

#endif /* PUF_OVERCOOKED_RENDER_H */
