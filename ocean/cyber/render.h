#ifndef PUF_CYBER_RENDER_H
#define PUF_CYBER_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color ccyb_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void ccyb_render_state(const CCybState* st) {
    const int WIN_W = 920;
    const int WIN_H = 560;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - CybORG / CAGE-2 Cyber Defense (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* HNAME[CCYB_HOSTS] = {
        "User0", "User1", "User2", "User3", "User4",
        "Ent0", "Ent1", "Ent2", "Defender",
        "Op_H0", "Op_H1", "Op_H2", "Op_Server0"
    };
    static const char* COMP_LBL[5] = {"CLEAN", "SCAN", "USER", "ROOT", "IMPACT"};

    BeginDrawing();
    ClearBackground(ccyb_rgba(12, 16, 24, 255));

    /* 3 Subnets */
    const char* sub_t[3] = {"SUBNET 0: USER NETWORK", "SUBNET 1: ENTERPRISE DMZ", "SUBNET 2: OPERATIONAL OT (CROWN JEWEL)"};
    int sub_start[3] = {0, 5, 9};
    int sub_cnt[3] = {5, 4, 4};

    for (int s = 0; s < 3; s++) {
        int sy = HUD_H + 18 + s * 162;
        DrawRectangleRounded((Rectangle){20.0f, (float)sy, (float)(WIN_W - 40), 146.0f}, 0.08f, 4, ccyb_rgba(20, 26, 38, 255));
        DrawRectangleRoundedLines((Rectangle){20.0f, (float)sy, (float)(WIN_W - 40), 146.0f}, 0.08f, 4,
                                  (s == 2) ? ccyb_rgba(218, 168, 62, 220) : ccyb_rgba(68, 92, 128, 220));
        DrawText(sub_t[s], 34, sy + 10, 15, (s == 2) ? ccyb_rgba(255, 214, 92, 255) : ccyb_rgba(155, 195, 235, 255));

        int cnt = sub_cnt[s];
        int bw = (WIN_W - 96 - (cnt - 1) * 16) / cnt;
        for (int k = 0; k < cnt; k++) {
            int h = sub_start[s] + k;
            int hx = 38 + k * (bw + 16);
            int hy = sy + 36;
            uint8_t c = st->comp[h];
            Color bg = ccyb_rgba(32, 92, 64, 255);
            if (c == CCYB_SCANNED) bg = ccyb_rgba(116, 108, 42, 255);
            else if (c == CCYB_USER) bg = ccyb_rgba(186, 106, 36, 255);
            else if (c == CCYB_ROOT) bg = ccyb_rgba(196, 52, 56, 255);
            else if (c >= CCYB_IMPACT) bg = ccyb_rgba(232, 28, 92, 255);

            DrawRectangleRounded((Rectangle){(float)hx, (float)hy, (float)bw, 96.0f}, 0.12f, 4, bg);
            if (h == (int)st->red_host) {
                DrawRectangleLinesEx((Rectangle){(float)(hx - 3), (float)(hy - 3), (float)(bw + 6), 102.0f}, 3.0f, ccyb_rgba(255, 68, 68, 255));
            }
            DrawText(HNAME[h], hx + 10, hy + 8, 16, ccyb_rgba(248, 250, 255, 255));
            DrawText(COMP_LBL[c < 5 ? c : 4], hx + 10, hy + 32, 14, ccyb_rgba(255, 240, 210, 255));
            char bdg[64];
            snprintf(bdg, sizeof(bdg), "IDS:%u  Dec:%u%s",
                     (unsigned)st->obs_alert[h], (unsigned)st->decoy[h], st->hardened[h] ? "  [P]" : "");
            DrawText(bdg, hx + 10, hy + 56, 12, ccyb_rgba(215, 236, 250, 230));
            if (st->restore_cd[h] > 0) {
                DrawText("RESTORING", hx + 10, hy + 76, 11, ccyb_rgba(255, 232, 110, 255));
            }
        }
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, ccyb_rgba(10, 14, 20, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "CYBORG CAGE-2 [Scen %u]  Tick:%u/%u  Impacts:%u  Restores:%u  Ret:%.2f%s",
             (unsigned)st->active_scen, (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->impacts, (unsigned)st->restores,
             (float)st->ep_return_milli * 0.001f, st->won ? "  [DEFENDED!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? ccyb_rgba(95, 250, 145, 255) : ccyb_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void ccyb_render_state(const CCybState* st) { (void)st; }
#endif

#endif /* PUF_CYBER_RENDER_H */
