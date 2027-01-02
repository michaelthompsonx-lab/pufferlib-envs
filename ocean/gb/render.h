#pragma once
/* Hardware Game Boy / Game Boy Color (Sharp SM83 + DMG/CGB PPU) live Raylib visualizer. */
#include "cgb_types.h"
#include <stdio.h>
#include <stdlib.h>

static inline Color cgb_rgb555(uint16_t c) {
    return (Color){ (unsigned char)((c & 31) * 8), (unsigned char)(((c >> 5) & 31) * 8), (unsigned char)(((c >> 10) & 31) * 8), 255 };
}

static inline void cgb_render_state(const CGbState* st, const CGbRom* rom) {
#ifndef PUF_CUSTOM_WINDOW
    static const Color dmg_pal[4] = {
        {224, 248, 208, 255}, {136, 192, 112, 255}, {52, 104, 86, 255}, {8, 24, 32, 255}
    };
    static int win_open = 0;
    static Texture2D tex = {0};
    static Color fb[160 * 144];
    const int scale = 4, hud_h = 36;
    if (!win_open) {
        InitWindow(160 * scale, 144 * scale + hud_h, "PufferLib Hardware Game Boy / GBC (SM83)");
        SetTargetFPS(60);
        Image img = { fb, 160, 144, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        tex = LoadTextureFromImage(img);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    if (st->profile == CGB_PROF_BUILTIN || (rom && rom->is_builtin)) {
        for (int i = 0; i < 160 * 144; i++) fb[i] = dmg_pal[0];
        int px = (int)st->wram[0x0010];
        int py = (int)st->wram[0x0011];
        if (py == 0) py = 100;
        for (int y = 116; y < 144; y++)
            for (int x = 0; x < 160; x++) fb[y * 160 + x] = (((x >> 3) + (y >> 3)) & 1) ? dmg_pal[2] : dmg_pal[1];
        int gx = (int)st->wram[0x0012];
        if (gx < 10 || gx > 152) gx = 136;
        for (int dy = -6; dy <= 6; dy++)
            for (int dx = -6; dx <= 6; dx++) {
                int xx = gx + dx, yy = 104 + dy;
                if (xx >= 0 && xx < 160 && yy >= 0 && yy < 144) fb[yy * 160 + xx] = dmg_pal[2];
            }
        int sx = (px < 8) ? 8 : ((px > 152) ? 152 : px);
        int sy = (py < 12) ? 12 : ((py > 110) ? 110 : py);
        for (int dy = -6; dy <= 6; dy++)
            for (int dx = -5; dx <= 5; dx++) {
                int xx = sx + dx, yy = sy + dy;
                if (xx >= 0 && xx < 160 && yy >= 0 && yy < 144) fb[yy * 160 + xx] = dmg_pal[3];
            }
    } else {
        /* Authentic DMG / CGB Tilemap + OAM PPU framebuffer from VRAM & BG/OBJ palettes */
        uint8_t lcdc = st->io[0x40];
        uint8_t scy = st->io[0x42], scx = st->io[0x43], bgp = st->io[0x47], obp0 = st->io[0x48], obp1 = st->io[0x49];
        int map_base = (lcdc & 0x08) ? 0x1C00 : 0x1800;
        int unsigned_td = (lcdc & 0x10) != 0;
        for (int y = 0; y < 144; y++) {
            int my = (y + scy) & 255;
            for (int x = 0; x < 160; x++) {
                int mx = (x + scx) & 255;
                int moff = map_base + (my >> 3) * 32 + (mx >> 3);
                uint8_t tid = st->vram[moff];
                uint8_t attr = st->cgb_mode ? st->vram[0x2000 + moff] : 0;
                int vbank = (st->cgb_mode && (attr & 0x08)) ? 0x2000 : 0;
                int toff = unsigned_td ? ((int)tid * 16) : (0x1000 + (int)(int8_t)tid * 16);
                int ty = (attr & 0x40) ? (7 - (my & 7)) : (my & 7);
                int tx = (attr & 0x20) ? (mx & 7) : (7 - (mx & 7));
                uint8_t lo = st->vram[vbank + toff + ty * 2];
                uint8_t hi = st->vram[vbank + toff + ty * 2 + 1];
                int ci = ((lo >> tx) & 1) | (((hi >> tx) & 1) << 1);
                if (st->cgb_mode) {
                    int pi = (attr & 7) * 8 + ci * 2;
                    uint16_t c15 = (uint16_t)st->bg_pal[pi] | ((uint16_t)st->bg_pal[pi + 1] << 8);
                    fb[y * 160 + x] = cgb_rgb555(c15);
                } else {
                    fb[y * 160 + x] = dmg_pal[(bgp >> (ci * 2)) & 3];
                }
            }
        }
        /* 40 OAM sprites */
        int sh = (lcdc & 0x04) ? 16 : 8;
        for (int s = 39; s >= 0; s--) {
            int sy = (int)st->oam[s * 4 + 0] - 16;
            int sx = (int)st->oam[s * 4 + 1] - 8;
            uint8_t tid = st->oam[s * 4 + 2] & (sh == 16 ? 0xFE : 0xFF);
            uint8_t at = st->oam[s * 4 + 3];
            int vbank = (st->cgb_mode && (at & 0x08)) ? 0x2000 : 0;
            for (int r = 0; r < sh; r++) {
                int py = sy + r; if (py < 0 || py >= 144) continue;
                int ry = (at & 0x40) ? (sh - 1 - r) : r;
                uint8_t lo = st->vram[vbank + tid * 16 + ry * 2];
                uint8_t hi = st->vram[vbank + tid * 16 + ry * 2 + 1];
                for (int c = 0; c < 8; c++) {
                    int px = sx + c; if (px < 0 || px >= 160) continue;
                    int rx = (at & 0x20) ? c : (7 - c);
                    int ci = ((lo >> rx) & 1) | (((hi >> rx) & 1) << 1);
                    if (!ci) continue;
                    if (st->cgb_mode) {
                        int pi = (at & 7) * 8 + ci * 2;
                        uint16_t c15 = (uint16_t)st->obj_pal[pi] | ((uint16_t)st->obj_pal[pi + 1] << 8);
                        fb[py * 160 + px] = cgb_rgb555(c15);
                    } else {
                        uint8_t op = (at & 0x10) ? obp1 : obp0;
                        fb[py * 160 + px] = dmg_pal[(op >> (ci * 2)) & 3];
                    }
                }
            }
        }
    }
    UpdateTexture(tex, fb);
    BeginDrawing();
    ClearBackground((Color){14, 18, 16, 255});
    DrawTextureEx(tex, (Vector2){0, 0}, 0.0f, (float)scale, WHITE);
    DrawText(TextFormat("%s SM83 | PC=$%04X AF=$%02X%02X BC=$%02X%02X | frame=%u ret=%.2f",
             st->cgb_mode ? "GBC" : "DMG", st->cpu.pc, st->cpu.a, st->cpu.f, st->cpu.b, st->cpu.c, st->frame, st->ep_return),
             10, 144 * scale + 8, 18, RAYWHITE);
    EndDrawing();
    puf_web_vsync();
#else
    (void)st; (void)rom;
#endif
}
