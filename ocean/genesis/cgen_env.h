#pragma once
#include "cgen_m68k.h"
#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Built-in Original Assembled Motorola 68000 Genesis Cartridge + RL Env
 * ========================================================================= */

static inline void cgen_emit16(uint8_t* rom, uint32_t* pc, uint16_t w) {
    rom[*pc] = (uint8_t)(w >> 8);
    rom[*pc + 1u] = (uint8_t)(w & 0xFFu);
    *pc += 2u;
}

static inline void cgen_emit32(uint8_t* rom, uint32_t* pc, uint32_t v) {
    cgen_emit16(rom, pc, (uint16_t)(v >> 16));
    cgen_emit16(rom, pc, (uint16_t)(v & 0xFFFFu));
}

/* Built-in WRAM Game State Map ($FF0000-$FF003F, big-endian 16-bit words):
 *  $FF0000: frame_counter   $FF0002: vblank_flag
 *  $FF0010: player_x        $FF0012: player_y (0=ground, >0=air)
 *  $FF0014: player_vy       $FF0016: rings
 *  $FF0018: score           $FF001A: ring_x
 *  $FF001C: ring_y          $FF001E: hazard_x
 *  $FF0020: lives           $FF0022: prng_seed
 *  $FF0024: zone_x          $FF0026: joy_cur
 */
static inline void cgen_build_builtin_rom(CGenRom* rom) {
    memset(rom, 0, sizeof(CGenRom));
    rom->rom_size = 4096u;
    rom->is_builtin = 1;
    uint8_t* r = rom->rom;

    /* 68000 Exception Vector Table */
    uint32_t p = 0;
    cgen_emit32(r, &p, 0x00FFFE00u); /* 0: Initial SSP */
    cgen_emit32(r, &p, 0x00000200u); /* 1: Initial PC (reset entry) */
    for (int i = 2; i < 64; i++) {
        uint32_t vec = (i == 30) ? 0x00000500u : 0x000004F0u; /* Vec 30 = Level 6 VBlank IRQ */
        cgen_emit32(r, &p, vec);
    }

    /* Sega Mega Drive ROM Header at $0100 */
    const char* hdr = "SEGA MEGA DRIVE C-GENESIS 68000 ";
    for (int i = 0; hdr[i]; i++) r[0x100 + i] = (uint8_t)hdr[i];

    /* Default dummy RTE at $04F0 */
    p = 0x04F0u;
    cgen_emit16(r, &p, 0x4E73u); /* RTE */

    /* ---- Level-6 VBlank IRQ Handler at $0500 ----
     *  ADDQ.W #1, ($FF0000).L
     *  MOVE.W #1, ($FF0002).L
     *  RTE
     */
    p = 0x0500u;
    cgen_emit16(r, &p, 0x5279u); cgen_emit32(r, &p, 0x00FF0000u); /* ADDQ.W #1, ($FF0000).L */
    cgen_emit16(r, &p, 0x33FCu); cgen_emit16(r, &p, 0x0001u); cgen_emit32(r, &p, 0x00FF0002u); /* MOVE.W #1, ($FF0002).L */
    cgen_emit16(r, &p, 0x4E73u); /* RTE */

    /* ---- Reset Entry & Main 68000 Game Loop at $0200 ---- */
    p = 0x0200u;
    /* LEA $00C00004, A1 (VDP Ctrl) ; LEA $00C00000, A2 (VDP Data) ; LEA $00FF0000, A0 (WRAM base) */
    cgen_emit16(r, &p, 0x43F9u); cgen_emit32(r, &p, 0x00C00004u); /* LEA $C00004, A1 */
    cgen_emit16(r, &p, 0x45F9u); cgen_emit32(r, &p, 0x00C00000u); /* LEA $C00000, A2 */
    cgen_emit16(r, &p, 0x41F9u); cgen_emit32(r, &p, 0x00FF0000u); /* LEA $FF0000, A0 */
    /* Enable VDP Display + Level-6 VBlank IRQ: MOVE.W #$8164, (A1) ; auto-inc=2: MOVE.W #$8F02, (A1) */
    cgen_emit16(r, &p, 0x32BCu); cgen_emit16(r, &p, 0x8164u);
    cgen_emit16(r, &p, 0x32BCu); cgen_emit16(r, &p, 0x8F02u);
    /* Configure Joypad 1 TH pin output: MOVE.B #$40, ($A10009).L */
    cgen_emit16(r, &p, 0x13FCu); cgen_emit16(r, &p, 0x0040u); cgen_emit32(r, &p, 0x00A10009u);
    /* Init WRAM state: player_x=32, player_y=0, vy=0, rings=0, score=0, ring_x=112, ring_y=12, hazard_x=200, lives=3 */
    cgen_emit16(r, &p, 0x317Cu); cgen_emit16(r, &p, 32u);  cgen_emit16(r, &p, 0x0010u); /* MOVE.W #32, 16(A0) */
    cgen_emit16(r, &p, 0x4268u); cgen_emit16(r, &p, 0x0012u);                           /* CLR.W 18(A0) */
    cgen_emit16(r, &p, 0x4268u); cgen_emit16(r, &p, 0x0014u);                           /* CLR.W 20(A0) */
    cgen_emit16(r, &p, 0x4268u); cgen_emit16(r, &p, 0x0016u);                           /* CLR.W 22(A0) */
    cgen_emit16(r, &p, 0x4268u); cgen_emit16(r, &p, 0x0018u);                           /* CLR.W 24(A0) */
    cgen_emit16(r, &p, 0x317Cu); cgen_emit16(r, &p, 112u); cgen_emit16(r, &p, 0x001Au); /* ring_x=112 */
    cgen_emit16(r, &p, 0x317Cu); cgen_emit16(r, &p, 16u);  cgen_emit16(r, &p, 0x001Cu); /* ring_y=16 */
    cgen_emit16(r, &p, 0x317Cu); cgen_emit16(r, &p, 210u); cgen_emit16(r, &p, 0x001Eu); /* hazard_x=210 */
    cgen_emit16(r, &p, 0x317Cu); cgen_emit16(r, &p, 3u);   cgen_emit16(r, &p, 0x0020u); /* lives=3 */
    cgen_emit16(r, &p, 0x317Cu); cgen_emit16(r, &p, 0x1357u); cgen_emit16(r, &p, 0x0022u); /* prng */
    cgen_emit16(r, &p, 0x4268u); cgen_emit16(r, &p, 0x0024u);                           /* zone_x=0 */

    /* ---- Main Loop ($0270) ---- */
    uint32_t loop_pc = p;
    /* STOP #$2000 -> sleep until Level-6 VBlank IRQ fires! */
    cgen_emit16(r, &p, 0x4E72u); cgen_emit16(r, &p, 0x2000u);
    /* Read 3-button Genesis Controller: TH=1 -> D0 = ~($A10003) & $3F (C,B,R,L,D,U) */
    cgen_emit16(r, &p, 0x13FCu); cgen_emit16(r, &p, 0x0040u); cgen_emit32(r, &p, 0x00A10003u); /* TH=1 */
    cgen_emit16(r, &p, 0x7000u);                                                                /* MOVEQ #0, D0 */
    cgen_emit16(r, &p, 0x1039u); cgen_emit32(r, &p, 0x00A10003u);                               /* MOVE.B ($A10003).L, D0 */
    cgen_emit16(r, &p, 0x4600u);                                                                /* NOT.B D0 */
    cgen_emit16(r, &p, 0x0240u); cgen_emit16(r, &p, 0x003Fu);                                   /* ANDI.W #$3F, D0 */
    cgen_emit16(r, &p, 0x3140u); cgen_emit16(r, &p, 0x0026u);                                   /* MOVE.W D0, joy_cur(A0) */

    /* Move Right if bit 3 set: BTST #3, D0 ; BEQ +6 ; ADDQ.W #4, 16(A0) ; ADDQ.W #4, 36(A0) */
    cgen_emit16(r, &p, 0x0800u); cgen_emit16(r, &p, 0x0003u);
    uint32_t beq_r = p; cgen_emit16(r, &p, 0x6700u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x5868u); cgen_emit16(r, &p, 0x0010u); /* ADDQ.W #4, player_x */
    cgen_emit16(r, &p, 0x5868u); cgen_emit16(r, &p, 0x0024u); /* ADDQ.W #4, zone_x */
    { int16_t disp = (int16_t)(p - (beq_r + 2u)); r[beq_r+2u]=(uint8_t)(disp>>8); r[beq_r+3u]=(uint8_t)(disp&0xFFu); }

    /* Move Left if bit 2 set: BTST #2, D0 ; BEQ + ; CMP.W #8, 16(A0) ; BLE + ; SUBQ.W #3, 16(A0) */
    cgen_emit16(r, &p, 0x0800u); cgen_emit16(r, &p, 0x0002u);
    uint32_t beq_l = p; cgen_emit16(r, &p, 0x6700u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x0C68u); cgen_emit16(r, &p, 0x0008u); cgen_emit16(r, &p, 0x0010u); /* CMPI.W #8, player_x */
    uint32_t ble_l = p; cgen_emit16(r, &p, 0x6F00u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x5768u); cgen_emit16(r, &p, 0x0010u); /* SUBQ.W #3, player_x */
    { int16_t disp = (int16_t)(p - (ble_l + 2u)); r[ble_l+2u]=(uint8_t)(disp>>8); r[ble_l+3u]=(uint8_t)(disp&0xFFu); }
    { int16_t disp = (int16_t)(p - (beq_l + 2u)); r[beq_l+2u]=(uint8_t)(disp>>8); r[beq_l+3u]=(uint8_t)(disp&0xFFu); }

    /* Jump if C (bit 5) or B (bit 4) pressed AND player_y == 0 */
    cgen_emit16(r, &p, 0x0240u); cgen_emit16(r, &p, 0x0030u); /* ANDI.W #$30, D0 */
    uint32_t beq_j = p; cgen_emit16(r, &p, 0x6700u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x4A68u); cgen_emit16(r, &p, 0x0012u); /* TST.W player_y */
    uint32_t bne_j = p; cgen_emit16(r, &p, 0x6600u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x317Cu); cgen_emit16(r, &p, 12u); cgen_emit16(r, &p, 0x0014u); /* player_vy = 12 */
    { int16_t disp = (int16_t)(p - (bne_j + 2u)); r[bne_j+2u]=(uint8_t)(disp>>8); r[bne_j+3u]=(uint8_t)(disp&0xFFu); }
    { int16_t disp = (int16_t)(p - (beq_j + 2u)); r[beq_j+2u]=(uint8_t)(disp>>8); r[beq_j+3u]=(uint8_t)(disp&0xFFu); }

    /* Vertical physics: D1 = player_y + player_vy; if D1 <= 0 { player_y=0; player_vy=0 } else { player_y=D1; player_vy -= 2 } */
    cgen_emit16(r, &p, 0x3228u); cgen_emit16(r, &p, 0x0012u); /* MOVE.W player_y, D1 */
    cgen_emit16(r, &p, 0xD268u); cgen_emit16(r, &p, 0x0014u); /* ADD.W player_vy, D1 */
    uint32_t bgt_y = p; cgen_emit16(r, &p, 0x6E00u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x4268u); cgen_emit16(r, &p, 0x0012u); /* CLR.W player_y */
    cgen_emit16(r, &p, 0x4268u); cgen_emit16(r, &p, 0x0014u); /* CLR.W player_vy */
    uint32_t bra_y = p; cgen_emit16(r, &p, 0x6000u); cgen_emit16(r, &p, 0u);
    { int16_t disp = (int16_t)(p - (bgt_y + 2u)); r[bgt_y+2u]=(uint8_t)(disp>>8); r[bgt_y+3u]=(uint8_t)(disp&0xFFu); }
    cgen_emit16(r, &p, 0x3141u); cgen_emit16(r, &p, 0x0012u); /* MOVE.W D1, player_y */
    cgen_emit16(r, &p, 0x5568u); cgen_emit16(r, &p, 0x0014u); /* SUBQ.W #2, player_vy */
    { int16_t disp = (int16_t)(p - (bra_y + 2u)); r[bra_y+2u]=(uint8_t)(disp>>8); r[bra_y+3u]=(uint8_t)(disp&0xFFu); }

    /* Ring pickup check: |player_x - ring_x| < 16 AND |player_y - ring_y| < 20 */
    cgen_emit16(r, &p, 0x3428u); cgen_emit16(r, &p, 0x0010u); /* MOVE.W player_x, D2 */
    cgen_emit16(r, &p, 0x9468u); cgen_emit16(r, &p, 0x001Au); /* SUB.W ring_x, D2 */
    uint32_t bpl_dx = p; cgen_emit16(r, &p, 0x6A00u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x4442u); /* NEG.W D2 */
    { int16_t disp = (int16_t)(p - (bpl_dx + 2u)); r[bpl_dx+2u]=(uint8_t)(disp>>8); r[bpl_dx+3u]=(uint8_t)(disp&0xFFu); }
    cgen_emit16(r, &p, 0x0C42u); cgen_emit16(r, &p, 16u); /* CMPI.W #16, D2 */
    uint32_t bge_ring = p; cgen_emit16(r, &p, 0x6C00u); cgen_emit16(r, &p, 0u);
    /* Collect ring! rings++, score += 100, ring_x += 64 */
    cgen_emit16(r, &p, 0x5268u); cgen_emit16(r, &p, 0x0016u); /* ADDQ.W #1, rings */
    cgen_emit16(r, &p, 0x0668u); cgen_emit16(r, &p, 100u); cgen_emit16(r, &p, 0x0018u); /* ADDI.W #100, score */
    cgen_emit16(r, &p, 0x0668u); cgen_emit16(r, &p, 64u);  cgen_emit16(r, &p, 0x001Au); /* ADDI.W #64, ring_x */
    { int16_t disp = (int16_t)(p - (bge_ring + 2u)); r[bge_ring+2u]=(uint8_t)(disp>>8); r[bge_ring+3u]=(uint8_t)(disp&0xFFu); }

    /* Hazard check: if |player_x - hazard_x| < 12 AND player_y < 10 -> lose 1 life or rings, push hazard +96 */
    cgen_emit16(r, &p, 0x3428u); cgen_emit16(r, &p, 0x0010u); /* MOVE.W player_x, D2 */
    cgen_emit16(r, &p, 0x9468u); cgen_emit16(r, &p, 0x001Eu); /* SUB.W hazard_x, D2 */
    uint32_t bpl_hx = p; cgen_emit16(r, &p, 0x6A00u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x4442u); /* NEG.W D2 */
    { int16_t disp = (int16_t)(p - (bpl_hx + 2u)); r[bpl_hx+2u]=(uint8_t)(disp>>8); r[bpl_hx+3u]=(uint8_t)(disp&0xFFu); }
    cgen_emit16(r, &p, 0x0C42u); cgen_emit16(r, &p, 12u); /* CMPI.W #12, D2 */
    uint32_t bge_haz = p; cgen_emit16(r, &p, 0x6C00u); cgen_emit16(r, &p, 0u);
    cgen_emit16(r, &p, 0x0C68u); cgen_emit16(r, &p, 10u); cgen_emit16(r, &p, 0x0012u); /* CMPI.W #10, player_y */
    uint32_t bge_jump = p; cgen_emit16(r, &p, 0x6C00u); cgen_emit16(r, &p, 0u);
    /* Hit hazard on ground: lives-- if >0, hazard_x += 96 */
    cgen_emit16(r, &p, 0x5368u); cgen_emit16(r, &p, 0x0020u); /* SUBQ.W #1, lives */
    cgen_emit16(r, &p, 0x0668u); cgen_emit16(r, &p, 96u); cgen_emit16(r, &p, 0x001Eu); /* ADDI.W #96, hazard_x */
    uint32_t bra_haz = p; cgen_emit16(r, &p, 0x6000u); cgen_emit16(r, &p, 0u);
    { int16_t disp = (int16_t)(p - (bge_jump + 2u)); r[bge_jump+2u]=(uint8_t)(disp>>8); r[bge_jump+3u]=(uint8_t)(disp&0xFFu); }
    /* Cleared hazard by jumping! score += 50, hazard_x += 96 */
    cgen_emit16(r, &p, 0x0668u); cgen_emit16(r, &p, 50u); cgen_emit16(r, &p, 0x0018u);
    cgen_emit16(r, &p, 0x0668u); cgen_emit16(r, &p, 96u); cgen_emit16(r, &p, 0x001Eu);
    { int16_t disp = (int16_t)(p - (bra_haz + 2u)); r[bra_haz+2u]=(uint8_t)(disp>>8); r[bra_haz+3u]=(uint8_t)(disp&0xFFu); }
    { int16_t disp = (int16_t)(p - (bge_haz + 2u)); r[bge_haz+2u]=(uint8_t)(disp>>8); r[bge_haz+3u]=(uint8_t)(disp&0xFFu); }

    /* Write player/ring/hazard coordinates into VDP VRAM at $0000 (command $40000000 -> VRAM write $0000) */
    cgen_emit16(r, &p, 0x22BCu); cgen_emit32(r, &p, 0x40000000u); /* MOVE.L #$40000000, (A1) */
    cgen_emit16(r, &p, 0x34A8u); cgen_emit16(r, &p, 0x0010u);     /* MOVE.W player_x(A0), (A2) */
    cgen_emit16(r, &p, 0x34A8u); cgen_emit16(r, &p, 0x0012u);     /* MOVE.W player_y(A0), (A2) */
    cgen_emit16(r, &p, 0x34A8u); cgen_emit16(r, &p, 0x001Au);     /* MOVE.W ring_x(A0), (A2) */
    cgen_emit16(r, &p, 0x34A8u); cgen_emit16(r, &p, 0x001Eu);     /* MOVE.W hazard_x(A0), (A2) */

    /* Loop back: BRA.W loop_pc */
    cgen_emit16(r, &p, 0x6000u);
    int16_t back = (int16_t)((int32_t)loop_pc - (int32_t)p);
    cgen_emit16(r, &p, (uint16_t)back);
}

static inline int cgen_load_rom_file(CGenRom* rom, const char* path) {
    if (!path || !path[0]) { cgen_build_builtin_rom(rom); return 0; }
    FILE* f = fopen(path, "rb");
    if (!f) { cgen_build_builtin_rom(rom); return -1; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); cgen_build_builtin_rom(rom); return -1; }
    /* Strip 512-byte SMD header if present (size % 16384 == 512) */
    if ((sz % 16384) == 512) {
        fseek(f, 512, SEEK_SET);
        sz -= 512;
    }
    if (sz > CGEN_MAX_ROM_SIZE) sz = CGEN_MAX_ROM_SIZE;
    memset(rom, 0, sizeof(CGenRom));
    size_t nr = fread(rom->rom, 1, (size_t)sz, f);
    fclose(f);
    rom->rom_size = (uint32_t)nr;
    rom->is_builtin = 0;
    return 0;
}

static CGEN_HD inline int cgen_profile_from_name(const char* name) {
    if (!name) return CGEN_PROF_SONIC1;
    if (name[0] == 's' && name[1] == 'o' && name[2] == 'n' && name[3] == 'i' && name[4] == 'c' && name[5] == '2') return CGEN_PROF_SONIC2;
    if (name[0] == 's' && name[1] == 'o' && name[2] == 'n') return CGEN_PROF_SONIC1;
    if (name[0] == 's' && name[1] == 't') return CGEN_PROF_SOR;
    return CGEN_PROF_GENERIC;
}

static CGEN_HD inline uint16_t cgen_action_to_joy(int action) {
    static const uint16_t tbl[CGEN_NUM_ACTIONS] = {
        0u,
        CGEN_BTN_UP,
        CGEN_BTN_DOWN,
        CGEN_BTN_LEFT,
        CGEN_BTN_RIGHT,
        CGEN_BTN_A,
        CGEN_BTN_B,
        CGEN_BTN_C,
        CGEN_BTN_START,
        CGEN_BTN_RIGHT | CGEN_BTN_A,
        CGEN_BTN_RIGHT | CGEN_BTN_C,
        CGEN_BTN_LEFT  | CGEN_BTN_C
    };
    return (action >= 0 && action < CGEN_NUM_ACTIONS) ? tbl[action] : 0u;
}

static CGEN_HD inline uint16_t cgen_wram_u16(const CGenState* st, uint32_t off) {
    off &= 0xFFFEu;
    return (uint16_t)(((uint16_t)st->wram[off] << 8) | st->wram[off + 1u]);
}

static CGEN_HD inline void cgen_reset(CGenState* st, const CGenRom* rom, uint32_t seed, int profile_id) {
    memset(st, 0, sizeof(CGenState));
    st->rng_state = seed ? seed : 0x68000001u;
    st->profile_id = (uint8_t)(profile_id >= 0 ? (profile_id % CGEN_NUM_PROFILES) : CGEN_PROF_SONIC1);
    st->max_steps = 512;
    st->sr = 0x2700u; /* Supervisor mode, IRQ mask = 7 on reset */
    st->ssp = cgen_read32_bus(st, rom, 0x000000u);
    st->a[7] = st->ssp;
    st->pc = cgen_read32_bus(st, rom, 0x000004u) & 0xFFFFFFu;
    st->joy_th = 1u;
    /* Boot console for 2 frames so game initializes WRAM & VDP */
    cgen_run_frame(st, rom);
    cgen_run_frame(st, rom);
    if (rom->is_builtin) {
        /* Randomize initial ring/hazard slightly per seed for diversity */
        uint32_t r = st->rng_state;
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        st->rng_state = r;
        uint16_t rx = (uint16_t)(96u + (r & 63u));
        uint16_t hx = (uint16_t)(180u + ((r >> 8) & 63u));
        st->wram[0x1A] = (uint8_t)(rx >> 8); st->wram[0x1B] = (uint8_t)(rx & 0xFFu);
        st->wram[0x1E] = (uint8_t)(hx >> 8); st->wram[0x1F] = (uint8_t)(hx & 0xFFu);
        st->prev_x = cgen_wram_u16(st, 0x10u);
        st->best_x = (uint16_t)st->prev_x;
        st->prev_score = cgen_wram_u16(st, 0x18u);
    }
}

static CGEN_HD inline void cgen_write_obs(const CGenState* st, const CGenRom* rom, float* obs) {
    for (int i = 0; i < CGEN_OBS_SIZE; i++) obs[i] = 0.0f;
    /* 0..63: 64 bytes of 68K WRAM gameplay state ($FF0000-$FF003F) */
    for (int i = 0; i < 64; i++) obs[i] = (float)st->wram[i] * (1.0f / 255.0f);
    /* 64..127: 64 sampled bytes of VDP VRAM */
    for (int i = 0; i < 64; i++) obs[64 + i] = (float)st->vram[i] * (1.0f / 255.0f);
    /* 128..159: 32 CRAM palette entries */
    for (int i = 0; i < 32; i++) obs[128 + i] = (float)st->cram[i] * (1.0f / 4095.0f);
    /* 160..191: CPU registers & high-level telemetry */
    for (int i = 0; i < 8; i++) obs[160 + i] = (float)(st->d[i] & 0xFFFFu) * (1.0f / 65535.0f);
    obs[168] = (float)(st->pc & 0xFFFFu) * (1.0f / 65535.0f);
    obs[169] = (float)st->sr * (1.0f / 65535.0f);
    obs[170] = (float)st->steps / (float)(st->max_steps ? st->max_steps : 1);
    obs[171] = (float)st->best_x * (1.0f / 2048.0f);
    obs[172] = (float)st->best_rings * 0.05f;
    obs[173] = (float)rom->is_builtin;
    if (st->profile_id < CGEN_NUM_PROFILES) obs[176 + st->profile_id] = 1.0f;
}

static CGEN_HD inline float cgen_step(CGenState* st, const CGenRom* rom, int action) {
    if (st->done) return 0.0f;
    st->joy_state = cgen_action_to_joy(action);
    for (int f = 0; f < CGEN_FRAME_SKIP; f++) {
        cgen_run_frame(st, rom);
    }
    st->steps++;

    int32_t rew_m = -2;
    if (rom->is_builtin) {
        uint16_t px = cgen_wram_u16(st, 0x10u);
        uint16_t rings = cgen_wram_u16(st, 0x16u);
        uint16_t score = cgen_wram_u16(st, 0x18u);
        uint16_t lives = cgen_wram_u16(st, 0x20u);
        if (score > st->prev_score) {
            rew_m += (int32_t)(score - st->prev_score) * 5;
            st->prev_score = score;
        }
        if (px > st->best_x) {
            rew_m += (int32_t)(px - st->best_x) * 2;
            st->best_x = px;
        }
        if (rings > st->best_rings) st->best_rings = rings;
        if (lives == 0u) {
            st->done = 1;
            rew_m -= 1000;
        } else if (rings >= 12u || px >= 1024u) {
            st->done = 1;
            st->won = 1;
            rew_m += 4000;
        }
    } else {
        /* External Genesis ROM RAM-watch reward (Sonic 1/2 X-pos & rings, or generic WRAM novelty) */
        uint32_t x_val = 0, s_val = 0;
        if (st->profile_id == CGEN_PROF_SONIC1) {
            x_val = cgen_wram_u16(st, 0xD008u); /* Sonic 1 player X */
            s_val = cgen_wram_u16(st, 0xFE20u); /* Sonic 1 rings */
        } else if (st->profile_id == CGEN_PROF_SONIC2) {
            x_val = cgen_wram_u16(st, 0xB008u); /* Sonic 2 player X */
            s_val = cgen_wram_u16(st, 0xFE20u); /* Sonic 2 rings */
        } else {
            x_val = cgen_wram_u16(st, 0x0010u);
            s_val = cgen_wram_u16(st, 0x0018u);
        }
        if (x_val > st->best_x && x_val < 0x8000u) {
            rew_m += (int32_t)(x_val - st->best_x);
            st->best_x = (uint16_t)x_val;
        }
        if (s_val > st->prev_score && s_val < 1000u) {
            rew_m += (int32_t)(s_val - st->prev_score) * 100;
            st->prev_score = s_val;
        }
    }

    if (st->steps >= st->max_steps) st->done = 1;
    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CGEN_HD inline float cgen_score(const CGenState* st) {
    return (float)st->prev_score + (float)st->best_x * 0.1f;
}
