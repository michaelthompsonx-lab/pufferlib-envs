#pragma once
/* Hardware PC Engine / TurboGrafx-16 (Hudson HuC6280 + HuC6270 VDC) live Raylib visualizer. */
#include "cpce_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline Color cpce_vce_color(uint16_t w) {
    /* HuC6260 VCE 9-bit GRB: GGG RRR BBB */
    unsigned char b = (unsigned char)((w & 7) * 36);
    unsigned char r = (unsigned char)(((w >> 3) & 7) * 36);
    unsigned char g = (unsigned char)(((w >> 6) & 7) * 36);
    return (Color){ r, g, b, 255 };
}

static inline void cpce_render_state(const CPceState* st, const CPceRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[256 * 224];
    const int scale = 3, hud_h = 36;
    if (!win_open) {
        InitWindow(256 * scale, 224 * scale + hud_h, "PufferLib Hardware PC Engine / TG-16 (HuC6280)");
        SetTargetFPS(60);
        Image img = { fb, 256, 224, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    if (rom && rom->built_in) {
        for (int i = 0; i < 256 * 224; i++) fb[i] = (Color){108, 188, 252, 255};
        int px = (int)st->wram[0x10] | ((int)st->wram[0x11] << 8);
        int py = (int)st->wram[0x12];
        int cam = (px > 120) ? (px - 120) : 0;
        for (int y = 160; y < 224; y++)
            for (int x = 0; x < 256; x++)
                fb[y * 256 + x] = (y < 168) ? (Color){72, 208, 64, 255} : ((((x + cam) >> 4) + (y >> 4)) & 1 ? (Color){196, 128, 64, 255} : (Color){156, 96, 44, 255});
        for (int c = 0; c < 16; c++) {
            int cx = c * 32 + 16 - cam;
            if (cx >= 6 && cx < 250 && st->wram[0x40 + c])
                for (int dy = -5; dy <= 5; dy++)
                    for (int dx = -5; dx <= 5; dx++)
                        if (dx * dx + dy * dy <= 20) fb[(136 + dy) * 256 + (cx + dx)] = (Color){252, 212, 48, 255};
        }
        int gx = 384 - cam;
        if (gx >= 4 && gx < 252)
            for (int y = 80; y < 160; y++) fb[y * 256 + gx] = WHITE;
        int sx = px - cam; if (sx < 8) sx = 8; if (sx > 240) sx = 240;
        int sy = (py + 28 > 150) ? 150 : ((py + 28 < 20) ? 20 : (py + 28));
        for (int dy = -10; dy <= 10; dy++)
            for (int dx = -7; dx <= 7; dx++)
                fb[(sy + dy) * 256 + (sx + dx)] = (dy < -1) ? (Color){252, 204, 152, 255} : (Color){228, 72, 48, 255};
    } else {
        /* Authentic HuC6270 VDC BAT + 4bpp VRAM + 9-bit VCE CRAM */
        Color bd = cpce_vce_color(st->cram[0]);
        for (int i = 0; i < 256 * 224; i++) fb[i] = bd;
        for (int ty = 0; ty < 28; ty++) {
            for (int tx = 0; tx < 32; tx++) {
                uint16_t bat = st->vram[(ty * 64 + tx) & 0x7FFF];
                int tid = bat & 0x7FF, pal = (bat >> 12) & 15;
                int tbase = (tid * 16) & 0x7FF0;
                for (int r = 0; r < 8; r++) {
                    uint16_t w0 = st->vram[(tbase + r) & 0x7FFF];
                    uint16_t w1 = st->vram[(tbase + 8 + r) & 0x7FFF];
                    uint8_t p0 = (uint8_t)(w0 & 0xFF), p1 = (uint8_t)(w0 >> 8);
                    uint8_t p2 = (uint8_t)(w1 & 0xFF), p3 = (uint8_t)(w1 >> 8);
                    for (int c = 0; c < 8; c++) {
                        int b = 7 - c;
                        int ci = ((p0 >> b) & 1) | (((p1 >> b) & 1) << 1) | (((p2 >> b) & 1) << 2) | (((p3 >> b) & 1) << 3);
                        if (ci) fb[(ty * 8 + r) * 256 + (tx * 8 + c)] = cpce_vce_color(st->cram[pal * 16 + ci]);
                    }
                }
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){12, 14, 22, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("PCE HuC6280 | PC=$%04X A=$%02X X=$%02X Y=$%02X | frame=%u coins=%u ret=%.2f",
             st->PC, st->A, st->X, st->Y, st->frame_count, st->wram[0x14], st->ep_return),
             10, 224 * scale + 8, 17, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
