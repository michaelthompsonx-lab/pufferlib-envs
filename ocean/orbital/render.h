#ifndef PUF_ORBITAL_RENDER_H
#define PUF_ORBITAL_RENDER_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color corb_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void corb_render_state(const COrbState* st) {
    const int WIN_W = 900;
    const int WIN_H = 580;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - 6-DOF LVLH Orbital Rendezvous & Docking (C/CUDA)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(corb_rgba(8, 10, 18, 255));

    int ox = 290, oy = HUD_H + 255;
    float sc = 4.2f; /* pixels per meter (covers +/- 60m) */
    DrawRectangle(20, HUD_H + 14, 540, 492, corb_rgba(12, 16, 28, 255));
    DrawRectangleLines(20, HUD_H + 14, 540, 492, corb_rgba(68, 96, 138, 255));

    /* Range Rings & LVLH Axes */
    DrawCircleLines(ox, oy, 10.0f * sc, corb_rgba(44, 68, 98, 180));
    DrawCircleLines(ox, oy, 25.0f * sc, corb_rgba(44, 68, 98, 150));
    DrawCircleLines(ox, oy, 50.0f * sc, corb_rgba(44, 68, 98, 120));
    DrawLine(20, oy, 560, oy, corb_rgba(52, 74, 104, 160));
    DrawLine(ox, HUD_H + 14, ox, HUD_H + 506, corb_rgba(52, 74, 104, 160));

    /* Approach Keep-Out Cone */
    DrawLine(ox, oy, ox - 200, oy - 75, corb_rgba(72, 224, 138, 140));
    DrawLine(ox, oy, ox - 200, oy + 75, corb_rgba(72, 224, 138, 140));

    /* Target Station Docking Port at Origin */
    DrawRectangle(ox - 12, oy - 12, 24, 24, corb_rgba(220, 232, 248, 255));
    DrawRectangle(ox - 4, oy - 36, 8, 72, corb_rgba(72, 148, 235, 255));
    DrawText("ISS", ox + 14, oy - 22, 13, corb_rgba(235, 245, 255, 255));

    /* 2 Orbital Debris Obstacles */
    for (int d = 0; d < 2; d++) {
        int dx = ox + (int)(st->deb_pos[d][1] * sc);
        int dy = oy - (int)(st->deb_pos[d][0] * sc);
        if (dx > 24 && dx < 556 && dy > HUD_H + 18 && dy < HUD_H + 502) {
            DrawCircle(dx, dy, 10.0f, corb_rgba(238, 72, 72, 220));
            DrawCircleLines(dx, dy, 16.0f, corb_rgba(255, 130, 110, 160));
        }
    }

    /* Chaser Spacecraft + Live RCS Plumes */
    int cx = ox + (int)(st->pos[1] * sc);
    int cy = oy - (int)(st->pos[0] * sc);
    if (cx < 28) cx = 28;
    if (cx > 552) cx = 552;
    if (cy < HUD_H + 22) cy = HUD_H + 22;
    if (cy > HUD_H + 498) cy = HUD_H + 498;
    DrawLineEx((Vector2){(float)cx, (float)cy},
               (Vector2){(float)cx - st->last_act[1] * 26.0f, (float)cy + st->last_act[0] * 26.0f},
               4.0f, corb_rgba(255, 188, 62, 240));
    DrawCircle(cx, cy, 10.0f, corb_rgba(72, 224, 255, 255));
    DrawCircleLines(cx, cy, 10.0f, corb_rgba(255, 255, 255, 240));

    /* Right GNC Telemetry Panel */
    int sx = 580;
    DrawRectangle(sx, HUD_H + 14, 300, 492, corb_rgba(14, 18, 30, 255));
    DrawRectangleLines(sx, HUD_H + 14, 300, 492, corb_rgba(68, 96, 138, 255));
    DrawText("6-DOF GNC TELEMETRY", sx + 14, HUD_H + 28, 17, corb_rgba(110, 224, 255, 255));

    float dist = sqrtf(st->pos[0] * st->pos[0] + st->pos[1] * st->pos[1] + st->pos[2] * st->pos[2]);
    float spd  = sqrtf(st->vel[0] * st->vel[0] + st->vel[1] * st->vel[1] + st->vel[2] * st->vel[2]);
    char gnc[280];
    snprintf(gnc, sizeof(gnc), "Range: %.2f m (Min %.2f)\nRel Vel: %.2f m/s\nPos: (%+.1f, %+.1f, %+.1f)\nAtt: (%+.2f, %+.2f, %+.2f)\nDock Dwell: %u ticks",
             dist, st->min_dist, spd, st->pos[0], st->pos[1], st->pos[2],
             st->att[0], st->att[1], st->att[2], (unsigned)st->dock_dwell);
    DrawText(gnc, sx + 14, HUD_H + 64, 15, corb_rgba(225, 238, 252, 255));

    /* Propellant Gauge */
    DrawText("RCS Propellant Remaining:", sx + 14, HUD_H + 240, 15, corb_rgba(255, 214, 86, 255));
    float ff = st->fuel;
    if (ff < 0.0f) ff = 0.0f;
    if (ff > 1.0f) ff = 1.0f;
    DrawRectangle(sx + 14, HUD_H + 266, 268, 24, corb_rgba(24, 30, 46, 255));
    DrawRectangle(sx + 14, HUD_H + 266, (int)(268.0f * ff), 24, ff > 0.25f ? corb_rgba(72, 226, 148, 255) : corb_rgba(246, 72, 72, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, corb_rgba(6, 8, 14, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "ORBITAL RENDEZVOUS [Scen %u]  Tick:%u/%u  Dist:%.1fm  Fuel:%.0f%%  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->tick, (unsigned)st->max_ticks,
             dist, ff * 100.0f, st->ep_return, st->won ? "  [DOCKED!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? corb_rgba(95, 250, 145, 255) : corb_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void corb_render_state(const COrbState* st) { (void)st; }
#endif

#endif /* PUF_ORBITAL_RENDER_H */
