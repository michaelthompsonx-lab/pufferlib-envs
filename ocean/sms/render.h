#pragma once
/* Hardware Sega Master System / Game Gear (Zilog Z80 + 315-5124 VDP) live Raylib visualizer. */
#include "csms_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline Color csms_cram_color(uint8_t b) {
    /* SMS 6-bit CRAM: 00BBGGRR */
    return (Color){ (unsigned char)((b & 3) * 85), (unsigned char)(((b >> 2) & 3) * 85), (unsigned char)(((b >> 4) & 3) * 85), 255 };
}

static inline void csms_render_state(const CSmsState* st, const CSmsRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[256 * 192];
    const int scale = 3, hud_h = 36;
    if (!win_open) {
        InitWindow(256 * scale, 192 * scale + hud_h, "PufferLib Hardware Sega Master System / GG (Z80)");
        SetTargetFPS(60);
        Image img = { fb, 256, 192, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    if (rom && rom->is_builtin) {
        for (int i = 0; i < 256 * 192; i++) fb[i] = (Color){64, 152, 236, 255};
        int px = (int)st->ram[0x10] | ((int)st->ram[0x11] << 8);
        int py = (int)st->ram[0x12];
        if (py == 0) py = 128;
        int cam = (px > 120) ? (px - 120) : 0;
        for (int y = 152; y < 192; y++)
            for (int x = 0; x < 256; x++)
                fb[y * 256 + x] = (y < 160) ? (Color){84, 212, 84, 255} : ((((x + cam) >> 4) + (y >> 4)) & 1 ? (Color){180, 100, 44, 255} : (Color){144, 76, 32, 255});
        for (int c = 0; c < 12; c++) {
            int cx = c * 32 + 32 - cam;
            if (cx >= 6 && cx < 250 && st->ram[0x40 + c])
                for (int dy = -4; dy <= 4; dy++)
                    for (int dx = -4; dx <= 4; dx++)
                        if (dx * dx + dy * dy <= 16) fb[(136 + dy) * 256 + (cx + dx)] = (Color){252, 216, 48, 255};
        }
        int sx = px - cam; if (sx < 8) sx = 8; if (sx > 240) sx = 240;
        int sy = (py > 142) ? 142 : ((py < 16) ? 16 : py);
        for (int dy = -9; dy <= 9; dy++)
            for (int dx = -6; dx <= 6; dx++)
                fb[(sy + dy) * 256 + (sx + dx)] = (dy < -2) ? (Color){232, 48, 48, 255} : (Color){250, 224, 172, 255};
    } else {
        /* Authentic 315-5124 Mode 4 tilemap + 4bpp VRAM + 32-color CRAM */
        int nt_base = ((int)(st->vdp_reg[2] & 0x0E)) << 10;
        Color bd = csms_cram_color(st->cram[16 + (st->vdp_reg[7] & 15)]);
        for (int i = 0; i < 256 * 192; i++) fb[i] = bd;
        for (int ty = 0; ty < 24; ty++) {
            for (int tx = 0; tx < 32; tx++) {
                int off = (nt_base + (ty * 32 + tx) * 2) & 0x3FFE;
                uint16_t e = (uint16_t)st->vram[off] | ((uint16_t)st->vram[off + 1] << 8);
                int tid = e & 0x1FF, pal = (e & 0x800) ? 16 : 0;
                int tbase = (tid * 32) & 0x3FE0;
                for (int r = 0; r < 8; r++) {
                    uint8_t p0 = st->vram[tbase + r * 4], p1 = st->vram[tbase + r * 4 + 1];
                    uint8_t p2 = st->vram[tbase + r * 4 + 2], p3 = st->vram[tbase + r * 4 + 3];
                    for (int c = 0; c < 8; c++) {
                        int b = 7 - c;
                        int ci = ((p0 >> b) & 1) | (((p1 >> b) & 1) << 1) | (((p2 >> b) & 1) << 2) | (((p3 >> b) & 1) << 3);
                        if (ci) fb[(ty * 8 + r) * 256 + (tx * 8 + c)] = csms_cram_color(st->cram[pal + ci]);
                    }
                }
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){12, 14, 22, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("SMS Z80 | PC=$%04X AF=$%02X%02X BC=$%02X%02X HL=$%02X%02X | frame=%u coins=%u ret=%.2f",
             st->pc, st->a, st->f, st->b, st->c, st->h, st->l, st->frame_count, st->best_coins, st->ep_return),
             10, 192 * scale + 8, 17, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
