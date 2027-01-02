#ifndef PUF_TOKAMAK_RENDER_H
#define PUF_TOKAMAK_RENDER_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color ctok_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void ctok_draw_plasma(float r0, float z0, float kappa, float delta, float ox, float oy, float sc, Color col, int fill) {
    const int N = 48;
    const float a = 0.16f;
    Vector2 pts[49];
    for (int i = 0; i <= N; i++) {
        float th = (float)i * (6.2831853f / (float)N);
        float rr = r0 + a * cosf(th + delta * sinf(th));
        float zz = z0 + kappa * a * sinf(th);
        pts[i].x = ox + (rr - 0.60f) * sc;
        pts[i].y = oy - zz * sc;
    }
    if (fill) {
        Vector2 ctr = {ox + (r0 - 0.60f) * sc, oy - z0 * sc};
        Color core = col; core.a = 110;
        for (int i = 0; i < N; i++) {
            DrawTriangle(ctr, pts[i + 1], pts[i], core);
        }
    }
    for (int i = 0; i < N; i++) {
        DrawLineEx(pts[i], pts[i + 1], fill ? 3.0f : 2.0f, col);
    }
}

static inline void ctok_render_state(const CTokState* st) {
    const int WIN_W = 880;
    const int WIN_H = 600;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Tokamak Fusion Plasma Control (C/CUDA)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(ctok_rgba(10, 12, 22, 255));

    /* Vacuum Vessel Cross-Section: R in [0.64, 1.12], Z in [-0.28, +0.28] */
    float sc = 680.0f;
    float ox = 110.0f;
    float oy = (float)HUD_H + 265.0f;
    int vx = (int)(ox + (0.64f - 0.60f) * sc);
    int vy = (int)(oy - 0.28f * sc);
    int vw = (int)(0.48f * sc);
    int vh = (int)(0.56f * sc);

    DrawRectangle(vx, vy, vw, vh, ctok_rgba(18, 22, 36, 255));
    DrawRectangleLinesEx((Rectangle){(float)vx, (float)vy, (float)vw, (float)vh}, 4.0f,
                         st->disrupted ? ctok_rgba(255, 52, 52, 255) : ctok_rgba(130, 152, 186, 255));

    /* Target & Live D-Shaped Plasma */
    ctok_draw_plasma(st->target_r, st->target_z, st->target_kappa, st->target_delta, ox, oy, sc, ctok_rgba(92, 240, 168, 170), 0);
    Color pcol = st->disrupted ? ctok_rgba(255, 62, 62, 255) : ctok_rgba(224, 92, 255, 255);
    ctok_draw_plasma(st->r, st->z, st->kappa, st->delta, ox, oy, sc, pcol, 1);

    /* 8 PF Magnetic Coils around Vessel */
    static const float CX_R[8] = {0.61f, 0.61f, 0.88f, 0.88f, 1.16f, 1.16f, 0.56f, 1.16f};
    static const float CX_Z[8] = {0.26f, -0.26f, 0.34f, -0.34f, 0.22f, -0.22f, 0.0f, 0.0f};
    static const char* CNM[8] = {"E1", "E8", "E2", "E7", "F1", "F8", "OH", "G"};
    for (int i = 0; i < CTOK_NUM_COILS; i++) {
        int px = (int)(ox + (CX_R[i] - 0.60f) * sc);
        int py = (int)(oy - CX_Z[i] * sc);
        float ci = st->coil_i[i];
        int mag = (int)(fabsf(ci) * 140.0f);
        if (mag > 220) mag = 220;
        Color cc = (ci >= 0.0f) ? ctok_rgba(35, 110 + mag / 2, 255, 255) : ctok_rgba(255, 90 + mag / 2, 40, 255);
        DrawRectangle(px - 14, py - 14, 28, 28, cc);
        DrawRectangleLines(px - 14, py - 14, 28, 28, ctok_rgba(235, 245, 255, 220));
        DrawText(CNM[i], px - 8, py - 6, 12, ctok_rgba(12, 16, 22, 255));
    }

    /* Right Telemetry Panel */
    int sx = 544;
    DrawRectangle(sx, HUD_H + 16, 316, WIN_H - HUD_H - 32, ctok_rgba(16, 20, 32, 255));
    DrawRectangleLines(sx, HUD_H + 16, 316, WIN_H - HUD_H - 32, ctok_rgba(82, 98, 138, 255));
    DrawText("PLASMA EQUILIBRIUM", sx + 14, HUD_H + 28, 17, ctok_rgba(235, 148, 255, 255));
    char eq[256];
    snprintf(eq, sizeof(eq), "R: %.3f m  (tgt %.3f)\nZ: %+.3f m (tgt %+.3f)\nIp: %.2f MA (tgt %.2f)\nKappa: %.2f (tgt %.2f)\nDelta: %.2f (tgt %.2f)\nBeta_N: %.2f  ELMs: %u\nClearance: %.3f m",
             st->r, st->target_r, st->z, st->target_z, st->ip, st->target_ip,
             st->kappa, st->target_kappa, st->delta, st->target_delta,
             st->beta_n, (unsigned)st->elm_count, st->wall_clearance);
    DrawText(eq, sx + 14, HUD_H + 62, 16, ctok_rgba(225, 236, 252, 255));

    /* ELM Pedestal Bar */
    DrawText("ELM Edge Pedestal Pressure:", sx + 14, HUD_H + 292, 14, ctok_rgba(255, 206, 92, 255));
    float ef = st->elm_energy;
    if (ef < 0.0f) ef = 0.0f;
    if (ef > 1.0f) ef = 1.0f;
    DrawRectangle(sx + 14, HUD_H + 314, 284, 20, ctok_rgba(26, 32, 46, 255));
    DrawRectangle(sx + 14, HUD_H + 314, (int)(284.0f * ef), 20, ef > 0.8f ? ctok_rgba(255, 72, 72, 255) : ctok_rgba(248, 176, 56, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, ctok_rgba(8, 10, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "TOKAMAK FUSION [Scen %u]  Tick:%u/%u  Stable:%u  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->stable_ticks, st->ep_return,
             st->disrupted ? "  [DISRUPTION!]" : (st->won ? "  [CONFINED!]" : ""));
    DrawText(hud, 16, 18, 17, st->disrupted ? ctok_rgba(255, 82, 82, 255) : ctok_rgba(232, 240, 255, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void ctok_render_state(const CTokState* st) { (void)st; }
#endif

#endif /* PUF_TOKAMAK_RENDER_H */
