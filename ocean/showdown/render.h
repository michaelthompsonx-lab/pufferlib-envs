#ifndef PUF_SHOWDOWN_RENDER_H
#define PUF_SHOWDOWN_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color csd_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline const char* csd_sp_name(uint8_t sp) {
    static const char* names[CSD_NUM_SPECIES] = {
        "Qwilfish", "Garchomp", "Corviknight", "Heatran",
        "Toxapex", "Kingambit", "Dragapult", "Iron Valiant",
        "Zapdos", "Tyranitar", "Pelipper", "Rillaboom",
        "Great Tusk", "Flutter Mane", "Incineroar", "Landorus-T"
    };
    return (sp < CSD_NUM_SPECIES) ? names[sp] : "Unknown";
}

static inline Color csd_sp_color(uint8_t sp) {
    static const unsigned char pal[16][3] = {
        {64, 178, 235}, {84, 112, 212}, {122, 134, 152}, {218, 92, 62},
        {148, 86, 214}, {182, 54, 68},  {92, 198, 178},  {238, 118, 192},
        {248, 212, 58}, {148, 132, 92}, {92, 186, 246},  {74, 196, 96},
        {192, 128, 72}, {168, 118, 238},{228, 72, 56},   {226, 152, 64}
    };
    int k = sp & 15;
    return csd_rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}

static inline void csd_draw_mon_card(const CSdMon* m, int x, int y, int is_p1) {
    static const char* ST_LBL[5] = {"", "BRN", "PAR", "TOX", "SLP"};
    DrawRectangleRounded((Rectangle){(float)x, (float)y, 320.0f, 128.0f}, 0.14f, 4, csd_rgba(22, 28, 38, 235));
    DrawRectangleRoundedLines((Rectangle){(float)x, (float)y, 320.0f, 128.0f}, 0.14f, 4,
                              m->terastallized ? csd_rgba(120, 235, 255, 255) : (is_p1 ? csd_rgba(78, 178, 255, 255) : csd_rgba(248, 96, 102, 255)));
    char nm[64];
    snprintf(nm, sizeof(nm), "%s%s", csd_sp_name(m->species), m->terastallized ? " [TERA]" : "");
    DrawText(nm, x + 14, y + 12, 20, csd_rgba(242, 246, 252, 255));
    if (m->status > 0 && m->status < 5) {
        DrawRectangle(x + 250, y + 12, 54, 22, csd_rgba(208, 76, 82, 255));
        DrawText(ST_LBL[m->status], x + 260, y + 16, 14, csd_rgba(255, 255, 255, 255));
    }
    float hf = (m->max_hp > 0) ? ((float)m->hp / (float)m->max_hp) : 0.0f;
    if (hf < 0.0f) hf = 0.0f;
    Color hcol = (hf > 0.5f) ? csd_rgba(78, 224, 112, 255) : ((hf > 0.2f) ? csd_rgba(248, 206, 56, 255) : csd_rgba(242, 68, 68, 255));
    DrawRectangle(x + 14, y + 46, 290, 18, csd_rgba(16, 20, 26, 255));
    DrawRectangle(x + 14, y + 46, (int)(290.0f * hf), 18, hcol);
    char hpb[48];
    snprintf(hpb, sizeof(hpb), "HP: %d / %d (%.0f%%)", (int)m->hp, (int)m->max_hp, hf * 100.0f);
    DrawText(hpb, x + 14, y + 70, 15, csd_rgba(220, 232, 244, 255));
    char stg[96];
    snprintf(stg, sizeof(stg), "ATK:%+d DEF:%+d SPA:%+d SPD:%+d SPE:%+d",
             (int)m->atk_stage, (int)m->def_stage, (int)m->spa_stage, (int)m->spd_stage, (int)m->spe_stage);
    DrawText(stg, x + 14, y + 96, 12, csd_rgba(176, 194, 214, 255));
}

static inline void csd_render_state(const CSdState* st) {
    const int WIN_W = 880;
    const int WIN_H = 560;
    const int HUD_H = 56;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Pokemon Showdown Competitive Arena (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* WNAME[4] = {"Clear", "Harsh Sun", "Heavy Rain", "Sandstorm"};
    Color sky = csd_rgba(32, 54, 82, 255);
    if (st->weather == CSD_W_SUN) sky = csd_rgba(92, 62, 34, 255);
    else if (st->weather == CSD_W_RAIN) sky = csd_rgba(24, 48, 86, 255);
    else if (st->weather == CSD_W_SAND) sky = csd_rgba(88, 74, 46, 255);

    BeginDrawing();
    ClearBackground(sky);

    /* Battlefield platforms */
    DrawEllipse(640, HUD_H + 175, 130.0f, 36.0f, csd_rgba(52, 88, 62, 220));
    DrawEllipse(230, HUD_H + 365, 140.0f, 40.0f, csd_rgba(58, 98, 68, 220));

    /* Active Sprites */
    const CSdMon* m1 = &st->p1[st->p1_active % CSD_TEAM_SIZE];
    const CSdMon* m2 = &st->p2[st->p2_active % CSD_TEAM_SIZE];
    DrawCircle(640, HUD_H + 135, 50.0f, csd_sp_color(m2->species));
    DrawCircleLines(640, HUD_H + 135, 50.0f, csd_rgba(255, 255, 255, 220));
    DrawCircle(230, HUD_H + 320, 56.0f, csd_sp_color(m1->species));
    DrawCircleLines(230, HUD_H + 320, 56.0f, csd_rgba(255, 255, 255, 220));

    /* Hazards */
    if (st->p2_sr || st->p2_spikes) {
        char hz[48];
        snprintf(hz, sizeof(hz), "%s%s(%u)", st->p2_sr ? "SR " : "", st->p2_spikes ? "SPK" : "", (unsigned)st->p2_spikes);
        DrawText(hz, 590, HUD_H + 216, 14, csd_rgba(248, 204, 112, 255));
    }
    if (st->p1_sr || st->p1_spikes) {
        char hz[48];
        snprintf(hz, sizeof(hz), "%s%s(%u)", st->p1_sr ? "SR " : "", st->p1_spikes ? "SPK" : "", (unsigned)st->p1_spikes);
        DrawText(hz, 175, HUD_H + 412, 14, csd_rgba(248, 204, 112, 255));
    }

    csd_draw_mon_card(m2, 36, HUD_H + 28, 0);
    csd_draw_mon_card(m1, 524, HUD_H + 284, 1);

    /* Team Pokeballs */
    int n = st->team_len > CSD_TEAM_SIZE ? CSD_TEAM_SIZE : st->team_len;
    for (int i = 0; i < n; i++) {
        DrawCircle(60 + i * 28, HUD_H + 174, 9.0f, st->p2[i].alive ? csd_rgba(235, 76, 76, 255) : csd_rgba(68, 72, 80, 255));
        DrawCircle(548 + i * 28, HUD_H + 432, 9.0f, st->p1[i].alive ? csd_rgba(78, 178, 255, 255) : csd_rgba(68, 72, 80, 255));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, csd_rgba(12, 16, 24, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "SHOWDOWN [Scen %u]  Turn:%u  Weather:%s  KO:%u-%u  Ret:%.2f%s",
             (unsigned)st->active_scen, (unsigned)st->turn, WNAME[st->weather & 3],
             (unsigned)st->p2_fainted, (unsigned)st->p1_fainted,
             (float)st->ep_return_milli * 0.001f, st->won ? "  [WIN!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? csd_rgba(95, 250, 145, 255) : csd_rgba(232, 240, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void csd_render_state(const CSdState* st) { (void)st; }
#endif

#endif /* PUF_SHOWDOWN_RENDER_H */
