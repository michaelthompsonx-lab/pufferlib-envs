#ifndef PUF_SMAC_RENDER_H
#define PUF_SMAC_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cs_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline const char* cs_utype_tag(uint8_t t) {
    static const char* tags[CS_NUM_UTYPES] = {"M", "MR", "MV", "ST", "ZL", "CL", "ZG", "BN", "HY"};
    return (t < CS_NUM_UTYPES) ? tags[t] : "U";
}

static inline void cs_draw_unit(const CSUnit* u, int is_enemy, int is_active, float scale, int off_x, int off_y) {
    if (!u->alive) return;
    CSUnitStats st = cs_unit_stats(u->type);
    int px = off_x + (int)(u->x * scale);
    int py = off_y + (int)(u->y * scale);
    float rad = (u->type == CS_U_COLOSSUS || u->type == CS_U_MEDIVAC) ? 16.0f :
                (u->type == CS_U_MARAUDER || u->type == CS_U_STALKER) ? 13.0f : 11.0f;

    if (is_active) {
        DrawCircleLines(px, py, st.range * scale, cs_rgba(80, 200, 255, 85));
        DrawCircleLines(px, py, rad + 5.0f, cs_rgba(255, 235, 80, 255));
    }

    Color body = is_enemy ? cs_rgba(225, 68, 76, 255) :
                 (st.is_healer ? cs_rgba(70, 225, 165, 255) : cs_rgba(68, 158, 255, 255));
    Color rim  = is_enemy ? cs_rgba(255, 155, 155, 255) : cs_rgba(170, 225, 255, 255);

    if (st.is_healer) {
        DrawPoly((Vector2){(float)px, (float)py}, 6, rad, 0.0f, body);
        DrawPolyLines((Vector2){(float)px, (float)py}, 6, rad, 0.0f, rim);
    } else if (st.is_armored) {
        DrawRectangle(px - (int)rad, py - (int)rad, (int)(rad * 2.0f), (int)(rad * 2.0f), body);
        DrawRectangleLines(px - (int)rad, py - (int)rad, (int)(rad * 2.0f), (int)(rad * 2.0f), rim);
    } else {
        DrawCircle(px, py, rad, body);
        DrawCircleLines(px, py, rad, rim);
    }

    const char* tag = cs_utype_tag(u->type);
    int tw = MeasureText(tag, 11);
    DrawText(tag, px - tw / 2, py - 5, 11, cs_rgba(15, 18, 26, 255));

    /* HP + Shield bars */
    int bw = 28;
    int bx = px - bw / 2;
    int by = py - (int)rad - 10;
    float hp_frac = (st.max_hp > 0.0f) ? (u->hp / st.max_hp) : 0.0f;
    if (hp_frac < 0.0f) hp_frac = 0.0f;
    if (hp_frac > 1.0f) hp_frac = 1.0f;
    DrawRectangle(bx, by, bw, 4, cs_rgba(28, 28, 34, 255));
    DrawRectangle(bx, by, (int)(bw * hp_frac), 4, is_enemy ? cs_rgba(245, 92, 92, 255) : cs_rgba(88, 240, 122, 255));
    if (st.max_shield > 0.0f) {
        float sh_frac = u->shield / st.max_shield;
        if (sh_frac < 0.0f) sh_frac = 0.0f;
        if (sh_frac > 1.0f) sh_frac = 1.0f;
        DrawRectangle(bx, by - 4, bw, 3, cs_rgba(24, 34, 52, 255));
        DrawRectangle(bx, by - 4, (int)(bw * sh_frac), 3, cs_rgba(78, 198, 255, 255));
    }
}

static inline void cs_render_state(const CSmacState* st) {
    const int MAP_PX = 640;
    const int HUD_H = 58;
    const int WIN_W = MAP_PX + 40;
    const int WIN_H = MAP_PX + HUD_H + 20;
    const float SCALE = (float)MAP_PX / CS_MAP_SIZE;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - SMACv2 StarCraft Micro (C/CUDA)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(cs_rgba(16, 20, 28, 255));

    int ox = 20, oy = HUD_H;
    DrawRectangle(ox, oy, MAP_PX, MAP_PX, cs_rgba(24, 30, 38, 255));
    for (int i = 0; i <= 8; i++) {
        int p = i * (MAP_PX / 8);
        DrawLine(ox + p, oy, ox + p, oy + MAP_PX, cs_rgba(36, 44, 56, 255));
        DrawLine(ox, oy + p, ox + MAP_PX, oy + p, cs_rgba(36, 44, 56, 255));
    }
    DrawRectangleLines(ox, oy, MAP_PX, MAP_PX, cs_rgba(76, 92, 114, 255));

    for (int i = 0; i < st->n_allies; i++) {
        cs_draw_unit(&st->ally[i], 0, (i == (int)st->cur_ally), SCALE, ox, oy);
    }
    for (int i = 0; i < st->n_enemies; i++) {
        cs_draw_unit(&st->enemy[i], 1, 0, SCALE, ox, oy);
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cs_rgba(12, 15, 22, 255));
    char hud[192];
    snprintf(hud, sizeof(hud), "SMACv2 [%s]  Tick:%d/%d  Allies:%u/%u  Enemies:%u/%u  Ret:%.2f%s",
             cs_scen_name(st->scen_id), (int)st->tick, CS_MAX_TICKS,
             (unsigned)st->allies_alive, (unsigned)st->n_allies,
             (unsigned)st->enemies_alive, (unsigned)st->n_enemies,
             st->ep_return, st->battle_won ? "  [VICTORY]" : "");
    DrawText(hud, 16, 18, 17, st->battle_won ? cs_rgba(95, 248, 140, 255) : cs_rgba(225, 236, 250, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cs_render_state(const CSmacState* st) { (void)st; }
#endif

#endif /* PUF_SMAC_RENDER_H */
