#pragma once
/* Hardware SNES (WDC 65C816 + S-PPU) live Raylib visualizer. */
#include "csnes_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline Color csnes_rgb555(uint16_t c) {
    return (Color){ (unsigned char)((c & 31) * 8), (unsigned char)(((c >> 5) & 31) * 8), (unsigned char)(((c >> 10) & 31) * 8), 255 };
}

static inline void csnes_render_state(const CSnesState* st, const CSnesRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[256 * 224];
    const int scale = 3, hud_h = 36;
    if (!win_open) {
        InitWindow(256 * scale, 224 * scale + hud_h, "PufferLib Hardware SNES (WDC 65C816)");
        SetTargetFPS(60);
        Image img = { fb, 256, 224, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    if (st->profile == CSNES_PROF_BUILTIN || (rom && rom->is_builtin)) {
        for (int i = 0; i < 256 * 224; i++) fb[i] = (Color){88, 164, 248, 255};
        int px = (int)st->wram[0x10] | ((int)st->wram[0x11] << 8);
        int py = (int)st->wram[0x12] | ((int)st->wram[0x13] << 8);
        if (py == 0) py = 160;
        int cam = (px > 120) ? (px - 120) : 0;
        for (int y = 184; y < 224; y++)
            for (int x = 0; x < 256; x++)
                fb[y * 256 + x] = (y < 192) ? (Color){72, 200, 72, 255} : ((((x + cam) >> 4) + (y >> 4)) & 1 ? (Color){168, 108, 56, 255} : (Color){140, 88, 44, 255});
        int sx = px - cam; if (sx < 8) sx = 8; if (sx > 240) sx = 240;
        int sy = (py > 172) ? 172 : ((py < 16) ? 16 : py);
        for (int dy = -10; dy <= 10; dy++)
            for (int dx = -7; dx <= 7; dx++)
                fb[(sy + dy) * 256 + (sx + dx)] = (dy < -3) ? (Color){236, 48, 48, 255} : (Color){48, 104, 236, 255};
    } else {
        /* S-PPU 4bpp Tile VRAM + 256-color CGRAM + OAM */
        Color bd = csnes_rgb555((uint16_t)st->cgram[0] | ((uint16_t)st->cgram[1] << 8));
        for (int i = 0; i < 256 * 224; i++) fb[i] = bd;
        for (int ty = 0; ty < 28; ty++) {
            for (int tx = 0; tx < 32; tx++) {
                int moff = (ty * 32 + tx) * 2;
                uint16_t entry = (uint16_t)st->vram[moff] | ((uint16_t)st->vram[moff + 1] << 8);
                int tid = entry & 0x3FF;
                int pal = (entry >> 10) & 7;
                int tbase = (0x2000 + tid * 32) & 0xFFE0;
                for (int r = 0; r < 8; r++) {
                    uint8_t p0 = st->vram[tbase + r * 2], p1 = st->vram[tbase + r * 2 + 1];
                    uint8_t p2 = st->vram[tbase + 16 + r * 2], p3 = st->vram[tbase + 16 + r * 2 + 1];
                    for (int c = 0; c < 8; c++) {
                        int b = 7 - c;
                        int ci = ((p0 >> b) & 1) | (((p1 >> b) & 1) << 1) | (((p2 >> b) & 1) << 2) | (((p3 >> b) & 1) << 3);
                        if (ci) {
                            int co = (pal * 16 + ci) * 2;
                            fb[(ty * 8 + r) * 256 + (tx * 8 + c)] = csnes_rgb555((uint16_t)st->cgram[co] | ((uint16_t)st->cgram[co + 1] << 8));
                        }
                    }
                }
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){12, 12, 20, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("SNES 65C816 | PB:PC=$%02X:%04X A=$%04X X=$%04X Y=$%04X | frame=%u ret=%.2f",
             st->cpu.pb, st->cpu.pc, st->cpu.a, st->cpu.x, st->cpu.y, st->frame, st->ep_return),
             10, 224 * scale + 8, 18, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
