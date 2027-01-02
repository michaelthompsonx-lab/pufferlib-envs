#ifndef PUF_AUCTION_RENDER_H
#define PUF_AUCTION_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cauc_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cauc_render_state(const CAucState* st) {
    const int WIN_W = 900;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Combinatorial Spectrum & Ad Auction (C/CUDA)");
        SetTargetFPS(16);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cauc_rgba(14, 16, 26, 255));

    /* Top: 6 Spectrum Bands in 3 Synergy Pairs (0-1, 2-3, 4-5) */
    DrawText("6 SPECTRUM BANDS (SYNERGY PAIRS: 0-1, 2-3, 4-5)", 24, HUD_H + 14, 16, cauc_rgba(255, 218, 92, 255));
    for (int b = 0; b < CAUC_BANDS; b++) {
        int pair = b / 2;
        int bx = 24 + b * 136 + pair * 18;
        int by = HUD_H + 44;
        int active = (b == (int)st->cur_band);
        int held = (st->held_mask >> b) & 1u;

        Color bg = held ? cauc_rgba(42, 138, 92, 255) : cauc_rgba(24, 32, 48, 255);
        DrawRectangleRounded((Rectangle){(float)bx, (float)by, 124.0f, 118.0f}, 0.12f, 4, bg);
        DrawRectangleRoundedLines((Rectangle){(float)bx, (float)by, 124.0f, 118.0f}, 0.12f, 4,
                                  active ? cauc_rgba(255, 224, 62, 255) : cauc_rgba(88, 118, 158, 220));
        char bl[24], cl[24];
        snprintf(bl, sizeof(bl), "BAND %d", b);
        snprintf(cl, sizeof(cl), "Won: %u", (unsigned)st->band_counts[b]);
        DrawText(bl, bx + 24, by + 16, 17, cauc_rgba(248, 250, 255, 255));
        DrawText(cl, bx + 28, by + 50, 15, cauc_rgba(218, 234, 250, 255));
        if (active) DrawText("ON BLOCK", bx + 20, by + 84, 14, cauc_rgba(255, 228, 72, 255));
        else if (held) DrawText("OWNED", bx + 32, by + 84, 14, cauc_rgba(148, 255, 182, 255));
    }

    /* Middle: Active Lot Auction Podium */
    int py = HUD_H + 190;
    DrawRectangleRounded((Rectangle){24.0f, (float)py, 412.0f, 270.0f}, 0.08f, 4, cauc_rgba(20, 26, 40, 255));
    DrawRectangleRoundedLines((Rectangle){24.0f, (float)py, 412.0f, 270.0f}, 0.08f, 4, cauc_rgba(255, 214, 72, 255));
    DrawText("CURRENT LOT VALUATION", 42, py + 16, 17, cauc_rgba(255, 224, 98, 255));
    char lot[224];
    snprintf(lot, sizeof(lot), "Band Category:   #%u\nPrivate Signal:  $%d\nReserve Price:   $%d\nLast Win Price:  $%d\n\nAgent Budget:    $%d / $%d\nTotal Surplus:   $%+d",
             (unsigned)st->cur_band, (int)st->cur_est_val, (int)st->cur_reserve, (int)st->last_win_price,
             (int)st->budget, (int)st->init_budget, (int)st->total_surplus);
    DrawText(lot, 42, py + 52, 18, cauc_rgba(232, 244, 252, 255));

    /* Right: 3 Strategic Rival Bidder Desks */
    int rx = 460;
    DrawRectangleRounded((Rectangle){(float)rx, (float)py, 416.0f, 270.0f}, 0.08f, 4, cauc_rgba(20, 24, 36, 255));
    DrawRectangleRoundedLines((Rectangle){(float)rx, (float)py, 416.0f, 270.0f}, 0.08f, 4, cauc_rgba(128, 152, 198, 255));
    DrawText("RIVAL BIDDER DESKS", rx + 18, py + 16, 17, cauc_rgba(246, 138, 132, 255));
    for (int r = 0; r < CAUC_RIVALS; r++) {
        int ry = py + 58 + r * 66;
        char rb[96];
        snprintf(rb, sizeof(rb), "Rival %d   Budget: $%4d   Last Bid: $%3d",
                 r + 1, (int)st->rival_budget[r], (int)st->rival_last_bid[r]);
        DrawText(rb, rx + 18, ry, 16, cauc_rgba(232, 238, 248, 255));
        float bf = (st->init_budget > 0) ? ((float)st->rival_budget[r] / (float)st->init_budget) : 0.0f;
        if (bf < 0.0f) bf = 0.0f;
        if (bf > 1.0f) bf = 1.0f;
        DrawRectangle(rx + 18, ry + 26, 372, 16, cauc_rgba(28, 34, 48, 255));
        DrawRectangle(rx + 18, ry + 26, (int)(372.0f * bf), 16, cauc_rgba(232, 92, 98, 255));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cauc_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "AUCTION [Scen %u]  Round:%u/%u  Lots:%u  Syn:%u  Surplus:$%+d  Ret:%.2f",
             (unsigned)st->scen_id, (unsigned)st->round, (unsigned)st->max_rounds,
             (unsigned)st->lots_won, (unsigned)st->synergies_hit, (int)st->total_surplus, st->ep_return);
    DrawText(hud, 16, 18, 17, st->won ? cauc_rgba(95, 250, 145, 255) : cauc_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cauc_render_state(const CAucState* st) { (void)st; }
#endif

#endif /* PUF_AUCTION_RENDER_H */
