#ifndef PUF_COMPILER_RENDER_H
#define PUF_COMPILER_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color ccomp_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void ccomp_render_state(const CCompState* st) {
    const int WIN_W = 880;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - CompilerGym LLVM Phase-Ordering (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(ccomp_rgba(14, 16, 24, 255));

    const char* lbl[8] = {"ALU Ops", "Loads", "Stores", "Allocas", "Branches", "Calls", "Dead Ops", "Loop Inv"};
    int vals[8] = {st->ir_alu, st->ir_loads, st->ir_stores, st->ir_allocas, st->ir_branches, st->ir_calls, st->ir_dead, st->ir_invariant};
    Color cols[8] = {
        ccomp_rgba(72, 178, 248, 255), ccomp_rgba(88, 224, 172, 255),
        ccomp_rgba(246, 178, 68, 255), ccomp_rgba(242, 92, 96, 255),
        ccomp_rgba(192, 118, 248, 255), ccomp_rgba(248, 128, 172, 255),
        ccomp_rgba(132, 140, 156, 255), ccomp_rgba(246, 218, 72, 255)
    };
    int maxv = 20;
    for (int i = 0; i < 8; i++) if (vals[i] > maxv) maxv = vals[i];

    DrawText("SSA IR INSTRUCTION PROFILE", 28, HUD_H + 18, 17, ccomp_rgba(128, 218, 255, 255));
    for (int i = 0; i < 8; i++) {
        int y = HUD_H + 52 + i * 44;
        DrawText(lbl[i], 28, y + 6, 15, ccomp_rgba(220, 232, 246, 255));
        DrawRectangle(136, y + 2, 340, 26, ccomp_rgba(24, 30, 42, 255));
        int bw = (int)((float)(vals[i] > 0 ? vals[i] : 0) / (float)maxv * 340.0f);
        DrawRectangle(136, y + 4, bw, 22, cols[i]);
        char vb[16];
        snprintf(vb, sizeof(vb), "%d", vals[i]);
        DrawText(vb, 486, y + 6, 15, cols[i]);
    }

    /* Right Telemetry Panel */
    int sx = 544;
    DrawRectangle(sx, HUD_H + 18, 312, 420, ccomp_rgba(20, 24, 36, 255));
    DrawRectangleLines(sx, HUD_H + 18, 312, 420, ccomp_rgba(72, 96, 134, 255));
    DrawText("HARDWARE & PASS STATUS", sx + 16, HUD_H + 32, 16, ccomp_rgba(255, 218, 92, 255));

    float speedup = (st->cur_cost > 0) ? ((float)st->init_cost / (float)st->cur_cost) : 1.0f;
    char sp[96];
    snprintf(sp, sizeof(sp), "Speedup: %.2fx\nCost: %d -> %d (Best %d)", speedup, st->init_cost, st->cur_cost, st->best_cost);
    DrawText(sp, sx + 16, HUD_H + 66, 17, ccomp_rgba(92, 246, 148, 255));

    /* Register Pressure Gauge */
    DrawText("Register Pressure (16 GPRs)", sx + 16, HUD_H + 132, 14, ccomp_rgba(218, 228, 242, 255));
    DrawRectangle(sx + 16, HUD_H + 154, 276, 22, ccomp_rgba(30, 36, 50, 255));
    float rf = (float)st->reg_pressure / 32.0f;
    if (rf > 1.0f) rf = 1.0f;
    DrawRectangle(sx + 16, HUD_H + 154, (int)(276.0f * rf), 22, (st->reg_pressure > 16) ? ccomp_rgba(246, 68, 72, 255) : ccomp_rgba(78, 224, 138, 255));
    DrawLine(sx + 16 + 138, HUD_H + 150, sx + 16 + 138, HUD_H + 180, ccomp_rgba(255, 232, 86, 255));

    /* L1 Miss Rate */
    DrawText("L1 Cache Miss Rate", sx + 16, HUD_H + 194, 14, ccomp_rgba(218, 228, 242, 255));
    DrawRectangle(sx + 16, HUD_H + 216, 276, 22, ccomp_rgba(30, 36, 50, 255));
    float lf = (float)st->l1_miss_pct / 1000.0f;
    if (lf > 1.0f) lf = 1.0f;
    DrawRectangle(sx + 16, HUD_H + 216, (int)(276.0f * lf), 22, ccomp_rgba(246, 152, 58, 255));

    char hw[128];
    snprintf(hw, sizeof(hw), "SIMD Width: %dx    Unroll: %dx\nSSA:%u  Tiled:%u  Fused:%u  LCSSA:%u",
             st->simd_width, st->unroll_factor,
             (unsigned)st->is_ssa, (unsigned)st->is_tiled, (unsigned)st->is_fused, (unsigned)st->is_lcssa);
    DrawText(hw, sx + 16, HUD_H + 266, 16, ccomp_rgba(195, 222, 248, 255));

    /* 20-Pass Bitmask LEDs */
    DrawText("LLVM Passes Applied (0..19):", sx + 16, HUD_H + 332, 13, ccomp_rgba(182, 198, 218, 255));
    for (int p = 0; p < 20; p++) {
        int px = sx + 16 + (p % 10) * 28;
        int py = HUD_H + 356 + (p / 10) * 28;
        int on = (st->pass_applied >> p) & 1u;
        DrawRectangle(px, py, 22, 22, on ? ccomp_rgba(72, 218, 132, 255) : ccomp_rgba(32, 38, 52, 255));
        char pb[8];
        snprintf(pb, sizeof(pb), "%d", p);
        DrawText(pb, px + 4, py + 5, 10, on ? ccomp_rgba(12, 18, 22, 255) : ccomp_rgba(145, 160, 182, 255));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, ccomp_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "COMPILERGYM [Scen %u]  Pass:%u/%u  Speedup:%.2fx  Ret:%.2f%s",
             (unsigned)st->active_scen, (unsigned)st->step, (unsigned)st->max_steps,
             speedup, (float)st->ep_return_milli * 0.001f, st->won ? "  [TARGET HIT!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? ccomp_rgba(95, 250, 145, 255) : ccomp_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void ccomp_render_state(const CCompState* st) { (void)st; }
#endif

#endif /* PUF_COMPILER_RENDER_H */
