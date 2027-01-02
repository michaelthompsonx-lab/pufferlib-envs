#ifndef PUF_SUPPLY_RENDER_H
#define PUF_SUPPLY_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color csup_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void csup_render_state(const CSupState* st) {
    const int WIN_W = 940;
    const int WIN_H = 540;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Multi-Echelon Supply Chain (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* STAGE[4] = {"RETAILER", "WHOLESALER", "DISTRIBUTOR", "FACTORY"};
    static const char* PRICE[3] = {"NORMAL", "PROMO (-15%)", "SURGE (+25%)"};

    BeginDrawing();
    ClearBackground(csup_rgba(14, 18, 26, 255));

    /* Draw Factory(3) -> Distributor(2) -> Wholesaler(1) -> Retailer(0) left-to-right */
    for (int col = 0; col < CSUP_STAGES; col++) {
        int s = 3 - col;
        int bx = 26 + col * 228;
        int by = HUD_H + 34;
        int active = (s == (int)st->cur_stage);
        int disr = (st->disrupted_ticks[s] > 0);

        DrawRectangleRounded((Rectangle){(float)bx, (float)by, 198.0f, 336.0f}, 0.08f, 4,
                             disr ? csup_rgba(68, 24, 28, 255) : csup_rgba(20, 26, 38, 255));
        DrawRectangleRoundedLines((Rectangle){(float)bx, (float)by, 198.0f, 336.0f}, 0.08f, 4,
                                  active ? csup_rgba(255, 224, 72, 255) : (disr ? csup_rgba(246, 72, 72, 255) : csup_rgba(72, 108, 152, 255)));

        DrawText(STAGE[s], bx + 14, by + 12, 16, active ? csup_rgba(255, 228, 86, 255) : csup_rgba(140, 212, 255, 255));
        if (disr) DrawText("DISRUPTED!", bx + 14, by + 34, 13, csup_rgba(255, 92, 92, 255));

        /* Inventory Bar */
        float invf = (float)st->inv[s] / 60.0f;
        if (invf > 1.0f) invf = 1.0f;
        if (invf < 0.0f) invf = 0.0f;
        char ib[48];
        snprintf(ib, sizeof(ib), "Inv: %d", (int)st->inv[s]);
        DrawText(ib, bx + 14, by + 60, 15, csup_rgba(92, 232, 148, 255));
        DrawRectangle(bx + 14, by + 82, 170, 20, csup_rgba(28, 36, 48, 255));
        DrawRectangle(bx + 14, by + 82, (int)(170.0f * invf), 20, csup_rgba(68, 206, 128, 255));

        /* Backlog Bar */
        float blf = (float)st->backlog[s] / 40.0f;
        if (blf > 1.0f) blf = 1.0f;
        if (blf < 0.0f) blf = 0.0f;
        char bb[48];
        snprintf(bb, sizeof(bb), "Backlog: %d", (int)st->backlog[s]);
        DrawText(bb, bx + 14, by + 114, 15, csup_rgba(248, 108, 108, 255));
        DrawRectangle(bx + 14, by + 136, 170, 18, csup_rgba(28, 36, 48, 255));
        DrawRectangle(bx + 14, by + 136, (int)(170.0f * blf), 18, csup_rgba(238, 76, 78, 255));

        /* In-Transit Pipeline */
        DrawText("Pipeline:", bx + 14, by + 168, 13, csup_rgba(182, 204, 228, 255));
        for (int k = 0; k < CSUP_MAX_LEAD; k++) {
            int px = bx + 14 + k * 42;
            DrawRectangle(px, by + 188, 36, 30, csup_rgba(32, 48, 72, 255));
            char pb[12];
            snprintf(pb, sizeof(pb), "%d", (int)st->pipe[s][k]);
            DrawText(pb, px + 8, by + 196, 13, csup_rgba(130, 222, 255, 255));
        }

        char lo[96];
        snprintf(lo, sizeof(lo), "Last Order: %d\nLead Time: %u\nFresh/Mid/Exp:\n %d / %d / %d",
                 (int)st->last_order[s], (unsigned)st->lead_time[s],
                 (int)st->age[s][0], (int)st->age[s][1], (int)st->age[s][2]);
        DrawText(lo, bx + 14, by + 232, 14, csup_rgba(218, 232, 246, 255));

        if (col < 3) {
            DrawText("->", bx + 204, by + 150, 20, csup_rgba(128, 198, 242, 255));
        }
    }

    /* Bottom KPI Strip */
    int ky = HUD_H + 392;
    DrawRectangle(26, ky, WIN_W - 52, 74, csup_rgba(18, 24, 34, 255));
    DrawRectangleLines(26, ky, WIN_W - 52, 74, csup_rgba(68, 92, 128, 255));
    char kpi[256];
    snprintf(kpi, sizeof(kpi), "Demand: %d (Prev %d)   Pricing: %s   Sales: %u / %u   Lost: %u   Spoiled: %u   Profit: $%.2f",
             (int)st->last_demand, (int)st->prev_demand, PRICE[st->price_mode % 3],
             (unsigned)st->total_sales, (unsigned)st->total_demand,
             (unsigned)st->total_lost, (unsigned)st->total_spoil, (float)st->profit_cents * 0.01f);
    DrawText(kpi, 40, ky + 26, 16, csup_rgba(232, 244, 252, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, csup_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "SUPPLY CHAIN [Scen %u]  Tick:%u/%u  Profit:$%.1f  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->tick, (unsigned)st->max_ticks,
             (float)st->profit_cents * 0.01f, st->ep_return, st->won ? "  [PROFITABLE!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? csup_rgba(95, 250, 145, 255) : csup_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void csup_render_state(const CSupState* st) { (void)st; }
#endif

#endif /* PUF_SUPPLY_RENDER_H */
