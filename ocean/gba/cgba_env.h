#ifndef CGBA_ENV_H
#define CGBA_ENV_H

#include "cgba_cpu.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef CGBA_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Built-in Original Assembled ARM7TDMI (ARM + Thumb!) GBA Cartridge ROM
// ============================================================================
// Genuine ARMv4T + Thumb machine code executing on real GBA hardware:
//   - Entry at 0x08000000 (ARM): installs ARM VBlank IRQ handler at 0x03007FFC,
//     enables DISPSTAT VBlank IRQ, IE=VBlank, IME=1, initializes state in IWRAM
//     (0x03000000..0x0300003F), and switches via `BX` into 16-bit Thumb main loop!
//   - ARM VBlank IRQ handler: acknowledges IF=1, increments frame_cnt, runs real
//     GBA DMA3 (0x040000D4) from shadow OAM (0x03000200) -> OAM (0x07000000), BX LR!
//   - Thumb Main Loop: calls `SWI 0x05` (VBlankIntrWait!), reads active-low
//     KEYINPUT (0x04000130), moves player (px, py) on 16x16 grid every 4th frame,
//     patrols enemy, detects gem pickup (score += 10, badges++, LFSR respawn),
//     enemy hit (hp--, game_over), and writes real 8-byte GBA OAM entries!
// ============================================================================

static inline void cgba_emit32(uint8_t* rom, uint32_t* pc, uint32_t word) {
    rom[(*pc)++] = (uint8_t)(word & 0xFF);
    rom[(*pc)++] = (uint8_t)((word >> 8) & 0xFF);
    rom[(*pc)++] = (uint8_t)((word >> 16) & 0xFF);
    rom[(*pc)++] = (uint8_t)(word >> 24);
}
static inline void cgba_emit16(uint8_t* rom, uint32_t* pc, uint16_t hw) {
    rom[(*pc)++] = (uint8_t)(hw & 0xFF);
    rom[(*pc)++] = (uint8_t)(hw >> 8);
}

static inline void cgba_emit_arm_ldr_lit(uint8_t* r, uint32_t* pc, uint32_t lit_base, uint32_t rd, int lit_idx) {
    uint32_t target = lit_base + (uint32_t)lit_idx * 4u;
    uint32_t off = target - (*pc + 8u);
    cgba_emit32(r, pc, 0xE59F0000u | (rd << 12) | (off & 0xFFFu));
}

static inline void cgba_build_builtin_rom(CGbaRom* out) {
    memset(out, 0, sizeof(CGbaRom));
    out->rom_size = 65536; // 64 KB built-in GBA ROM
    out->is_builtin = 1;
    uint8_t* r = out->rom;

    // 1. GBA Header at 0x08000000: B 0x08000100 (offset = (0x100 - 8) >> 2 = 0x3E)
    uint32_t p = 0x0000;
    cgba_emit32(r, &p, 0xEA00003Eu); // B 0x08000100
    const char* title = "CGBA-ARM7-Q";
    for (int i = 0; title[i] && i < 12; ++i) r[0xA0 + i] = (uint8_t)title[i];
    r[0xB2] = 0x96; // Fixed GBA header byte

    // Literal pool at 0x08000600 (well clear of 0x0300..0x05FF Thumb code!)
    const uint32_t LIT_BASE = 0x0600;
    uint32_t lp = LIT_BASE;
    // [0] 0x03000000 IWRAM state base
    // [1] 0x04000000 I/O base
    // [2] 0x03007FFC IRQ vector address
    // [3] 0x08000200 ARM IRQ handler address
    // [4] 0x08000301 Thumb main loop address (bit 0 = 1 for Thumb!)
    // [5] 0x03000200 Shadow OAM buffer
    // [6] 0x07000000 Hardware OAM
    // [7] 0x84000010 DMA3 control: Enable(31) | 32-bit(26) | 16 words (64 bytes = 8 sprites)
    // [8] 0x04000130 KEYINPUT
    // [9] 0x040000D4 DMA3SAD
    // [10] 0x04000200 IE/IF/IME base
    const uint32_t lits[11] = {
        0x03000000u, 0x04000000u, 0x03007FFCu, 0x08000200u, 0x08000301u,
        0x03000200u, 0x07000000u, 0x84000010u, 0x04000130u, 0x040000D4u,
        0x04000200u
    };
    for (int i = 0; i < 11; ++i) cgba_emit32(r, &lp, lits[i]);

    // 2. ARM Boot & Init at 0x08000100
    // IWRAM state layout at 0x03000000 (word-aligned 32-bit fields!):
    //   +0x00 px (0..15), +0x04 py (0..15), +0x08 gx, +0x0C gy,
    //   +0x10 ex, +0x14 ey, +0x18 score, +0x1C badges,
    //   +0x20 hp (5), +0x24 game_over, +0x28 frame_cnt, +0x2C lfsr,
    //   +0x30 enemy_dir, +0x34 last_keys
    p = 0x0100;
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 0, 2); // R0 = 0x03007FFC
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 1, 3); // R1 = 0x08000200 (IRQ handler)
    cgba_emit32(r, &p, 0xE5801000u); // STR R1, [R0]
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 0, 1); // R0 = 0x04000000 (I/O)
    cgba_emit32(r, &p, 0xE3A01008u); // MOV R1, #8 (DISPSTAT VBlank IRQ enable)
    cgba_emit32(r, &p, 0xE1C010B4u); // STRH R1, [R0, #4]
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 0, 10); // R0 = 0x04000200 (IE/IF/IME)
    cgba_emit32(r, &p, 0xE3A01001u); // MOV R1, #1
    cgba_emit32(r, &p, 0xE1C010B0u); // STRH R1, [R0, #0] (IE = VBlank)
    cgba_emit32(r, &p, 0xE1C010B8u); // STRH R1, [R0, #8] (IME = 1)

    // Init IWRAM state at 0x03000000
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 0, 0); // R0 = 0x03000000
    cgba_emit32(r, &p, 0xE3A01004u); cgba_emit32(r, &p, 0xE5801000u); // px = 4
    cgba_emit32(r, &p, 0xE3A01004u); cgba_emit32(r, &p, 0xE5801004u); // py = 4
    cgba_emit32(r, &p, 0xE3A0100Bu); cgba_emit32(r, &p, 0xE5801008u); // gx = 11
    cgba_emit32(r, &p, 0xE3A01009u); cgba_emit32(r, &p, 0xE580100Cu); // gy = 9
    cgba_emit32(r, &p, 0xE3A01008u); cgba_emit32(r, &p, 0xE5801010u); // ex = 8
    cgba_emit32(r, &p, 0xE3A0100Cu); cgba_emit32(r, &p, 0xE5801014u); // ey = 12
    cgba_emit32(r, &p, 0xE3A01000u); cgba_emit32(r, &p, 0xE5801018u); // score = 0
    cgba_emit32(r, &p, 0xE580101Cu); // badges = 0
    cgba_emit32(r, &p, 0xE3A01005u); cgba_emit32(r, &p, 0xE5801020u); // hp = 5
    cgba_emit32(r, &p, 0xE3A01000u); cgba_emit32(r, &p, 0xE5801024u); // game_over = 0
    cgba_emit32(r, &p, 0xE5801028u); // frame_cnt = 0
    cgba_emit32(r, &p, 0xE3A0105Du); cgba_emit32(r, &p, 0xE580102Cu); // lfsr = 0x5D
    cgba_emit32(r, &p, 0xE3A01000u); cgba_emit32(r, &p, 0xE5801030u); // enemy_dir = 0

    // Branch & Exchange into 16-bit Thumb Main Loop at 0x08000300!
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 4, 0); // R4 = 0x03000000 (IWRAM base, preserved in Thumb!)
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 5, 8); // R5 = 0x04000130 (KEYINPUT)
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 6, 5); // R6 = 0x03000200 (Shadow OAM)
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 0, 4); // R0 = 0x08000301 (Thumb entry)
    cgba_emit32(r, &p, 0xE12FFF10u); // BX R0

    // 3. ARM VBlank IRQ Handler at 0x08000200
    //    Acknowledges IF, runs real GBA DMA3 from Shadow OAM -> Hardware OAM, returns via BX LR!
    p = 0x0200;
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 0, 10); // R0 = 0x04000200
    cgba_emit32(r, &p, 0xE3A01001u); // MOV R1, #1
    cgba_emit32(r, &p, 0xE1C010B2u); // STRH R1, [R0, #2] (IF = 1, ack VBlank)
    // DMA3: Shadow OAM (0x03000200) -> OAM (0x07000000), 16 words (64 bytes)
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 0, 9); // R0 = 0x040000D4 (DMA3SAD)
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 1, 5); // R1 = 0x03000200
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 2, 6); // R2 = 0x07000000
    cgba_emit_arm_ldr_lit(r, &p, LIT_BASE, 3, 7); // R3 = 0x84000010 (DMA3CNT: 32-bit, enable, 16 words)
    cgba_emit32(r, &p, 0xE5801000u); // STR R1, [DMA3SAD]
    cgba_emit32(r, &p, 0xE5802004u); // STR R2, [DMA3DAD]
    cgba_emit32(r, &p, 0xE5803008u); // STR R3, [DMA3CNT] -> fires DMA3!
    cgba_emit32(r, &p, 0xE12FFF1Eu); // BX LR

    // 4. 16-bit Thumb Main Loop at 0x08000300
    //    R4 = 0x03000000 (IWRAM state), R5 = 0x04000130 (KEYINPUT), R6 = 0x03000200 (Shadow OAM)
    p = 0x0300;
    uint32_t thumb_loop = p;
    cgba_emit16(r, &p, 0xDF05u); // SWI 0x05 (VBlankIntrWait!)

    // frame_cnt++ at [R4, #0x28]
    cgba_emit16(r, &p, 0x6AA0u); // LDR R0, [R4, #0x28]
    cgba_emit16(r, &p, 0x3001u); // ADD R0, #1
    cgba_emit16(r, &p, 0x62A0u); // STR R0, [R4, #0x28]

    // Read active-low KEYINPUT from [R5] -> R7 = (~keys) & 0x3FF
    cgba_emit16(r, &p, 0x882Fu); // LDRH R7, [R5, #0]
    cgba_emit16(r, &p, 0x43FFu); // MVN R7, R7
    cgba_emit16(r, &p, 0x6367u); // STR R7, [R4, #0x34]

    // Move player & patrol enemy every 4th frame (frame_cnt & 3 == 0)
    cgba_emit16(r, &p, 0x2103u); // MOV R1, #3
    cgba_emit16(r, &p, 0x4008u); // AND R0, R1
    uint32_t skip_mv = p; cgba_emit16(r, &p, 0xD100u); // BNE skip_mv

    // Load px (R0 = [R4, #0]), py (R1 = [R4, #4])
    cgba_emit16(r, &p, 0x6820u); // LDR R0, [R4, #0]
    cgba_emit16(r, &p, 0x6861u); // LDR R1, [R4, #4]

    // Right (bit 4 = 0x10)
    cgba_emit16(r, &p, 0x2210u); // MOV R2, #0x10
    cgba_emit16(r, &p, 0x4217u); // TST R7, R2
    uint32_t nr = p; cgba_emit16(r, &p, 0xD000u); // BEQ
    cgba_emit16(r, &p, 0x280Fu); // CMP R0, #15
    uint32_t nr2 = p; cgba_emit16(r, &p, 0xD200u); // BCS
    cgba_emit16(r, &p, 0x3001u); // ADD R0, #1
    r[nr]  = (uint8_t)(((int)p - (int)(nr + 4)) >> 1);
    r[nr2] = (uint8_t)(((int)p - (int)(nr2 + 4)) >> 1);

    // Left (bit 5 = 0x20)
    cgba_emit16(r, &p, 0x2220u);
    cgba_emit16(r, &p, 0x4217u);
    uint32_t nl = p; cgba_emit16(r, &p, 0xD000u);
    cgba_emit16(r, &p, 0x2800u); // CMP R0, #0
    uint32_t nl2 = p; cgba_emit16(r, &p, 0xD000u);
    cgba_emit16(r, &p, 0x3801u); // SUB R0, #1
    r[nl]  = (uint8_t)(((int)p - (int)(nl + 4)) >> 1);
    r[nl2] = (uint8_t)(((int)p - (int)(nl2 + 4)) >> 1);

    // Up (bit 6 = 0x40)
    cgba_emit16(r, &p, 0x2240u);
    cgba_emit16(r, &p, 0x4217u);
    uint32_t nu = p; cgba_emit16(r, &p, 0xD000u);
    cgba_emit16(r, &p, 0x2900u); // CMP R1, #0
    uint32_t nu2 = p; cgba_emit16(r, &p, 0xD000u);
    cgba_emit16(r, &p, 0x3901u); // SUB R1, #1
    r[nu]  = (uint8_t)(((int)p - (int)(nu + 4)) >> 1);
    r[nu2] = (uint8_t)(((int)p - (int)(nu2 + 4)) >> 1);

    // Down (bit 7 = 0x80)
    cgba_emit16(r, &p, 0x2280u);
    cgba_emit16(r, &p, 0x4217u);
    uint32_t nd = p; cgba_emit16(r, &p, 0xD000u);
    cgba_emit16(r, &p, 0x290Fu); // CMP R1, #15
    uint32_t nd2 = p; cgba_emit16(r, &p, 0xD200u);
    cgba_emit16(r, &p, 0x3101u); // ADD R1, #1
    r[nd]  = (uint8_t)(((int)p - (int)(nd + 4)) >> 1);
    r[nd2] = (uint8_t)(((int)p - (int)(nd2 + 4)) >> 1);

    // Store px, py
    cgba_emit16(r, &p, 0x6020u); // STR R0, [R4, #0]
    cgba_emit16(r, &p, 0x6061u); // STR R1, [R4, #4]

    // Patrol enemy ex ([R4, #0x10]) between 2..13 using enemy_dir ([R4, #0x30])
    cgba_emit16(r, &p, 0x6922u); // LDR R2, [R4, #0x10] (ex)
    cgba_emit16(r, &p, 0x6B23u); // LDR R3, [R4, #0x30] (dir)
    cgba_emit16(r, &p, 0x2B00u); // CMP R3, #0
    uint32_t en_l = p; cgba_emit16(r, &p, 0xD100u); // BNE en_l
    cgba_emit16(r, &p, 0x3201u); // ADD R2, #1
    cgba_emit16(r, &p, 0x2A0Du); // CMP R2, #13
    uint32_t en_d1 = p; cgba_emit16(r, &p, 0xD300u); // BCC
    cgba_emit16(r, &p, 0x2301u); // MOV R3, #1
    uint32_t en_d2 = p; cgba_emit16(r, &p, 0xE000u); // B
    r[en_l] = (uint8_t)(((int)p - (int)(en_l + 4)) >> 1);
    cgba_emit16(r, &p, 0x3A01u); // SUB R2, #1
    cgba_emit16(r, &p, 0x2A02u); // CMP R2, #2
    uint32_t en_d3 = p; cgba_emit16(r, &p, 0xD800u); // BHI
    cgba_emit16(r, &p, 0x2300u); // MOV R3, #0
    r[en_d1] = (uint8_t)(((int)p - (int)(en_d1 + 4)) >> 1);
    r[en_d2] = (uint8_t)(((int)p - (int)(en_d2 + 4)) >> 1);
    r[en_d3] = (uint8_t)(((int)p - (int)(en_d3 + 4)) >> 1);
    cgba_emit16(r, &p, 0x6122u); // STR R2, [R4, #0x10]
    cgba_emit16(r, &p, 0x6323u); // STR R3, [R4, #0x30]

    // Patch skip_mv
    r[skip_mv] = (uint8_t)(((int)p - (int)(skip_mv + 4)) >> 1);

    // Check Gem pickup: |px - gx| <= 1 && |py - gy| <= 1
    cgba_emit16(r, &p, 0x6820u); // R0 = px
    cgba_emit16(r, &p, 0x68A2u); // R2 = gx
    cgba_emit16(r, &p, 0x1A80u); // SUB R0, R0, R2
    uint32_t gp1 = p; cgba_emit16(r, &p, 0xD500u); // BPL
    cgba_emit16(r, &p, 0x4240u); // NEG R0, R0
    r[gp1] = (uint8_t)(((int)p - (int)(gp1 + 4)) >> 1);
    cgba_emit16(r, &p, 0x2801u); // CMP R0, #1
    uint32_t ng1 = p; cgba_emit16(r, &p, 0xD800u); // BHI no_gem

    cgba_emit16(r, &p, 0x6861u); // R1 = py
    cgba_emit16(r, &p, 0x68E3u); // R3 = gy
    cgba_emit16(r, &p, 0x1AC9u); // SUB R1, R1, R3
    uint32_t gp2 = p; cgba_emit16(r, &p, 0xD500u);
    cgba_emit16(r, &p, 0x4249u); // NEG R1, R1
    r[gp2] = (uint8_t)(((int)p - (int)(gp2 + 4)) >> 1);
    cgba_emit16(r, &p, 0x2901u); // CMP R1, #1
    uint32_t ng2 = p; cgba_emit16(r, &p, 0xD800u); // BHI no_gem

    // Gem picked up! score += 10, badges++ (cap 8), advance LFSR & respawn (gx, gy)
    cgba_emit16(r, &p, 0x69A0u); // score = [R4, #0x18]
    cgba_emit16(r, &p, 0x300Au); // ADD R0, #10
    cgba_emit16(r, &p, 0x61A0u);
    cgba_emit16(r, &p, 0x69E0u); // badges = [R4, #0x1C]
    cgba_emit16(r, &p, 0x2808u);
    uint32_t bcap = p; cgba_emit16(r, &p, 0xD200u);
    cgba_emit16(r, &p, 0x3001u);
    cgba_emit16(r, &p, 0x61E0u);
    r[bcap] = (uint8_t)(((int)p - (int)(bcap + 4)) >> 1);

    cgba_emit16(r, &p, 0x6AE0u); // lfsr = [R4, #0x2C]
    cgba_emit16(r, &p, 0x303Bu); // ADD R0, #0x3B
    cgba_emit16(r, &p, 0x215Au); // MOV R1, #0x5A
    cgba_emit16(r, &p, 0x4048u); // EOR R0, R1
    cgba_emit16(r, &p, 0x62E0u); // STR lfsr
    cgba_emit16(r, &p, 0x210Fu); // MOV R1, #15
    cgba_emit16(r, &p, 0x1C02u); // MOV R2, R0
    cgba_emit16(r, &p, 0x400Au); // AND R2, R1 -> gx
    cgba_emit16(r, &p, 0x60A2u); // STR gx
    cgba_emit16(r, &p, 0x0900u); // LSR R0, R0, #4
    cgba_emit16(r, &p, 0x4008u); // AND R0, R1 -> gy
    cgba_emit16(r, &p, 0x60E0u); // STR gy

    r[ng1] = (uint8_t)(((int)p - (int)(ng1 + 4)) >> 1);
    r[ng2] = (uint8_t)(((int)p - (int)(ng2 + 4)) >> 1);

    // Check Enemy collision: px == ex && py == ey
    cgba_emit16(r, &p, 0x6820u); // px
    cgba_emit16(r, &p, 0x6922u); // ex
    cgba_emit16(r, &p, 0x4290u); // CMP R0, R2
    uint32_t nh1 = p; cgba_emit16(r, &p, 0xD100u);
    cgba_emit16(r, &p, 0x6861u); // py
    cgba_emit16(r, &p, 0x6963u); // ey
    cgba_emit16(r, &p, 0x4299u); // CMP R1, R3
    uint32_t nh2 = p; cgba_emit16(r, &p, 0xD100u);
    cgba_emit16(r, &p, 0x6A20u); // hp
    cgba_emit16(r, &p, 0x2800u);
    uint32_t hz = p; cgba_emit16(r, &p, 0xD000u);
    cgba_emit16(r, &p, 0x3801u); // hp--
    cgba_emit16(r, &p, 0x6220u);
    cgba_emit16(r, &p, 0x2800u);
    uint32_t hok = p; cgba_emit16(r, &p, 0xD100u);
    cgba_emit16(r, &p, 0x2001u);
    cgba_emit16(r, &p, 0x6260u); // game_over = 1
    r[hz]  = (uint8_t)(((int)p - (int)(hz + 4)) >> 1);
    r[hok] = (uint8_t)(((int)p - (int)(hok + 4)) >> 1);
    cgba_emit16(r, &p, 0x2001u);
    cgba_emit16(r, &p, 0x6020u); // px = 1
    cgba_emit16(r, &p, 0x6060u); // py = 1
    r[nh1] = (uint8_t)(((int)p - (int)(nh1 + 4)) >> 1);
    r[nh2] = (uint8_t)(((int)p - (int)(nh2 + 4)) >> 1);

    // Populate Shadow OAM at R6 (0x03000200) — DMA3 copies to 0x07000000 on VBlank!
    // GBA OAM Entry (8 bytes): Attr0=Y (halfword), Attr1=X (halfword), Attr2=tile
    // Sprite 0: Player (Y = py*8+8, X = px*8+8)
    cgba_emit16(r, &p, 0x6860u); cgba_emit16(r, &p, 0x00C0u); cgba_emit16(r, &p, 0x3008u); cgba_emit16(r, &p, 0x8030u); // STRH R0, [R6, #0]
    cgba_emit16(r, &p, 0x6820u); cgba_emit16(r, &p, 0x00C0u); cgba_emit16(r, &p, 0x3008u); cgba_emit16(r, &p, 0x8070u); // STRH R0, [R6, #2]
    // Sprite 1: Gem (Y = gy*8+8, X = gx*8+8)
    cgba_emit16(r, &p, 0x68E0u); cgba_emit16(r, &p, 0x00C0u); cgba_emit16(r, &p, 0x3008u); cgba_emit16(r, &p, 0x8130u); // STRH R0, [R6, #8]
    cgba_emit16(r, &p, 0x68A0u); cgba_emit16(r, &p, 0x00C0u); cgba_emit16(r, &p, 0x3008u); cgba_emit16(r, &p, 0x8170u); // STRH R0, [R6, #10]
    // Sprite 2: Enemy (Y = ey*8+8, X = ex*8+8)
    cgba_emit16(r, &p, 0x6960u); cgba_emit16(r, &p, 0x00C0u); cgba_emit16(r, &p, 0x3008u); cgba_emit16(r, &p, 0x8230u); // STRH R0, [R6, #16]
    cgba_emit16(r, &p, 0x6920u); cgba_emit16(r, &p, 0x00C0u); cgba_emit16(r, &p, 0x3008u); cgba_emit16(r, &p, 0x8270u); // STRH R0, [R6, #18]

    // Branch unconditionally back to thumb_loop!
    int32_t back = ((int32_t)thumb_loop - (int32_t)(p + 4)) >> 1;
    cgba_emit16(r, &p, (uint16_t)(0xE000u | (back & 0x07FFu)));
}

// ============================================================================
// Real External .gba Cartridge Loader (Host-side)
// ============================================================================
static inline int cgba_load_gba_file(const char* path, CGbaRom* out) {
    if (!path || !path[0]) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0x100 || sz > CGBA_MAX_ROM) { fclose(f); return 0; }
    memset(out, 0, sizeof(CGbaRom));
    size_t nr = fread(out->rom, 1, (size_t)sz, f);
    fclose(f);
    if ((long)nr != sz) return 0;
    out->rom_size = (uint32_t)sz;
    out->is_builtin = 0;
    return 1;
}

// ============================================================================
// GBA RL Reset / Step / Observation
// ============================================================================

CGBA_HD uint16_t cgba_action_to_keys(int action) {
    switch (action) {
        case 0:  return 0;
        case 1:  return CGBA_KEY_UP;
        case 2:  return CGBA_KEY_DOWN;
        case 3:  return CGBA_KEY_LEFT;
        case 4:  return CGBA_KEY_RIGHT;
        case 5:  return CGBA_KEY_A;
        case 6:  return CGBA_KEY_B;
        case 7:  return CGBA_KEY_L;
        case 8:  return CGBA_KEY_R;
        case 9:  return CGBA_KEY_START;
        case 10: return CGBA_KEY_SELECT;
        case 11: return (uint16_t)(CGBA_KEY_RIGHT | CGBA_KEY_A);
        default: return 0;
    }
}

CGBA_HD int cgba_mark_visited(CGbaState* s, uint32_t key) {
    uint32_t h = (key * 2654435761u) >> 21;
    uint32_t w = h >> 5, m = 1u << (h & 31);
    if (s->visited[w] & m) return 0;
    s->visited[w] |= m;
    return 1;
}

CGBA_HD_NOINLINE void cgba_reset(CGbaState* s, const CGbaRom* rom, uint32_t seed, uint8_t profile, uint8_t frameskip) {
    memset(s, 0, sizeof(CGbaState));
    s->rng = seed ? seed : 0x6BA77D11u;
    s->profile = rom->is_builtin ? CGBA_PROF_BUILTIN : profile;
    s->frameskip = frameskip > 0 ? frameskip : 4;
    s->max_steps = 512;

    // Authentic GBA post-BIOS boot state
    s->cpu.cpsr = CGBA_MODE_SYS;
    s->cpu.r[13] = 0x03007F00u;
    s->cpu.r13_usr = 0x03007F00u;
    s->cpu.r13_irq = 0x03007FA0u;
    s->cpu.r13_svc = 0x03007FE0u;
    s->cpu.r[15] = 0x08000000u;

    for (int f = 0; f < 4; ++f) cgba_run_frame(s, rom);

    if (s->profile == CGBA_PROF_BUILTIN) {
        uint32_t r = cgba_xorshift32(&s->rng);
        uint32_t px = 2 + (r & 3u), py = 2 + ((r >> 4) & 3u);
        uint32_t gx = 9 + ((r >> 8) % 6u), gy = 7 + ((r >> 12) % 8u);
        cgba_wr32_le(s->iwram, 0x00, px);
        cgba_wr32_le(s->iwram, 0x04, py);
        cgba_wr32_le(s->iwram, 0x08, gx);
        cgba_wr32_le(s->iwram, 0x0C, gy);
        cgba_wr32_le(s->iwram, 0x2C, (r >> 16) | 1u);
        int dx = (int)px - (int)gx; if (dx < 0) dx = -dx;
        int dy = (int)py - (int)gy; if (dy < 0) dy = -dy;
        s->prev_metric = (float)(dx + dy);
        cgba_mark_visited(s, (py << 4) | px);
    }
}

CGBA_HD_NOINLINE float cgba_step(CGbaState* s, const CGbaRom* rom, int action, int* done_out) {
    if (action < 0 || action >= CGBA_NUM_ACTIONS) action = 0;
    s->last_action = (uint8_t)action;
    s->key_state = cgba_action_to_keys(action);

    uint32_t prev_score = cgba_rd32_le(s->iwram, 0x18);
    uint32_t prev_hp    = cgba_rd32_le(s->iwram, 0x20);

    int fs = s->frameskip > 0 ? s->frameskip : 4;
    #pragma unroll 1
    for (int f = 0; f < fs; ++f) cgba_run_frame(s, rom);
    s->step_count++;

    float reward = -0.002f;
    int done = 0;

    if (s->profile == CGBA_PROF_BUILTIN) {
        uint32_t score = cgba_rd32_le(s->iwram, 0x18);
        uint32_t hp    = cgba_rd32_le(s->iwram, 0x20);
        uint32_t px    = cgba_rd32_le(s->iwram, 0x00);
        uint32_t py    = cgba_rd32_le(s->iwram, 0x04);
        uint32_t gx    = cgba_rd32_le(s->iwram, 0x08);
        uint32_t gy    = cgba_rd32_le(s->iwram, 0x0C);
        if (score > prev_score) reward += 0.1f * (float)(score - prev_score);
        if (hp < prev_hp) reward -= 0.5f;
        int dx = (int)px - (int)gx; if (dx < 0) dx = -dx;
        int dy = (int)py - (int)gy; if (dy < 0) dy = -dy;
        float dist = (float)(dx + dy);
        if (score == prev_score) reward += (s->prev_metric - dist) * 0.03f;
        s->prev_metric = dist;
        if (cgba_mark_visited(s, (py << 4) | px)) reward += 0.02f;
        if (cgba_rd32_le(s->iwram, 0x24) != 0 || s->step_count >= s->max_steps) done = 1;
    } else if (s->profile == CGBA_PROF_POKEMON_EMERALD || s->profile == CGBA_PROF_POKEMON_FIRERED) {
        // Gen-3 Pokemon Emerald/FireRed EWRAM/IWRAM SaveBlock pointer & exploration novelty
        uint32_t sb1 = cgba_rd32_le(s->iwram, 0x5D8C); // gSaveBlock1Ptr (Emerald)
        uint32_t off = (sb1 >= 0x02000000u && sb1 < 0x0203F000u) ? (sb1 & 0x3FFFFu) : 0x25730u;
        uint16_t x = cgba_rd16_le(s->ewram, off + 0);
        uint16_t y = cgba_rd16_le(s->ewram, off + 2);
        uint8_t mg = s->ewram[off + 4], mn = s->ewram[off + 5];
        uint32_t key = ((uint32_t)mg << 20) | ((uint32_t)mn << 12) | ((uint32_t)(y & 0x3F) << 6) | (uint32_t)(x & 0x3F);
        if (cgba_mark_visited(s, key)) reward += 0.05f;
        uint8_t mtag = (uint8_t)((mg << 4) ^ mn);
        if (mtag != s->prev_map_id) { reward += 0.5f; s->prev_map_id = mtag; }
        if (s->step_count >= s->max_steps) done = 1;
    } else {
        uint32_t h = 2166136261u;
        for (int i = 0; i < 64; ++i) h = (h ^ s->iwram[i]) * 16777619u;
        if (cgba_mark_visited(s, h)) reward += 0.02f;
        if (s->step_count >= s->max_steps) done = 1;
    }

    s->ep_return += reward;
    s->done = (uint8_t)done;
    if (done_out) *done_out = done;
    return reward;
}

CGBA_HD void cgba_extract_obs_f32(const CGbaState* s, float* out) {
    const float inv255 = 1.0f / 255.0f;
    int k = 0;
    // 64 IWRAM bytes + 64 EWRAM bytes = 128 floats
    for (int i = 0; i < 64; ++i) out[k++] = (float)s->iwram[i] * inv255;
    for (int i = 0; i < 64; ++i) out[k++] = (float)s->ewram[i] * inv255;
    // 24 GBA OAM sprites (Attr0 Y, Attr1 X) = 48 floats
    for (int i = 0; i < 24; ++i) {
        out[k++] = (float)(cgba_rd16_le(s->oam, i * 8 + 0) & 0xFFu) * inv255;
        out[k++] = (float)(cgba_rd16_le(s->oam, i * 8 + 2) & 0x1FFu) * (1.0f / 511.0f);
    }
    // 16 hardware / state features = 192 total
    out[k++] = (float)s->ppu_vcount / 228.0f;
    out[k++] = (float)s->key_state / 1023.0f;
    out[k++] = (float)(s->cpu.cpsr & CGBA_CPSR_T ? 1.0f : 0.0f);
    out[k++] = (float)(s->cpu.r[15] & 0xFFFFu) / 65535.0f;
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x00) / 15.0f; // px
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x04) / 15.0f; // py
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x08) / 15.0f; // gx
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x0C) / 15.0f; // gy
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x10) / 15.0f; // ex
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x14) / 15.0f; // ey
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x18) / 100.0f; // score
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x1C) / 8.0f;   // badges
    out[k++] = (float)cgba_rd32_le(s->iwram, 0x20) / 5.0f;   // hp
    out[k++] = (float)s->ie / 65535.0f;
    out[k++] = (float)s->ime;
    out[k++] = (float)s->step_count / (float)(s->max_steps ? s->max_steps : 512);
}

#ifdef CGBA_GPU_BUILD
CGBA_HD void cgba_extract_obs_bf16(const CGbaState* s, __nv_bfloat16* out) {
    float tmp[CGBA_OBS_SIZE];
    cgba_extract_obs_f32(s, tmp);
    for (int i = 0; i < CGBA_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CGBA_ENV_H
