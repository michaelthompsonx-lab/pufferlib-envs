#ifndef PUF_QEC_RENDER_H
#define PUF_QEC_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cqec_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cqec_render_state(const CQecState* st) {
    const int WIN_W = 680;
    const int WIN_H = 660;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Surface Code Quantum Error Correction (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    int d = (st->d >= 3 && st->d <= CQEC_MAX_D) ? (int)st->d : 5;
    int step = 88;
    int ox = (WIN_W - (d - 1) * step) / 2;
    int oy = HUD_H + (WIN_H - HUD_H - 44 - (d - 1) * step) / 2;

    BeginDrawing();
    ClearBackground(cqec_rgba(12, 16, 28, 255));

    /* Lattice edges */
    for (int r = 0; r < d; r++) {
        DrawLine(ox, oy + r * step, ox + (d - 1) * step, oy + r * step, cqec_rgba(48, 62, 92, 255));
        DrawLine(ox + r * step, oy, ox + r * step, oy + (d - 1) * step, cqec_rgba(48, 62, 92, 255));
    }

    /* Z-Stabilizer Plaquettes between data qubits */
    int sidx = 0;
    for (int r = 0; r < d - 1; r++) {
        for (int c = 0; c < d - 1; c++, sidx++) {
            int sx = ox + c * step + step / 2;
            int sy = oy + r * step + step / 2;
            int defect = (int)((st->synd_z >> sidx) & 1u);
            Color sc = defect ? cqec_rgba(246, 62, 168, 245) : cqec_rgba(32, 48, 76, 220);
            DrawPoly((Vector2){(float)sx, (float)sy}, 4, defect ? 24.0f : 18.0f, 0.0f, sc);
            DrawPolyLines((Vector2){(float)sx, (float)sy}, 4, defect ? 24.0f : 18.0f, 0.0f,
                          defect ? cqec_rgba(255, 210, 245, 255) : cqec_rgba(82, 114, 168, 200));
            if (defect) DrawText("Z", sx - 4, sy - 7, 14, cqec_rgba(255, 255, 255, 255));
        }
    }

    /* Data Qubits */
    for (int r = 0; r < d; r++) {
        for (int c = 0; c < d; c++) {
            int q = r * d + c;
            int qx = ox + c * step;
            int qy = oy + r * step;
            int err = (int)((st->err_x >> q) & 1u);
            int cor = (int)((st->corr_x >> q) & 1u);
            Color qc = cqec_rgba(46, 78, 128, 255);
            if (err && cor) qc = cqec_rgba(68, 232, 132, 255);       /* Canceled error! */
            else if (err && !cor) qc = cqec_rgba(242, 86, 68, 255);  /* Uncorrected Pauli-X */
            else if (!err && cor) qc = cqec_rgba(72, 204, 248, 255); /* Applied correction */

            DrawCircle(qx, qy, 17.0f, qc);
            DrawCircleLines(qx, qy, 17.0f, cqec_rgba(220, 236, 255, 230));
            char qb[8];
            snprintf(qb, sizeof(qb), "%d", q);
            int tw = MeasureText(qb, 12);
            DrawText(qb, qx - tw / 2, qy - 6, 12, cqec_rgba(12, 16, 24, 255));
        }
    }

    DrawText("Magenta Diamond=Z-Syndrome Defect | Red=Pauli-X | Cyan=Correction | Green=Canceled",
             24, WIN_H - 30, 14, cqec_rgba(176, 202, 232, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, cqec_rgba(8, 12, 20, 255));
    int defs = 0;
    for (int i = 0; i < 64; i++) defs += (int)((st->synd_z >> i) & 1u);
    char hud[224];
    snprintf(hud, sizeof(hud), "SURFACE CODE QEC d=%d  Step:%u/%u  Defects:%d  Ret:%.2f%s",
             d, (unsigned)st->step, (unsigned)st->max_steps, defs,
             (float)st->ep_return_milli * 0.001f, st->won ? "  [DECODED!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? cqec_rgba(95, 250, 145, 255) : cqec_rgba(232, 242, 255, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cqec_render_state(const CQecState* st) { (void)st; }
#endif

#endif /* PUF_QEC_RENDER_H */
