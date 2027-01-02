#ifndef PUF_BIO_RENDER_H
#define PUF_BIO_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cbio_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cbio_render_state(const CBioState* st) {
    const int WIN_W = 860;
    const int WIN_H = 560;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Bio RL (HP Protein Folding & Eterna RNA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    int is_rna = (st->active_scen == CBIO_SCEN_RNA_HAIRPIN || st->active_scen == CBIO_SCEN_RNA_MULTI);
    int n = (st->len <= CBIO_MAX_LEN) ? (int)st->len : CBIO_MAX_LEN;
    int placed = (st->cur <= (uint8_t)n) ? (int)st->cur : n;

    BeginDrawing();
    ClearBackground(cbio_rgba(14, 18, 28, 255));

    if (!is_rna) {
        /* 2D / 3D HP Protein Lattice Folding */
        int cx = WIN_W / 2;
        int cy = HUD_H + (WIN_H - HUD_H) / 2;
        float sc = 42.0f;
        int sx[CBIO_MAX_LEN], sy[CBIO_MAX_LEN];
        for (int i = 0; i < placed; i++) {
            /* Isometric tilt for Z axis so 3D folds pop clearly */
            sx[i] = cx + (int)((float)st->pos_x[i] * sc + (float)st->pos_z[i] * 18.0f);
            sy[i] = cy - (int)((float)st->pos_y[i] * sc + (float)st->pos_z[i] * 14.0f);
        }
        /* Native H-H topological contacts (non-sequential Manhattan dist == 1) */
        for (int i = 0; i < placed; i++) {
            if (st->seq[i] != 1) continue;
            for (int j = i + 2; j < placed; j++) {
                if (st->seq[j] != 1) continue;
                int d = abs((int)st->pos_x[i] - (int)st->pos_x[j]) +
                        abs((int)st->pos_y[i] - (int)st->pos_y[j]) +
                        abs((int)st->pos_z[i] - (int)st->pos_z[j]);
                if (d == 1) {
                    DrawLineEx((Vector2){(float)sx[i], (float)sy[i]},
                               (Vector2){(float)sx[j], (float)sy[j]}, 3.0f, cbio_rgba(78, 246, 138, 210));
                }
            }
        }
        /* Polymer backbone */
        for (int i = 0; i + 1 < placed; i++) {
            DrawLineEx((Vector2){(float)sx[i], (float)sy[i]},
                       (Vector2){(float)sx[i + 1], (float)sy[i + 1]}, 5.0f, cbio_rgba(192, 206, 226, 255));
        }
        /* Residues */
        for (int i = 0; i < placed; i++) {
            int is_h = (st->seq[i] == 1);
            Color bc = is_h ? cbio_rgba(246, 138, 52, 255) : cbio_rgba(68, 156, 246, 255);
            DrawCircle(sx[i], sy[i], 14.0f, bc);
            DrawCircleLines(sx[i], sy[i], 14.0f, (i == placed - 1) ? cbio_rgba(255, 240, 86, 255) : cbio_rgba(240, 246, 255, 220));
            DrawText(is_h ? "H" : "P", sx[i] - 5, sy[i] - 7, 14, cbio_rgba(14, 18, 24, 255));
        }
        DrawText("Orange=Hydrophobic(H)  Blue=Polar(P)  Green=Native H-H Contact", 24, WIN_H - 32, 15, cbio_rgba(175, 198, 222, 255));
    } else {
        /* Eterna RNA Secondary-Structure Arc Diagram */
        static const char* BNM[5] = {"?", "A", "U", "G", "C"};
        Color bcol[5] = {
            cbio_rgba(74, 82, 98, 255),
            cbio_rgba(242, 204, 54, 255),
            cbio_rgba(68, 156, 248, 255),
            cbio_rgba(238, 76, 82, 255),
            cbio_rgba(72, 212, 112, 255)
        };
        int ox = 56;
        int step = (n > 1) ? ((WIN_W - 112) / (n - 1)) : 32;
        int by = WIN_H - 130;

        /* Base-pair arcs */
        for (int i = 0; i < n; i++) {
            int j = (int)st->pos_x[i];
            if (j > i && j < n) {
                float x0 = (float)(ox + i * step);
                float x1 = (float)(ox + j * step);
                float mx = 0.5f * (x0 + x1);
                float rad = 0.5f * (x1 - x0);
                uint8_t a = st->seq[i], b = st->seq[j];
                Color ac = cbio_rgba(92, 108, 134, 180);
                if ((a == 3 && b == 4) || (a == 4 && b == 3)) ac = cbio_rgba(72, 242, 132, 240);
                else if ((a == 1 && b == 2) || (a == 2 && b == 1)) ac = cbio_rgba(248, 214, 62, 240);
                else if ((a == 3 && b == 2) || (a == 2 && b == 3)) ac = cbio_rgba(78, 218, 246, 240);
                else if (a > 0 && b > 0) ac = cbio_rgba(245, 72, 72, 220);
                DrawRing((Vector2){mx, (float)by}, rad - 2.0f, rad + 2.0f, 180.0f, 360.0f, 28, ac);
            }
        }
        /* Nucleotide sequence */
        for (int i = 0; i < n; i++) {
            int nx = ox + i * step;
            uint8_t b = (st->seq[i] < 5) ? st->seq[i] : 0;
            DrawCircle(nx, by, 14.0f, bcol[b]);
            DrawCircleLines(nx, by, 14.0f, (i == (int)st->cur) ? cbio_rgba(255, 255, 255, 255) : cbio_rgba(22, 26, 36, 255));
            DrawText(BNM[b], nx - 5, by - 7, 14, cbio_rgba(14, 18, 24, 255));
        }
        DrawText("A=Yellow  U=Blue  G=Red  C=Green  |  Arcs: Green=GC(-3) Yellow=AU(-2) Cyan=GU(-1)", 24, WIN_H - 36, 15, cbio_rgba(182, 204, 224, 255));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cbio_rgba(10, 14, 22, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "BIO RL [%s]  Step:%u/%u  Energy:%d  Score:%u  Ret:%.2f%s",
             is_rna ? "Eterna RNA" : "HP Protein", (unsigned)st->cur, (unsigned)st->len,
             (int)st->energy, (unsigned)st->score, (float)st->ep_return_milli * 0.001f,
             st->won ? "  [OPTIMAL!]" : "");
    DrawText(hud, 16, 18, 18, st->won ? cbio_rgba(95, 250, 145, 255) : cbio_rgba(232, 240, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cbio_render_state(const CBioState* st) { (void)st; }
#endif

#endif /* PUF_BIO_RENDER_H */
