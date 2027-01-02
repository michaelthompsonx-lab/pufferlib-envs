#ifndef PUF_DECKBUILDER_RENDER_H
#define PUF_DECKBUILDER_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cdb_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cdb_render_state(const CDeckBuilderState* st) {
    const int WIN_W = 920;
    const int WIN_H = 560;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Balatro & Slay the Spire Deckbuilder (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    int is_sts = (st->task_id == CDB_TASK_STS_IRONCLAD || st->task_id == CDB_TASK_STS_BOSS);

    BeginDrawing();
    ClearBackground(is_sts ? cdb_rgba(24, 18, 28, 255) : cdb_rgba(18, 52, 42, 255));

    if (!is_sts) {
        /* BALATRO */
        static const char* BLIND[3] = {"SMALL BLIND", "BIG BLIND", "BOSS BLIND"};
        static const char* RANKS = "23456789TJQKA";
        static const char* SUITS = "cdhs";

        /* Score vs Target Bar */
        DrawRectangle(28, HUD_H + 18, 360, 108, cdb_rgba(14, 28, 26, 255));
        DrawRectangleLines(28, HUD_H + 18, 360, 108, cdb_rgba(220, 180, 68, 255));
        char bbuf[96];
        snprintf(bbuf, sizeof(bbuf), "ANTE %u  -  %s", (unsigned)st->ante, BLIND[st->blind_idx % 3]);
        DrawText(bbuf, 42, HUD_H + 28, 17, cdb_rgba(255, 214, 84, 255));
        char scb[96];
        snprintf(scb, sizeof(scb), "CHIPS: %d / %d", (int)st->chips_scored, (int)st->chips_target);
        DrawText(scb, 42, HUD_H + 54, 19, cdb_rgba(110, 232, 255, 255));
        float frac = (st->chips_target > 0) ? ((float)st->chips_scored / (float)st->chips_target) : 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        DrawRectangle(42, HUD_H + 86, 330, 22, cdb_rgba(26, 40, 42, 255));
        DrawRectangle(42, HUD_H + 86, (int)(330.0f * frac), 22, cdb_rgba(78, 232, 138, 255));

        /* Jokers Rack */
        DrawText("JOKERS", 420, HUD_H + 18, 15, cdb_rgba(245, 210, 110, 255));
        for (int j = 0; j < CDB_BAL_MAX_JOKERS; j++) {
            int jx = 420 + j * 94;
            int jy = HUD_H + 40;
            if (j < st->n_jokers) {
                DrawRectangleRounded((Rectangle){(float)jx, (float)jy, 82.0f, 86.0f}, 0.14f, 4, cdb_rgba(148, 56, 178, 255));
                DrawRectangleRoundedLines((Rectangle){(float)jx, (float)jy, 82.0f, 86.0f}, 0.14f, 4, cdb_rgba(255, 218, 86, 255));
                char jb[16];
                snprintf(jb, sizeof(jb), "J#%u", (unsigned)st->jokers[j]);
                DrawText(jb, jx + 20, jy + 32, 18, cdb_rgba(255, 245, 210, 255));
            } else {
                DrawRectangleRoundedLines((Rectangle){(float)jx, (float)jy, 82.0f, 86.0f}, 0.14f, 4, cdb_rgba(68, 102, 92, 180));
            }
        }

        /* Status Pills */
        char inf[160];
        snprintf(inf, sizeof(inf), "Hands: %u   Discards: %u   Money: $%d   Phase: %s",
                 (unsigned)st->hands_left, (unsigned)st->discards_left, (int)st->money,
                 st->phase ? "SHOP" : "PLAY");
        DrawText(inf, 32, HUD_H + 150, 18, cdb_rgba(245, 232, 180, 255));

        if (st->phase == 1) {
            DrawText("SHOP OFFERS", 32, HUD_H + 196, 18, cdb_rgba(255, 215, 72, 255));
            for (int i = 0; i < 3; i++) {
                int sx = 32 + i * 180;
                int bought = (st->shop_bought >> i) & 1;
                DrawRectangleRounded((Rectangle){(float)sx, (float)(HUD_H + 228), 156.0f, 94.0f}, 0.14f, 4,
                                     bought ? cdb_rgba(40, 48, 46, 255) : cdb_rgba(58, 92, 142, 255));
                char sb[32];
                snprintf(sb, sizeof(sb), bought ? "SOLD" : "ITEM #%u", (unsigned)st->shop_items[i]);
                DrawText(sb, sx + 30, HUD_H + 266, 18, cdb_rgba(245, 245, 248, 255));
            }
        }

        /* Playing Hand */
        int n = st->hand_size;
        if (n > CDB_BAL_MAX_HAND) n = CDB_BAL_MAX_HAND;
        for (int i = 0; i < n; i++) {
            int sel = (st->selected_mask >> i) & 1;
            int cx = 42 + i * 104;
            int cy = HUD_H + 340 - (sel ? 28 : 0);
            uint8_t card = st->hand[i];
            int r = card % 13;
            int s = (card / 13) & 3;
            Color tc = (s == 1 || s == 2) ? cdb_rgba(216, 42, 48, 255) : cdb_rgba(22, 26, 32, 255);
            DrawRectangleRounded((Rectangle){(float)cx, (float)cy, 88.0f, 126.0f}, 0.14f, 4, cdb_rgba(248, 245, 238, 255));
            DrawRectangleRoundedLines((Rectangle){(float)cx, (float)cy, 88.0f, 126.0f}, 0.14f, 4,
                                      sel ? cdb_rgba(255, 214, 48, 255) : cdb_rgba(32, 36, 42, 255));
            char rs[4] = {RANKS[r], SUITS[s], '\0', '\0'};
            DrawText(rs, cx + 14, cy + 14, 28, tc);
            if (sel) DrawText("SEL", cx + 22, cy + 96, 14, cdb_rgba(218, 142, 18, 255));
        }
    } else {
        /* SLAY THE SPIRE */
        static const char* INTENTS[5] = {"ATTACK", "MULTI-ATK", "ATK+BLK", "BUFF", "DEBUFF"};
        /* Ironclad Hero Box */
        DrawRectangleRounded((Rectangle){48.0f, (float)(HUD_H + 40), 260.0f, 180.0f}, 0.12f, 4, cdb_rgba(52, 28, 38, 255));
        DrawRectangleRoundedLines((Rectangle){48.0f, (float)(HUD_H + 40), 260.0f, 180.0f}, 0.12f, 4, cdb_rgba(235, 92, 92, 255));
        DrawText("IRONCLAD", 72, HUD_H + 56, 22, cdb_rgba(255, 132, 122, 255));
        char hb[96];
        snprintf(hb, sizeof(hb), "HP: %d / %d   BLK: %d", (int)st->sts_hp, (int)st->sts_max_hp, (int)st->sts_block);
        DrawText(hb, 72, HUD_H + 94, 17, cdb_rgba(245, 240, 240, 255));
        float phf = (st->sts_max_hp > 0) ? ((float)st->sts_hp / (float)st->sts_max_hp) : 0.0f;
        if (phf < 0.0f) phf = 0.0f;
        DrawRectangle(72, HUD_H + 122, 210, 16, cdb_rgba(26, 18, 24, 255));
        DrawRectangle(72, HUD_H + 122, (int)(210.0f * phf), 16, cdb_rgba(226, 68, 72, 255));
        char sb[96];
        snprintf(sb, sizeof(sb), "STR:%d  VUL:%u  WK:%u  POT:%u",
                 (int)st->sts_strength, (unsigned)st->sts_vulnerable, (unsigned)st->sts_weak, (unsigned)st->sts_potions);
        DrawText(sb, 72, HUD_H + 154, 14, cdb_rgba(230, 212, 172, 255));

        /* Energy Orb */
        DrawCircle(450, HUD_H + 130, 42.0f, cdb_rgba(238, 152, 42, 255));
        DrawCircleLines(450, HUD_H + 130, 42.0f, cdb_rgba(255, 232, 142, 255));
        char eb[16];
        snprintf(eb, sizeof(eb), "%u/%u", (unsigned)st->sts_energy, (unsigned)st->sts_max_energy);
        DrawText(eb, 426, HUD_H + 118, 24, cdb_rgba(24, 16, 12, 255));
        char flb[48];
        snprintf(flb, sizeof(flb), "FLOOR %u/%u", (unsigned)st->sts_floor, (unsigned)st->sts_max_floors);
        DrawText(flb, 396, HUD_H + 188, 16, cdb_rgba(220, 214, 240, 255));

        /* Enemy Box */
        DrawRectangleRounded((Rectangle){590.0f, (float)(HUD_H + 40), 280.0f, 180.0f}, 0.12f, 4, cdb_rgba(38, 28, 56, 255));
        DrawRectangleRoundedLines((Rectangle){590.0f, (float)(HUD_H + 40), 280.0f, 180.0f}, 0.12f, 4, cdb_rgba(182, 112, 245, 255));
        DrawText("SPIRE FOE", 614, HUD_H + 56, 22, cdb_rgba(218, 165, 255, 255));
        char ehb[96];
        snprintf(ehb, sizeof(ehb), "HP: %d / %d   BLK: %d", (int)st->enemy_hp, (int)st->enemy_max_hp, (int)st->enemy_block);
        DrawText(ehb, 614, HUD_H + 94, 17, cdb_rgba(245, 240, 250, 255));
        float ehf = (st->enemy_max_hp > 0) ? ((float)st->enemy_hp / (float)st->enemy_max_hp) : 0.0f;
        if (ehf < 0.0f) ehf = 0.0f;
        DrawRectangle(614, HUD_H + 122, 230, 16, cdb_rgba(22, 18, 32, 255));
        DrawRectangle(614, HUD_H + 122, (int)(230.0f * ehf), 16, cdb_rgba(196, 76, 232, 255));
        char ib[64];
        snprintf(ib, sizeof(ib), "INTENT: %s (%u)", INTENTS[st->enemy_intent % 5], (unsigned)st->enemy_val);
        DrawText(ib, 614, HUD_H + 154, 16, cdb_rgba(255, 212, 86, 255));

        /* Hand Cards */
        int n = st->hand_size;
        if (n > 8) n = 8;
        for (int i = 0; i < n; i++) {
            int cx = 40 + i * 106;
            int cy = HUD_H + 310;
            DrawRectangleRounded((Rectangle){(float)cx, (float)cy, 94.0f, 134.0f}, 0.14f, 4, cdb_rgba(88, 36, 44, 255));
            DrawRectangleRoundedLines((Rectangle){(float)cx, (float)cy, 94.0f, 134.0f}, 0.14f, 4, cdb_rgba(235, 185, 118, 255));
            char cb[24];
            snprintf(cb, sizeof(cb), "CARD\n #%u", (unsigned)st->hand[i]);
            DrawText(cb, cx + 18, cy + 44, 18, cdb_rgba(252, 240, 224, 255));
        }
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cdb_rgba(12, 14, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "DECKBUILDER [%s]  Step:%u  Score:%d  Ret:%.2f%s",
             cdb_task_name(st->task_id), (unsigned)st->step_count, (int)st->total_score,
             (float)st->ep_return_milli * 0.001f, st->won ? "  [VICTORY!]" : "");
    DrawText(hud, 16, 18, 18, st->won ? cdb_rgba(95, 250, 145, 255) : cdb_rgba(235, 240, 248, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cdb_render_state(const CDeckBuilderState* st) { (void)st; }
#endif

#endif /* PUF_DECKBUILDER_RENDER_H */
