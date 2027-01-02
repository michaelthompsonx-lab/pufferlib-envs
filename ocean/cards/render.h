#ifndef PUF_CARDS_RENDER_H
#define PUF_CARDS_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cc_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void cc_draw_poker_card(int x, int y, int w, int h, uint8_t card, int face_up, int game_id) {
    Rectangle rec = {(float)x, (float)y, (float)w, (float)h};
    if (!face_up) {
        DrawRectangleRounded(rec, 0.14f, 4, cc_rgba(44, 72, 148, 255));
        DrawRectangleRoundedLines(rec, 0.14f, 4, cc_rgba(210, 224, 248, 255));
        DrawRectangle(x + 8, y + 8, w - 16, h - 16, cc_rgba(62, 96, 186, 255));
        return;
    }
    DrawRectangleRounded(rec, 0.14f, 4, cc_rgba(248, 246, 240, 255));
    DrawRectangleRoundedLines(rec, 0.14f, 4, cc_rgba(32, 36, 44, 255));
    static const char* RANKS = "23456789TJQKA";
    static const char* SUITS = "cdhs";
    char rbuf[8] = "?";
    char sbuf[4] = "";
    Color tc = cc_rgba(24, 26, 32, 255);
    if (game_id == CC_GAME_KUHN) {
        const char* kr[3] = {"J", "Q", "K"};
        snprintf(rbuf, sizeof(rbuf), "%s", kr[card % 3]);
        tc = (card % 3 == 2) ? cc_rgba(206, 38, 46, 255) : cc_rgba(26, 28, 34, 255);
    } else if (game_id == CC_GAME_LEDUC) {
        const char* lr[3] = {"J", "Q", "K"};
        snprintf(rbuf, sizeof(rbuf), "%s", lr[(card / 2) % 3]);
        snprintf(sbuf, sizeof(sbuf), "%s", (card & 1) ? "h" : "s");
        tc = (card & 1) ? cc_rgba(206, 38, 46, 255) : cc_rgba(26, 28, 34, 255);
    } else {
        int r = (card % 13);
        int s = (card / 13) & 3;
        rbuf[0] = RANKS[r]; rbuf[1] = '\0';
        sbuf[0] = SUITS[s]; sbuf[1] = '\0';
        if (s == 1 || s == 2) tc = cc_rgba(206, 38, 46, 255);
    }
    DrawText(rbuf, x + 8, y + 6, 22, tc);
    if (sbuf[0]) DrawText(sbuf, x + w - 20, y + h - 28, 22, tc);
}

static inline Color cc_han_col(int c) {
    static const unsigned char pal[5][3] = {
        {238, 72, 72}, {245, 206, 54}, {74, 212, 108}, {68, 152, 248}, {240, 242, 248}
    };
    int k = (c >= 0 && c < 5) ? c : 0;
    return cc_rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}

static inline void cc_render_state(const CCardsState* st) {
    const int WIN_W = 860;
    const int WIN_H = 560;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Card Games (Kuhn / Leduc / NLHE / Hanabi)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cc_rgba(18, 68, 44, 255));
    DrawRectangleLinesEx((Rectangle){18.0f, (float)(HUD_H + 10), (float)(WIN_W - 36), (float)(WIN_H - HUD_H - 26)}, 4.0f, cc_rgba(142, 108, 52, 255));

    if (st->game_id == CC_GAME_HANABI) {
        /* Fireworks piles */
        DrawText("FIREWORKS", 36, HUD_H + 22, 16, cc_rgba(235, 242, 232, 255));
        for (int c = 0; c < 5; c++) {
            int fx = 160 + c * 116;
            int fy = HUD_H + 20;
            Color fc = cc_han_col(c);
            DrawRectangleRounded((Rectangle){(float)fx, (float)fy, 92.0f, 112.0f}, 0.14f, 4, cc_rgba(16, 44, 30, 255));
            DrawRectangleRoundedLines((Rectangle){(float)fx, (float)fy, 92.0f, 112.0f}, 0.14f, 4, fc);
            char fb[8];
            snprintf(fb, sizeof(fb), "%u", (unsigned)st->fireworks[c]);
            DrawText(fb, fx + 34, fy + 38, 38, fc);
        }
        /* Info & Life tokens */
        int ty = HUD_H + 150;
        DrawText("INFO:", 36, ty, 16, cc_rgba(160, 218, 255, 255));
        for (int i = 0; i < CC_HAN_MAX_INFO; i++) {
            DrawCircle(110 + i * 26, ty + 8, 9.0f, (i < st->info_tokens) ? cc_rgba(68, 178, 255, 255) : cc_rgba(32, 54, 48, 255));
        }
        DrawText("LIFE:", 360, ty, 16, cc_rgba(255, 160, 160, 255));
        for (int i = 0; i < CC_HAN_MAX_LIFE; i++) {
            DrawCircle(430 + i * 28, ty + 8, 10.0f, (i < st->life_tokens) ? cc_rgba(245, 68, 72, 255) : cc_rgba(54, 36, 36, 255));
        }
        char dk[48];
        snprintf(dk, sizeof(dk), "DECK LEFT: %d", CC_HAN_DECK_SIZE - (int)st->deck_pos);
        DrawText(dk, 560, ty, 16, cc_rgba(240, 240, 220, 255));

        /* Both Players' Hands */
        for (int p = 0; p < 2; p++) {
            int hy = HUD_H + 204 + p * 145;
            char pl[32];
            snprintf(pl, sizeof(pl), "PLAYER %d%s", p, (p == st->cur_player) ? " [TURN]" : "");
            DrawText(pl, 36, hy + 42, 16, (p == st->cur_player) ? cc_rgba(255, 232, 86, 255) : cc_rgba(220, 235, 225, 255));
            for (int s = 0; s < CC_HAN_HAND_SIZE; s++) {
                int cx = 185 + s * 116;
                uint8_t card = st->hand[p][s];
                if (card == 255) continue;
                int col = card / 5;
                int rnk = (card % 5) + 1;
                Color cc = cc_han_col(col);
                DrawRectangleRounded((Rectangle){(float)cx, (float)hy, 92.0f, 114.0f}, 0.14f, 4, cc);
                DrawRectangleRoundedLines((Rectangle){(float)cx, (float)hy, 92.0f, 114.0f}, 0.14f, 4, cc_rgba(22, 26, 30, 255));
                char rb[8];
                snprintf(rb, sizeof(rb), "%d", rnk);
                DrawText(rb, cx + 34, hy + 34, 38, cc_rgba(18, 22, 26, 255));
                char kb[24];
                snprintf(kb, sizeof(kb), "C:%02x R:%02x", (unsigned)st->know_col[p][s], (unsigned)st->know_rnk[p][s]);
                DrawText(kb, cx + 6, hy + 94, 11, cc_rgba(20, 24, 28, 220));
            }
        }
    } else {
        /* Poker Table: Villain top, Board center, Hero bottom */
        int hero = st->hero_seat & 1;
        int vill = hero ^ 1;
        int n_hole = (st->game_id == CC_GAME_NLHE) ? 2 : 1;

        char vb[96], hb[96], pb[64];
        snprintf(vb, sizeof(vb), "VILLAIN (P%d)  Stack:%d  Bet:%d", vill, (int)st->stack[vill], (int)st->street_bet[vill]);
        DrawText(vb, 44, HUD_H + 26, 18, cc_rgba(255, 198, 198, 255));
        for (int i = 0; i < n_hole; i++) {
            int idx = (st->game_id == CC_GAME_NLHE) ? (vill * 2 + i) : vill;
            cc_draw_poker_card(360 + i * 76, HUD_H + 26, 66, 94, st->deck[idx], st->terminal ? 1 : 0, st->game_id);
        }

        /* Board + Pot */
        snprintf(pb, sizeof(pb), "POT: %d", (int)st->pot);
        DrawText(pb, 64, HUD_H + 204, 26, cc_rgba(255, 224, 78, 255));
        int n_board = 0;
        if (st->game_id == CC_GAME_LEDUC && st->round >= 1) n_board = 1;
        else if (st->game_id == CC_GAME_NLHE) {
            if (st->round == 1) n_board = 3;
            else if (st->round == 2) n_board = 4;
            else if (st->round >= 3) n_board = 5;
        }
        int bbase = (st->game_id == CC_GAME_NLHE) ? 4 : 2;
        for (int i = 0; i < 5; i++) {
            if (i < n_board) {
                cc_draw_poker_card(240 + i * 84, HUD_H + 178, 72, 102, st->deck[bbase + i], 1, st->game_id);
            } else if (st->game_id == CC_GAME_NLHE || i == 0) {
                DrawRectangleRoundedLines((Rectangle){(float)(240 + i * 84), (float)(HUD_H + 178), 72.0f, 102.0f}, 0.14f, 4, cc_rgba(68, 128, 92, 160));
            }
        }

        /* Hero */
        snprintf(hb, sizeof(hb), "HERO (P%d)%s  Stack:%d  Bet:%d",
                 hero, (st->cur_player == hero) ? " [YOUR TURN]" : "",
                 (int)st->stack[hero], (int)st->street_bet[hero]);
        DrawText(hb, 44, HUD_H + 340, 18, cc_rgba(175, 245, 200, 255));
        for (int i = 0; i < n_hole; i++) {
            int idx = (st->game_id == CC_GAME_NLHE) ? (hero * 2 + i) : hero;
            cc_draw_poker_card(360 + i * 76, HUD_H + 336, 66, 94, st->deck[idx], 1, st->game_id);
        }
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cc_rgba(10, 30, 20, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "CARDS [%s]  Step:%d  Round:%u  Score:%u  Ret:%.2f",
             cc_game_name(st->game_id), (int)st->step_count, (unsigned)st->round,
             (unsigned)st->score, st->ep_return);
    DrawText(hud, 16, 18, 18, cc_rgba(232, 245, 236, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cc_render_state(const CCardsState* st) { (void)st; }
#endif

#endif /* PUF_CARDS_RENDER_H */
