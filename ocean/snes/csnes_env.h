#ifndef CSNES_ENV_H
#define CSNES_ENV_H

#include "csnes_cpu.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef CSNES_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Built-in Original Assembled WDC 65C816 LoROM SNES Cartridge
// ============================================================================
// Genuine 65C816 16-bit native-mode machine code executing on real SNES hardware:
//   - RESET vector ($00:FFFC -> $8000): CLC; XCE (enter Native 65C816 mode!),
//     REP #$30 (16-bit A/X/Y!), initializes stack $1FFF, WRAM state $0000..$001F,
//     enables NMI + Auto-Joypad ($4200 = $81), enters Main Loop!
//   - NMI VBlank ISR ($00:FFEA -> $8080): reads $4210, runs real SNES DMA Ch-0
//     ($420B = $01) copying Shadow OAM ($7E:0200, 64 bytes) -> Hardware OAM ($2104),
//     increments vblank_flag ($001E), returns via RTI!
//   - Main Loop ($8100): waits via real 65C816 `WAI`, reads real 16-bit Auto-Joypad
//     ($4218/$4219), moves player (px, py) on 16x16 grid every 4th frame, patrols enemy,
//     detects gem pickup (16-bit score += 10, badges++, LFSR respawn), enemy collision
//     (hp--, game_over), and writes real 4-byte SNES OAM sprites at $7E:0200!
// ============================================================================

static inline void csnes_e1(uint8_t* r, uint16_t* pc, uint8_t a) { r[(*pc)++ - 0x8000] = a; }
static inline void csnes_e2(uint8_t* r, uint16_t* pc, uint8_t a, uint8_t b) { csnes_e1(r, pc, a); csnes_e1(r, pc, b); }
static inline void csnes_e3(uint8_t* r, uint16_t* pc, uint8_t a, uint16_t v) {
    csnes_e1(r, pc, a); csnes_e1(r, pc, (uint8_t)(v & 0xFF)); csnes_e1(r, pc, (uint8_t)(v >> 8));
}

static inline void csnes_build_builtin_rom(CSnesRom* out) {
    memset(out, 0, sizeof(CSnesRom));
    out->rom_size = 32768; // 32 KB LoROM bank 0 ($00:8000-$00:FFFF)
    out->map_mode = CSNES_MAP_LOROM;
    out->is_builtin = 1;
    uint8_t* r = out->rom;

    // SNES LoROM Header at $00:FFC0 ($7FC0 in ROM)
    const char* title = "CSNES-65C816-QUEST   ";
    for (int i = 0; i < 21; ++i) r[0x7FC0 + i] = (uint8_t)title[i];
    r[0x7FD5] = 0x20; // LoROM
    // Native NMI vector ($FFEA) = $8080, Emulation RESET vector ($FFFC) = $8000
    r[0x7FEA] = 0x80; r[0x7FEB] = 0x80;
    r[0x7FFC] = 0x00; r[0x7FFD] = 0x80;

    // WRAM Direct-Page Layout ($0000..$001F, 16-bit words in Native mode!):
    //   $00 = px, $02 = py, $04 = gx, $06 = gy, $08 = ex, $0A = ey,
    //   $0C = score, $0E = badges, $10 = hp (5), $12 = game_over,
    //   $14 = frame_cnt, $16 = lfsr, $18 = enemy_dir, $1A = joy1_state, $1C = tmp, $1E = vb_flag

    // 1. RESET Boot at $8000
    uint16_t p = 0x8000;
    csnes_e1(r, &p, 0x78);             // SEI
    csnes_e1(r, &p, 0x18);             // CLC
    csnes_e1(r, &p, 0xFB);             // XCE -> Native 65C816 mode!
    csnes_e2(r, &p, 0xC2, 0x30);       // REP #$30 -> 16-bit A, X, Y!
    csnes_e3(r, &p, 0xA9, 0x1FFF);     // LDA #$1FFF
    csnes_e1(r, &p, 0x1B);             // TCS (SP = $1FFF)
    csnes_e3(r, &p, 0xA9, 0x0000);     // LDA #$0000
    csnes_e1(r, &p, 0x5B);             // TCD (Direct Page = $0000)

    // Init WRAM game state ($00..$1E)
    csnes_e3(r, &p, 0xA9, 4);  csnes_e2(r, &p, 0x85, 0x00); // px = 4
    csnes_e3(r, &p, 0xA9, 4);  csnes_e2(r, &p, 0x85, 0x02); // py = 4
    csnes_e3(r, &p, 0xA9, 11); csnes_e2(r, &p, 0x85, 0x04); // gx = 11
    csnes_e3(r, &p, 0xA9, 9);  csnes_e2(r, &p, 0x85, 0x06); // gy = 9
    csnes_e3(r, &p, 0xA9, 8);  csnes_e2(r, &p, 0x85, 0x08); // ex = 8
    csnes_e3(r, &p, 0xA9, 12); csnes_e2(r, &p, 0x85, 0x0A); // ey = 12
    csnes_e2(r, &p, 0x64, 0x0C); // STZ score
    csnes_e2(r, &p, 0x64, 0x0E); // STZ badges
    csnes_e3(r, &p, 0xA9, 5);  csnes_e2(r, &p, 0x85, 0x10); // hp = 5
    csnes_e2(r, &p, 0x64, 0x12); // STZ game_over
    csnes_e2(r, &p, 0x64, 0x14); // STZ frame_cnt
    csnes_e3(r, &p, 0xA9, 0x5D); csnes_e2(r, &p, 0x85, 0x16); // lfsr
    csnes_e2(r, &p, 0x64, 0x18); // STZ enemy_dir
    csnes_e2(r, &p, 0x64, 0x1E); // STZ vb_flag

    // Enable NMI + Auto-Joypad ($4200 = $81) in 8-bit A then back to 16-bit A
    csnes_e2(r, &p, 0xE2, 0x20);       // SEP #$20 (8-bit A)
    csnes_e2(r, &p, 0xA9, 0x81);       // LDA #$81
    csnes_e3(r, &p, 0x8D, 0x4200);     // STA $4200 (NMITIMEN)
    csnes_e2(r, &p, 0xC2, 0x20);       // REP #$20 (16-bit A)
    csnes_e1(r, &p, 0x58);             // CLI
    csnes_e3(r, &p, 0x4C, 0x8100);     // JMP $8100 (main_loop)

    // 2. Native NMI VBlank ISR at $8080
    //    Reads $4210, fires real SNES DMA Ch-0 ($7E:0200 -> $2104 OAM, 64 bytes), sets vb_flag!
    p = 0x8080;
    csnes_e1(r, &p, 0x08);             // PHP
    csnes_e2(r, &p, 0xC2, 0x20);       // REP #$20
    csnes_e1(r, &p, 0x48);             // PHA (16-bit)
    csnes_e2(r, &p, 0xE2, 0x20);       // SEP #$20 (8-bit A for PPU/DMA regs)
    csnes_e3(r, &p, 0xAD, 0x4210);     // LDA $4210 (ack RDNMI)
    csnes_e2(r, &p, 0xA9, 0x00);
    csnes_e3(r, &p, 0x8D, 0x2102);     // OAMADDL = 0
    csnes_e3(r, &p, 0x8D, 0x2103);     // OAMADDH = 0
    csnes_e3(r, &p, 0x8D, 0x4300);     // DMAP0 = $00 (1-byte write, inc A)
    csnes_e2(r, &p, 0xA9, 0x04);
    csnes_e3(r, &p, 0x8D, 0x4301);     // BBAD0 = $04 ($2104 OAMDATA)
    csnes_e2(r, &p, 0xA9, 0x00); csnes_e3(r, &p, 0x8D, 0x4302); // A1T0L = $00
    csnes_e2(r, &p, 0xA9, 0x02); csnes_e3(r, &p, 0x8D, 0x4303); // A1T0H = $02 ($0200)
    csnes_e2(r, &p, 0xA9, 0x7E); csnes_e3(r, &p, 0x8D, 0x4304); // A1B0  = $7E
    csnes_e2(r, &p, 0xA9, 0x40); csnes_e3(r, &p, 0x8D, 0x4305); // DAS0L = 64 bytes
    csnes_e2(r, &p, 0xA9, 0x00); csnes_e3(r, &p, 0x8D, 0x4306); // DAS0H = 0
    csnes_e2(r, &p, 0xA9, 0x01); csnes_e3(r, &p, 0x8D, 0x420B); // MDMAEN = Ch-0 FIRE!
    csnes_e2(r, &p, 0xC2, 0x20);       // REP #$20
    csnes_e2(r, &p, 0xE6, 0x1E);       // INC $1E (vb_flag)
    csnes_e1(r, &p, 0x68);             // PLA (16-bit)
    csnes_e1(r, &p, 0x28);             // PLP
    csnes_e1(r, &p, 0x40);             // RTI

    // 3. Main Loop at $8100 (Native 16-bit A/X/Y mode!)
    p = 0x8100;
    uint16_t main_loop = p;
    uint16_t wait_vb = p;
    csnes_e1(r, &p, 0xCB);             // WAI (halts until VBlank NMI!)
    csnes_e2(r, &p, 0xA5, 0x1E);       // LDA vb_flag
    csnes_e2(r, &p, 0xF0, (uint8_t)((int)wait_vb - (int)(p + 2))); // BEQ wait_vb
    csnes_e2(r, &p, 0x64, 0x1E);       // STZ vb_flag

    // frame_cnt++
    csnes_e2(r, &p, 0xE6, 0x14);       // INC $14
    // Read 16-bit Auto-Joypad ($4218/$4219) into $1A!
    csnes_e3(r, &p, 0xAD, 0x4218);     // LDA $4218 (16-bit!)
    csnes_e2(r, &p, 0x85, 0x1A);       // STA joy1_state

    // Move player & patrol enemy every 4th frame (frame_cnt & 3 == 0)
    csnes_e2(r, &p, 0xA5, 0x14);
    csnes_e3(r, &p, 0x29, 0x0003);     // AND #3
    uint16_t skip_mv = p; csnes_e2(r, &p, 0xD0, 0); // BNE skip_mv

    // Right ($0100)
    csnes_e2(r, &p, 0xA5, 0x1A); csnes_e3(r, &p, 0x89, CSNES_BTN_RIGHT);
    uint16_t nr = p; csnes_e2(r, &p, 0xF0, 0);
    csnes_e2(r, &p, 0xA5, 0x00); csnes_e3(r, &p, 0xC9, 15);
    uint16_t nr2 = p; csnes_e2(r, &p, 0xB0, 0);
    csnes_e2(r, &p, 0xE6, 0x00);
    r[nr + 1 - 0x8000]  = (uint8_t)(p - (nr + 2));
    r[nr2 + 1 - 0x8000] = (uint8_t)(p - (nr2 + 2));

    // Left ($0200)
    csnes_e2(r, &p, 0xA5, 0x1A); csnes_e3(r, &p, 0x89, CSNES_BTN_LEFT);
    uint16_t nl = p; csnes_e2(r, &p, 0xF0, 0);
    csnes_e2(r, &p, 0xA5, 0x00);
    uint16_t nl2 = p; csnes_e2(r, &p, 0xF0, 0);
    csnes_e2(r, &p, 0xC6, 0x00);
    r[nl + 1 - 0x8000]  = (uint8_t)(p - (nl + 2));
    r[nl2 + 1 - 0x8000] = (uint8_t)(p - (nl2 + 2));

    // Down ($0400)
    csnes_e2(r, &p, 0xA5, 0x1A); csnes_e3(r, &p, 0x89, CSNES_BTN_DOWN);
    uint16_t nd = p; csnes_e2(r, &p, 0xF0, 0);
    csnes_e2(r, &p, 0xA5, 0x02); csnes_e3(r, &p, 0xC9, 15);
    uint16_t nd2 = p; csnes_e2(r, &p, 0xB0, 0);
    csnes_e2(r, &p, 0xE6, 0x02);
    r[nd + 1 - 0x8000]  = (uint8_t)(p - (nd + 2));
    r[nd2 + 1 - 0x8000] = (uint8_t)(p - (nd2 + 2));

    // Up ($0800)
    csnes_e2(r, &p, 0xA5, 0x1A); csnes_e3(r, &p, 0x89, CSNES_BTN_UP);
    uint16_t nu = p; csnes_e2(r, &p, 0xF0, 0);
    csnes_e2(r, &p, 0xA5, 0x02);
    uint16_t nu2 = p; csnes_e2(r, &p, 0xF0, 0);
    csnes_e2(r, &p, 0xC6, 0x02);
    r[nu + 1 - 0x8000]  = (uint8_t)(p - (nu + 2));
    r[nu2 + 1 - 0x8000] = (uint8_t)(p - (nu2 + 2));

    // Enemy patrol ex ($08) between 2..13
    csnes_e2(r, &p, 0xA5, 0x18);
    uint16_t en_l = p; csnes_e2(r, &p, 0xD0, 0);
    csnes_e2(r, &p, 0xE6, 0x08);
    csnes_e2(r, &p, 0xA5, 0x08); csnes_e3(r, &p, 0xC9, 13);
    uint16_t ed1 = p; csnes_e2(r, &p, 0x90, 0);
    csnes_e3(r, &p, 0xA9, 1); csnes_e2(r, &p, 0x85, 0x18);
    uint16_t ed2 = p; csnes_e2(r, &p, 0x80, 0);
    r[en_l + 1 - 0x8000] = (uint8_t)(p - (en_l + 2));
    csnes_e2(r, &p, 0xC6, 0x08);
    csnes_e2(r, &p, 0xA5, 0x08); csnes_e3(r, &p, 0xC9, 3);
    uint16_t ed3 = p; csnes_e2(r, &p, 0xB0, 0);
    csnes_e2(r, &p, 0x64, 0x18);
    r[ed1 + 1 - 0x8000] = (uint8_t)(p - (ed1 + 2));
    r[ed2 + 1 - 0x8000] = (uint8_t)(p - (ed2 + 2));
    r[ed3 + 1 - 0x8000] = (uint8_t)(p - (ed3 + 2));

    // Patch skip_mv
    r[skip_mv + 1 - 0x8000] = (uint8_t)(p - (skip_mv + 2));

    // Gem pickup check: |px - gx| <= 1 && |py - gy| <= 1
    csnes_e1(r, &p, 0x38);             // SEC
    csnes_e2(r, &p, 0xA5, 0x00);       // LDA px
    csnes_e2(r, &p, 0xE5, 0x04);       // SBC gx
    uint16_t dp1 = p; csnes_e2(r, &p, 0x10, 0); // BPL
    csnes_e3(r, &p, 0x49, 0xFFFF); csnes_e1(r, &p, 0x1A); // NEG A
    r[dp1 + 1 - 0x8000] = (uint8_t)(p - (dp1 + 2));
    csnes_e3(r, &p, 0xC9, 2);
    uint16_t ng1 = p; csnes_e2(r, &p, 0xB0, 0); // BCS no_gem

    csnes_e1(r, &p, 0x38);
    csnes_e2(r, &p, 0xA5, 0x02);
    csnes_e2(r, &p, 0xE5, 0x06);
    uint16_t dp2 = p; csnes_e2(r, &p, 0x10, 0);
    csnes_e3(r, &p, 0x49, 0xFFFF); csnes_e1(r, &p, 0x1A);
    r[dp2 + 1 - 0x8000] = (uint8_t)(p - (dp2 + 2));
    csnes_e3(r, &p, 0xC9, 2);
    uint16_t ng2 = p; csnes_e2(r, &p, 0xB0, 0);

    // Gem collected! score += 10, badges++ (cap 8), LFSR respawn (gx, gy)
    csnes_e1(r, &p, 0x18);
    csnes_e2(r, &p, 0xA5, 0x0C); csnes_e3(r, &p, 0x69, 10); csnes_e2(r, &p, 0x85, 0x0C);
    csnes_e2(r, &p, 0xA5, 0x0E); csnes_e3(r, &p, 0xC9, 8);
    uint16_t bcap = p; csnes_e2(r, &p, 0xB0, 0);
    csnes_e2(r, &p, 0xE6, 0x0E);
    r[bcap + 1 - 0x8000] = (uint8_t)(p - (bcap + 2));

    csnes_e1(r, &p, 0x18);
    csnes_e2(r, &p, 0xA5, 0x16); csnes_e3(r, &p, 0x69, 0x003B);
    csnes_e3(r, &p, 0x49, 0x005A); csnes_e2(r, &p, 0x85, 0x16);
    csnes_e2(r, &p, 0x85, 0x1C); // tmp
    csnes_e3(r, &p, 0x29, 0x000F); csnes_e2(r, &p, 0x85, 0x04); // gx
    csnes_e2(r, &p, 0xA5, 0x1C);
    csnes_e1(r, &p, 0x4A); csnes_e1(r, &p, 0x4A); csnes_e1(r, &p, 0x4A); csnes_e1(r, &p, 0x4A);
    csnes_e3(r, &p, 0x29, 0x000F); csnes_e2(r, &p, 0x85, 0x06); // gy

    r[ng1 + 1 - 0x8000] = (uint8_t)(p - (ng1 + 2));
    r[ng2 + 1 - 0x8000] = (uint8_t)(p - (ng2 + 2));

    // Enemy hit check: px == ex && py == ey
    csnes_e2(r, &p, 0xA5, 0x00); csnes_e2(r, &p, 0xC5, 0x08);
    uint16_t nh1 = p; csnes_e2(r, &p, 0xD0, 0);
    csnes_e2(r, &p, 0xA5, 0x02); csnes_e2(r, &p, 0xC5, 0x0A);
    uint16_t nh2 = p; csnes_e2(r, &p, 0xD0, 0);
    csnes_e2(r, &p, 0xA5, 0x10);
    uint16_t hz = p; csnes_e2(r, &p, 0xF0, 0);
    csnes_e2(r, &p, 0xC6, 0x10);
    csnes_e2(r, &p, 0xA5, 0x10);
    uint16_t hok = p; csnes_e2(r, &p, 0xD0, 0);
    csnes_e3(r, &p, 0xA9, 1); csnes_e2(r, &p, 0x85, 0x12);
    r[hz + 1 - 0x8000]  = (uint8_t)(p - (hz + 2));
    r[hok + 1 - 0x8000] = (uint8_t)(p - (hok + 2));
    csnes_e3(r, &p, 0xA9, 1); csnes_e2(r, &p, 0x85, 0x00); csnes_e2(r, &p, 0x85, 0x02);
    r[nh1 + 1 - 0x8000] = (uint8_t)(p - (nh1 + 2));
    r[nh2 + 1 - 0x8000] = (uint8_t)(p - (nh2 + 2));

    // Populate Shadow OAM at $0200 (8-bit A: byte0=X, byte1=Y, byte2=tile, byte3=attr)
    csnes_e2(r, &p, 0xE2, 0x20); // SEP #$20 (8-bit A)
    // Sprite 0: Player (X=px*8+8, Y=py*8+8)
    csnes_e2(r, &p, 0xA5, 0x00); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A);
    csnes_e1(r, &p, 0x18); csnes_e2(r, &p, 0x69, 8); csnes_e3(r, &p, 0x8D, 0x0200);
    csnes_e2(r, &p, 0xA5, 0x02); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A);
    csnes_e1(r, &p, 0x18); csnes_e2(r, &p, 0x69, 8); csnes_e3(r, &p, 0x8D, 0x0201);
    csnes_e2(r, &p, 0xA9, 1); csnes_e3(r, &p, 0x8D, 0x0202);
    // Sprite 1: Gem
    csnes_e2(r, &p, 0xA5, 0x04); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A);
    csnes_e1(r, &p, 0x18); csnes_e2(r, &p, 0x69, 8); csnes_e3(r, &p, 0x8D, 0x0204);
    csnes_e2(r, &p, 0xA5, 0x06); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A);
    csnes_e1(r, &p, 0x18); csnes_e2(r, &p, 0x69, 8); csnes_e3(r, &p, 0x8D, 0x0205);
    csnes_e2(r, &p, 0xA9, 2); csnes_e3(r, &p, 0x8D, 0x0206);
    // Sprite 2: Enemy
    csnes_e2(r, &p, 0xA5, 0x08); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A);
    csnes_e1(r, &p, 0x18); csnes_e2(r, &p, 0x69, 8); csnes_e3(r, &p, 0x8D, 0x0208);
    csnes_e2(r, &p, 0xA5, 0x0A); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A); csnes_e1(r, &p, 0x0A);
    csnes_e1(r, &p, 0x18); csnes_e2(r, &p, 0x69, 8); csnes_e3(r, &p, 0x8D, 0x0209);
    csnes_e2(r, &p, 0xA9, 3); csnes_e3(r, &p, 0x8D, 0x020A);
    csnes_e2(r, &p, 0xC2, 0x20); // REP #$20 (back to 16-bit A)

    csnes_e3(r, &p, 0x4C, main_loop); // JMP main_loop
}

// ============================================================================
// Real External .sfc / .smc Cartridge Loader (Auto-strips 512B SMC header & detects LoROM/HiROM)
// ============================================================================
static inline int csnes_score_header(const uint8_t* rom, uint32_t sz, uint32_t hdr) {
    if (hdr + 0x40 > sz) return -1;
    uint16_t comp = (uint16_t)rom[hdr + 0x1C] | ((uint16_t)rom[hdr + 0x1D] << 8);
    uint16_t csum = (uint16_t)rom[hdr + 0x1E] | ((uint16_t)rom[hdr + 0x1F] << 8);
    int sc = 0;
    if ((uint16_t)(comp ^ csum) == 0xFFFFu) sc += 4;
    uint16_t rst = (uint16_t)rom[hdr + 0x3C] | ((uint16_t)rom[hdr + 0x3D] << 8);
    if (rst >= 0x8000u) sc += 2;
    return sc;
}

static inline int csnes_load_snes_file(const char* path, CSnesRom* out) {
    if (!path || !path[0]) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    long skip = (sz % 1024 == 512) ? 512 : 0; // Strip 512-byte SMC copier header!
    sz -= skip;
    if (sz < 0x8000 || sz > CSNES_MAX_ROM) { fclose(f); return 0; }
    if (skip) fseek(f, skip, SEEK_SET);
    memset(out, 0, sizeof(CSnesRom));
    size_t nr = fread(out->rom, 1, (size_t)sz, f);
    fclose(f);
    if ((long)nr != sz) return 0;
    out->rom_size = (uint32_t)sz;
    int lo_sc = csnes_score_header(out->rom, out->rom_size, 0x7FC0u);
    int hi_sc = csnes_score_header(out->rom, out->rom_size, 0xFFC0u);
    out->map_mode = (hi_sc > lo_sc) ? CSNES_MAP_HIROM : CSNES_MAP_LOROM;
    out->is_builtin = 0;
    return 1;
}

// ============================================================================
// SNES RL Reset / Step / Observation
// ============================================================================

CSNES_HD uint16_t csnes_action_to_joy1(int action) {
    switch (action) {
        case 0:  return 0;
        case 1:  return CSNES_BTN_UP;
        case 2:  return CSNES_BTN_DOWN;
        case 3:  return CSNES_BTN_LEFT;
        case 4:  return CSNES_BTN_RIGHT;
        case 5:  return CSNES_BTN_B;
        case 6:  return CSNES_BTN_Y;
        case 7:  return CSNES_BTN_A;
        case 8:  return CSNES_BTN_X;
        case 9:  return CSNES_BTN_L;
        case 10: return CSNES_BTN_R;
        case 11: return CSNES_BTN_START;
        case 12: return (uint16_t)(CSNES_BTN_RIGHT | CSNES_BTN_B);
        case 13: return (uint16_t)(CSNES_BTN_RIGHT | CSNES_BTN_Y | CSNES_BTN_B);
        default: return 0;
    }
}

CSNES_HD int csnes_mark_visited(CSnesState* s, uint32_t key) {
    uint32_t h = (key * 2654435761u) >> 21;
    uint32_t w = h >> 5, m = 1u << (h & 31);
    if (s->visited[w] & m) return 0;
    s->visited[w] |= m;
    return 1;
}

CSNES_HD uint16_t csnes_wram16(const CSnesState* s, uint32_t off) {
    return (uint16_t)s->wram[off] | ((uint16_t)s->wram[off + 1] << 8);
}

CSNES_HD_NOINLINE void csnes_reset(CSnesState* s, const CSnesRom* rom, uint32_t seed, uint8_t profile, uint8_t frameskip) {
    memset(s, 0, sizeof(CSnesState));
    s->rng = seed ? seed : 0x5E516816u;
    s->profile = rom->is_builtin ? CSNES_PROF_BUILTIN : profile;
    s->frameskip = frameskip > 0 ? frameskip : 4;
    s->max_steps = 512;

    // Authentic 65C816 RESET state (Emulation mode E=1, M=1, X=1, I=1, S=$01FF)
    s->cpu.e = 1;
    s->cpu.p = CSNES_FLAG_M | CSNES_FLAG_X | CSNES_FLAG_I;
    s->cpu.s = 0x01FF;
    s->cpu.pb = 0x00;
    s->cpu.pc = csnes_read16(s, rom, 0x00, 0xFFFCu);

    for (int f = 0; f < 4; ++f) csnes_run_frame(s, rom);

    if (s->profile == CSNES_PROF_BUILTIN) {
        uint32_t r = csnes_xorshift32(&s->rng);
        uint16_t px = (uint16_t)(2 + (r & 3u)), py = (uint16_t)(2 + ((r >> 4) & 3u));
        uint16_t gx = (uint16_t)(9 + ((r >> 8) % 6u)), gy = (uint16_t)(7 + ((r >> 12) % 8u));
        s->wram[0x00] = (uint8_t)px; s->wram[0x01] = 0;
        s->wram[0x02] = (uint8_t)py; s->wram[0x03] = 0;
        s->wram[0x04] = (uint8_t)gx; s->wram[0x05] = 0;
        s->wram[0x06] = (uint8_t)gy; s->wram[0x07] = 0;
        s->wram[0x16] = (uint8_t)((r >> 16) | 1u);
        int dx = (int)px - (int)gx; if (dx < 0) dx = -dx;
        int dy = (int)py - (int)gy; if (dy < 0) dy = -dy;
        s->prev_metric = (float)(dx + dy);
        csnes_mark_visited(s, ((uint32_t)py << 4) | px);
    } else if (s->profile == CSNES_PROF_SMW) {
        s->prev_lives = s->wram[0x0DBE];
        s->prev_level = s->wram[0x13BF];
        s->prev_metric = (float)csnes_wram16(s, 0x0094); // Mario X ($7E0094)
    }
}

CSNES_HD_NOINLINE float csnes_step(CSnesState* s, const CSnesRom* rom, int action, int* done_out) {
    if (action < 0 || action >= CSNES_NUM_ACTIONS) action = 0;
    s->last_action = (uint8_t)action;
    s->joy1 = csnes_action_to_joy1(action);

    uint16_t prev_sc = csnes_wram16(s, 0x0C);
    uint16_t prev_hp = csnes_wram16(s, 0x10);

    int fs = s->frameskip > 0 ? s->frameskip : 4;
    #pragma unroll 1
    for (int f = 0; f < fs; ++f) csnes_run_frame(s, rom);
    s->step_count++;

    float reward = -0.002f;
    int done = 0;

    if (s->profile == CSNES_PROF_BUILTIN) {
        uint16_t sc = csnes_wram16(s, 0x0C), hp = csnes_wram16(s, 0x10);
        uint16_t px = csnes_wram16(s, 0x00), py = csnes_wram16(s, 0x02);
        uint16_t gx = csnes_wram16(s, 0x04), gy = csnes_wram16(s, 0x06);
        if (sc > prev_sc) reward += 0.1f * (float)(sc - prev_sc);
        if (hp < prev_hp) reward -= 0.5f;
        int dx = (int)px - (int)gx; if (dx < 0) dx = -dx;
        int dy = (int)py - (int)gy; if (dy < 0) dy = -dy;
        float dist = (float)(dx + dy);
        if (sc == prev_sc) reward += (s->prev_metric - dist) * 0.03f;
        s->prev_metric = dist;
        if (csnes_mark_visited(s, ((uint32_t)py << 4) | px)) reward += 0.02f;
        if (csnes_wram16(s, 0x12) != 0 || s->step_count >= s->max_steps) done = 1;
    } else if (s->profile == CSNES_PROF_SMW) {
        // Authentic Super Mario World WRAM ($7E0094 X, $7E0DBE lives, $7E13BF level)
        float mx = (float)csnes_wram16(s, 0x0094);
        if (mx > s->prev_metric && mx - s->prev_metric < 128.0f) reward += 0.02f * (mx - s->prev_metric);
        s->prev_metric = mx;
        if (s->wram[0x13BF] != s->prev_level) { reward += 5.0f; s->prev_level = s->wram[0x13BF]; }
        if (s->wram[0x0DBE] < s->prev_lives) { reward -= 1.0f; s->prev_lives = s->wram[0x0DBE]; }
        if (s->step_count >= s->max_steps) done = 1;
    } else {
        uint32_t h = 2166136261u;
        for (int i = 0; i < 64; ++i) h = (h ^ s->wram[i]) * 16777619u;
        if (csnes_mark_visited(s, h)) reward += 0.02f;
        if (s->step_count >= s->max_steps) done = 1;
    }

    s->ep_return += reward;
    s->done = (uint8_t)done;
    if (done_out) *done_out = done;
    return reward;
}

CSNES_HD void csnes_extract_obs_f32(const CSnesState* s, float* out) {
    const float inv255 = 1.0f / 255.0f;
    int k = 0;
    // 128 low-WRAM bytes ($7E:0000..$7E:007F) = 128 floats
    for (int i = 0; i < 128; ++i) out[k++] = (float)s->wram[i] * inv255;
    // 24 SNES OAM sprites (X, Y) = 48 floats
    for (int i = 0; i < 24; ++i) {
        out[k++] = (float)s->oam[i * 4 + 0] * inv255;
        out[k++] = (float)s->oam[i * 4 + 1] * inv255;
    }
    // 16 hardware / state features = 192 total
    out[k++] = (float)s->ppu_scanline / 262.0f;
    out[k++] = (float)s->joy1 / 65535.0f;
    out[k++] = (float)s->cpu.e;
    out[k++] = (float)s->cpu.p * inv255;
    out[k++] = (float)s->cpu.pc / 65535.0f;
    out[k++] = (float)csnes_wram16(s, 0x00) / 15.0f; // px
    out[k++] = (float)csnes_wram16(s, 0x02) / 15.0f; // py
    out[k++] = (float)csnes_wram16(s, 0x04) / 15.0f; // gx
    out[k++] = (float)csnes_wram16(s, 0x06) / 15.0f; // gy
    out[k++] = (float)csnes_wram16(s, 0x08) / 15.0f; // ex
    out[k++] = (float)csnes_wram16(s, 0x0A) / 15.0f; // ey
    out[k++] = (float)csnes_wram16(s, 0x0C) / 100.0f; // score
    out[k++] = (float)csnes_wram16(s, 0x0E) / 8.0f;   // badges
    out[k++] = (float)csnes_wram16(s, 0x10) / 5.0f;   // hp
    out[k++] = (float)s->nmitimen * inv255;
    out[k++] = (float)s->step_count / (float)(s->max_steps ? s->max_steps : 512);
}

#ifdef CSNES_GPU_BUILD
CSNES_HD void csnes_extract_obs_bf16(const CSnesState* s, __nv_bfloat16* out) {
    float tmp[CSNES_OBS_SIZE];
    csnes_extract_obs_f32(s, tmp);
    for (int i = 0; i < CSNES_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CSNES_ENV_H
