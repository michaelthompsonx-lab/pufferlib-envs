#ifndef PUF_HVAC_RENDER_H
#define PUF_HVAC_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color chvc_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color chvc_temp_col(float t) {
    if (t < 19.5f) return chvc_rgba(52, 128, 224, 255);
    if (t > 25.0f) return chvc_rgba(224, 72, 62, 255);
    return chvc_rgba(48, 152, 108, 255);
}

static inline void chvc_render_state(const CHvcState* st) {
    const int WIN_W = 900;
    const int WIN_H = 560;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Smart Building 4-Zone HVAC & Solar BESS (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* ZNM[4] = {"ZONE 0: LOBBY", "ZONE 1: OFFICE", "ZONE 2: SERVER RM", "ZONE 3: CONF HALL"};

    BeginDrawing();
    ClearBackground(chvc_rgba(14, 18, 26, 255));

    /* 2x2 Building Floorplan */
    for (int z = 0; z < CHVC_ZONES; z++) {
        int col = z & 1, row = z >> 1;
        int zx = 24 + col * 276;
        int zy = HUD_H + 22 + row * 228;
        Color bg = chvc_temp_col(st->temp[z]);
        bg.a = 165;
        DrawRectangleRounded((Rectangle){(float)zx, (float)zy, 260.0f, 212.0f}, 0.08f, 4, bg);
        DrawRectangleRoundedLines((Rectangle){(float)zx, (float)zy, 260.0f, 212.0f}, 0.08f, 4, chvc_rgba(220, 236, 252, 220));

        DrawText(ZNM[z], zx + 14, zy + 14, 16, chvc_rgba(248, 250, 255, 255));
        char tb[48];
        snprintf(tb, sizeof(tb), "%.1f C", st->temp[z]);
        DrawText(tb, zx + 14, zy + 54, 38, chvc_rgba(255, 255, 255, 255));
        char sb[48];
        snprintf(sb, sizeof(sb), "Setpoint: %.1f C", st->setpoint[z]);
        DrawText(sb, zx + 14, zy + 108, 15, chvc_rgba(232, 244, 252, 255));

        /* HVAC Actuator Command (-1 Cool .. +1 Heat) */
        float u = st->last_act[z];
        if (u < -1.0f) u = -1.0f;
        if (u > 1.0f) u = 1.0f;
        DrawText("HVAC Cmd (Cool <-> Heat):", zx + 14, zy + 142, 13, chvc_rgba(225, 235, 248, 230));
        DrawRectangle(zx + 14, zy + 164, 232, 18, chvc_rgba(20, 26, 36, 230));
        int mid = zx + 14 + 116;
        int w = (int)(u * 116.0f);
        if (w >= 0) DrawRectangle(mid, zy + 164, w, 18, chvc_rgba(255, 136, 52, 255));
        else DrawRectangle(mid + w, zy + 164, -w, 18, chvc_rgba(72, 198, 255, 255));
    }

    /* Right Microgrid Panel: Solar PV, Battery SoC, CO2, Tariff */
    int sx = 588;
    DrawRectangle(sx, HUD_H + 22, 288, 440, chvc_rgba(18, 24, 36, 255));
    DrawRectangleLines(sx, HUD_H + 22, 288, 440, chvc_rgba(72, 102, 142, 255));
    DrawText("MICROGRID & IAQ", sx + 16, HUD_H + 36, 17, chvc_rgba(255, 218, 86, 255));

    char mg[256];
    snprintf(mg, sizeof(mg), "Outdoor Temp: %.1f C\nSolar PV:     %.1f kW\nCloud Factor: %.0f%%\nTOU Tariff:   $%.2f/kWh\nIndoor CO2:   %.0f ppm\nTotal Cost:   $%.2f\nPeak Draw:    %.1f kW",
             st->t_out, st->solar_kw, st->cloud_factor * 100.0f, st->tariff,
             st->co2_ppm, st->total_cost, st->peak_kw);
    DrawText(mg, sx + 16, HUD_H + 74, 16, chvc_rgba(225, 238, 252, 255));

    /* Battery SoC Bar */
    DrawText("Battery BESS SoC:", sx + 16, HUD_H + 312, 15, chvc_rgba(110, 238, 165, 255));
    float soc = st->soc;
    if (soc < 0.0f) soc = 0.0f;
    if (soc > 1.0f) soc = 1.0f;
    DrawRectangle(sx + 16, HUD_H + 338, 252, 28, chvc_rgba(26, 34, 48, 255));
    DrawRectangle(sx + 16, HUD_H + 338, (int)(252.0f * soc), 28, chvc_rgba(68, 224, 132, 255));
    char scb[24];
    snprintf(scb, sizeof(scb), "%.0f%%", soc * 100.0f);
    DrawText(scb, sx + 126, HUD_H + 344, 16, chvc_rgba(14, 18, 24, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, chvc_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "SMART HVAC [Scen %u]  %02u:%02u  Comfort:%u/%u  Cost:$%.2f  Ret:%.2f",
             (unsigned)st->scen_id, (unsigned)((st->tick * 15) / 60), (unsigned)((st->tick * 15) % 60),
             (unsigned)st->comfort_ok, (unsigned)st->max_ticks, st->total_cost, st->ep_return);
    DrawText(hud, 16, 18, 17, st->won ? chvc_rgba(95, 250, 145, 255) : chvc_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void chvc_render_state(const CHvcState* st) { (void)st; }
#endif

#endif /* PUF_HVAC_RENDER_H */
