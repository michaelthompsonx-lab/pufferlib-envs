#ifndef PUF_CHEM_RENDER_H
#define PUF_CHEM_RENDER_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cchem_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cchem_render_state(const CChemState* st) {
    const int WIN_W = 840;
    const int WIN_H = 580;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Molecular Graph Drug Design (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* EL_SYM[6] = {"C", "N", "O", "F", "S", "Cl"};
    Color el_col[6] = {
        cchem_rgba(92, 100, 114, 255),  /* C */
        cchem_rgba(68, 142, 248, 255),  /* N */
        cchem_rgba(238, 68, 74, 255),   /* O */
        cchem_rgba(128, 232, 72, 255),  /* F */
        cchem_rgba(246, 208, 52, 255),  /* S */
        cchem_rgba(52, 204, 128, 255)   /* Cl */
    };

    int n = (st->num_atoms <= CCHEM_MAX_ATOMS) ? (int)st->num_atoms : CCHEM_MAX_ATOMS;
    float cx = 330.0f, cy = (float)HUD_H + 255.0f;
    float ax[CCHEM_MAX_ATOMS], ay[CCHEM_MAX_ATOMS];
    for (int i = 0; i < n; i++) {
        if (n <= 1) { ax[i] = cx; ay[i] = cy; }
        else {
            float rad = (i < 6) ? 102.0f : 194.0f;
            float cnt = (i < 6) ? (float)(n < 6 ? n : 6) : (float)(n - 6);
            float idx = (i < 6) ? (float)i : (float)(i - 6);
            float ang = -1.570796f + idx * (6.2831853f / cnt) + ((i >= 6) ? 0.35f : 0.0f);
            ax[i] = cx + cosf(ang) * rad;
            ay[i] = cy + sinf(ang) * rad;
        }
    }

    BeginDrawing();
    ClearBackground(cchem_rgba(14, 18, 26, 255));

    /* Chemical Bonds (single / double / triple) */
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            uint8_t ord = st->bond[i][j];
            if (ord == 0) continue;
            float dx = ax[j] - ax[i], dy = ay[j] - ay[i];
            float len = sqrtf(dx * dx + dy * dy);
            if (len < 1.0f) len = 1.0f;
            float nx = -dy / len * 5.0f, ny = dx / len * 5.0f;
            if (ord == 1) {
                DrawLineEx((Vector2){ax[i], ay[i]}, (Vector2){ax[j], ay[j]}, 4.0f, cchem_rgba(186, 202, 224, 255));
            } else if (ord == 2) {
                DrawLineEx((Vector2){ax[i] + nx, ay[i] + ny}, (Vector2){ax[j] + nx, ay[j] + ny}, 3.0f, cchem_rgba(110, 224, 255, 255));
                DrawLineEx((Vector2){ax[i] - nx, ay[i] - ny}, (Vector2){ax[j] - nx, ay[j] - ny}, 3.0f, cchem_rgba(110, 224, 255, 255));
            } else {
                DrawLineEx((Vector2){ax[i], ay[i]}, (Vector2){ax[j], ay[j]}, 2.5f, cchem_rgba(255, 214, 84, 255));
                DrawLineEx((Vector2){ax[i] + nx * 1.4f, ay[i] + ny * 1.4f}, (Vector2){ax[j] + nx * 1.4f, ay[j] + ny * 1.4f}, 2.5f, cchem_rgba(255, 214, 84, 255));
                DrawLineEx((Vector2){ax[i] - nx * 1.4f, ay[i] - ny * 1.4f}, (Vector2){ax[j] - nx * 1.4f, ay[j] - ny * 1.4f}, 2.5f, cchem_rgba(255, 214, 84, 255));
            }
        }
    }

    /* Atoms */
    for (int i = 0; i < n; i++) {
        uint8_t el = st->atom_type[i] % 6;
        if (i == (int)st->focus) {
            DrawCircleLines((int)ax[i], (int)ay[i], 25.0f, cchem_rgba(255, 232, 76, 255));
        }
        DrawCircle((int)ax[i], (int)ay[i], 20.0f, el_col[el]);
        DrawCircleLines((int)ax[i], (int)ay[i], 20.0f, cchem_rgba(235, 245, 255, 235));
        int tw = MeasureText(EL_SYM[el], 18);
        DrawText(EL_SYM[el], (int)ax[i] - tw / 2, (int)ay[i] - 9, 18, cchem_rgba(14, 18, 24, 255));
    }

    /* Right Telemetry */
    int sx = 600;
    DrawRectangle(sx, HUD_H + 16, 224, WIN_H - HUD_H - 32, cchem_rgba(18, 24, 36, 255));
    DrawRectangleLines(sx, HUD_H + 16, 224, WIN_H - HUD_H - 32, cchem_rgba(68, 92, 128, 255));
    DrawText("MOLECULAR PROPS", sx + 14, HUD_H + 28, 16, cchem_rgba(128, 222, 255, 255));
    char info[200];
    snprintf(info, sizeof(info), "Atoms: %d / %d\nFocus: #%u\n5-Rings: %u\n6-Rings: %u\nScore: %.3f\nBest:  %.3f",
             n, CCHEM_MAX_ATOMS, (unsigned)st->focus, (unsigned)st->rings5, (unsigned)st->rings6,
             (float)st->cur_score_x1000 * 0.001f, (float)st->best_score_x1000 * 0.001f);
    DrawText(info, sx + 14, HUD_H + 64, 17, cchem_rgba(230, 240, 252, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, cchem_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "CHEM DRUG DESIGN [Scen %u]  Step:%u/%u  Score:%.3f  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->steps, (unsigned)st->max_steps,
             (float)st->cur_score_x1000 * 0.001f, st->ep_return, st->won ? "  [HIT!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? cchem_rgba(95, 250, 145, 255) : cchem_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cchem_render_state(const CChemState* st) { (void)st; }
#endif

#endif /* PUF_CHEM_RENDER_H */
