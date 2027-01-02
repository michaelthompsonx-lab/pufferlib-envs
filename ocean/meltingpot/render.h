#ifndef PUF_MELTINGPOT_RENDER_H
#define PUF_MELTINGPOT_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cmp_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color cmp_agent_col(int idx) {
    static const unsigned char pal[4][3] = {
        {72, 182, 255}, {250, 118, 92}, {212, 128, 255}, {255, 206, 74}
    };
    int k = idx & 3;
    return cmp_rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}

static inline void cmp_render_state(const CMeltingPotState* st) {
    const int CELL = 56;
    const int HUD_H = 60;
    const int WIN_W = CMP_W * CELL + 32;
    const int WIN_H = CMP_H * CELL + HUD_H + 20;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Melting Pot Social Dilemmas (C/CUDA)");
        SetTargetFPS(24);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* ARCH_TAG[4] = {"L", "C", "F", "R"};

    BeginDrawing();
    ClearBackground(cmp_rgba(18, 24, 22, 255));
    int ox = 16, oy = HUD_H + 4;

    for (int y = 0; y < CMP_H; y++) {
        for (int x = 0; x < CMP_W; x++) {
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            uint8_t t = st->tiles[y * CMP_W + x];
            uint8_t own = st->owner[y * CMP_W + x];

            Color bg = cmp_rgba(32, 42, 36, 255);
            if (t == CMP_T_WALL) bg = cmp_rgba(68, 74, 82, 255);
            else if (t == CMP_T_APPLE_SEED) bg = cmp_rgba(44, 62, 42, 255);
            else if (t == CMP_T_RIVER) bg = cmp_rgba(36, 122, 206, 255);
            else if (t == CMP_T_WASTE) bg = cmp_rgba(104, 134, 48, 255);
            else if (t == CMP_T_RESOURCE) bg = cmp_rgba(74, 66, 94, 255);
            else if (t == CMP_T_DOOR) bg = cmp_rgba(116, 96, 62, 255);

            DrawRectangle(px, py, CELL, CELL, bg);
            if (own >= 1 && own <= CMP_MAX_AGENTS) {
                Color oc = cmp_agent_col(own - 1);
                oc.a = 72;
                DrawRectangle(px + 2, py + 2, CELL - 4, CELL - 4, oc);
                oc.a = 220;
                DrawRectangleLines(px + 2, py + 2, CELL - 4, CELL - 4, oc);
            } else {
                DrawRectangleLines(px, py, CELL, CELL, cmp_rgba(46, 56, 50, 255));
            }

            if (t == CMP_T_APPLE) {
                DrawCircle(px + CELL / 2, py + CELL / 2 + 2, 13.0f, cmp_rgba(84, 232, 96, 255));
                DrawCircle(px + CELL / 2 - 4, py + CELL / 2 - 2, 4.0f, cmp_rgba(182, 255, 172, 255));
            } else if (t == CMP_T_WASTE) {
                DrawCircle(px + CELL / 2, py + CELL / 2, 14.0f, cmp_rgba(154, 198, 42, 220));
                DrawText("X", px + CELL / 2 - 5, py + CELL / 2 - 8, 16, cmp_rgba(42, 54, 16, 255));
            } else if (t == CMP_T_RESOURCE) {
                DrawPoly((Vector2){(float)(px + CELL / 2), (float)(py + CELL / 2)}, 4, 14.0f, 0.0f, cmp_rgba(240, 208, 86, 255));
            }
        }
    }

    for (int i = 0; i < CMP_MAX_AGENTS; i++) {
        int cx = ox + st->ax[i] * CELL + CELL / 2;
        int cy = oy + st->ay[i] * CELL + CELL / 2;
        Color col = cmp_agent_col(i);
        if (st->afrozen[i] > 0) {
            DrawCircleLines(cx, cy, 22.0f, cmp_rgba(255, 240, 72, 255));
        }
        DrawCircle(cx, cy, 17.0f, col);
        DrawCircleLines(cx, cy, 17.0f, (i == 0) ? cmp_rgba(255, 255, 255, 255) : cmp_rgba(20, 24, 28, 255));
        int fx = cx + cmp_dx(st->adir[i]) * 14;
        int fy = cy + cmp_dy(st->adir[i]) * 14;
        DrawCircle(fx, fy, 4.5f, cmp_rgba(255, 255, 255, 240));
        const char* tg = ARCH_TAG[st->atype[i] & 3];
        DrawText(tg, cx - 5, cy - 7, 14, cmp_rgba(14, 18, 24, 255));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cmp_rgba(12, 16, 15, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "MELTING POT [%s]  Tick:%u/%u  Apples:%u (Grp:%u)  Clean:%u  Ret:%.2f",
             cmp_scen_name(st->scen_id), (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->apples_eaten, (unsigned)st->total_group_apples,
             (unsigned)st->waste_cleaned, (float)st->ep_return_milli * 0.001f);
    DrawText(hud, 14, 18, 16, cmp_rgba(225, 242, 232, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cmp_render_state(const CMeltingPotState* st) { (void)st; }
#endif

#endif /* PUF_MELTINGPOT_RENDER_H */
