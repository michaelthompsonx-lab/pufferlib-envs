#ifndef PUF_TRAFFIC_RENDER_H
#define PUF_TRAFFIC_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color ctrf_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void ctrf_render_state(const CTrafState* st) {
    const int WIN_W = 960;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Arterial Traffic Signal Control (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(ctrf_rgba(22, 34, 28, 255));

    /* 2x4 Arterial Road Grid */
    int gx[4] = {150, 370, 590, 810};
    int gy[2] = {HUD_H + 130, HUD_H + 340};

    for (int r = 0; r < 2; r++) {
        DrawRectangle(20, gy[r] - 24, WIN_W - 40, 48, ctrf_rgba(48, 52, 58, 255));
        DrawLine(20, gy[r], WIN_W - 20, gy[r], ctrf_rgba(220, 196, 72, 180));
    }
    for (int c = 0; c < 4; c++) {
        DrawRectangle(gx[c] - 24, HUD_H + 14, 48, WIN_H - HUD_H - 68, ctrf_rgba(48, 52, 58, 255));
        DrawLine(gx[c], HUD_H + 14, gx[c], WIN_H - 54, ctrf_rgba(220, 196, 72, 180));
    }

    int maxq = (st->max_q > 0) ? (int)st->max_q : 20;
    for (int n = 0; n < CTRF_NODES; n++) {
        int r = n / 4, c = n % 4;
        int ix = gx[c], iy = gy[r];
        uint8_t ph = st->phase[n];
        int yel = (st->yellow[n] > 0);
        int ns_green = (!yel) && (ph == 0 || ph == 2);
        int ew_green = (!yel) && (ph == 1 || ph == 3);

        DrawRectangle(ix - 26, iy - 26, 52, 52, ctrf_rgba(36, 40, 46, 255));
        DrawRectangleLines(ix - 26, iy - 26, 52, 52, ctrf_rgba(140, 150, 165, 255));

        /* Signal indicators N/S and E/W */
        Color nsc = yel ? ctrf_rgba(255, 214, 42, 255) : (ns_green ? ctrf_rgba(68, 242, 112, 255) : ctrf_rgba(236, 62, 62, 255));
        Color ewc = yel ? ctrf_rgba(255, 214, 42, 255) : (ew_green ? ctrf_rgba(68, 242, 112, 255) : ctrf_rgba(236, 62, 62, 255));
        DrawCircle(ix, iy - 16, 6.0f, nsc);
        DrawCircle(ix, iy + 16, 6.0f, nsc);
        DrawCircle(ix - 16, iy, 6.0f, ewc);
        DrawCircle(ix + 16, iy, 6.0f, ewc);

        /* Approach Queue Bars: 0=N, 1=S, 2=E, 3=W */
        int qn = (int)((float)st->queue[n][0] / (float)maxq * 68.0f);
        int qs = (int)((float)st->queue[n][1] / (float)maxq * 68.0f);
        int qe = (int)((float)st->queue[n][2] / (float)maxq * 76.0f);
        int qw = (int)((float)st->queue[n][3] / (float)maxq * 76.0f);

        DrawRectangle(ix - 18, iy - 30 - qn, 14, qn, st->queue[n][0] >= maxq - 2 ? ctrf_rgba(255, 68, 68, 255) : ctrf_rgba(78, 188, 255, 255));
        DrawRectangle(ix + 4,  iy + 30,      14, qs, st->queue[n][1] >= maxq - 2 ? ctrf_rgba(255, 68, 68, 255) : ctrf_rgba(78, 188, 255, 255));
        DrawRectangle(ix + 30, iy - 18,      qe, 14, st->queue[n][2] >= maxq - 2 ? ctrf_rgba(255, 68, 68, 255) : ctrf_rgba(250, 178, 64, 255));
        DrawRectangle(ix - 30 - qw, iy + 4,  qw, 14, st->queue[n][3] >= maxq - 2 ? ctrf_rgba(255, 68, 68, 255) : ctrf_rgba(250, 178, 64, 255));

        if (st->ev_active && (int)st->ev_node == n) {
            DrawCircleLines(ix, iy, 34.0f, ctrf_rgba(255, 56, 72, 255));
            DrawText("AMB", ix - 14, iy - 6, 13, ctrf_rgba(255, 255, 255, 255));
        } else {
            char nb[8];
            snprintf(nb, sizeof(nb), "I%d", n);
            DrawText(nb, ix - 7, iy - 6, 12, ctrf_rgba(220, 232, 246, 255));
        }
    }

    char ft[224];
    snprintf(ft, sizeof(ft), "Served: %u / %u   Wait: %u   Spillbacks: %u   EV Cleared: %u",
             (unsigned)st->total_served, (unsigned)st->total_arrived,
             (unsigned)st->total_wait, (unsigned)st->spillback_events, (unsigned)st->ev_cleared);
    DrawText(ft, 20, WIN_H - 34, 16, ctrf_rgba(225, 238, 248, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, ctrf_rgba(10, 14, 20, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "TRAFFIC GRID 2x4 [Scen %u]  Tick:%u/%u  Served:%u  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->total_served, st->ep_return, st->won ? "  [FLOW CLEAR!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? ctrf_rgba(95, 250, 145, 255) : ctrf_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void ctrf_render_state(const CTrafState* st) { (void)st; }
#endif

#endif /* PUF_TRAFFIC_RENDER_H */
