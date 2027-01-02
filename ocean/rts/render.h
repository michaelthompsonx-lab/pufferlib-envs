#ifndef PUF_RTS_RENDER_H
#define PUF_RTS_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color crts_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void crts_render_state(const CRtsState* st) {
    const int CELL = 76;
    const int HUD_H = 62;
    const int WIN_W = CRTS_G * CELL + 32;
    const int WIN_H = CRTS_G * CELL + HUD_H + 20;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - MicroRTS / Lux Real-Time Strategy (C/CUDA)");
        SetTargetFPS(24);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* UTAG[7] = {"", "BS", "BK", "W", "L", "H", "R"};

    BeginDrawing();
    ClearBackground(crts_rgba(16, 20, 26, 255));
    int ox = 16, oy = HUD_H + 4;

    for (int y = 0; y < CRTS_G; y++) {
        for (int x = 0; x < CRTS_G; x++) {
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            int idx = y * CRTS_G + x;
            int visible = (!st->fog_enabled) || ((st->vis_mask >> idx) & 1u);
            Color bg = ((x + y) & 1) ? crts_rgba(32, 40, 38, 255) : crts_rgba(28, 36, 34, 255);
            if (!visible) bg = crts_rgba(18, 22, 26, 255);
            DrawRectangle(px, py, CELL, CELL, bg);
            DrawRectangleLines(px, py, CELL, CELL, crts_rgba(46, 56, 54, 255));

            if (st->res[idx] > 0) {
                float r = 10.0f + (float)(st->res[idx] > 10 ? 10 : st->res[idx]) * 1.1f;
                DrawPoly((Vector2){(float)(px + CELL / 2), (float)(py + CELL / 2)}, 6, r, 0.0f, crts_rgba(72, 224, 208, 235));
                char rb[12];
                snprintf(rb, sizeof(rb), "%u", (unsigned)st->res[idx]);
                DrawText(rb, px + CELL / 2 - 6, py + CELL / 2 - 6, 12, crts_rgba(12, 24, 28, 255));
            }
        }
    }

    for (int i = 0; i < CRTS_MAX_UNITS; i++) {
        const CRtsUnit* u = &st->units[i];
        if (!u->alive) continue;
        int idx = u->y * CRTS_G + u->x;
        if (st->fog_enabled && u->team == 1 && !((st->vis_mask >> idx) & 1u)) continue;

        int px = ox + u->x * CELL;
        int py = oy + u->y * CELL;
        int cx = px + CELL / 2;
        int cy = py + CELL / 2;
        Color col = (u->team == 0) ? crts_rgba(68, 168, 255, 255) : crts_rgba(242, 84, 88, 255);

        if (i == (int)st->cur_unit && u->team == 0) {
            DrawRectangleLinesEx((Rectangle){(float)(px + 3), (float)(py + 3), (float)(CELL - 6), (float)(CELL - 6)}, 3.0f, crts_rgba(255, 232, 76, 255));
        }

        if (u->type == CRTS_U_BASE || u->type == CRTS_U_BARRACKS) {
            DrawRectangle(px + 10, py + 10, CELL - 20, CELL - 20, col);
            DrawRectangleLines(px + 10, py + 10, CELL - 20, CELL - 20, crts_rgba(245, 245, 245, 230));
        } else if (u->type == CRTS_U_HEAVY) {
            DrawPoly((Vector2){(float)cx, (float)cy}, 6, 22.0f, 0.0f, col);
        } else if (u->type == CRTS_U_RANGED) {
            DrawPoly((Vector2){(float)cx, (float)cy}, 3, 21.0f, -90.0f, col);
        } else {
            DrawCircle(cx, cy, (u->type == CRTS_U_LIGHT) ? 20.0f : 16.0f, col);
        }
        if (u->carry > 0) {
            DrawCircle(cx + 14, cy - 12, 6.0f, crts_rgba(72, 248, 225, 255));
        }
        const char* tg = (u->type <= 6) ? UTAG[u->type] : "?";
        int tw = MeasureText(tg, 15);
        DrawText(tg, cx - tw / 2, cy - 8, 15, crts_rgba(14, 18, 22, 255));

        char hpb[12];
        snprintf(hpb, sizeof(hpb), "HP:%u", (unsigned)u->hp);
        DrawText(hpb, px + 8, py + CELL - 15, 11, crts_rgba(240, 245, 250, 230));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, crts_rgba(12, 16, 22, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "MICRORTS [%s]  Tick:%u/%u  Crystals B:%u R:%u  Kills:%u  Ret:%.2f%s",
             crts_scen_name(st->scen_id), (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->crystals[0], (unsigned)st->crystals[1], (unsigned)st->units_killed,
             (float)st->ep_return_milli * 0.001f, st->won ? "  [WIN!]" : "");
    DrawText(hud, 14, 18, 16, st->won ? crts_rgba(95, 250, 140, 255) : crts_rgba(225, 238, 250, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void crts_render_state(const CRtsState* st) { (void)st; }
#endif

#endif /* PUF_RTS_RENDER_H */
