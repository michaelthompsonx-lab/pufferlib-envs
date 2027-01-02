#ifndef PUF_SAT_RENDER_H
#define PUF_SAT_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color csat_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void csat_render_state(const CSatState* st) {
    const int WIN_W = 880;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - CDCL SAT / MaxSAT Solver (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(csat_rgba(14, 16, 24, 255));

    /* Variable Assignment Strip (0..num_vars-1) */
    int nv = (st->num_vars <= CSAT_MAX_VARS && st->num_vars > 0) ? (int)st->num_vars : CSAT_MAX_VARS;
    DrawText("VARIABLES (GREEN=TRUE, RED=FALSE, GRAY=OPEN)", 24, HUD_H + 14, 15, csat_rgba(150, 206, 248, 255));
    for (int v = 0; v < nv; v++) {
        int vx = 24 + v * 52;
        int vy = HUD_H + 40;
        int is_t = (st->val_true >> v) & 1u;
        int is_f = (st->val_false >> v) & 1u;
        Color vc = is_t ? csat_rgba(58, 198, 108, 255) : (is_f ? csat_rgba(218, 68, 72, 255) : csat_rgba(46, 54, 72, 255));
        DrawRectangleRounded((Rectangle){(float)vx, (float)vy, 46.0f, 52.0f}, 0.14f, 4, vc);
        char vb[12];
        snprintf(vb, sizeof(vb), "x%d", v);
        DrawText(vb, vx + 12, vy + 8, 14, csat_rgba(248, 250, 255, 255));
        DrawText(is_t ? "T" : (is_f ? "F" : "?"), vx + 18, vy + 28, 16, csat_rgba(14, 18, 24, 255));
    }

    /* Clause Satisfaction Grid (Original 64 + Learned 16 = 80 clauses in 10x8 grid) */
    DrawText("CLAUSE MATRIX (ORIG 0..63 + CDCL LEARNED 64..79)", 24, HUD_H + 114, 15, csat_rgba(255, 218, 92, 255));
    int sat_cnt = 0;
    int tot = (int)st->orig_clauses + (int)st->learned_clauses;
    if (tot > CSAT_MAX_CLAUSES) tot = CSAT_MAX_CLAUSES;
    for (int c = 0; c < CSAT_MAX_CLAUSES; c++) {
        int col = c % 16;
        int row = c / 16;
        int cx = 24 + col * 52;
        int cy = HUD_H + 142 + row * 56;
        int active = (c < (int)st->orig_clauses) || (c >= CSAT_ORIG_CLAUSES && (c - CSAT_ORIG_CLAUSES) < (int)st->learned_clauses);
        if (!active) {
            DrawRectangleLines(cx, cy, 46, 46, csat_rgba(34, 40, 56, 200));
            continue;
        }
        uint16_t pos = st->cl_pos[c];
        uint16_t neg = st->cl_neg[c];
        int sat = ((pos & st->val_true) != 0) || ((neg & st->val_false) != 0);
        uint16_t unassigned_mask = (uint16_t)(~(st->val_true | st->val_false));
        int open_lits = ((pos | neg) & unassigned_mask) != 0;
        if (sat && c < (int)st->orig_clauses) sat_cnt++;

        Color cc = sat ? csat_rgba(52, 186, 102, 255) : (open_lits ? csat_rgba(218, 168, 48, 255) : csat_rgba(226, 56, 62, 255));
        DrawRectangle(cx, cy, 46, 46, cc);
        if (c >= CSAT_ORIG_CLAUSES) {
            DrawRectangleLinesEx((Rectangle){(float)cx, (float)cy, 46.0f, 46.0f}, 2.0f, csat_rgba(88, 224, 255, 255));
        }
        char cb[12];
        snprintf(cb, sizeof(cb), "C%d", c);
        DrawText(cb, cx + 8, cy + 16, 13, csat_rgba(14, 18, 24, 255));
    }

    char foot[224];
    snprintf(foot, sizeof(foot), "Decision Level: %u   Trail: %u/%d   Conflicts: %u   Propagations: %u   Learned: %u   SAT: %d/%u",
             (unsigned)st->dec_level, (unsigned)st->trail_len, nv,
             (unsigned)st->conflicts, (unsigned)st->propagations, (unsigned)st->learned_clauses,
             sat_cnt, (unsigned)st->orig_clauses);
    DrawText(foot, 24, WIN_H - 42, 16, csat_rgba(215, 232, 248, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, csat_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "CDCL SAT [Scen %u]  Step:%u/%u  BestSAT:%u/%u  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->steps, (unsigned)st->max_steps,
             (unsigned)st->best_sat_clauses, (unsigned)st->orig_clauses,
             st->ep_return, st->won ? "  [SOLVED!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? csat_rgba(95, 250, 145, 255) : csat_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void csat_render_state(const CSatState* st) { (void)st; }
#endif

#endif /* PUF_SAT_RENDER_H */
