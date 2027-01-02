#pragma once
/* Hardware Sega Genesis / Mega Drive (Motorola 68000 + VDP) live Raylib visualizer. */
#include "cgen_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline Color cgen_cram_color(uint16_t w) {
    /* Genesis CRAM: 0000 BBB0 GGG0 RRR0 */
    unsigned char r = (unsigned char)(((w >> 1) & 7) * 36);
    unsigned char g = (unsigned char)(((w >> 5) & 7) * 36);
    unsigned char b = (unsigned char)(((w >> 9) & 7) * 36);
    return (Color){ r, g, b, 255 };
}

static inline void cgen_render_state(const CGenState* st, const CGenRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[320 * 224];
    const int scale = 2, hud_h = 36;
    if (!win_open) {
        InitWindow(320 * scale, 224 * scale + hud_h, "PufferLib Hardware Sega Genesis (MC68000 + VDP)");
        SetTargetFPS(60);
        Image img = { fb, 320, 224, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    if (rom && rom->is_builtin) {
        /* Green Hill Zone inspired live render from real 68000 big-endian WRAM ($0000-$00FF) */
        for (int y = 0; y < 224; y++) {
            Color sky = (y < 120) ? (Color){40, 108, 228, 255} : (Color){72, 168, 240, 255};
            for (int x = 0; x < 320; x++) fb[y * 320 + x] = sky;
        }
        int px = ((int)st->wram[0x00] << 8) | st->wram[0x01];
        int py = ((int)st->wram[0x02] << 8) | st->wram[0x03];
        if (py == 0) py = 160;
        int cam = (px > 140) ? (px - 140) : 0;
        for (int y = 176; y < 224; y++)
            for (int x = 0; x < 320; x++)
                fb[y * 320 + x] = (y < 184) ? (Color){44, 212, 68, 255} : ((((x + cam) >> 4) + (y >> 4)) & 1 ? (Color){184, 112, 48, 255} : (Color){128, 72, 28, 255});
        /* Golden rings */
        for (int r = 0; r < 16; r++) {
            int rx = r * 32 + 48 - cam;
            if (rx >= 6 && rx < 314)
                for (int dy = -5; dy <= 5; dy++)
                    for (int dx = -5; dx <= 5; dx++) {
                        int d2 = dx * dx + dy * dy;
                        if (d2 >= 9 && d2 <= 25) fb[(156 + dy) * 320 + (rx + dx)] = (Color){252, 224, 40, 255};
                    }
        }
        /* Blue hedgehog hero */
        int sx = px - cam; if (sx < 12) sx = 12; if (sx > 304) sx = 304;
        int sy = (py > 164) ? 164 : ((py < 20) ? 20 : py);
        for (int dy = -10; dy <= 10; dy++)
            for (int dx = -8; dx <= 8; dx++)
                if (dx * dx + dy * dy <= 88)
                    fb[(sy + dy) * 320 + (sx + dx)] = (dy > 5) ? (Color){236, 40, 40, 255} : (Color){36, 92, 248, 255};
    } else {
        /* Authentic Genesis VDP Plane A + 4bpp VRAM + 64-color CRAM */
        int plane_a = ((int)(st->vdp_reg[2] & 0x38)) << 10;
        Color bd = cgen_cram_color(st->cram[st->vdp_reg[7] & 63]);
        for (int i = 0; i < 320 * 224; i++) fb[i] = bd;
        for (int ty = 0; ty < 28; ty++) {
            for (int tx = 0; tx < 40; tx++) {
                int off = (plane_a + (ty * 64 + tx) * 2) & 0xFFFE;
                uint16_t e = ((uint16_t)st->vram[off] << 8) | st->vram[off + 1];
                int tid = e & 0x7FF, pal = (e >> 13) & 3;
                int tbase = (tid * 32) & 0xFFE0;
                for (int r = 0; r < 8; r++) {
                    for (int c = 0; c < 8; c++) {
                        uint8_t b = st->vram[(tbase + r * 4 + (c >> 1)) & 0xFFFF];
                        int ci = (c & 1) ? (b & 15) : (b >> 4);
                        if (ci) fb[(ty * 8 + r) * 320 + (tx * 8 + c)] = cgen_cram_color(st->cram[pal * 16 + ci]);
                    }
                }
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){10, 12, 20, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("GENESIS 68K | PC=$%06X D0=$%08X SR=$%04X | frame=%u rings=%u ret=%.2f",
             st->pc, st->d[0], st->sr, st->frame_count, st->best_rings, st->ep_return),
             10, 224 * scale + 8, 17, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
