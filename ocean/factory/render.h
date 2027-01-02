#ifndef PUF_FACTORY_RENDER_H
#define PUF_FACTORY_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color cfact_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline Color cfact_item_col(uint8_t it) {
    switch (it) {
        case CFACT_IT_COAL:         return cfact_rgba(48, 48, 54, 255);
        case CFACT_IT_IRON_ORE:     return cfact_rgba(130, 162, 198, 255);
        case CFACT_IT_COPPER_ORE:   return cfact_rgba(218, 118, 62, 255);
        case CFACT_IT_IRON_PLATE:   return cfact_rgba(202, 214, 228, 255);
        case CFACT_IT_COPPER_PLATE: return cfact_rgba(246, 148, 76, 255);
        case CFACT_IT_GEAR:         return cfact_rgba(165, 178, 196, 255);
        case CFACT_IT_CABLE:        return cfact_rgba(255, 172, 82, 255);
        case CFACT_IT_CIRCUIT:      return cfact_rgba(72, 218, 112, 255);
        case CFACT_IT_RED_SCI:      return cfact_rgba(246, 68, 78, 255);
        case CFACT_IT_GREEN_SCI:    return cfact_rgba(68, 238, 118, 255);
        case CFACT_IT_STEEL:        return cfact_rgba(232, 238, 248, 255);
        default:                    return cfact_rgba(0, 0, 0, 0);
    }
}

static inline void cfact_render_state(const CFactState* st) {
    const int CELL = 58;
    const int GRID_PX = CFACT_W * CELL;
    const int SIDE_W = 240;
    const int HUD_H = 56;
    const int WIN_W = GRID_PX + SIDE_W + 24;
    const int WIN_H = GRID_PX + HUD_H + 16;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Factorio Logistics Factory (C/CUDA)");
        SetTargetFPS(24);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* ENAME[11] = {"", "MIN", "FRN", "GER", "CBL", "CRC", "RED", "GRN", "BLT", "INS", "PWR"};

    BeginDrawing();
    ClearBackground(cfact_rgba(24, 22, 20, 255));
    int ox = 12, oy = HUD_H + 4;

    for (int y = 0; y < CFACT_H; y++) {
        for (int x = 0; x < CFACT_W; x++) {
            int idx = y * CFACT_W + x;
            int px = ox + x * CELL;
            int py = oy + y * CELL;
            uint8_t ter = st->terrain[idx];
            Color bg = cfact_rgba(62, 54, 44, 255);
            if (ter == CFACT_TER_IRON_ORE) bg = cfact_rgba(74, 96, 122, 255);
            else if (ter == CFACT_TER_COPPER_ORE) bg = cfact_rgba(148, 82, 46, 255);
            else if (ter == CFACT_TER_COAL_ORE) bg = cfact_rgba(38, 38, 42, 255);
            else if (ter == CFACT_TER_LAB_SINK) bg = cfact_rgba(46, 118, 148, 255);
            else if (ter == CFACT_TER_ROCK) bg = cfact_rgba(92, 86, 80, 255);
            DrawRectangle(px, py, CELL, CELL, bg);
            DrawRectangleLines(px, py, CELL, CELL, cfact_rgba(44, 38, 32, 255));

            if (ter == CFACT_TER_LAB_SINK) {
                DrawText("LAB", px + 14, py + 20, 15, cfact_rgba(195, 245, 255, 255));
            }

            uint8_t ent = st->ent_type[idx];
            if (ent > 0 && ent <= 10) {
                uint8_t meta = st->ent_meta[idx];
                uint8_t dir = cfact_meta_dir(meta);
                uint8_t item = cfact_meta_item(meta);
                Color ec = cfact_rgba(116, 122, 132, 255);
                if (ent == CFACT_ENT_BELT) ec = cfact_rgba(196, 166, 62, 255);
                else if (ent == CFACT_ENT_INSERTER) ec = cfact_rgba(226, 148, 46, 255);
                else if (ent == CFACT_ENT_FURNACE) ec = cfact_rgba(182, 88, 52, 255);
                else if (ent == CFACT_ENT_POWER) ec = cfact_rgba(68, 168, 224, 255);
                else if (ent >= CFACT_ENT_ASM_GEAR && ent <= CFACT_ENT_ASM_GREEN) ec = cfact_rgba(78, 136, 178, 255);

                DrawRectangle(px + 5, py + 5, CELL - 10, CELL - 10, ec);
                DrawRectangleLines(px + 5, py + 5, CELL - 10, CELL - 10, cfact_rgba(26, 28, 34, 255));
                /* Direction arrow */
                int cx = px + CELL / 2, cy = py + CELL / 2;
                DrawLineEx((Vector2){(float)cx, (float)cy},
                           (Vector2){(float)(cx + cfact_dx(dir) * 18), (float)(cy + cfact_dy(dir) * 18)},
                           3.0f, cfact_rgba(255, 248, 195, 255));
                DrawText(ENAME[ent], px + 9, py + 8, 11, cfact_rgba(16, 18, 22, 255));
                if (item > 0 && item < CFACT_NUM_ITEMS) {
                    DrawCircle(cx, cy + 8, 7.0f, cfact_item_col(item));
                    DrawCircleLines(cx, cy + 8, 7.0f, cfact_rgba(16, 18, 22, 255));
                }
            }
        }
    }

    /* Engineer cursor */
    int ecx = ox + st->cx * CELL;
    int ecy = oy + st->cy * CELL;
    DrawRectangleLinesEx((Rectangle){(float)(ecx + 2), (float)(ecy + 2), (float)(CELL - 4), (float)(CELL - 4)}, 3.0f, cfact_rgba(255, 224, 62, 255));

    /* Sidebar Production & Power */
    int sx = ox + GRID_PX + 12;
    DrawRectangle(sx, oy, SIDE_W - 8, GRID_PX, cfact_rgba(30, 28, 26, 255));
    DrawText("FACTORY TELEMETRY", sx + 12, oy + 12, 16, cfact_rgba(255, 206, 78, 255));
    char pw[64];
    snprintf(pw, sizeof(pw), "Power: %u / %u kW", (unsigned)st->power_gen, (unsigned)st->power_dem);
    DrawText(pw, sx + 12, oy + 42, 15, (st->power_gen >= st->power_dem) ? cfact_rgba(92, 238, 132, 255) : cfact_rgba(255, 92, 82, 255));
    static const char* INM[CFACT_NUM_ITEMS] = {
        "None", "Coal", "FeOre", "CuOre", "FePlt", "CuPlt", "Gear", "Cable", "Circ", "RedSci", "GrnSci", "Steel"
    };
    DrawText("ITEM      PROD  LAB", sx + 12, oy + 76, 13, cfact_rgba(175, 185, 198, 255));
    for (int i = 1; i < CFACT_NUM_ITEMS; i++) {
        char rb[64];
        snprintf(rb, sizeof(rb), "%-8s  %4u  %3u", INM[i], (unsigned)st->produced[i], (unsigned)st->delivered[i]);
        DrawText(rb, sx + 12, oy + 96 + (i - 1) * 24, 14, cfact_item_col((uint8_t)i));
    }

    DrawRectangle(0, 0, WIN_W, HUD_H, cfact_rgba(16, 14, 14, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "FACTORIO [Scen %u]  Tick:%u/%u  Score:%u  Ret:%.2f%s",
             (unsigned)st->active_scen, (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->score, (float)st->ep_return_milli * 0.001f, st->won ? "  [COMPLETE!]" : "");
    DrawText(hud, 14, 18, 18, st->won ? cfact_rgba(95, 250, 145, 255) : cfact_rgba(245, 232, 200, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void cfact_render_state(const CFactState* st) { (void)st; }
#endif

#endif /* PUF_FACTORY_RENDER_H */
