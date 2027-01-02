#pragma once
/* Hardware Game Boy Advance (ARM7TDMI + 240x160 PPU) live Raylib visualizer. */
#include "cgba_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline Color cgba_rgb555(uint16_t c) {
    return (Color){ (unsigned char)((c & 31) * 8), (unsigned char)(((c >> 5) & 31) * 8), (unsigned char)(((c >> 10) & 31) * 8), 255 };
}

static inline void cgba_render_state(const CGbaState* st, const CGbaRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[240 * 160];
    const int scale = 3, hud_h = 36;
    if (!win_open) {
        InitWindow(240 * scale, 160 * scale + hud_h, "PufferLib Hardware GBA (ARM7TDMI)");
        SetTargetFPS(60);
        Image img = { fb, 240, 160, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    uint16_t dispcnt = (uint16_t)st->io[0] | ((uint16_t)st->io[1] << 8);
    int mode = dispcnt & 7;
    if (st->profile == CGBA_PROF_BUILTIN || (rom && rom->is_builtin)) {
        for (int i = 0; i < 240 * 160; i++) fb[i] = (Color){24, 34, 62, 255};
        int px = (int)st->iwram[0x00] | ((int)st->iwram[0x01] << 8);
        int py = (int)st->iwram[0x04] | ((int)st->iwram[0x05] << 8);
        if (py == 0) py = 110;
        for (int y = 128; y < 160; y++)
            for (int x = 0; x < 240; x++) fb[y * 240 + x] = (((x >> 4) + (y >> 4)) & 1) ? (Color){64, 156, 84, 255} : (Color){48, 128, 68, 255};
        int sx = (px % 220) + 10;
        int sy = (py > 120) ? 120 : ((py < 16) ? 16 : py);
        for (int dy = -8; dy <= 8; dy++)
            for (int dx = -6; dx <= 6; dx++)
                fb[(sy + dy) * 240 + (sx + dx)] = (dy < -2) ? (Color){240, 72, 72, 255} : (Color){250, 210, 80, 255};
        /* Show live OAM/VRAM activity strip in upper-right */
        for (int i = 0; i < 64; i++) {
            uint8_t v = st->oam[i];
            for (int dy = 0; dy < 4; dy++)
                for (int dx = 0; dx < 2; dx++) fb[(8 + dy) * 240 + (100 + i * 2 + dx)] = (Color){v, (unsigned char)(v ^ 0x55), 220, 255};
        }
    } else if (mode == 3) {
        /* Mode 3: 240x160 15-bit direct bitmap */
        for (int i = 0; i < 240 * 160; i++) {
            uint16_t c = (uint16_t)st->vram[i * 2] | ((uint16_t)st->vram[i * 2 + 1] << 8);
            fb[i] = cgba_rgb555(c);
        }
    } else if (mode == 4) {
        /* Mode 4: 240x160 8-bit paletted bitmap */
        int base = (dispcnt & 0x10) ? 0xA000 : 0;
        for (int i = 0; i < 240 * 160; i++) {
            uint8_t ci = st->vram[base + i];
            uint16_t c = (uint16_t)st->pram[ci * 2] | ((uint16_t)st->pram[ci * 2 + 1] << 8);
            fb[i] = cgba_rgb555(c);
        }
    } else {
        /* Mode 0/1/2: BG0 Tilemap + PRAM + OAM */
        uint16_t bg0cnt = (uint16_t)st->io[0x08] | ((uint16_t)st->io[0x09] << 8);
        int cbb = ((bg0cnt >> 2) & 3) * 0x4000;
        int sbb = ((bg0cnt >> 8) & 31) * 0x0800;
        int is8bpp = (bg0cnt & 0x80) != 0;
        uint16_t hofs = (uint16_t)st->io[0x10] | ((uint16_t)st->io[0x11] << 8);
        uint16_t vofs = (uint16_t)st->io[0x12] | ((uint16_t)st->io[0x13] << 8);
        uint16_t bd = (uint16_t)st->pram[0] | ((uint16_t)st->pram[1] << 8);
        Color bdc = cgba_rgb555(bd);
        for (int y = 0; y < 160; y++) {
            int my = (y + vofs) & 255;
            for (int x = 0; x < 240; x++) {
                int mx = (x + hofs) & 255;
                int se_off = sbb + ((my >> 3) * 32 + (mx >> 3)) * 2;
                uint16_t se = (uint16_t)st->vram[se_off & 0xFFFF] | ((uint16_t)st->vram[(se_off + 1) & 0xFFFF] << 8);
                int tid = se & 0x3FF;
                int tx = (se & 0x400) ? (7 - (mx & 7)) : (mx & 7);
                int ty = (se & 0x800) ? (7 - (my & 7)) : (my & 7);
                int ci = 0;
                if (is8bpp) {
                    int off = cbb + tid * 64 + ty * 8 + tx;
                    ci = (off < CGBA_VRAM_SIZE) ? st->vram[off] : 0;
                } else {
                    int off = cbb + tid * 32 + ty * 4 + (tx >> 1);
                    uint8_t b = (off < CGBA_VRAM_SIZE) ? st->vram[off] : 0;
                    int nib = (tx & 1) ? (b >> 4) : (b & 15);
                    ci = nib ? (((se >> 12) & 15) * 16 + nib) : 0;
                }
                fb[y * 240 + x] = ci ? cgba_rgb555((uint16_t)st->pram[ci * 2] | ((uint16_t)st->pram[ci * 2 + 1] << 8)) : bdc;
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){12, 14, 20, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("GBA ARM7TDMI (%s) | PC=$%08X R0=$%08X | frame=%u ret=%.2f",
             (st->cpu.cpsr & CGBA_CPSR_T) ? "Thumb" : "ARM", st->cpu.r[15], st->cpu.r[0], st->frame, st->ep_return),
             10, 160 * scale + 8, 18, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
