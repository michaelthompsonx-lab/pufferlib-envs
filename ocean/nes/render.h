#pragma once
/* Hardware NES (Ricoh 2A03 + 2C02 PPU) live Raylib visualizer (zero training overhead). */
#include "cnes_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline void cnes_render_state(const CNesState* st, const CNesRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static const Color nes_pal[64] = {
        {84,84,84,255},{0,30,116,255},{8,16,144,255},{48,0,136,255},{68,0,100,255},{92,0,48,255},{84,4,0,255},{60,24,0,255},
        {32,42,0,255},{8,58,0,255},{0,64,0,255},{0,60,0,255},{0,50,60,255},{0,0,0,255},{0,0,0,255},{0,0,0,255},
        {152,150,152,255},{8,76,196,255},{48,50,236,255},{92,30,228,255},{136,20,176,255},{160,20,100,255},{152,34,32,255},{120,60,0,255},
        {84,90,0,255},{40,114,0,255},{8,124,0,255},{0,118,40,255},{0,102,120,255},{0,0,0,255},{0,0,0,255},{0,0,0,255},
        {236,238,236,255},{76,154,236,255},{120,124,236,255},{176,98,236,255},{228,84,236,255},{236,88,180,255},{236,106,100,255},{212,136,32,255},
        {160,170,0,255},{116,196,0,255},{76,208,32,255},{56,204,108,255},{56,180,204,255},{60,60,60,255},{0,0,0,255},{0,0,0,255},
        {236,238,236,255},{168,204,236,255},{188,188,236,255},{212,178,236,255},{236,174,236,255},{236,174,212,255},{236,180,176,255},{228,196,144,255},
        {204,210,120,255},{180,222,120,255},{168,226,144,255},{152,226,180,255},{160,214,228,255},{160,162,160,255},{0,0,0,255},{0,0,0,255}
    };
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[256 * 240];
    const int scale = 3, hud_h = 36;
    if (!win_open) {
        InitWindow(256 * scale, 240 * scale + hud_h, "PufferLib Hardware NES (6502 + 2C02)");
        SetTargetFPS(60);
        Image img = { fb, 256, 240, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    Color bg = nes_pal[st->ppu.pal[0] & 63];
    if (st->profile == CNES_PROF_BUILTIN || (rom && rom->profile == CNES_PROF_BUILTIN)) {
        /* Crisp side-scrolling live render from real 6502 RAM ($0010-$002F) + PPU OAM */
        bg = (Color){92, 148, 252, 255};
        for (int i = 0; i < 256 * 240; i++) fb[i] = bg;
        int px = (int)st->ram[0x10] | ((int)st->ram[0x11] << 8);
        int py = (int)st->ram[0x12];
        if (py == 0) py = 180;
        int cam = (px > 120) ? (px - 120) : 0;
        /* Ground & bricks */
        for (int y = 200; y < 240; y++)
            for (int x = 0; x < 256; x++)
                fb[y * 256 + x] = (((x + cam) / 16 + y / 16) & 1) ? (Color){184, 92, 32, 255} : (Color){152, 72, 20, 255};
        /* Coins */
        for (int c = 0; c < 16; c++) {
            int cx = c * 28 + 32 - cam;
            if (cx >= 4 && cx < 252) {
                for (int dy = -5; dy <= 5; dy++)
                    for (int dx = -4; dx <= 4; dx++)
                        if (dx * dx + dy * dy <= 20) fb[(168 + dy) * 256 + (cx + dx)] = (Color){252, 216, 48, 255};
            }
        }
        /* Flagpole goal */
        int gx = 384 - cam;
        if (gx >= 4 && gx < 252) {
            for (int y = 80; y < 200; y++) fb[y * 256 + gx] = WHITE;
            for (int y = 80; y < 100; y++)
                for (int x = gx + 1; x < gx + 18 && x < 256; x++) fb[y * 256 + x] = (Color){40, 220, 80, 255};
        }
        /* Player sprite (red/blue hero) */
        int sx = px - cam;
        if (sx < 8) sx = 8; if (sx > 240) sx = 240;
        int sy = (py > 188) ? 188 : ((py < 20) ? 20 : py);
        for (int dy = -12; dy < 12; dy++)
            for (int dx = -6; dx < 6; dx++) {
                int xx = sx + dx, yy = sy + dy;
                if (xx >= 0 && xx < 256 && yy >= 0 && yy < 240)
                    fb[yy * 256 + xx] = (dy < -4) ? (Color){228, 40, 40, 255} : ((dy < 4) ? (Color){252, 200, 152, 255} : (Color){40, 80, 228, 255});
            }
    } else {
        /* Authentic 2C02 Nametable + CHR ROM + OAM sprite framebuffer for external .nes ROMs */
        for (int i = 0; i < 256 * 240; i++) fb[i] = bg;
        int bg_pt = (st->ppu.ctrl & 0x10) ? 0x1000 : 0x0000;
        int sp_pt = (st->ppu.ctrl & 0x08) ? 0x1000 : 0x0000;
        uint32_t chr_mask = (rom && rom->chr_size) ? (rom->chr_size - 1u) : 0x1FFFu;
        for (int ty = 0; ty < 30; ty++) {
            for (int tx = 0; tx < 32; tx++) {
                uint8_t tile = st->ppu.vram[ty * 32 + tx];
                uint8_t attr = st->ppu.vram[0x3C0 + (ty / 4) * 8 + (tx / 4)];
                int shift = ((ty & 2) ? 4 : 0) + ((tx & 2) ? 2 : 0);
                int pal_id = (attr >> shift) & 3;
                for (int r = 0; r < 8; r++) {
                    uint32_t addr = (uint32_t)(bg_pt + tile * 16 + r);
                    uint8_t p0 = rom ? rom->chr[addr & chr_mask] : 0;
                    uint8_t p1 = rom ? rom->chr[(addr + 8u) & chr_mask] : 0;
                    for (int c = 0; c < 8; c++) {
                        int ci = (((p0 >> (7 - c)) & 1) | (((p1 >> (7 - c)) & 1) << 1));
                        if (ci) fb[(ty * 8 + r) * 256 + (tx * 8 + c)] = nes_pal[st->ppu.pal[pal_id * 4 + ci] & 63];
                    }
                }
            }
        }
        /* 64 OAM hardware sprites */
        for (int s = 63; s >= 0; s--) {
            int sy = (int)st->ppu.oam[s * 4 + 0] + 1;
            uint8_t tile = st->ppu.oam[s * 4 + 1];
            uint8_t at = st->ppu.oam[s * 4 + 2];
            int sx = (int)st->ppu.oam[s * 4 + 3];
            int pal_id = at & 3;
            for (int r = 0; r < 8; r++) {
                int ry = (at & 0x80) ? (7 - r) : r;
                uint32_t addr = (uint32_t)(sp_pt + tile * 16 + ry);
                uint8_t p0 = rom ? rom->chr[addr & chr_mask] : 0;
                uint8_t p1 = rom ? rom->chr[(addr + 8u) & chr_mask] : 0;
                for (int c = 0; c < 8; c++) {
                    int rx = (at & 0x40) ? (7 - c) : c;
                    int ci = (((p0 >> (7 - rx)) & 1) | (((p1 >> (7 - rx)) & 1) << 1));
                    int py = sy + r, px = sx + c;
                    if (ci && py >= 0 && py < 240 && px >= 0 && px < 256)
                        fb[py * 256 + px] = nes_pal[st->ppu.pal[16 + pal_id * 4 + ci] & 63];
                }
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){12, 14, 20, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("NES 6502 | PC=$%04X A=$%02X X=$%02X Y=$%02X | step=%u score=%u ret=%.2f",
             st->cpu.pc, st->cpu.a, st->cpu.x, st->cpu.y, st->step_count, st->score, st->ep_return_milli * 0.001f),
             10, 240 * scale + 8, 18, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
