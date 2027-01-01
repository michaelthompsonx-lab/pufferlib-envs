#pragma once
#include "csms_z80.h"
#include <stdio.h>
#include <string.h>

/* =========================================================================
 * Built-in Original Assembled Zilog Z80 Sega Master System Cartridge + RL Env
 * ========================================================================= */

static inline void csms_emit8(uint8_t* r, uint16_t* pc, uint8_t b) { r[(*pc)++] = b; }
static inline void csms_emit16(uint8_t* r, uint16_t* pc, uint16_t w) {
    r[(*pc)++] = (uint8_t)(w & 0xFFu);
    r[(*pc)++] = (uint8_t)(w >> 8);
}

/* Built-in RAM Map ($C000-$C01F):
 *  $C000: frame_lo  $C001: frame_hi
 *  $C010: player_x  $C011: player_y  $C012: player_vy (signed int8)
 *  $C013: coins     $C014: score_lo  $C015: score_hi
 *  $C016: coin_x    $C017: enemy_x   $C018: lives
 *  $C019: joy_cur   $C01A: progress_hi
 */
static inline void csms_build_builtin_rom(CSmsRom* rom) {
    memset(rom, 0, sizeof(CSmsRom));
    rom->rom_size = 32768u;
    rom->num_banks = 2;
    rom->is_builtin = 1;
    uint8_t* r = rom->rom;

    /* $0000: DI ; IM 1 ; LD SP, $DFF0 ; JP $0100 */
    uint16_t p = 0x0000u;
    csms_emit8(r, &p, 0xF3u);                          /* DI */
    csms_emit8(r, &p, 0xEDu); csms_emit8(r, &p, 0x56u);/* IM 1 */
    csms_emit8(r, &p, 0x31u); csms_emit16(r, &p, 0xDFF0u); /* LD SP, $DFF0 */
    csms_emit8(r, &p, 0xC3u); csms_emit16(r, &p, 0x0100u); /* JP $0100 */

    /* $0038: IM 1 VBlank IRQ Handler */
    p = 0x0038u;
    csms_emit8(r, &p, 0xF5u);                          /* PUSH AF */
    csms_emit8(r, &p, 0xE5u);                          /* PUSH HL */
    csms_emit8(r, &p, 0xDBu); csms_emit8(r, &p, 0xBFu);/* IN A, ($BF) -> ack VDP VBlank */
    csms_emit8(r, &p, 0x2Au); csms_emit16(r, &p, 0xC000u); /* LD HL, ($C000) */
    csms_emit8(r, &p, 0x23u);                          /* INC HL */
    csms_emit8(r, &p, 0x22u); csms_emit16(r, &p, 0xC000u); /* LD ($C000), HL */
    csms_emit8(r, &p, 0xE1u);                          /* POP HL */
    csms_emit8(r, &p, 0xF1u);                          /* POP AF */
    csms_emit8(r, &p, 0xFBu);                          /* EI */
    csms_emit8(r, &p, 0xEDu); csms_emit8(r, &p, 0x4Du);/* RETI */

    /* $0100: Main Init & Z80 Game Loop */
    p = 0x0100u;
    /* Enable VDP Display + VBlank IRQ: R1 = $60 -> OUT ($BF) $60 ; OUT ($BF) $81 */
    csms_emit8(r, &p, 0x3Eu); csms_emit8(r, &p, 0x60u); csms_emit8(r, &p, 0xD3u); csms_emit8(r, &p, 0xBFu);
    csms_emit8(r, &p, 0x3Eu); csms_emit8(r, &p, 0x81u); csms_emit8(r, &p, 0xD3u); csms_emit8(r, &p, 0xBFu);
    /* Init IX = $C010 (uses genuine Z80 IX indexed addressing!) */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x21u); csms_emit16(r, &p, 0xC010u); /* LD IX, $C010 */
    /* (IX+0)=player_x=16, (IX+1)=y=0, (IX+2)=vy=0, (IX+3)=coins=0, (IX+6)=coin_x=64, (IX+7)=enemy_x=120, (IX+8)=lives=3 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 0); csms_emit8(r, &p, 16);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 1); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 2); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 3); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 6); csms_emit8(r, &p, 64);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 7); csms_emit8(r, &p, 120);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 8); csms_emit8(r, &p, 3);
    csms_emit8(r, &p, 0xFBu); /* EI */

    /* ---- Main Loop ---- */
    uint16_t loop_pc = p;
    csms_emit8(r, &p, 0x76u); /* HALT -> fast-forward until VBlank IRQ! */
    /* Read SMS joypad Port $DC (active-low -> invert -> B) */
    csms_emit8(r, &p, 0xDBu); csms_emit8(r, &p, 0xDCu); /* IN A, ($DC) */
    csms_emit8(r, &p, 0x2Fu);                           /* CPL */
    csms_emit8(r, &p, 0xE6u); csms_emit8(r, &p, 0x3Fu); /* AND $3F */
    csms_emit8(r, &p, 0x47u);                           /* LD B, A */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x77u); csms_emit8(r, &p, 9); /* LD (IX+9), A */

    /* Move Right if bit 3 set (BIT 3, B ; JR Z, +) */
    csms_emit8(r, &p, 0xCBu); csms_emit8(r, &p, 0x58u); /* BIT 3, B */
    uint16_t jr_r = p; csms_emit8(r, &p, 0x28u); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 0); /* LD A, (IX+0) */
    csms_emit8(r, &p, 0xC6u); csms_emit8(r, &p, 3);                           /* ADD A, 3 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x77u); csms_emit8(r, &p, 0); /* LD (IX+0), A */
    csms_emit8(r, &p, 0x30u); csms_emit8(r, &p, 3);                           /* JR NC, +3 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x34u); csms_emit8(r, &p, 10);/* INC (IX+10) progress_hi */
    r[jr_r + 1] = (uint8_t)(p - (jr_r + 2));

    /* Move Left if bit 2 set (BIT 2, B ; JR Z, +) */
    csms_emit8(r, &p, 0xCBu); csms_emit8(r, &p, 0x50u); /* BIT 2, B */
    uint16_t jr_l = p; csms_emit8(r, &p, 0x28u); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xFEu); csms_emit8(r, &p, 6);                           /* CP 6 */
    uint16_t jr_lc = p; csms_emit8(r, &p, 0x38u); csms_emit8(r, &p, 0);       /* JR C, + */
    csms_emit8(r, &p, 0xD6u); csms_emit8(r, &p, 2);                           /* SUB 2 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x77u); csms_emit8(r, &p, 0);
    r[jr_lc + 1] = (uint8_t)(p - (jr_lc + 2));
    r[jr_l + 1] = (uint8_t)(p - (jr_l + 2));

    /* Jump if Btn1 (bit 4) or Btn2 (bit 5) pressed AND y == 0 */
    csms_emit8(r, &p, 0x78u);                           /* LD A, B */
    csms_emit8(r, &p, 0xE6u); csms_emit8(r, &p, 0x30u); /* AND $30 */
    uint16_t jr_j = p; csms_emit8(r, &p, 0x28u); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 1); /* LD A, (IX+1) y */
    csms_emit8(r, &p, 0xB7u);                           /* OR A */
    uint16_t jr_j2 = p; csms_emit8(r, &p, 0x20u); csms_emit8(r, &p, 0);       /* JR NZ, + */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 2); csms_emit8(r, &p, 10); /* vy = 10 */
    r[jr_j2 + 1] = (uint8_t)(p - (jr_j2 + 2));
    r[jr_j + 1] = (uint8_t)(p - (jr_j + 2));

    /* Vertical physics: y = y + vy (signed); if bit7 set or 0 -> y=0,vy=0 else vy-=2 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 1); /* LD A, y */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x86u); csms_emit8(r, &p, 2); /* ADD A, vy */
    uint16_t jr_yg = p; csms_emit8(r, &p, 0xFAu); csms_emit16(r, &p, 0);      /* JP M, ground */
    uint16_t jr_yz = p; csms_emit8(r, &p, 0xCAu); csms_emit16(r, &p, 0);      /* JP Z, ground */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x77u); csms_emit8(r, &p, 1); /* LD (IX+1), A */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 2);
    csms_emit8(r, &p, 0xD6u); csms_emit8(r, &p, 2);                           /* SUB 2 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x77u); csms_emit8(r, &p, 2);
    uint16_t jp_yd = p; csms_emit8(r, &p, 0xC3u); csms_emit16(r, &p, 0);
    { uint16_t g = p; r[jr_yg+1]=(uint8_t)(g&0xFFu); r[jr_yg+2]=(uint8_t)(g>>8); r[jr_yz+1]=(uint8_t)(g&0xFFu); r[jr_yz+2]=(uint8_t)(g>>8); }
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 1); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x36u); csms_emit8(r, &p, 2); csms_emit8(r, &p, 0);
    { uint16_t d = p; r[jp_yd+1]=(uint8_t)(d&0xFFu); r[jp_yd+2]=(uint8_t)(d>>8); }

    /* Coin pickup: |player_x - coin_x| < 14 -> coins++, score+=100, coin_x += 53 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 0); /* LD A, player_x */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x96u); csms_emit8(r, &p, 6); /* SUB (IX+6) coin_x */
    csms_emit8(r, &p, 0x30u); csms_emit8(r, &p, 2);                           /* JR NC, +2 */
    csms_emit8(r, &p, 0xEDu); csms_emit8(r, &p, 0x44u);                       /* NEG (genuine Z80 ED prefix!) */
    csms_emit8(r, &p, 0xFEu); csms_emit8(r, &p, 14);                          /* CP 14 */
    uint16_t jr_nc = p; csms_emit8(r, &p, 0x30u); csms_emit8(r, &p, 0);       /* JR NC, skip */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x34u); csms_emit8(r, &p, 3); /* INC coins */
    csms_emit8(r, &p, 0x2Au); csms_emit16(r, &p, 0xC014u);                    /* LD HL, (score) */
    csms_emit8(r, &p, 0x11u); csms_emit16(r, &p, 100u);                       /* LD DE, 100 */
    csms_emit8(r, &p, 0x19u);                                                 /* ADD HL, DE */
    csms_emit8(r, &p, 0x22u); csms_emit16(r, &p, 0xC014u);                    /* LD (score), HL */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 6);
    csms_emit8(r, &p, 0xC6u); csms_emit8(r, &p, 53);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x77u); csms_emit8(r, &p, 6);
    r[jr_nc + 1] = (uint8_t)(p - (jr_nc + 2));

    /* Enemy check: |player_x - enemy_x| < 10 -> if y < 8: lives--, else score+=50; enemy_x += 79 */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x96u); csms_emit8(r, &p, 7);
    csms_emit8(r, &p, 0x30u); csms_emit8(r, &p, 2);
    csms_emit8(r, &p, 0xEDu); csms_emit8(r, &p, 0x44u); /* NEG */
    csms_emit8(r, &p, 0xFEu); csms_emit8(r, &p, 10);
    uint16_t jr_ne = p; csms_emit8(r, &p, 0x30u); csms_emit8(r, &p, 0);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 1); /* y */
    csms_emit8(r, &p, 0xFEu); csms_emit8(r, &p, 8);
    uint16_t jr_ej = p; csms_emit8(r, &p, 0x30u); csms_emit8(r, &p, 0);       /* JR NC, jumped */
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x35u); csms_emit8(r, &p, 8); /* DEC lives */
    uint16_t jr_ed = p; csms_emit8(r, &p, 0x18u); csms_emit8(r, &p, 0);
    r[jr_ej + 1] = (uint8_t)(p - (jr_ej + 2));
    csms_emit8(r, &p, 0x2Au); csms_emit16(r, &p, 0xC014u);
    csms_emit8(r, &p, 0x11u); csms_emit16(r, &p, 50u);
    csms_emit8(r, &p, 0x19u);
    csms_emit8(r, &p, 0x22u); csms_emit16(r, &p, 0xC014u);
    r[jr_ed + 1] = (uint8_t)(p - (jr_ed + 2));
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x7Eu); csms_emit8(r, &p, 7);
    csms_emit8(r, &p, 0xC6u); csms_emit8(r, &p, 79);
    csms_emit8(r, &p, 0xDDu); csms_emit8(r, &p, 0x77u); csms_emit8(r, &p, 7);
    r[jr_ne + 1] = (uint8_t)(p - (jr_ne + 2));

    /* Stream 8 bytes of WRAM state ($C010..$C017) to VDP VRAM $0000 via Z80 OTIR! */
    csms_emit8(r, &p, 0xAFu);                           /* XOR A */
    csms_emit8(r, &p, 0xD3u); csms_emit8(r, &p, 0xBFu); /* OUT ($BF), 0x00 */
    csms_emit8(r, &p, 0x3Eu); csms_emit8(r, &p, 0x40u); /* LD A, $40 (VRAM write $0000) */
    csms_emit8(r, &p, 0xD3u); csms_emit8(r, &p, 0xBFu); /* OUT ($BF), $40 */
    csms_emit8(r, &p, 0x21u); csms_emit16(r, &p, 0xC010u); /* LD HL, $C010 */
    csms_emit8(r, &p, 0x01u); csms_emit16(r, &p, 0x08BEu); /* LD B, 8 ; LD C, $BE */
    csms_emit8(r, &p, 0xEDu); csms_emit8(r, &p, 0xB3u);    /* OTIR (Z80 block I/O!) */

    /* JP loop_pc */
    csms_emit8(r, &p, 0xC3u); csms_emit16(r, &p, loop_pc);
}

static inline int csms_load_rom_file(CSmsRom* rom, const char* path) {
    if (!path || !path[0]) { csms_build_builtin_rom(rom); return 0; }
    FILE* f = fopen(path, "rb");
    if (!f) { csms_build_builtin_rom(rom); return -1; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); csms_build_builtin_rom(rom); return -1; }
    if ((sz % 16384) == 512) { fseek(f, 512, SEEK_SET); sz -= 512; }
    if (sz > CSMS_MAX_ROM_SIZE) sz = CSMS_MAX_ROM_SIZE;
    memset(rom, 0, sizeof(CSmsRom));
    size_t nr = fread(rom->rom, 1, (size_t)sz, f);
    fclose(f);
    rom->rom_size = (uint32_t)nr;
    rom->num_banks = (uint8_t)((nr + 16383u) / 16384u);
    if (rom->num_banks == 0) rom->num_banks = 1;
    rom->is_builtin = 0;
    return 0;
}

static CSMS_HD inline int csms_profile_from_name(const char* name) {
    if (!name) return CSMS_PROF_ALEX_KIDD;
    if (name[0] == 'a') return CSMS_PROF_ALEX_KIDD;
    if (name[0] == 's') return CSMS_PROF_SONIC_SMS;
    if (name[0] == 'p') return CSMS_PROF_PHANTASY_STAR;
    return CSMS_PROF_GENERIC;
}

static CSMS_HD inline uint8_t csms_action_to_joy(int action) {
    static const uint8_t tbl[CSMS_NUM_ACTIONS] = {
        0u,
        CSMS_BTN_UP,
        CSMS_BTN_DOWN,
        CSMS_BTN_LEFT,
        CSMS_BTN_RIGHT,
        CSMS_BTN_1,
        CSMS_BTN_2,
        CSMS_BTN_RIGHT | CSMS_BTN_1,
        CSMS_BTN_RIGHT | CSMS_BTN_2,
        CSMS_BTN_LEFT  | CSMS_BTN_1
    };
    return (action >= 0 && action < CSMS_NUM_ACTIONS) ? tbl[action] : 0u;
}

static CSMS_HD inline void csms_reset(CSmsState* st, const CSmsRom* rom, uint32_t seed, int profile_id) {
    memset(st, 0, sizeof(CSmsState));
    st->rng_state = seed ? seed : 0x5A800001u;
    st->profile_id = (uint8_t)(profile_id >= 0 ? (profile_id % CSMS_NUM_PROFILES) : CSMS_PROF_ALEX_KIDD);
    st->max_steps = 512;
    st->sp = 0xDFF0u;
    st->bank[0] = 0; st->bank[1] = 0; st->bank[2] = 1; st->bank[3] = 2;
    csms_run_frame(st, rom);
    csms_run_frame(st, rom);
    if (rom->is_builtin) {
        uint32_t r = st->rng_state; r ^= r << 13; r ^= r >> 17; r ^= r << 5; st->rng_state = r;
        st->ram[0x16] = (uint8_t)(48u + (r & 31u));
        st->ram[0x17] = (uint8_t)(104u + ((r >> 8) & 31u));
        st->best_x = (uint16_t)(((uint16_t)st->ram[0x1A] << 8) | st->ram[0x10]);
        st->prev_score = (uint32_t)st->ram[0x14] | ((uint32_t)st->ram[0x15] << 8);
    }
}

static CSMS_HD inline void csms_write_obs(const CSmsState* st, const CSmsRom* rom, float* obs) {
    for (int i = 0; i < CSMS_OBS_SIZE; i++) obs[i] = 0.0f;
    for (int i = 0; i < 64; i++) obs[i] = (float)st->ram[i] * (1.0f / 255.0f);
    for (int i = 0; i < 64; i++) obs[64 + i] = (float)st->vram[i] * (1.0f / 255.0f);
    for (int i = 0; i < 32; i++) obs[128 + i] = (float)st->cram[i] * (1.0f / 63.0f);
    obs[160] = (float)st->a * (1.0f / 255.0f);
    obs[161] = (float)st->b * (1.0f / 255.0f);
    obs[162] = (float)st->c * (1.0f / 255.0f);
    obs[163] = (float)st->d * (1.0f / 255.0f);
    obs[164] = (float)st->e * (1.0f / 255.0f);
    obs[165] = (float)st->h * (1.0f / 255.0f);
    obs[166] = (float)st->l * (1.0f / 255.0f);
    obs[167] = (float)st->pc * (1.0f / 65535.0f);
    obs[168] = (float)st->steps / (float)(st->max_steps ? st->max_steps : 1);
    obs[169] = (float)st->best_x * (1.0f / 1024.0f);
    obs[170] = (float)st->best_coins * 0.05f;
    obs[171] = (float)rom->is_builtin;
    if (st->profile_id < CSMS_NUM_PROFILES) obs[176 + st->profile_id] = 1.0f;
}

static CSMS_HD inline float csms_step(CSmsState* st, const CSmsRom* rom, int action) {
    if (st->done) return 0.0f;
    st->joy_state = csms_action_to_joy(action);
    for (int f = 0; f < CSMS_FRAME_SKIP; f++) csms_run_frame(st, rom);
    st->steps++;

    int32_t rew_m = -2;
    if (rom->is_builtin) {
        uint16_t px = (uint16_t)(((uint16_t)st->ram[0x1A] << 8) | st->ram[0x10]);
        uint8_t coins = st->ram[0x13];
        uint16_t score = (uint16_t)((uint16_t)st->ram[0x14] | ((uint16_t)st->ram[0x15] << 8));
        uint8_t lives = st->ram[0x18];
        if (score > st->prev_score) {
            rew_m += (int32_t)(score - st->prev_score) * 5;
            st->prev_score = score;
        }
        if (px > st->best_x) {
            rew_m += (int32_t)(px - st->best_x) * 2;
            st->best_x = px;
        }
        if (coins > st->best_coins) st->best_coins = coins;
        if (lives == 0u) {
            st->done = 1;
            rew_m -= 1000;
        } else if (coins >= 12u || px >= 768u) {
            st->done = 1;
            st->won = 1;
            rew_m += 4000;
        }
    } else {
        uint16_t px = (uint16_t)((uint16_t)st->ram[0x10] | ((uint16_t)st->ram[0x11] << 8));
        uint16_t sc = (uint16_t)((uint16_t)st->ram[0x14] | ((uint16_t)st->ram[0x15] << 8));
        if (px > st->best_x && px < 0x4000u) { rew_m += (int32_t)(px - st->best_x); st->best_x = px; }
        if (sc > st->prev_score && sc < 10000u) { rew_m += (int32_t)(sc - st->prev_score) * 10; st->prev_score = sc; }
    }

    if (st->steps >= st->max_steps) st->done = 1;
    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CSMS_HD inline float csms_score(const CSmsState* st) {
    return (float)st->prev_score + (float)st->best_x * 0.1f;
}
