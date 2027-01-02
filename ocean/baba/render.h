#ifndef PUF_BABA_RENDER_H
#define PUF_BABA_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cb_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cb_render_state(const CBabaState* st) {
    const int CELL = 76;
    const int BOARD_W = CB_W * CELL;
    const int SIDE_W = 240;
    const int HUD_H = 56;
    const int WIN_W = BOARD_W + SIDE_W;
    const int WIN_H = CB_H * CELL + HUD_H;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Baba Is You (Bitboard C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* WORD_LBL[13] = {
        "BABA", "FLAG", "WALL", "ROCK", "WATER", "BOX",
        "IS",
        "YOU", "WIN", "STOP", "PUSH", "DEFEAT", "SINK"
    };
    static const char* NOUN_NAME[6] = {"BABA", "FLAG", "WALL", "ROCK", "WATER", "BOX"};
    static const char* PROP_NAME[6] = {"YOU", "WIN", "STOP", "PUSH", "DEFEAT", "SINK"};

    BeginDrawing();
    ClearBackground(cb_rgba(18, 16, 26, 255));

    for (int y = 0; y < CB_H; y++) {
        for (int x = 0; x < CB_W; x++) {
            int px = x * CELL;
            int py = HUD_H + y * CELL;
            uint64_t bit = UINT64_C(1) << (y * CB_W + x);

            Color bg = ((x + y) & 1) ? cb_rgba(26, 24, 38, 255) : cb_rgba(22, 20, 33, 255);
            DrawRectangle(px, py, CELL, CELL, bg);
            DrawRectangleLines(px, py, CELL, CELL, cb_rgba(38, 35, 54, 255));

            /* Physical objects (0..5) */
            if (st->bb[CB_OBJ_WATER] & bit) {
                DrawRectangle(px + 4, py + 4, CELL - 8, CELL - 8, cb_rgba(36, 108, 210, 235));
                DrawLine(px + 12, py + 28, px + 34, py + 24, cb_rgba(120, 195, 255, 220));
                DrawLine(px + 34, py + 48, px + 60, py + 44, cb_rgba(120, 195, 255, 220));
            }
            if (st->bb[CB_OBJ_WALL] & bit) {
                DrawRectangle(px + 3, py + 3, CELL - 6, CELL - 6, cb_rgba(82, 86, 108, 255));
                DrawRectangleLines(px + 6, py + 6, CELL - 12, CELL - 12, cb_rgba(120, 126, 152, 255));
                DrawLine(px + 6, py + CELL / 2, px + CELL - 6, py + CELL / 2, cb_rgba(52, 55, 72, 255));
            }
            if (st->bb[CB_OBJ_BOX] & bit) {
                DrawRectangle(px + 10, py + 10, CELL - 20, CELL - 20, cb_rgba(176, 118, 54, 255));
                DrawRectangleLines(px + 10, py + 10, CELL - 20, CELL - 20, cb_rgba(235, 185, 112, 255));
                DrawLine(px + 12, py + 12, px + CELL - 12, py + CELL - 12, cb_rgba(120, 74, 30, 255));
            }
            if (st->bb[CB_OBJ_ROCK] & bit) {
                DrawCircle(px + CELL / 2, py + CELL / 2, 24.0f, cb_rgba(155, 134, 96, 255));
                DrawCircle(px + CELL / 2 - 6, py + CELL / 2 - 6, 8.0f, cb_rgba(198, 178, 138, 255));
            }
            if (st->bb[CB_OBJ_FLAG] & bit) {
                DrawRectangle(px + 22, py + 14, 5, CELL - 26, cb_rgba(220, 200, 140, 255));
                DrawTriangle(
                    (Vector2){(float)(px + 27), (float)(py + 15)},
                    (Vector2){(float)(px + 27), (float)(py + 44)},
                    (Vector2){(float)(px + 60), (float)(py + 29)},
                    cb_rgba(255, 215, 48, 255));
            }
            if (st->bb[CB_OBJ_BABA] & bit) {
                DrawCircle(px + CELL / 2, py + CELL / 2 + 4, 21.0f, cb_rgba(248, 242, 248, 255));
                DrawRectangle(px + CELL / 2 - 14, py + 12, 9, 20, cb_rgba(248, 242, 248, 255));
                DrawRectangle(px + CELL / 2 + 5, py + 12, 9, 20, cb_rgba(248, 242, 248, 255));
                DrawCircle(px + CELL / 2 - 7, py + CELL / 2 + 2, 3.5f, cb_rgba(220, 62, 110, 255));
                DrawCircle(px + CELL / 2 + 7, py + CELL / 2 + 2, 3.5f, cb_rgba(220, 62, 110, 255));
            }

            /* Highlight YOU / WIN objects */
            for (int n = 0; n < CB_NUM_NOUNS; n++) {
                if (st->bb[n] & bit) {
                    if (st->prop[n] & CB_PROP_YOU)
                        DrawRectangleLinesEx((Rectangle){(float)(px + 2), (float)(py + 2), (float)(CELL - 4), (float)(CELL - 4)}, 3.0f, cb_rgba(255, 92, 168, 255));
                    if (st->prop[n] & CB_PROP_WIN)
                        DrawRectangleLinesEx((Rectangle){(float)(px + 5), (float)(py + 5), (float)(CELL - 10), (float)(CELL - 10)}, 2.0f, cb_rgba(255, 224, 64, 255));
                }
            }

            /* Text blocks (6..18) */
            for (int l = CB_TXT_BABA; l <= CB_TXT_SINK; l++) {
                if (st->bb[l] & bit) {
                    Color tc;
                    if (l <= CB_TXT_BOX) tc = cb_rgba(218, 72, 128, 255);
                    else if (l == CB_TXT_IS) tc = cb_rgba(235, 235, 245, 255);
                    else if (l == CB_TXT_WIN) tc = cb_rgba(240, 195, 36, 255);
                    else if (l == CB_TXT_YOU) tc = cb_rgba(235, 78, 155, 255);
                    else if (l == CB_TXT_DEFEAT) tc = cb_rgba(220, 56, 56, 255);
                    else if (l == CB_TXT_SINK) tc = cb_rgba(52, 165, 235, 255);
                    else tc = cb_rgba(92, 196, 118, 255);

                    DrawRectangleRounded((Rectangle){(float)(px + 6), (float)(py + 12), (float)(CELL - 12), (float)(CELL - 24)}, 0.22f, 4, cb_rgba(14, 12, 22, 240));
                    DrawRectangleRoundedLines((Rectangle){(float)(px + 6), (float)(py + 12), (float)(CELL - 12), (float)(CELL - 24)}, 0.22f, 4, tc);
                    const char* lbl = WORD_LBL[l - CB_TXT_BABA];
                    int fs = (l == CB_TXT_DEFEAT || l == CB_TXT_WATER) ? 14 : 16;
                    int tw = MeasureText(lbl, fs);
                    DrawText(lbl, px + (CELL - tw) / 2, py + (CELL - fs) / 2, fs, tc);
                }
            }
        }
    }

    /* Sidebar: Active Rules */
    DrawRectangle(BOARD_W, HUD_H, SIDE_W, WIN_H - HUD_H, cb_rgba(22, 20, 34, 255));
    DrawLine(BOARD_W, HUD_H, BOARD_W, WIN_H, cb_rgba(68, 64, 96, 255));
    DrawText("ACTIVE RULES", BOARD_W + 16, HUD_H + 16, 18, cb_rgba(245, 215, 90, 255));
    int ry = HUD_H + 48;
    for (int n = 0; n < CB_NUM_NOUNS; n++) {
        for (int p = 0; p < CB_NUM_PROPS; p++) {
            if (st->prop[n] & (1u << p)) {
                char rbuf[64];
                snprintf(rbuf, sizeof(rbuf), "%s IS %s", NOUN_NAME[n], PROP_NAME[p]);
                DrawText(rbuf, BOARD_W + 16, ry, 16, cb_rgba(225, 232, 250, 255));
                ry += 24;
            }
        }
    }
    if (st->sokoban_mode) {
        DrawText("MODE: SOKOBAN", BOARD_W + 16, ry + 12, 16, cb_rgba(110, 225, 160, 255));
    }

    /* Top HUD */
    DrawRectangle(0, 0, WIN_W, HUD_H, cb_rgba(14, 12, 22, 255));
    DrawLine(0, HUD_H - 1, WIN_W, HUD_H - 1, cb_rgba(68, 64, 96, 255));
    char hud[192];
    snprintf(hud, sizeof(hud), "BABA IS YOU [%s]  Step:%u/%u  Rules:%u  Ret:%.2f%s",
             cb_task_name(st->task_id), (unsigned)st->step_count, (unsigned)st->max_steps,
             (unsigned)st->n_rules, st->ep_return, st->success ? "  [WIN!]" : "");
    DrawText(hud, 16, 18, 18, st->success ? cb_rgba(100, 255, 140, 255) : cb_rgba(235, 238, 248, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cb_render_state(const CBabaState* st) { (void)st; }
#endif

#endif /* PUF_BABA_RENDER_H */
