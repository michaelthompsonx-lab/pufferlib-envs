#pragma once
/* Hardware Bandai WonderSwan / WSC (NEC V30MZ 16-bit x86) live Raylib visualizer. */
#include "cws_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline void cws_render_state(const CWsState* st, const CWsRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static const Color ws_pal[8] = {
        {236, 240, 224, 255}, {200, 212, 192, 255}, {160, 176, 152, 255}, {120, 136, 116, 255},
        {88, 100, 88, 255}, {56, 68, 60, 255}, {32, 40, 36, 255}, {12, 16, 16, 255}
    };
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[224 * 144];
    const int scale = 3, hud_h = 36;
    if (!win_open) {
        InitWindow(224 * scale, 144 * scale + hud_h, "PufferLib Hardware WonderSwan (NEC V30MZ 16-bit x86)");
        SetTargetFPS(60);
        Image img = { fb, 224, 144, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    if (rom && rom->built_in) {
        for (int i = 0; i < 224 * 144; i++) fb[i] = (Color){32, 48, 84, 255};
        int px = (int)st->ram[0x0410] | ((int)st->ram[0x0411] << 8);
        int py = (int)st->ram[0x0412] | ((int)st->ram[0x0413] << 8);
        int cam = (px > 100) ? (px - 100) : 0;
        for (int y = 114; y < 144; y++)
            for (int x = 0; x < 224; x++)
                fb[y * 224 + x] = (y < 120) ? (Color){80, 212, 160, 255} : ((((x + cam) >> 4) + (y >> 4)) & 1 ? (Color){72, 88, 128, 255} : (Color){52, 64, 96, 255});
        for (int c = 0; c < 16; c++) {
            int cx = c * 32 + 16 - cam;
            if (cx >= 5 && cx < 219 && st->ram[0x0440 + c])
                for (int dy = -4; dy <= 4; dy++)
                    for (int dx = -4; dx <= 4; dx++)
                        if (dx * dx + dy * dy <= 16) fb[(98 + dy) * 224 + (cx + dx)] = (Color){252, 224, 64, 255};
        }
        int gx = 384 - cam;
        if (gx >= 4 && gx < 220)
            for (int y = 40; y < 114; y++) fb[y * 224 + gx] = WHITE;
        int sx = px - cam; if (sx < 8) sx = 8; if (sx > 212) sx = 212;
        int sy = (py - 14 > 106) ? 106 : ((py - 14 < 12) ? 12 : (py - 14));
        for (int dy = -8; dy <= 8; dy++)
            for (int dx = -6; dx <= 6; dx++)
                fb[(sy + dy) * 224 + (sx + dx)] = (dy < -2) ? (Color){248, 96, 80, 255} : (Color){240, 240, 252, 255};
    } else {
        /* Authentic WonderSwan 2bpp Tile VRAM ($2000-$3FFF) + Screen Map ($1800) */
        for (int ty = 0; ty < 18; ty++) {
            for (int tx = 0; tx < 28; tx++) {
                int moff = 0x1800 + (ty * 32 + tx) * 2;
                uint16_t e = (uint16_t)st->ram[moff] | ((uint16_t)st->ram[moff + 1] << 8);
                int tid = e & 0x1FF;
                int tbase = 0x2000 + tid * 16;
                for (int r = 0; r < 8; r++) {
                    uint8_t p0 = st->ram[tbase + r * 2], p1 = st->ram[tbase + r * 2 + 1];
                    for (int c = 0; c < 8; c++) {
                        int ci = ((p0 >> (7 - c)) & 1) | (((p1 >> (7 - c)) & 1) << 1);
                        fb[(ty * 8 + r) * 224 + (tx * 8 + c)] = ws_pal[ci * 2];
                    }
                }
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){12, 14, 22, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("WS V30MZ x86 | %04X:%04X AX=%04X BX=%04X | frame=%u coins=%u ret=%.2f",
             st->sregs[1], st->IP, st->regs[0], st->regs[3], st->frame_count, st->ram[0x0416], st->ep_return),
             10, 144 * scale + 8, 17, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
