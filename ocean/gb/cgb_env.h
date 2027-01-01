#ifndef CGB_ENV_H
#define CGB_ENV_H

#include "cgb_cpu.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef CGB_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Built-in Original Assembled Sharp SM83 (.gb) Game ROM
// ============================================================================
// Genuine Game Boy (DMG-01) machine code executing on real SM83 hardware:
//   - Entry $0100: NOP; JP $0150
//   - VBlank ISR at $0040: increments HRAM[$FF80] frame_flag, runs $FF46 OAM DMA
//     from WRAM $C100, and returns via RETI
//   - Main loop ($0150):
//       1. Enables LCD ($FF40=$91), VBlank IE ($FFFF=$01), EI
//       2. Waits via real HALT instruction for VBlank interrupt!
//       3. Reads real $FF00 Joypad Matrix (D-pad via $20, Buttons via $10)
//       4. Updates player (px=$C000, py=$C001), moves target gem (gx=$C002, gy=$C003)
//          and patrolling hazard (ex=$C004, ey=$C005)
//       5. Checks gem pickup (Manhattan dist <= 1 -> score++ at $C006/$C007,
//          respawns gem via LFSR in $C008, grants badge at $C009 every 4 gems)
//       6. Checks hazard collision (hp-- at $C00A, game_over=$C00B if hp==0)
//       7. Builds real 4-byte OAM entries in $C100..$C10F for DMA to $FE00!
// ============================================================================

static inline void cgb_emit(uint8_t* rom, uint16_t* pc, uint8_t b) {
    rom[(*pc)++] = b;
}
static inline void cgb_emit2(uint8_t* rom, uint16_t* pc, uint8_t a, uint8_t b) {
    rom[(*pc)++] = a; rom[(*pc)++] = b;
}
static inline void cgb_emit3(uint8_t* rom, uint16_t* pc, uint8_t a, uint8_t lo, uint8_t hi) {
    rom[(*pc)++] = a; rom[(*pc)++] = lo; rom[(*pc)++] = hi;
}
static inline void cgb_emit16(uint8_t* rom, uint16_t* pc, uint8_t op, uint16_t addr) {
    rom[(*pc)++] = op;
    rom[(*pc)++] = (uint8_t)(addr & 0xFF);
    rom[(*pc)++] = (uint8_t)(addr >> 8);
}

static inline void cgb_build_builtin_rom(CGbRom* out) {
    memset(out, 0, sizeof(CGbRom));
    out->rom_size   = 32768; // 32 KB ROM-only cartridge (2 banks)
    out->rom_banks  = 2;
    out->mbc_type   = CGB_MBC_NONE;
    out->ram_banks  = 1;
    out->is_builtin = 1;

    uint8_t* r = out->rom;

    // 1. VBlank Interrupt Vector at $0040
    //    PUSH AF; LD A, $C1; LDH ($46), A (OAM DMA from $C100!);
    //    LD A, 1; LDH ($80), A; POP AF; RETI
    {
        uint16_t p = 0x0040;
        cgb_emit (r, &p, 0xF5);             // PUSH AF
        cgb_emit2(r, &p, 0x3E, 0xC1);       // LD A, $C1
        cgb_emit2(r, &p, 0xE0, 0x46);       // LDH ($FF46), A  -> OAM DMA!
        cgb_emit2(r, &p, 0x3E, 0x01);       // LD A, 1
        cgb_emit2(r, &p, 0xE0, 0x80);       // LDH ($FF80), A  -> vblank_flag = 1
        cgb_emit (r, &p, 0xF1);             // POP AF
        cgb_emit (r, &p, 0xD9);             // RETI
    }

    // 2. Entry point at $0100: NOP; JP $0150
    {
        uint16_t p = 0x0100;
        cgb_emit  (r, &p, 0x00);            // NOP
        cgb_emit16(r, &p, 0xC3, 0x0150);    // JP $0150
    }

    // 3. Cartridge header title & checksum
    const char* title = "CGB-SM83-QUEST";
    for (int i = 0; title[i] && i < 15; ++i) r[0x0134 + i] = (uint8_t)title[i];
    r[0x0147] = 0x00; // ROM ONLY
    r[0x0148] = 0x00; // 32 KB
    r[0x0149] = 0x00; // No external RAM
    uint8_t hchk = 0;
    for (int i = 0x0134; i <= 0x014C; ++i) hchk = (uint8_t)(hchk - r[i] - 1);
    r[0x014D] = hchk;

    // 4. Main program at $0150
    // WRAM layout ($C000..$C00F):
    //   $C000 = px (0..15)
    //   $C001 = py (0..15)
    //   $C002 = gx (gem x, 0..15)
    //   $C003 = gy (gem y, 0..15)
    //   $C004 = ex (enemy x, 0..15)
    //   $C005 = ey (enemy y, 0..15)
    //   $C006 = score_lo
    //   $C007 = score_hi
    //   $C008 = lfsr_seed
    //   $C009 = badges
    //   $C00A = hp (starts 5)
    //   $C00B = game_over (0/1)
    //   $C00C = frame_cnt
    //   $C00D = dpad_state (active-high bits: 0=R,1=L,2=U,3=D)
    //   $C00E = btn_state  (active-high bits: 0=A,1=B,2=Sel,3=Start)
    //   $C00F = enemy_dir  (0=+1, 1=-1)
    uint16_t p = 0x0150;

    // Initialize stack & hardware
    cgb_emit16(r, &p, 0x31, 0xDFFF);        // LD SP, $DFFF
    cgb_emit2 (r, &p, 0x3E, 0x91);          // LD A, $91 (LCD ON)
    cgb_emit2 (r, &p, 0xE0, 0x40);          // LDH ($FF40), A
    cgb_emit2 (r, &p, 0x3E, 0x01);          // LD A, $01 (VBlank IE)
    cgb_emit2 (r, &p, 0xE0, 0xFF);          // LDH ($FFFF), A
    cgb_emit  (r, &p, 0xAF);                // XOR A
    cgb_emit2 (r, &p, 0xE0, 0x0F);          // LDH ($FF0F), A
    cgb_emit2 (r, &p, 0xE0, 0x80);          // LDH ($FF80), A

    // Initialize game state in WRAM ($C000..$C00F)
    cgb_emit16(r, &p, 0x21, 0xC000);        // LD HL, $C000
    cgb_emit2 (r, &p, 0x3E, 0x04); cgb_emit(r, &p, 0x22); // px = 4
    cgb_emit2 (r, &p, 0x3E, 0x04); cgb_emit(r, &p, 0x22); // py = 4
    cgb_emit2 (r, &p, 0x3E, 0x0B); cgb_emit(r, &p, 0x22); // gx = 11
    cgb_emit2 (r, &p, 0x3E, 0x09); cgb_emit(r, &p, 0x22); // gy = 9
    cgb_emit2 (r, &p, 0x3E, 0x08); cgb_emit(r, &p, 0x22); // ex = 8
    cgb_emit2 (r, &p, 0x3E, 0x0C); cgb_emit(r, &p, 0x22); // ey = 12
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // score_lo = 0
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // score_hi = 0
    cgb_emit2 (r, &p, 0x3E, 0x5D); cgb_emit(r, &p, 0x22); // lfsr = 0x5D
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // badges = 0
    cgb_emit2 (r, &p, 0x3E, 0x05); cgb_emit(r, &p, 0x22); // hp = 5
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // game_over = 0
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // frame_cnt = 0
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // dpad = 0
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // btn = 0
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22); // enemy_dir = 0
    cgb_emit  (r, &p, 0xFB);                // EI

    // --- Main Loop ---
    uint16_t main_loop = p;

    // Wait for VBlank using real HALT!
    uint16_t wait_vb = p;
    cgb_emit  (r, &p, 0x76);                // HALT
    cgb_emit2 (r, &p, 0xF0, 0x80);          // LDH A, ($FF80)
    cgb_emit  (r, &p, 0xB7);                // OR A
    cgb_emit2 (r, &p, 0x28, (uint8_t)((int)wait_vb - (int)(p + 2))); // JR Z, wait_vb
    cgb_emit  (r, &p, 0xAF);                // XOR A
    cgb_emit2 (r, &p, 0xE0, 0x80);          // LDH ($FF80), A (clear vblank_flag)

    // Increment frame_cnt ($C00C)
    cgb_emit16(r, &p, 0xFA, 0xC00C);        // LD A, ($C00C)
    cgb_emit  (r, &p, 0x3C);                // INC A
    cgb_emit16(r, &p, 0xEA, 0xC00C);        // LD ($C00C), A

    // Read $FF00 Joypad Matrix: D-pad (write $20 -> selects bit 4 low)
    cgb_emit2 (r, &p, 0x3E, 0x20);          // LD A, $20
    cgb_emit2 (r, &p, 0xE0, 0x00);          // LDH ($FF00), A
    cgb_emit2 (r, &p, 0xF0, 0x00);          // LDH A, ($FF00)
    cgb_emit  (r, &p, 0x2F);                // CPL
    cgb_emit2 (r, &p, 0xE6, 0x0F);          // AND $0F
    cgb_emit  (r, &p, 0x47);                // LD B, A (B = dpad: 0=R,1=L,2=U,3=D)
    cgb_emit16(r, &p, 0xEA, 0xC00D);        // LD ($C00D), A

    // Read $FF00 Joypad Matrix: Action buttons (write $10 -> selects bit 5 low)
    cgb_emit2 (r, &p, 0x3E, 0x10);          // LD A, $10
    cgb_emit2 (r, &p, 0xE0, 0x00);          // LDH ($FF00), A
    cgb_emit2 (r, &p, 0xF0, 0x00);          // LDH A, ($FF00)
    cgb_emit  (r, &p, 0x2F);                // CPL
    cgb_emit2 (r, &p, 0xE6, 0x0F);          // AND $0F
    cgb_emit  (r, &p, 0x4F);                // LD C, A (C = buttons: 0=A,1=B,2=Sel,3=Start)
    cgb_emit16(r, &p, 0xEA, 0xC00E);        // LD ($C00E), A

    // Move player every 4th frame (1 crisp grid cell per frameskip=4 RL step!)
    cgb_emit16(r, &p, 0xFA, 0xC00C);        // LD A, ($C00C)
    cgb_emit2 (r, &p, 0xE6, 0x03);          // AND 3
    uint16_t skip_move_j = p;
    cgb_emit2 (r, &p, 0x20, 0x00);          // JR NZ, skip_move (patched below)

    // Move Right (B bit 0)
    cgb_emit2 (r, &p, 0xCB, 0x40);          // BIT 0, B
    uint16_t no_r = p; cgb_emit2(r, &p, 0x28, 0x00);
    cgb_emit16(r, &p, 0xFA, 0xC000);        // LD A, (px)
    cgb_emit2 (r, &p, 0xFE, 0x0F);          // CP 15
    uint16_t no_r2 = p; cgb_emit2(r, &p, 0x30, 0x00); // JR NC
    cgb_emit  (r, &p, 0x3C);                // INC A
    cgb_emit16(r, &p, 0xEA, 0xC000);        // LD (px), A
    r[no_r + 1]  = (uint8_t)(p - (no_r + 2));
    r[no_r2 + 1] = (uint8_t)(p - (no_r2 + 2));

    // Move Left (B bit 1)
    cgb_emit2 (r, &p, 0xCB, 0x48);          // BIT 1, B
    uint16_t no_l = p; cgb_emit2(r, &p, 0x28, 0x00);
    cgb_emit16(r, &p, 0xFA, 0xC000);        // LD A, (px)
    cgb_emit  (r, &p, 0xB7);                // OR A
    uint16_t no_l2 = p; cgb_emit2(r, &p, 0x28, 0x00); // JR Z
    cgb_emit  (r, &p, 0x3D);                // DEC A
    cgb_emit16(r, &p, 0xEA, 0xC000);        // LD (px), A
    r[no_l + 1]  = (uint8_t)(p - (no_l + 2));
    r[no_l2 + 1] = (uint8_t)(p - (no_l2 + 2));

    // Move Up (B bit 2)
    cgb_emit2 (r, &p, 0xCB, 0x50);          // BIT 2, B
    uint16_t no_u = p; cgb_emit2(r, &p, 0x28, 0x00);
    cgb_emit16(r, &p, 0xFA, 0xC001);        // LD A, (py)
    cgb_emit  (r, &p, 0xB7);                // OR A
    uint16_t no_u2 = p; cgb_emit2(r, &p, 0x28, 0x00);
    cgb_emit  (r, &p, 0x3D);                // DEC A
    cgb_emit16(r, &p, 0xEA, 0xC001);        // LD (py), A
    r[no_u + 1]  = (uint8_t)(p - (no_u + 2));
    r[no_u2 + 1] = (uint8_t)(p - (no_u2 + 2));

    // Move Down (B bit 3)
    cgb_emit2 (r, &p, 0xCB, 0x58);          // BIT 3, B
    uint16_t no_d = p; cgb_emit2(r, &p, 0x28, 0x00);
    cgb_emit16(r, &p, 0xFA, 0xC001);        // LD A, (py)
    cgb_emit2 (r, &p, 0xFE, 0x0F);          // CP 15
    uint16_t no_d2 = p; cgb_emit2(r, &p, 0x30, 0x00);
    cgb_emit  (r, &p, 0x3C);                // INC A
    cgb_emit16(r, &p, 0xEA, 0xC001);        // LD (py), A
    r[no_d + 1]  = (uint8_t)(p - (no_d + 2));
    r[no_d2 + 1] = (uint8_t)(p - (no_d2 + 2));

    // Patch skip_move_j
    r[skip_move_j + 1] = (uint8_t)(p - (skip_move_j + 2));

    // Enemy patrol every 4 frames: bounce ex between 2..13
    cgb_emit16(r, &p, 0xFA, 0xC00C);
    cgb_emit2 (r, &p, 0xE6, 0x03);
    uint16_t skip_en = p; cgb_emit2(r, &p, 0x20, 0x00);
    cgb_emit16(r, &p, 0xFA, 0xC00F);        // enemy_dir
    cgb_emit  (r, &p, 0xB7);
    uint16_t en_left = p; cgb_emit2(r, &p, 0x20, 0x00);
    // Moving right
    cgb_emit16(r, &p, 0xFA, 0xC004);
    cgb_emit  (r, &p, 0x3C);
    cgb_emit16(r, &p, 0xEA, 0xC004);
    cgb_emit2 (r, &p, 0xFE, 0x0E);
    uint16_t en_done1 = p; cgb_emit2(r, &p, 0x38, 0x00); // JR C
    cgb_emit2 (r, &p, 0x3E, 0x01);
    cgb_emit16(r, &p, 0xEA, 0xC00F);
    uint16_t en_done2 = p; cgb_emit2(r, &p, 0x18, 0x00);
    // Moving left
    r[en_left + 1] = (uint8_t)(p - (en_left + 2));
    cgb_emit16(r, &p, 0xFA, 0xC004);
    cgb_emit  (r, &p, 0x3D);
    cgb_emit16(r, &p, 0xEA, 0xC004);
    cgb_emit2 (r, &p, 0xFE, 0x02);
    uint16_t en_done3 = p; cgb_emit2(r, &p, 0x30, 0x00); // JR NC
    cgb_emit  (r, &p, 0xAF);
    cgb_emit16(r, &p, 0xEA, 0xC00F);
    r[skip_en + 1]  = (uint8_t)(p - (skip_en + 2));
    r[en_done1 + 1] = (uint8_t)(p - (en_done1 + 2));
    r[en_done2 + 1] = (uint8_t)(p - (en_done2 + 2));
    r[en_done3 + 1] = (uint8_t)(p - (en_done3 + 2));

    // Check Gem pickup: |px - gx| <= 1 && |py - gy| <= 1
    // First compute D = |px - gx|
    cgb_emit16(r, &p, 0xFA, 0xC000);        // A = px
    cgb_emit  (r, &p, 0x57);                // D = px
    cgb_emit16(r, &p, 0xFA, 0xC002);        // A = gx
    cgb_emit  (r, &p, 0x92);                // SUB D  (A = gx - px)
    uint16_t dx_pos = p; cgb_emit2(r, &p, 0x30, 0x00); // JR NC
    cgb_emit  (r, &p, 0x2F); cgb_emit(r, &p, 0x3C);    // NEG A
    r[dx_pos + 1] = (uint8_t)(p - (dx_pos + 2));
    cgb_emit2 (r, &p, 0xFE, 0x02);          // CP 2
    uint16_t no_gem1 = p; cgb_emit2(r, &p, 0x30, 0x00); // JR NC (|dx| >= 2)

    // Compute |py - gy|
    cgb_emit16(r, &p, 0xFA, 0xC001);        // A = py
    cgb_emit  (r, &p, 0x57);                // D = py
    cgb_emit16(r, &p, 0xFA, 0xC003);        // A = gy
    cgb_emit  (r, &p, 0x92);                // SUB D
    uint16_t dy_pos = p; cgb_emit2(r, &p, 0x30, 0x00);
    cgb_emit  (r, &p, 0x2F); cgb_emit(r, &p, 0x3C);
    r[dy_pos + 1] = (uint8_t)(p - (dy_pos + 2));
    cgb_emit2 (r, &p, 0xFE, 0x02);          // CP 2
    uint16_t no_gem2 = p; cgb_emit2(r, &p, 0x30, 0x00); // JR NC (|dy| >= 2)

    // Gem collected! score += 10 (with DAA? binary 16-bit score at $C006/$C007!)
    cgb_emit16(r, &p, 0xFA, 0xC006);        // score_lo
    cgb_emit2 (r, &p, 0xC6, 0x0A);          // ADD A, 10
    cgb_emit16(r, &p, 0xEA, 0xC006);
    uint16_t no_hi = p; cgb_emit2(r, &p, 0x30, 0x00); // JR NC
    cgb_emit16(r, &p, 0xFA, 0xC007);
    cgb_emit  (r, &p, 0x3C);
    cgb_emit16(r, &p, 0xEA, 0xC007);
    r[no_hi + 1] = (uint8_t)(p - (no_hi + 2));

    // Advance LFSR ($C008) & respawn gem at new (gx, gy)
    cgb_emit16(r, &p, 0xFA, 0xC008);        // A = lfsr
    cgb_emit2 (r, &p, 0xC6, 0x3B);          // ADD A, $3B
    cgb_emit  (r, &p, 0x07);                // RLCA
    cgb_emit2 (r, &p, 0xEE, 0x5A);          // XOR $5A
    cgb_emit16(r, &p, 0xEA, 0xC008);        // store lfsr
    cgb_emit  (r, &p, 0x57);                // D = lfsr
    cgb_emit2 (r, &p, 0xE6, 0x0F);          // A = lfsr & 15
    cgb_emit16(r, &p, 0xEA, 0xC002);        // gx = A
    cgb_emit  (r, &p, 0x7A);                // A = D
    cgb_emit2 (r, &p, 0xCB, 0x37);          // SWAP A
    cgb_emit2 (r, &p, 0xE6, 0x0F);          // A = (lfsr >> 4) & 15
    cgb_emit16(r, &p, 0xEA, 0xC003);        // gy = A

    // Badges++ up to 8
    cgb_emit16(r, &p, 0xFA, 0xC009);
    cgb_emit2 (r, &p, 0xFE, 0x08);
    uint16_t max_bdg = p; cgb_emit2(r, &p, 0x30, 0x00);
    cgb_emit  (r, &p, 0x3C);
    cgb_emit16(r, &p, 0xEA, 0xC009);
    r[max_bdg + 1] = (uint8_t)(p - (max_bdg + 2));

    r[no_gem1 + 1] = (uint8_t)(p - (no_gem1 + 2));
    r[no_gem2 + 1] = (uint8_t)(p - (no_gem2 + 2));

    // Check Enemy collision: px == ex && py == ey
    cgb_emit16(r, &p, 0xFA, 0xC000);
    cgb_emit  (r, &p, 0x57);
    cgb_emit16(r, &p, 0xFA, 0xC004);
    cgb_emit  (r, &p, 0xBA);                // CP D
    uint16_t no_hit1 = p; cgb_emit2(r, &p, 0x20, 0x00);
    cgb_emit16(r, &p, 0xFA, 0xC001);
    cgb_emit  (r, &p, 0x57);
    cgb_emit16(r, &p, 0xFA, 0xC005);
    cgb_emit  (r, &p, 0xBA);                // CP D
    uint16_t no_hit2 = p; cgb_emit2(r, &p, 0x20, 0x00);
    // Hit! hp-- and bounce player to (1,1)
    cgb_emit16(r, &p, 0xFA, 0xC00A);
    cgb_emit  (r, &p, 0xB7);
    uint16_t hp_z = p; cgb_emit2(r, &p, 0x28, 0x00);
    cgb_emit  (r, &p, 0x3D);
    cgb_emit16(r, &p, 0xEA, 0xC00A);
    uint16_t hp_ok = p; cgb_emit2(r, &p, 0x20, 0x00);
    cgb_emit2 (r, &p, 0x3E, 0x01);
    cgb_emit16(r, &p, 0xEA, 0xC00B);        // game_over = 1
    r[hp_z + 1]  = (uint8_t)(p - (hp_z + 2));
    r[hp_ok + 1] = (uint8_t)(p - (hp_ok + 2));
    cgb_emit2 (r, &p, 0x3E, 0x01);
    cgb_emit16(r, &p, 0xEA, 0xC000);
    cgb_emit16(r, &p, 0xEA, 0xC001);
    r[no_hit1 + 1] = (uint8_t)(p - (no_hit1 + 2));
    r[no_hit2 + 1] = (uint8_t)(p - (no_hit2 + 2));

    // Populate OAM shadow buffer at $C100 (DMA'd to $FE00 in VBlank ISR!)
    // Sprite 0: Player (Y = py*8+16, X = px*8+8, tile=1)
    cgb_emit16(r, &p, 0x21, 0xC100);
    cgb_emit16(r, &p, 0xFA, 0xC001); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87);
    cgb_emit2 (r, &p, 0xC6, 0x10); cgb_emit(r, &p, 0x22);
    cgb_emit16(r, &p, 0xFA, 0xC000); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87);
    cgb_emit2 (r, &p, 0xC6, 0x08); cgb_emit(r, &p, 0x22);
    cgb_emit2 (r, &p, 0x3E, 0x01); cgb_emit(r, &p, 0x22);
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22);
    // Sprite 1: Gem (Y = gy*8+16, X = gx*8+8, tile=2)
    cgb_emit16(r, &p, 0xFA, 0xC003); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87);
    cgb_emit2 (r, &p, 0xC6, 0x10); cgb_emit(r, &p, 0x22);
    cgb_emit16(r, &p, 0xFA, 0xC002); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87);
    cgb_emit2 (r, &p, 0xC6, 0x08); cgb_emit(r, &p, 0x22);
    cgb_emit2 (r, &p, 0x3E, 0x02); cgb_emit(r, &p, 0x22);
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22);
    // Sprite 2: Enemy (Y = ey*8+16, X = ex*8+8, tile=3)
    cgb_emit16(r, &p, 0xFA, 0xC005); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87);
    cgb_emit2 (r, &p, 0xC6, 0x10); cgb_emit(r, &p, 0x22);
    cgb_emit16(r, &p, 0xFA, 0xC004); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87); cgb_emit(r, &p, 0x87);
    cgb_emit2 (r, &p, 0xC6, 0x08); cgb_emit(r, &p, 0x22);
    cgb_emit2 (r, &p, 0x3E, 0x03); cgb_emit(r, &p, 0x22);
    cgb_emit  (r, &p, 0xAF);       cgb_emit(r, &p, 0x22);

    // Update SCX/SCY smoothly from player position
    cgb_emit16(r, &p, 0xFA, 0xC000);
    cgb_emit2 (r, &p, 0xE0, 0x43); // SCX
    cgb_emit16(r, &p, 0xFA, 0xC001);
    cgb_emit2 (r, &p, 0xE0, 0x42); // SCY

    // Jump back to main_loop
    cgb_emit16(r, &p, 0xC3, main_loop);
}

// ============================================================================
// Real External .gb Cartridge Loader (Host-side)
// ============================================================================
static inline int cgb_load_gb_file(const char* path, CGbRom* out) {
    if (!path || !path[0]) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0x8000 || sz > CGB_MAX_ROM) {
        fclose(f);
        return 0;
    }
    memset(out, 0, sizeof(CGbRom));
    size_t nread = fread(out->rom, 1, (size_t)sz, f);
    fclose(f);
    if ((long)nread != sz) return 0;

    out->rom_size = (uint32_t)sz;
    out->rom_banks = (uint16_t)(sz / 16384);
    if (out->rom_banks < 2) out->rom_banks = 2;

    uint8_t cart_type = out->rom[0x0147];
    switch (cart_type) {
        case 0x00: case 0x08: case 0x09:
            out->mbc_type = CGB_MBC_NONE; break;
        case 0x01: case 0x02: case 0x03:
            out->mbc_type = CGB_MBC_1; break;
        case 0x05: case 0x06:
            out->mbc_type = CGB_MBC_2; break;
        case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13:
            out->mbc_type = CGB_MBC_3;
            out->has_rtc = (cart_type == 0x0F || cart_type == 0x10) ? 1 : 0;
            break;
        case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E:
            out->mbc_type = CGB_MBC_5; break;
        default:
            out->mbc_type = CGB_MBC_1; break;
    }
    uint8_t ram_code = out->rom[0x0149];
    out->ram_banks = (ram_code == 0x03) ? 4 : (ram_code == 0x02 ? 1 : 0);
    uint8_t cgb_flag = out->rom[0x0143];
    out->is_cgb = (cgb_flag == 0x80 || cgb_flag == 0xC0) ? 1 : 0;
    out->is_builtin = 0;
    return 1;
}

static inline uint8_t cgb_profile_from_name(const char* name) {
    if (!name || !name[0]) return CGB_PROF_BUILTIN;
    if (strcmp(name, "pokemon_red") == 0 || strcmp(name, "pokemon") == 0) return CGB_PROF_POKEMON_RED;
    if (strcmp(name, "pokemon_crystal") == 0 || strcmp(name, "crystal") == 0 || strcmp(name, "qwilfish_crystal") == 0) return CGB_PROF_POKEMON_CRYSTAL;
    if (strcmp(name, "gb_tetris") == 0 || strcmp(name, "tetris") == 0)    return CGB_PROF_TETRIS;
    if (strcmp(name, "mario_land") == 0 || strcmp(name, "mario") == 0)    return CGB_PROF_MARIO_LAND;
    if (strcmp(name, "generic") == 0)                                     return CGB_PROF_GENERIC;
    return CGB_PROF_BUILTIN;
}

// ============================================================================
// DMG Post-Boot-ROM Power-On State & RL Reset / Step / Observation
// ============================================================================

CGB_HD uint8_t cgb_action_to_buttons(int action) {
    switch (action) {
        case 0: return 0;
        case 1: return CGB_BTN_UP;
        case 2: return CGB_BTN_DOWN;
        case 3: return CGB_BTN_LEFT;
        case 4: return CGB_BTN_RIGHT;
        case 5: return CGB_BTN_A;
        case 6: return CGB_BTN_B;
        case 7: return CGB_BTN_START;
        case 8: return CGB_BTN_SELECT;
        case 9: return (uint8_t)(CGB_BTN_RIGHT | CGB_BTN_A);
        default: return 0;
    }
}

CGB_HD int cgb_mark_visited(CGbState* s, uint32_t key) {
    // 2048-bit coordinate/RAM-state novelty bitset
    uint32_t h = (key * 2654435761u) >> 21; // 11 bits -> 0..2047
    uint32_t word = h >> 5;
    uint32_t mask = 1u << (h & 31);
    if (s->visited[word] & mask) return 0;
    s->visited[word] |= mask;
    return 1;
}

CGB_HD_NOINLINE void cgb_reset(CGbState* s, const CGbRom* rom, uint32_t seed, uint8_t profile, uint8_t frameskip) {
    memset(s, 0, sizeof(CGbState));
    s->rng = seed ? seed : 0xC0FFEE42u;
    s->profile = rom->is_builtin ? CGB_PROF_BUILTIN : profile;
    s->frameskip = frameskip > 0 ? frameskip : 4;
    s->max_steps = 512;

    // Authentic DMG-01 / CGB-001 post-boot-ROM register state (Pan Docs)
    s->cgb_mode = rom->is_cgb ? 1 : 0;
    s->cgb_wram_bank = 1;
    if (s->cgb_mode) {
        s->cpu.a = 0x11; // Critical: Pokemon Crystal checks A == 0x11 for GBC!
        s->cpu.f = 0x80;
        s->cpu.b = 0x00;
        s->cpu.c = 0x00;
        s->cpu.d = 0xFF;
        s->cpu.e = 0x56;
        s->cpu.h = 0x00;
        s->cpu.l = 0x0D;
    } else {
        s->cpu.a = 0x01;
        s->cpu.f = 0xB0;
        s->cpu.b = 0x00;
        s->cpu.c = 0x13;
        s->cpu.d = 0x00;
        s->cpu.e = 0xD8;
        s->cpu.h = 0x01;
        s->cpu.l = 0x4D;
    }
    s->cpu.sp = 0xFFFE;
    s->cpu.pc = 0x0100;
    s->div_counter = 0xABCC;
    s->mbc_rom_bank = 1;

    s->io[0x00] = 0xCF; // P1
    s->io[0x05] = 0x00; // TIMA
    s->io[0x06] = 0x00; // TMA
    s->io[0x07] = 0xF8; // TAC
    s->io[0x0F] = 0xE1; // IF
    s->io[0x40] = 0x91; // LCDC
    s->io[0x41] = 0x85; // STAT
    s->io[0x47] = 0xFC; // BGP
    s->io[0x48] = 0xFF; // OBP0
    s->io[0x49] = 0xFF; // OBP1

    // Boot 4 warmup frames so ROM finishes init & first OAM DMA
    for (int f = 0; f < 4; ++f) {
        cgb_run_frame(s, rom);
    }

    // Slight randomized initial spawn for built-in ROM so parallel agents diversify
    if (s->profile == CGB_PROF_BUILTIN) {
        uint32_t r = cgb_xorshift32(&s->rng);
        s->wram[0x0000] = (uint8_t)(2 + (r & 0x03));         // px in [2..5]
        s->wram[0x0001] = (uint8_t)(2 + ((r >> 4) & 0x03));  // py in [2..5]
        s->wram[0x0002] = (uint8_t)(9 + ((r >> 8) & 0x05));  // gx in [9..14]
        s->wram[0x0003] = (uint8_t)(7 + ((r >> 12) & 0x07)); // gy in [7..14]
        s->wram[0x0008] = (uint8_t)((r >> 16) | 1);          // lfsr seed
        int dx = (int)s->wram[0x0000] - (int)s->wram[0x0002];
        int dy = (int)s->wram[0x0001] - (int)s->wram[0x0003];
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        s->prev_metric = (float)(dx + dy);
        cgb_mark_visited(s, ((uint32_t)s->wram[0x0001] << 4) | s->wram[0x0000]);
    } else if (s->profile == CGB_PROF_POKEMON_RED) {
        s->prev_map_id = s->wram[0x135E]; // $D35E wCurMap
        s->prev_badges = s->wram[0x1356]; // $D356 wObtainedBadges
        uint32_t key = ((uint32_t)s->wram[0x135E] << 16) |
                       ((uint32_t)s->wram[0x1361] << 8)  |
                        (uint32_t)s->wram[0x1362];
        cgb_mark_visited(s, key);
    } else if (s->profile == CGB_PROF_POKEMON_CRYSTAL) {
        // Authentic Pokemon Crystal (US) WRAM bank 1 ($D000-$DFFF -> wram[0x1000..0x1FFF])
        s->prev_map_id = (uint8_t)((s->wram[0x1CB5] << 4) ^ s->wram[0x1CB6]);
        s->prev_badges = s->wram[0x157C];       // wJohtoBadges ($D57C)
        s->prev_badges_kanto = s->wram[0x157D]; // wKantoBadges ($D57D)
        uint32_t key = ((uint32_t)s->wram[0x1CB5] << 20) | ((uint32_t)s->wram[0x1CB6] << 12) |
                       ((uint32_t)s->wram[0x1CB7] << 6)  |  (uint32_t)(s->wram[0x1CB8] & 0x3F);
        cgb_mark_visited(s, key);
    } else {
        s->prev_metric = 0.0f;
    }
}

CGB_HD_NOINLINE float cgb_step(CGbState* s, const CGbRom* rom, int action, int* done_out) {
    if (action < 0 || action >= CGB_NUM_ACTIONS) action = 0;
    s->last_action = (uint8_t)action;
    s->joypad_state = cgb_action_to_buttons(action);

    uint16_t prev_score_builtin = (uint16_t)s->wram[0x0006] | ((uint16_t)s->wram[0x0007] << 8);
    uint8_t  prev_hp_builtin    = s->wram[0x000A];

    int fs = s->frameskip > 0 ? s->frameskip : 4;
    #pragma unroll 1
    for (int f = 0; f < fs; ++f) {
        cgb_run_frame(s, rom);
    }
    s->step_count++;

    float reward = -0.002f; // tiny urgency so Epoch 1 rewards are never identically zero
    int done = 0;

    if (s->profile == CGB_PROF_BUILTIN) {
        uint16_t score = (uint16_t)s->wram[0x0006] | ((uint16_t)s->wram[0x0007] << 8);
        uint8_t  hp    = s->wram[0x000A];
        if (score > prev_score_builtin) {
            reward += 1.0f * (float)(score - prev_score_builtin) * 0.1f;
        }
        if (hp < prev_hp_builtin) {
            reward -= 0.5f;
        }
        int dx = (int)s->wram[0x0000] - (int)s->wram[0x0002];
        int dy = (int)s->wram[0x0001] - (int)s->wram[0x0003];
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        float dist = (float)(dx + dy);
        // Smooth distance shaping (only when gem didn't just respawn)
        if (score == prev_score_builtin) {
            reward += (s->prev_metric - dist) * 0.03f;
        }
        s->prev_metric = dist;
        if (cgb_mark_visited(s, ((uint32_t)s->wram[0x0001] << 4) | s->wram[0x0000])) {
            reward += 0.02f;
        }
        if (s->wram[0x000B] != 0 || s->step_count >= s->max_steps) {
            done = 1;
        }
    } else if (s->profile == CGB_PROF_POKEMON_RED) {
        // Authentic Pokemon Red (US) WRAM addresses ($C000-based offsets)
        // $D35E = wCurMap, $D361 = wYCoord, $D362 = wXCoord, $D356 = wObtainedBadges, $D163 = wPartyCount
        uint8_t map_id = s->wram[0x135E];
        uint8_t y      = s->wram[0x1361];
        uint8_t x      = s->wram[0x1362];
        uint8_t badges = s->wram[0x1356];
        uint32_t key   = ((uint32_t)map_id << 16) | ((uint32_t)y << 8) | x;
        if (cgb_mark_visited(s, key)) reward += 0.05f;
        if (map_id != s->prev_map_id) {
            reward += 0.5f;
            s->prev_map_id = map_id;
        }
        int new_b = __builtin_popcount((unsigned)badges);
        int old_b = __builtin_popcount((unsigned)s->prev_badges);
        if (new_b > old_b) {
            reward += 5.0f * (float)(new_b - old_b);
            s->prev_badges = badges;
        }
        // Party level sum ($D18C, stride 0x2C, up to 6)
        uint8_t pcnt = s->wram[0x1163];
        if (pcnt > 6) pcnt = 6;
        float lvl_sum = 0.0f;
        for (int i = 0; i < pcnt; ++i) lvl_sum += (float)s->wram[0x118C + i * 0x2C];
        if (lvl_sum > s->prev_metric) {
            reward += 0.5f * (lvl_sum - s->prev_metric);
            s->prev_metric = lvl_sum;
        }
        if (s->step_count >= s->max_steps) done = 1;
    } else if (s->profile == CGB_PROF_POKEMON_CRYSTAL) {
        // Authentic Pokemon Crystal (US) WRAM + Natural Qwilfish (#211 = 0xD3) Solo-Run Tracker!
        // $DCB5 wMapGroup, $DCB6 wMapNumber, $DCB7 wYCoord, $DCB8 wXCoord
        // $D57C wJohtoBadges, $D57D wKantoBadges, $DCD7 wPartyCount, $DCD8..$DCDD wPartySpecies
        uint8_t mg = s->wram[0x1CB5], mn = s->wram[0x1CB6];
        uint8_t y  = s->wram[0x1CB7], x  = s->wram[0x1CB8];
        uint8_t jb = s->wram[0x157C], kb = s->wram[0x157D];
        uint32_t key = ((uint32_t)mg << 20) | ((uint32_t)mn << 12) | ((uint32_t)y << 6) | (uint32_t)(x & 0x3F);
        if (cgb_mark_visited(s, key)) reward += 0.05f;
        uint8_t mtag = (uint8_t)((mg << 4) ^ mn);
        if (mtag != s->prev_map_id) { reward += 0.5f; s->prev_map_id = mtag; }
        int dj = __builtin_popcount((unsigned)jb) - __builtin_popcount((unsigned)s->prev_badges);
        int dk = __builtin_popcount((unsigned)kb) - __builtin_popcount((unsigned)s->prev_badges_kanto);
        if (dj > 0) { reward += 5.0f * (float)dj; s->prev_badges = jb; }
        if (dk > 0) { reward += 5.0f * (float)dk; s->prev_badges_kanto = kb; }
        uint8_t pcnt = s->wram[0x1CD7]; if (pcnt > 6) pcnt = 6;
        uint8_t has_qwil = 0;
        float lvl_sum = 0.0f;
        for (int i = 0; i < pcnt; ++i) {
            if (s->wram[0x1CD8 + i] == 0xD3u) has_qwil = 1; // Species 0xD3 = Qwilfish (#211)!
            lvl_sum += (float)s->wram[0x1CFE + i * 0x30];
        }
        if (has_qwil && !s->prev_qwilfish) {
            reward += 10.0f; // Caught Qwilfish naturally!
            s->prev_qwilfish = 1;
        }
        if (lvl_sum > s->prev_metric) {
            reward += 0.5f * (lvl_sum - s->prev_metric);
            s->prev_metric = lvl_sum;
        }
        if (s->step_count >= s->max_steps) done = 1;
    } else if (s->profile == CGB_PROF_TETRIS) {
        // Authentic Game Boy Tetris WRAM ($C0A0..$C0A2 BCD score, $FF9E lines)
        uint32_t sc = (uint32_t)s->wram[0x00A0] + ((uint32_t)s->wram[0x00A1] << 8) + ((uint32_t)s->wram[0x00A2] << 16);
        float mf = (float)sc;
        if (mf > s->prev_metric) {
            reward += 0.01f * (mf - s->prev_metric);
            s->prev_metric = mf;
        }
        if (s->step_count >= s->max_steps) done = 1;
    } else if (s->profile == CGB_PROF_MARIO_LAND) {
        // Super Mario Land WRAM ($C0A0-$C0A2 score, $DA15 lives, $C0AB scroll)
        float xprog = (float)((uint32_t)s->wram[0x00AB] + ((uint32_t)s->wram[0x00AC] << 8));
        if (xprog > s->prev_metric) {
            reward += 0.05f * (xprog - s->prev_metric);
            s->prev_metric = xprog;
        }
        if (s->step_count >= s->max_steps) done = 1;
    } else {
        // Generic RAM-novelty exploration for any external .gb ROM
        uint32_t h = 2166136261u;
        for (int i = 0; i < 64; ++i) h = (h ^ s->wram[i]) * 16777619u;
        if (cgb_mark_visited(s, h)) reward += 0.02f;
        if (s->step_count >= s->max_steps) done = 1;
    }

    s->ep_return += reward;
    s->done = (uint8_t)done;
    if (done_out) *done_out = done;
    return reward;
}

// Extract 192-float structured RAM + OAM + PPU hardware observation
CGB_HD void cgb_extract_obs_f32(const CGbState* s, float* out) {
    const float inv255 = 1.0f / 255.0f;
    int k = 0;
    if (s->profile == CGB_PROF_POKEMON_RED) {
        // 64 key Pokemon Red WRAM bytes (map, coords, badges, party, battle)
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->wram[0x1350 + i] * inv255;
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->wram[0x1160 + i] * inv255;
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->wram[0x1050 + i] * inv255;
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->hram[i] * inv255;
    } else if (s->profile == CGB_PROF_POKEMON_CRYSTAL) {
        // Key Pokemon Crystal WRAM bytes (Johto/Kanto map, coords, badges, party, Qwilfish)
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->wram[0x1CB0 + i] * inv255;
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->wram[0x1CD0 + i] * inv255;
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->wram[0x1570 + i] * inv255;
        for (int i = 0; i < 32; ++i) out[k++] = (float)s->hram[i] * inv255;
    } else {
        // 64 WRAM ($C000..$C03F) + 64 HRAM ($FF80..$FFBF) = 128 floats
        for (int i = 0; i < 64; ++i) out[k++] = (float)s->wram[i] * inv255;
        for (int i = 0; i < 64; ++i) out[k++] = (float)s->hram[i] * inv255;
    }
    // 24 OAM sprites (Y, X) = 48 floats
    for (int i = 0; i < 24; ++i) {
        out[k++] = (float)s->oam[i * 4 + 0] * inv255;
        out[k++] = (float)s->oam[i * 4 + 1] * inv255;
    }
    // 16 hardware / state features = 192 total
    out[k++] = (float)s->io[0x40] * inv255; // LCDC
    out[k++] = (float)s->io[0x42] * inv255; // SCY
    out[k++] = (float)s->io[0x43] * inv255; // SCX
    out[k++] = (float)s->ppu_ly / 154.0f;
    out[k++] = (float)s->joypad_state * inv255;
    out[k++] = (float)s->cpu.a * inv255;
    out[k++] = (float)s->cpu.f * inv255;
    out[k++] = (float)(s->cpu.pc >> 8) * inv255;
    out[k++] = (float)(s->cpu.pc & 0xFF) * inv255;
    out[k++] = (float)s->wram[0x0000] / 15.0f; // px (builtin)
    out[k++] = (float)s->wram[0x0001] / 15.0f; // py
    out[k++] = (float)s->wram[0x0002] / 15.0f; // gx
    out[k++] = (float)s->wram[0x0003] / 15.0f; // gy
    out[k++] = (float)s->wram[0x0004] / 15.0f; // ex
    out[k++] = (float)s->wram[0x0005] / 15.0f; // ey
    out[k++] = (float)s->step_count / (float)(s->max_steps ? s->max_steps : 512);
}

#ifdef CGB_GPU_BUILD
CGB_HD void cgb_extract_obs_bf16(const CGbState* s, __nv_bfloat16* out) {
    float tmp[CGB_OBS_SIZE];
    cgb_extract_obs_f32(s, tmp);
    for (int i = 0; i < CGB_OBS_SIZE; ++i) {
        out[i] = __float2bfloat16(tmp[i]);
    }
}
#endif

#endif // CGB_ENV_H
