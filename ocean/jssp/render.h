#ifndef PUF_JSSP_RENDER_H
#define PUF_JSSP_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cjssp_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cjssp_render_state(const CJsspState* st) {
    const int WIN_W = 900;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - JSSP Job-Shop & 2D Bin Packing (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cjssp_rgba(16, 18, 26, 255));

    if (st->active_scen == CJSSP_SCEN_BIN_PACK_2D) {
        /* 16-Column 2D Container Skyline */
        int ox = 72, oy = HUD_H + 34, bw = 46, bh = 420;
        int max_h = (st->makespan > 24) ? (int)st->makespan + 4 : 28;
        DrawRectangle(ox, oy, 16 * bw, bh, cjssp_rgba(22, 26, 36, 255));
        DrawRectangleLines(ox, oy, 16 * bw, bh, cjssp_rgba(110, 148, 198, 255));
        for (int c = 0; c < 16; c++) {
            int hpx = (int)((float)st->sky_h[c] / (float)max_h * (float)bh);
            if (hpx > bh) hpx = bh;
            DrawRectangle(ox + c * bw + 2, oy + bh - hpx, bw - 4, hpx, cjssp_rgba(72, 168, 232, 235));
            DrawRectangleLines(ox + c * bw + 2, oy + bh - hpx, bw - 4, hpx, cjssp_rgba(182, 224, 255, 220));
            char hb[12];
            snprintf(hb, sizeof(hb), "%u", (unsigned)st->sky_h[c]);
            DrawText(hb, ox + c * bw + 14, oy + bh + 6, 12, cjssp_rgba(195, 210, 228, 255));
        }
        int lb_y = oy + bh - (int)((float)st->lower_bound / (float)max_h * (float)bh);
        DrawLine(ox, lb_y, ox + 16 * bw, lb_y, cjssp_rgba(92, 245, 138, 255));
        DrawText("LB", ox + 16 * bw + 6, lb_y - 7, 14, cjssp_rgba(92, 245, 138, 255));
    } else {
        /* 8-Machine Gantt Load + 8-Job Operation Progress */
        int max_t = (st->makespan > st->lower_bound ? (int)st->makespan : (int)st->lower_bound) + 20;
        if (max_t < 40) max_t = 40;
        int ox = 90, bar_w = 500;
        DrawText("MACHINE LOAD HORIZONS (GANTT)", ox, HUD_H + 16, 16, cjssp_rgba(120, 218, 255, 255));
        for (int m = 0; m < CJSSP_MACHINES; m++) {
            int y = HUD_H + 46 + m * 54;
            char ml[16];
            snprintf(ml, sizeof(ml), "Mach %d", m);
            DrawText(ml, 20, y + 10, 15, cjssp_rgba(218, 228, 242, 255));
            DrawRectangle(ox, y, bar_w, 34, cjssp_rgba(26, 32, 44, 255));
            int fw = (int)((float)st->mach_free[m] / (float)max_t * (float)bar_w);
            Color mc = (st->mach_free[m] == st->makespan && st->makespan > 0) ? cjssp_rgba(246, 128, 62, 255) : cjssp_rgba(68, 168, 242, 255);
            DrawRectangle(ox, y + 3, fw, 28, mc);
            char tv[16];
            snprintf(tv, sizeof(tv), "%u", (unsigned)st->mach_free[m]);
            DrawText(tv, ox + fw + 8, y + 9, 14, cjssp_rgba(232, 240, 252, 255));
        }
        /* Lower bound vertical marker */
        int lbx = ox + (int)((float)st->lower_bound / (float)max_t * (float)bar_w);
        DrawLineEx((Vector2){(float)lbx, (float)(HUD_H + 42)}, (Vector2){(float)lbx, (float)(HUD_H + 42 + 8 * 54)}, 2.0f, cjssp_rgba(92, 248, 138, 230));
        DrawText("LB", lbx - 8, HUD_H + 22, 13, cjssp_rgba(92, 248, 138, 255));

        /* Job Progress Sidebar */
        int jx = 640;
        DrawText("JOB OPS (0..8)", jx, HUD_H + 16, 16, cjssp_rgba(255, 214, 92, 255));
        for (int j = 0; j < CJSSP_JOBS; j++) {
            int y = HUD_H + 46 + j * 54;
            char jl[32];
            snprintf(jl, sizeof(jl), "J%d: %u/8 (t=%u)", j, (unsigned)st->job_op[j], (unsigned)st->job_ready[j]);
            DrawText(jl, jx, y + 2, 14, cjssp_rgba(225, 234, 246, 255));
            DrawRectangle(jx, y + 22, 220, 12, cjssp_rgba(28, 34, 46, 255));
            DrawRectangle(jx, y + 22, (int)((float)st->job_op[j] / 8.0f * 220.0f), 12, cjssp_rgba(88, 224, 136, 255));
        }
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cjssp_rgba(10, 12, 18, 255));
    float ratio = (st->lower_bound > 0) ? ((float)st->makespan / (float)st->lower_bound) : 1.0f;
    char hud[224];
    snprintf(hud, sizeof(hud), "JSSP [Scen %u]  Ops:%u/%u  C_max:%u  LB:%u (%.2fx)  Ret:%.2f",
             (unsigned)st->active_scen, (unsigned)st->done_ops, (unsigned)st->total_ops,
             (unsigned)st->makespan, (unsigned)st->lower_bound, ratio, (float)st->ep_return_milli * 0.001f);
    DrawText(hud, 16, 18, 17, cjssp_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cjssp_render_state(const CJsspState* st) { (void)st; }
#endif

#endif /* PUF_JSSP_RENDER_H */
