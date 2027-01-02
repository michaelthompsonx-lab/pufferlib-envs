#ifndef PUF_DIPLOMACY_RENDER_H
#define PUF_DIPLOMACY_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cdip_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color cdip_pow_col(uint8_t own) {
    static const unsigned char pal[8][3] = {
        {118, 128, 138}, /* 0: Neutral */
        {68, 152, 248},  /* 1: France */
        {236, 72, 92},   /* 2: England */
        {138, 144, 156}, /* 3: Germany */
        {72, 206, 108},  /* 4: Italy */
        {236, 136, 62},  /* 5: Austria */
        {186, 102, 242}, /* 6: Russia */
        {248, 212, 58}   /* 7: Turkey */
    };
    int k = (own <= 7) ? (int)own : 0;
    return cdip_rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}

static inline void cdip_render_state(const CDipState* st) {
    const int WIN_W = 960;
    const int WIN_H = 600;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Diplomacy 7-Power European Theatre (C/CUDA)");
        SetTargetFPS(16);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    /* 22 Strategic European Province Nodes */
    static const int PX[CDIP_PROVS] = {
        170, 110, 210, 240, 180, 140, 320, 360, 330, 410, 420,
        360, 430, 490, 450, 560, 590, 630, 560, 650, 260, 500
    };
    static const int PY[CDIP_PROVS] = {
        150, 240, 260, 345, 395, 115, 220, 285, 165, 365, 445,
        395, 290, 330, 375, 175, 250, 330, 445, 475, 465, 495
    };
    static const char* PNAME[CDIP_POWERS] = {
        "France", "England", "Germany", "Italy", "Austria", "Russia", "Turkey"
    };

    BeginDrawing();
    ClearBackground(cdip_rgba(22, 42, 64, 255));
    DrawRectangle(24, HUD_H + 16, 680, WIN_H - HUD_H - 32, cdip_rgba(28, 52, 78, 255));
    DrawRectangleLines(24, HUD_H + 16, 680, WIN_H - HUD_H - 32, cdip_rgba(92, 134, 178, 255));

    /* Subtle proximity graph links */
    for (int i = 0; i < CDIP_PROVS; i++) {
        for (int j = i + 1; j < CDIP_PROVS; j++) {
            int dx = PX[i] - PX[j];
            int dy = PY[i] - PY[j];
            if (dx * dx + dy * dy < 17500) {
                DrawLine(PX[i], PY[i], PX[j], PY[j], cdip_rgba(74, 108, 146, 120));
            }
        }
    }

    /* Provinces, Supply Centers & Units */
    for (int p = 0; p < CDIP_PROVS; p++) {
        int x = PX[p], y = PY[p];
        uint8_t sc = st->sc_owner[p];
        uint8_t uo = st->unit_owner[p];
        uint8_t ut = st->unit_type[p];

        Color base = sc ? cdip_pow_col(sc) : cdip_rgba(74, 92, 112, 255);
        DrawCircle(x, y, 22.0f, base);
        DrawCircleLines(x, y, 22.0f, (p == (int)st->active_unit_prov) ? cdip_rgba(255, 240, 76, 255) : cdip_rgba(215, 228, 242, 180));
        if (sc > 0) {
            DrawCircle(x + 15, y - 15, 5.0f, cdip_rgba(255, 224, 68, 255));
        }

        if (uo > 0 && ut > 0) {
            Color uc = cdip_pow_col(uo);
            if (ut == 2) {
                DrawPoly((Vector2){(float)x, (float)y}, 3, 13.0f, -90.0f, cdip_rgba(18, 22, 28, 255));
                DrawPolyLines((Vector2){(float)x, (float)y}, 3, 13.0f, -90.0f, uc);
                DrawText("F", x - 3, y - 6, 11, uc);
            } else {
                DrawCircle(x, y, 12.0f, cdip_rgba(18, 22, 28, 255));
                DrawCircleLines(x, y, 12.0f, uc);
                DrawText("A", x - 4, y - 6, 11, uc);
            }
        }
        char pb[8];
        snprintf(pb, sizeof(pb), "P%d", p);
        DrawText(pb, x - 9, y + 24, 11, cdip_rgba(205, 222, 238, 220));
    }

    /* Power Standings */
    int sx = 720;
    DrawRectangle(sx, HUD_H + 16, 224, WIN_H - HUD_H - 32, cdip_rgba(16, 24, 36, 240));
    DrawRectangleLines(sx, HUD_H + 16, 224, WIN_H - HUD_H - 32, cdip_rgba(92, 134, 178, 255));
    DrawText("7 GREAT POWERS", sx + 16, HUD_H + 28, 17, cdip_rgba(255, 222, 108, 255));
    for (int i = 0; i < CDIP_POWERS; i++) {
        int py = HUD_H + 66 + i * 62;
        Color pc = cdip_pow_col((uint8_t)(i + 1));
        DrawRectangle(sx + 14, py, 10, 44, pc);
        char l1[48], l2[48];
        snprintf(l1, sizeof(l1), "%s%s", PNAME[i], (i == (int)st->agent_power) ? " *" : "");
        snprintf(l2, sizeof(l2), "SC: %u   Units: %u", (unsigned)st->sc_count[i], (unsigned)st->unit_count[i]);
        DrawText(l1, sx + 32, py + 2, 16, pc);
        DrawText(l2, sx + 32, py + 24, 14, cdip_rgba(225, 234, 246, 255));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cdip_rgba(12, 18, 28, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "DIPLOMACY [Scen %u]  %s %u  Agent:%s (%u SC)  Ret:%.2f%s",
             (unsigned)st->active_scen, st->season ? "Fall" : "Spring", 1901u + (unsigned)st->year,
             PNAME[st->agent_power % CDIP_POWERS], (unsigned)st->sc_count[st->agent_power % CDIP_POWERS],
             (float)st->ep_return_milli * 0.001f, st->won ? "  [SOLO VICTORY!]" : "");
    DrawText(hud, 16, 18, 18, st->won ? cdip_rgba(95, 250, 145, 255) : cdip_rgba(232, 240, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cdip_render_state(const CDipState* st) { (void)st; }
#endif

#endif /* PUF_DIPLOMACY_RENDER_H */
