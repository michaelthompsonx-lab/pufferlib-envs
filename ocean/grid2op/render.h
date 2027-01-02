#ifndef PUF_GRID2OP_RENDER_H
#define PUF_GRID2OP_RENDER_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cg2o_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cg2o_render_state(const CG2oState* st) {
    const int WIN_W = 920;
    const int WIN_H = 580;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Grid2Op IEEE-14 Power Grid (C/CUDA)");
        SetTargetFPS(24);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    /* Classic IEEE-14 bus schematic coordinates */
    static const int BX[CG2O_BUSES] = {
        90, 210, 410, 430, 250, 230, 520, 620, 540, 460, 340, 150, 250, 440
    };
    static const int BY[CG2O_BUSES] = {
        470, 470, 470, 370, 370, 240, 320, 320, 235, 190, 195, 140, 120, 115
    };
    /* Standard IEEE-14 20 transmission line endpoints */
    static const int L_FROM[CG2O_LINES] = {0,0,1,1,1,2,3,3,3,4,5,5,5,6,6,8,8,9,11,12};
    static const int L_TO[CG2O_LINES]   = {1,4,2,3,4,3,4,6,8,5,10,11,12,7,8,9,13,10,12,13};

    BeginDrawing();
    ClearBackground(cg2o_rgba(14, 18, 26, 255));

    /* Transmission Lines */
    for (int k = 0; k < CG2O_LINES; k++) {
        int a = L_FROM[k], b = L_TO[k];
        int up = (st->line_status >> k) & 1u;
        float rho = st->line_rho[k];
        Color lc = cg2o_rgba(62, 72, 86, 150);
        float thick = 2.0f;
        if (up) {
            if (rho >= 1.0f) { lc = cg2o_rgba(255, 56, 62, 255); thick = 5.0f; }
            else if (rho >= 0.8f) { lc = cg2o_rgba(250, 188, 52, 255); thick = 4.0f; }
            else { lc = cg2o_rgba(68, 212, 132, 255); thick = 3.0f; }
        }
        DrawLineEx((Vector2){(float)BX[a], (float)BY[a]}, (Vector2){(float)BX[b], (float)BY[b]}, thick, lc);
        int mx = (BX[a] + BX[b]) / 2;
        int my = (BY[a] + BY[b]) / 2;
        if (!up) {
            DrawText("X", mx - 4, my - 6, 13, cg2o_rgba(255, 86, 86, 255));
        } else if (rho > 0.75f) {
            char rb[16];
            snprintf(rb, sizeof(rb), "%.0f%%", rho * 100.0f);
            DrawText(rb, mx - 12, my - 6, 11, lc);
        }
    }

    /* 14 Substations */
    for (int b = 0; b < CG2O_BUSES; b++) {
        int split = (st->bus_split >> b) & 1u;
        DrawCircle(BX[b], BY[b], 18.0f, split ? cg2o_rgba(168, 108, 246, 255) : cg2o_rgba(44, 112, 188, 255));
        DrawCircleLines(BX[b], BY[b], 18.0f, cg2o_rgba(225, 240, 255, 230));
        char bb[12];
        snprintf(bb, sizeof(bb), "B%d", b + 1);
        DrawText(bb, BX[b] - 9, BY[b] - 6, 12, cg2o_rgba(248, 250, 255, 255));
        if (st->bus_load[b] > 1.0f) {
            char lb[16];
            snprintf(lb, sizeof(lb), "%.0fMW", st->bus_load[b]);
            DrawText(lb, BX[b] - 16, BY[b] + 20, 10, cg2o_rgba(175, 200, 224, 220));
        }
    }

    /* Right Panel: Generators & Line Loading */
    int sx = 675;
    DrawRectangle(sx, HUD_H + 14, 232, WIN_H - HUD_H - 28, cg2o_rgba(18, 24, 34, 255));
    DrawRectangleLines(sx, HUD_H + 14, 232, WIN_H - HUD_H - 28, cg2o_rgba(68, 92, 126, 255));
    DrawText("GENERATORS (MW)", sx + 14, HUD_H + 26, 15, cg2o_rgba(112, 224, 255, 255));
    for (int g = 0; g < CG2O_GENS; g++) {
        int gy = HUD_H + 54 + g * 34;
        float frac = st->gen_p[g] / 120.0f;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        DrawRectangle(sx + 54, gy + 4, 156, 14, cg2o_rgba(28, 36, 48, 255));
        DrawRectangle(sx + 54, gy + 4, (int)(156.0f * frac), 14, cg2o_rgba(72, 204, 242, 255));
        char gb[24];
        snprintf(gb, sizeof(gb), "G%d", g + 1);
        DrawText(gb, sx + 14, gy + 4, 14, cg2o_rgba(220, 235, 248, 255));
        snprintf(gb, sizeof(gb), "%.0f", st->gen_p[g]);
        DrawText(gb, sx + 178, gy + 4, 12, cg2o_rgba(248, 250, 255, 255));
    }

    int up_cnt = 0;
    float max_rho = 0.0f;
    for (int k = 0; k < CG2O_LINES; k++) {
        if ((st->line_status >> k) & 1u) up_cnt++;
        if (st->line_rho[k] > max_rho) max_rho = st->line_rho[k];
    }
    char sm[128];
    snprintf(sm, sizeof(sm), "Lines Up: %d / 20\nMax Rho: %.1f%%\nCascades: %u\nScore: %u",
             up_cnt, max_rho * 100.0f, (unsigned)st->cascades, (unsigned)st->score);
    DrawText(sm, sx + 14, HUD_H + 245, 16, cg2o_rgba(228, 238, 248, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, cg2o_rgba(10, 14, 22, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "GRID2OP IEEE-14 [Scen %u]  Tick:%u/%u  Lines:%d/20  MaxRho:%.0f%%  Ret:%.2f%s",
             (unsigned)st->active_scen, (unsigned)st->tick, (unsigned)st->max_ticks,
             up_cnt, max_rho * 100.0f, (float)st->ep_return_milli * 0.001f, st->won ? "  [24H SAFE!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? cg2o_rgba(95, 250, 145, 255) : cg2o_rgba(230, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cg2o_render_state(const CG2oState* st) { (void)st; }
#endif

#endif /* PUF_GRID2OP_RENDER_H */
