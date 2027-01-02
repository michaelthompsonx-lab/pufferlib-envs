#ifndef PUF_DOTA1V1_RENDER_H
#define PUF_DOTA1V1_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cd1_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline int cd1_sx(int x, int ox, int w) {
    return ox + (int)((float)(x - CD1_X_MIN) / (float)(CD1_X_MAX - CD1_X_MIN) * (float)w);
}
static inline int cd1_sy(int y, int oy, int h) {
    return oy + h - (int)((float)(y - CD1_Y_MIN) / (float)(CD1_Y_MAX - CD1_Y_MIN) * (float)h);
}

static inline void cd1_render_state(const CDota1v1State* st) {
    const int WIN_W = 1040;
    const int HUD_H = 74;
    const int MAP_W = 1000;
    const int MAP_H = 420;
    const int BOT_H = 74;
    const int WIN_H = HUD_H + MAP_H + BOT_H + 16;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Dota 2 1v1 Solo Mid Shadow Fiend (C/CUDA)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cd1_rgba(14, 18, 22, 255));
    int ox = 20, oy = HUD_H;

    /* Radiant high ground (left), River (center), Dire high ground (right) */
    int rx0 = cd1_sx(-CD1_RIVER_HALF, ox, MAP_W);
    int rx1 = cd1_sx(CD1_RIVER_HALF, ox, MAP_W);
    DrawRectangle(ox, oy, rx0 - ox, MAP_H, cd1_rgba(32, 54, 36, 255));
    DrawRectangle(rx0, oy, rx1 - rx0, MAP_H, cd1_rgba(24, 62, 92, 255));
    DrawRectangle(rx1, oy, ox + MAP_W - rx1, MAP_H, cd1_rgba(52, 32, 36, 255));
    /* Mid lane path */
    DrawRectangle(ox, oy + MAP_H / 2 - 48, MAP_W, 96, cd1_rgba(68, 62, 54, 90));
    DrawRectangleLines(ox, oy, MAP_W, MAP_H, cd1_rgba(92, 102, 114, 255));

    /* T1 Towers */
    for (int t = 0; t < 2; t++) {
        int tx = cd1_sx(t == 0 ? -CD1_TOWER_X : CD1_TOWER_X, ox, MAP_W);
        int ty = cd1_sy(0, oy, MAP_H);
        float rng_px = (float)CD1_TOWER_RANGE / (float)(CD1_X_MAX - CD1_X_MIN) * (float)MAP_W;
        if (st->tower_hp[t] > 0) {
            DrawCircleLines(tx, ty, rng_px, t == 0 ? cd1_rgba(90, 235, 130, 65) : cd1_rgba(245, 90, 90, 65));
            Color tc = (t == 0) ? cd1_rgba(74, 206, 118, 255) : cd1_rgba(224, 76, 76, 255);
            DrawRectangle(tx - 16, ty - 16, 32, 32, tc);
            DrawRectangleLines(tx - 16, ty - 16, 32, 32, cd1_rgba(245, 245, 245, 220));
            DrawText("T1", tx - 9, ty - 7, 14, cd1_rgba(14, 16, 18, 255));
            float hf = (float)st->tower_hp[t] / (float)CD1_TOWER_MAX_HP;
            DrawRectangle(tx - 24, ty - 26, 48, 6, cd1_rgba(24, 24, 28, 255));
            DrawRectangle(tx - 24, ty - 26, (int)(48.0f * hf), 6, tc);
        }
    }

    /* Power / Water Rune */
    if (st->rune_active > 0) {
        int rux = cd1_sx(0, ox, MAP_W);
        int ruy = cd1_sy(st->rune_side < 0 ? 380 : -380, oy, MAP_H);
        Color rc = (st->rune_active == 2) ? cd1_rgba(70, 172, 255, 255) :
                   (st->rune_active == 3) ? cd1_rgba(255, 72, 72, 255) : cd1_rgba(72, 235, 220, 255);
        DrawPoly((Vector2){(float)rux, (float)ruy}, 6, 11.0f, 0.0f, rc);
        DrawText(st->rune_active == 2 ? "DD" : (st->rune_active == 3 ? "HS" : "RG"), rux - 8, ruy - 22, 12, rc);
    }

    /* Lane Creeps */
    for (int i = 0; i < CD1_MAX_CREEPS; i++) {
        const CD1Creep* cr = &st->creeps[i];
        if (!cr->alive) continue;
        int cx = cd1_sx(cr->x, ox, MAP_W);
        int cy = cd1_sy(cr->y, oy, MAP_H);
        Color cc = (cr->team == 0) ? cd1_rgba(110, 225, 130, 255) : cd1_rgba(235, 102, 96, 255);
        float r = cr->is_ranged ? 7.0f : 9.0f;
        DrawCircle(cx, cy, r, cc);
        float hf = (cr->max_hp > 0) ? ((float)cr->hp / (float)cr->max_hp) : 0.0f;
        DrawRectangle(cx - 10, cy - 15, 20, 3, cd1_rgba(22, 22, 26, 255));
        DrawRectangle(cx - 10, cy - 15, (int)(20.0f * hf), 3, cc);
    }

    /* Shadow Fiend Heroes */
    for (int h = 0; h < 2; h++) {
        const CD1Hero* hr = &st->hero[h];
        if (hr->respawn_timer > 0) continue;
        int hx = cd1_sx(hr->x, ox, MAP_W);
        int hy = cd1_sy(hr->y, oy, MAP_H);
        Color hc = (h == 0) ? cd1_rgba(78, 245, 165, 255) : cd1_rgba(255, 84, 118, 255);
        DrawCircle(hx, hy, 15.0f, cd1_rgba(24, 18, 28, 255));
        DrawCircleLines(hx, hy, 15.0f, hc);
        DrawCircle(hx, hy, 10.0f, hc);
        /* Facing direction */
        DrawLineEx((Vector2){(float)hx, (float)hy},
                   (Vector2){(float)hx + hr->facing_x * 0.22f, (float)hy - hr->facing_y * 0.22f},
                   3.0f, cd1_rgba(255, 235, 120, 255));
        /* HP + MP bars */
        float hf = (hr->max_hp > 0) ? ((float)hr->hp / (float)hr->max_hp) : 0.0f;
        float mf = (hr->max_mp > 0) ? ((float)hr->mp / (float)hr->max_mp) : 0.0f;
        DrawRectangle(hx - 22, hy - 28, 44, 5, cd1_rgba(22, 22, 26, 255));
        DrawRectangle(hx - 22, hy - 28, (int)(44.0f * hf), 5, hc);
        DrawRectangle(hx - 22, hy - 22, 44, 4, cd1_rgba(22, 22, 34, 255));
        DrawRectangle(hx - 22, hy - 22, (int)(44.0f * mf), 4, cd1_rgba(76, 162, 255, 255));
        DrawText(h == 0 ? "SF1" : "SF2", hx - 11, hy - 5, 11, cd1_rgba(14, 14, 18, 255));
    }

    /* Top HUD */
    DrawRectangle(0, 0, WIN_W, HUD_H, cd1_rgba(10, 14, 18, 255));
    char top[224];
    snprintf(top, sizeof(top), "DOTA 2 1v1 MID [%s]  Time:%u:%02u  Radiant T1:%d  Dire T1:%d  Ret:%.2f%s",
             cd1_scen_name(st->scen_id), (unsigned)(st->tick / 240), (unsigned)((st->tick / 4) % 60),
             (int)st->tower_hp[0], (int)st->tower_hp[1], (float)st->ep_return_milli * 0.001f,
             st->won ? "  [RADIANT VICTORY]" : "");
    DrawText(top, 18, 12, 18, cd1_rgba(235, 240, 246, 255));
    DrawText("Radiant High Ground  |  River (Low Ground: 25% uphill miss)  |  Dire High Ground",
             18, 42, 14, cd1_rgba(155, 175, 195, 255));

    /* Bottom Hero Stats */
    int by = HUD_H + MAP_H + 10;
    for (int h = 0; h < 2; h++) {
        const CD1Hero* hr = &st->hero[h];
        char sb[200];
        snprintf(sb, sizeof(sb), "%s SF Lv%u  HP:%d/%d  MP:%d/%d  CS/DN:%u/%u  K/D:%u/%u  Souls:%u  Gold:%d  Q/W/E:%u/%u/%u",
                 h == 0 ? "RADIANT" : "DIRE   ", (unsigned)hr->level,
                 (int)hr->hp, (int)hr->max_hp, (int)hr->mp, (int)hr->max_mp,
                 (unsigned)hr->cs, (unsigned)hr->denies, (unsigned)hr->kills, (unsigned)hr->deaths,
                 (unsigned)hr->souls, (int)hr->gold,
                 (unsigned)hr->raze_cd[0], (unsigned)hr->raze_cd[1], (unsigned)hr->raze_cd[2]);
        DrawText(sb, 18, by + h * 28, 16, h == 0 ? cd1_rgba(110, 245, 170, 255) : cd1_rgba(255, 130, 145, 255));
    }

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cd1_render_state(const CDota1v1State* st) { (void)st; }
#endif

#endif /* PUF_DOTA1V1_RENDER_H */
