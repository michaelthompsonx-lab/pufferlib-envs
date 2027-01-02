#ifndef PUF_LOB_RENDER_H
#define PUF_LOB_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color clob_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void clob_render_state(const CLobState* st) {
    const int WIN_W = 900;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Limit Order Book Market Making & Execution (C/CUDA)");
        SetTargetFPS(24);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* REG[4] = {"CALM", "BULL", "BEAR", "FLASH CRASH"};
    uint16_t max_v = 20;
    for (int i = 0; i < CLOB_LEVELS; i++) {
        if (st->bid_vol[i] > max_v) max_v = st->bid_vol[i];
        if (st->ask_vol[i] > max_v) max_v = st->ask_vol[i];
    }

    BeginDrawing();
    ClearBackground(clob_rgba(12, 16, 22, 255));

    int mid_x = WIN_W / 2;
    int top_y = HUD_H + 46;
    int row_h = 34;
    int max_bar = 340;

    DrawText("BID DEPTH (BUY)", 80, HUD_H + 16, 17, clob_rgba(78, 226, 132, 255));
    DrawText("ASK DEPTH (SELL)", mid_x + 120, HUD_H + 16, 17, clob_rgba(246, 88, 92, 255));
    DrawLine(mid_x, top_y - 6, mid_x, top_y + CLOB_LEVELS * row_h, clob_rgba(92, 108, 128, 255));

    for (int i = 0; i < CLOB_LEVELS; i++) {
        int y = top_y + i * row_h;
        int bw = (int)((float)st->bid_vol[i] / (float)max_v * (float)max_bar);
        int aw = (int)((float)st->ask_vol[i] / (float)max_v * (float)max_bar);

        DrawRectangle(mid_x - 36 - bw, y + 4, bw, row_h - 8, clob_rgba(36, 152, 92, 235));
        DrawRectangle(mid_x + 36, y + 4, aw, row_h - 8, clob_rgba(186, 52, 58, 235));

        if (st->my_bid_off == i + 1) {
            DrawRectangleLinesEx((Rectangle){(float)(mid_x - 36 - bw - 2), (float)(y + 3), (float)(bw + 4), (float)(row_h - 6)}, 2.0f, clob_rgba(255, 228, 72, 255));
            DrawText("MY BID", mid_x - 36 - bw - 64, y + 8, 12, clob_rgba(255, 228, 72, 255));
        }
        if (st->my_ask_off == i + 1) {
            DrawRectangleLinesEx((Rectangle){(float)(mid_x + 34), (float)(y + 3), (float)(aw + 4), (float)(row_h - 6)}, 2.0f, clob_rgba(92, 228, 255, 255));
            DrawText("MY ASK", mid_x + 42 + aw, y + 8, 12, clob_rgba(92, 228, 255, 255));
        }

        char lv[16];
        snprintf(lv, sizeof(lv), "L%d", i + 1);
        DrawText(lv, mid_x - 10, y + 8, 14, clob_rgba(200, 214, 230, 255));

        char bv[16], av[16];
        snprintf(bv, sizeof(bv), "%u", (unsigned)st->bid_vol[i]);
        snprintf(av, sizeof(av), "%u", (unsigned)st->ask_vol[i]);
        DrawText(bv, mid_x - 30 - 24, y + 8, 12, clob_rgba(220, 250, 230, 255));
        DrawText(av, mid_x + 42, y + 8, 12, clob_rgba(255, 224, 224, 255));
    }

    /* Bottom Telemetry Bar */
    int by = top_y + CLOB_LEVELS * row_h + 18;
    DrawRectangle(24, by, WIN_W - 48, 86, clob_rgba(18, 24, 34, 255));
    DrawRectangleLines(24, by, WIN_W - 48, 86, clob_rgba(68, 88, 118, 255));
    float equity = st->cash + (float)st->inventory * st->mid_price;
    char l1[224], l2[224];
    snprintf(l1, sizeof(l1), "Mid: %.2f   Fair: %.2f   Regime: %s   Fills: %u   Inventory: %d lots",
             st->mid_price, st->fair_price, REG[st->regime & 3], (unsigned)st->fills, (int)st->inventory);
    snprintf(l2, sizeof(l2), "Cash: %.1f   MtM Equity: %.1f   Hawkes Buy/Sell: %.2f / %.2f",
             st->cash, equity, st->hawkes_buy, st->hawkes_sell);
    DrawText(l1, 40, by + 16, 17, clob_rgba(235, 244, 252, 255));
    DrawText(l2, 40, by + 48, 16, clob_rgba(175, 206, 235, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, clob_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "LIMIT ORDER BOOK [Scen %u]  Tick:%u/%u  Inv:%d  Equity:%.1f  Ret:%.2f",
             (unsigned)st->active_scen, (unsigned)st->tick, (unsigned)st->max_ticks,
             (int)st->inventory, equity, (float)st->ep_return_milli * 0.001f);
    DrawText(hud, 16, 18, 17, clob_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void clob_render_state(const CLobState* st) { (void)st; }
#endif

#endif /* PUF_LOB_RENDER_H */
