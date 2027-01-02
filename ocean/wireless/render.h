#ifndef PUF_WIRELESS_RENDER_H
#define PUF_WIRELESS_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cwir_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cwir_render_state(const CWirState* st) {
    const int WIN_W = 900;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - 5G NR Massive MIMO Scheduler (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cwir_rgba(12, 16, 24, 255));

    /* Left: 8x4 Channel Gain Heatmap h[ue][prb] */
    DrawText("5G CHANNEL GAIN MATRIX (8 UE x 4 PRB)", 24, HUD_H + 14, 16, cwir_rgba(128, 222, 255, 255));
    int ox = 112, oy = HUD_H + 54, cw = 82, ch = 46;
    for (int p = 0; p < CWIR_PRBS; p++) {
        char pl[16];
        snprintf(pl, sizeof(pl), "PRB %d", p);
        DrawText(pl, ox + p * cw + 18, oy - 22, 14, (p == (int)st->cur_prb) ? cwir_rgba(255, 224, 72, 255) : cwir_rgba(182, 204, 228, 255));
    }
    for (int u = 0; u < CWIR_UES; u++) {
        int y = oy + u * ch;
        char ul[24];
        snprintf(ul, sizeof(ul), "UE%d%s", u, u < 2 ? " URLLC" : " eMBB");
        DrawText(ul, 16, y + 14, 13, u < 2 ? cwir_rgba(255, 198, 72, 255) : cwir_rgba(182, 212, 242, 255));
        for (int p = 0; p < CWIR_PRBS; p++) {
            int x = ox + p * cw;
            int g = (int)st->chan[u][p];
            int r = 240 - g;
            int gr = g;
            DrawRectangle(x + 2, y + 2, cw - 4, ch - 4, cwir_rgba(r < 24 ? 24 : r, gr < 32 ? 32 : gr, 64, 255));
            if (p == (int)st->cur_prb) {
                DrawRectangleLinesEx((Rectangle){(float)(x + 2), (float)(y + 2), (float)(cw - 4), (float)(ch - 4)}, 2.0f, cwir_rgba(255, 228, 72, 255));
            }
            char gb[12];
            snprintf(gb, sizeof(gb), "%d", g);
            DrawText(gb, x + 26, y + 15, 14, cwir_rgba(14, 18, 24, 255));
        }
    }

    /* PRB Interference Strip */
    int iy = oy + CWIR_UES * ch + 14;
    DrawText("Interf:", 24, iy + 6, 14, cwir_rgba(246, 118, 118, 255));
    for (int p = 0; p < CWIR_PRBS; p++) {
        int x = ox + p * cw;
        float fr = (float)st->interf[p] / 120.0f;
        if (fr > 1.0f) fr = 1.0f;
        DrawRectangle(x + 2, iy + 4, cw - 4, 20, cwir_rgba(28, 34, 46, 255));
        DrawRectangle(x + 2, iy + 4, (int)((float)(cw - 4) * fr), 20, cwir_rgba(242, 78, 82, 255));
    }

    /* Right: UE Queues & HoL Latency */
    int sx = 472;
    DrawText("UE PACKET QUEUES & HOL AGE", sx, HUD_H + 14, 16, cwir_rgba(255, 218, 92, 255));
    for (int u = 0; u < CWIR_UES; u++) {
        int y = oy + u * ch;
        int sched = (st->alloc_mask >> u) & 1u;
        float qf = (float)st->queue[u] / 32.0f;
        if (qf > 1.0f) qf = 1.0f;
        DrawRectangle(sx, y + 6, 250, 26, cwir_rgba(24, 30, 42, 255));
        DrawRectangle(sx, y + 6, (int)(250.0f * qf), 26, sched ? cwir_rgba(72, 232, 138, 255) : (u < 2 ? cwir_rgba(248, 152, 52, 255) : cwir_rgba(68, 168, 246, 255)));
        char qb[64];
        snprintf(qb, sizeof(qb), "Q:%2u  Age:%2u  Srv:%2u", (unsigned)st->queue[u], (unsigned)st->hol_age[u], (unsigned)st->ue_served[u]);
        DrawText(qb, sx + 260, y + 12, 14, cwir_rgba(225, 236, 250, 255));
    }

    char ft[200];
    snprintf(ft, sizeof(ft), "Delivered: %u / %u   URLLC Drops: %u   SLO Hits: %u   BS Energy: %u",
             (unsigned)st->total_delivered, (unsigned)st->total_arrived,
             (unsigned)st->urllc_drops, (unsigned)st->slo_hits, (unsigned)st->energy_used);
    DrawText(ft, 472, iy + 6, 14, cwir_rgba(195, 222, 246, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, cwir_rgba(8, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "5G MIMO RAN [Scen %u]  TTI:%u/%u  PRB:%u  Deliv:%u  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->tti, (unsigned)st->max_ttis, (unsigned)st->cur_prb,
             (unsigned)st->total_delivered, st->ep_return, st->won ? "  [SLO MET!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? cwir_rgba(95, 250, 145, 255) : cwir_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cwir_render_state(const CWirState* st) { (void)st; }
#endif

#endif /* PUF_WIRELESS_RENDER_H */
