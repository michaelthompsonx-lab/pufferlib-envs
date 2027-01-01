#pragma once
#include "cpce_huc6280.h"
#include <stdio.h>
#include <stdlib.h>

static CPCE_HD inline uint32_t cpce_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x62801001u;
    return *s;
}

static CPCE_HD inline int cpce_profile_from_name(const char* name) {
    if (!name) return CPCE_PROF_BONK;
    if (name[0] == 'b' && name[1] == 'o' && name[2] == 'n') return CPCE_PROF_BONK;
    if (name[0] == 'r') return CPCE_PROF_RYGAR;
    if (name[0] == 'b' && name[1] == 'o' && name[2] == 'm') return CPCE_PROF_BOMBERMAN;
    return CPCE_PROF_GENERIC;
}

/* ============================================================================
 * Original Built-in Assembled HuC6280 PC Engine Cartridge (Zero Copyrighted ROMs)
 * ============================================================================
 * Bank 0 ($E000-$FFFF):
 *   - Reset vector ($FFFE) -> $E000
 *   - IRQ1 VBlank ISR ($FFF8) -> $E200 (reads VDC status $0000, increments $2000 frame_flag & $2001 frames)
 *   - Configures MPR0=$FF (Hardware I/O), MPR1=$F8 (8 KB WRAM), enables VDC VBlank IRQ via ST0/ST1/ST2,
 *     uses HuC6280 TII block transfer to seed level coin table at $2040, then runs a real-time
 *     side-scrolling Bonk-style speedrun loop reading the muxed $1000 joypad!
 *   - RAM layout in WRAM ($2000-$20FF, i.e. st->wram[0x00..0xFF]):
 *       $2000: vblank_flag
 *       $2001: frame_lo
 *       $2002: joy_dir   (active-high: U=1,R=2,D=4,L=8)
 *       $2003: joy_btn   (active-high: I=1,II=2,Sel=4,Run=8)
 *       $2010: player_x_lo   (starts 16, goal >= 400 -> hi=1, lo=144)
 *       $2011: player_x_hi
 *       $2012: player_y      (ground=120, lower=higher in air)
 *       $2013: vel_y         (signed jump velocity)
 *       $2014: coins         (collected 0..16)
 *       $2015: lives         (starts 3)
 *       $2016: score_lo
 *       $2017: score_hi
 *       $2018: goal_reached  (1 on clear!)
 *       $2040..$204F: 16 coin flags (initialized via HuC6280 TII from ROM $E300!)
 */
static inline void cpce_build_builtin_rom(CPceRom* rom) {
    memset(rom, 0, sizeof(CPceRom));
    rom->rom_size = 8192;
    rom->num_banks = 1;
    rom->built_in = 1;

    uint8_t* r = rom->data; /* Bank 0 maps to logical $E000-$FFFF */
    /* Coin table at $E300 (16 bytes of 1s) copied via TII */
    for (int i = 0; i < 16; i++) r[0x0300 + i] = 1;

    /* Helper lambda-style emitter */
    int p = 0x0000;
    #define EM(b) do { r[p++] = (uint8_t)(b); } while(0)
    #define EM16(w) do { r[p++] = (uint8_t)((w) & 0xFFu); r[p++] = (uint8_t)(((w) >> 8) & 0xFFu); } while(0)

    /* $E000: Boot — SEI, CSH (7.16MHz), setup stack, map MPR0=$FF (I/O) & MPR1=$F8 (WRAM) */
    EM(0x78);                   /* SEI */
    EM(0xD4);                   /* CSH (high speed 7.16MHz) */
    EM(0xA2); EM(0xFF);         /* LDX #$FF */
    EM(0x9A);                   /* TXS */
    EM(0xA9); EM(0xFF);         /* LDA #$FF */
    EM(0x53); EM(0x01);         /* TAM #$01 (MPR0 = I/O) */
    EM(0xA9); EM(0xF8);         /* LDA #$F8 */
    EM(0x53); EM(0x02);         /* TAM #$02 (MPR1 = WRAM $2000-$3FFF) */

    /* Clear ZP $2000..$203F */
    EM(0xA2); EM(0x00);         /* LDX #$00 */
    int lbl_clr = p;
    EM(0x74); EM(0x00);         /* STZ $00,X */
    EM(0xE8);                   /* INX */
    EM(0xE0); EM(0x40);         /* CPX #$40 */
    EM(0xD0); EM((uint8_t)(lbl_clr - (p + 1))); /* BNE lbl_clr */

    /* Initialize player state: x=16, y=120, lives=3 */
    EM(0xA9); EM(0x10); EM(0x85); EM(0x10); /* player_x_lo = 16 */
    EM(0xA9); EM(0x78); EM(0x85); EM(0x12); /* player_y = 120 */
    EM(0xA9); EM(0x03); EM(0x85); EM(0x15); /* lives = 3 */

    /* HuC6280 TII: copy 16 coin flags from $E300 -> $2040 */
    EM(0x73); EM16(0xE300); EM16(0x2040); EM16(0x0010);

    /* Configure HuC6270 VDC via ST0/ST1/ST2: Enable VBlank IRQ (CR=$0008), set MAWR=$0000 */
    EM(0x03); EM(0x05); EM(0x13); EM(0x08); EM(0x23); EM(0x00); /* VDC CR = $0008 (VBlank IRQ on) */
    EM(0x03); EM(0x00); EM(0x13); EM(0x00); EM(0x23); EM(0x00); /* VDC MAWR = $0000 */
    EM(0x03); EM(0x02);                                         /* Select VWR */

    /* Enable IRQ1 (clear bit 1 of $1402) and CLI */
    EM(0xA9); EM(0x05); EM(0x8D); EM16(0x1402); /* Disable IRQ2 & TIQ, enable IRQ1 */
    EM(0x58);                                   /* CLI */

    /* Main game loop: WAI until VBlank IRQ1 sets $2000 != 0 */
    int lbl_wait = p;
    EM(0xCB);                                   /* WAI (fast-forward to VBlank IRQ1) */
    EM(0xA5); EM(0x00);                         /* LDA $00 */
    EM(0xF0); EM((uint8_t)(lbl_wait - (p + 1)));/* BEQ lbl_wait */
    EM(0x64); EM(0x00);                         /* STZ $00 */

    /* Read muxed PC Engine joypad ($1000): SEL=1 -> D-pad (active-low -> invert) */
    EM(0xA9); EM(0x01); EM(0x8D); EM16(0x1000); /* STA $1000 (SEL=1) */
    EM(0xAD); EM16(0x1000);                     /* LDA $1000 */
    EM(0x49); EM(0xFF); EM(0x29); EM(0x0F);     /* EOR #$FF; AND #$0F */
    EM(0x85); EM(0x02);                         /* STA $02 (joy_dir: U=1,R=2,D=4,L=8) */

    EM(0xA9); EM(0x00); EM(0x8D); EM16(0x1000); /* STA $1000 (SEL=0) */
    EM(0xAD); EM16(0x1000);                     /* LDA $1000 */
    EM(0x49); EM(0xFF); EM(0x29); EM(0x0F);     /* EOR #$FF; AND #$0F */
    EM(0x85); EM(0x03);                         /* STA $03 (joy_btn: I=1,II=2,Sel=4,Run=8) */

    /* Horizontal movement: check Right (bit 1 of $02) -> speed = 2 (+1 if Dash II bit 1 of $03) */
    EM(0xA5); EM(0x02); EM(0x29); EM(0x02);     /* LDA $02; AND #$02 */
    int j_no_r = p; EM(0xF0); EM(0x00);         /* BEQ no_right */
    EM(0xA9); EM(0x02);                         /* LDA #2 */
    EM(0xA6); EM(0x03); EM(0x8A);               /* LDX $03; TXA -> wait use BIT/AND */
    p -= 3; /* clean: check Dash bit 1 of $03 */
    EM(0xA5); EM(0x03); EM(0x29); EM(0x02);     /* LDA $03; AND #$02 */
    int j_no_dash = p; EM(0xF0); EM(0x00);      /* BEQ +2 */
    EM(0xA9); EM(0x04);                         /* LDA #4 (dash speed) */
    int j_do_add = p; EM(0x80); EM(0x00);       /* BRA do_add */
    r[j_no_dash + 1] = (uint8_t)(p - (j_no_dash + 2));
    EM(0xA9); EM(0x02);                         /* LDA #2 */
    r[j_do_add + 1] = (uint8_t)(p - (j_do_add + 2));
    EM(0x18); EM(0x65); EM(0x10); EM(0x85); EM(0x10); /* CLC; ADC $10; STA $10 */
    int j_no_carry = p; EM(0x90); EM(0x00);     /* BCC +2 */
    EM(0xE6); EM(0x11);                         /* INC $11 (x_hi) */
    r[j_no_carry + 1] = (uint8_t)(p - (j_no_carry + 2));
    r[j_no_r + 1] = (uint8_t)(p - (j_no_r + 2));

    /* Check Left (bit 3 of $02): clamp at x >= 4 so unsigned x never underflows! */
    EM(0xA5); EM(0x02); EM(0x29); EM(0x08);
    int j_no_l = p; EM(0xF0); EM(0x00);
    EM(0xA5); EM(0x11); int j_sub_ok = p; EM(0xD0); EM(0x00); /* BNE sub_ok (x_hi > 0) */
    EM(0xA5); EM(0x10); EM(0xC9); EM(0x04); int j_l_clamp = p; EM(0x90); EM(0x00); /* BCC done_l (x_lo < 4) */
    r[j_sub_ok + 1] = (uint8_t)(p - (j_sub_ok + 2));
    EM(0x38); EM(0xA5); EM(0x10); EM(0xE9); EM(0x02); EM(0x85); EM(0x10); /* SEC; LDA $10; SBC #2; STA $10 */
    EM(0xB0); EM(0x02); EM(0xC6); EM(0x11);     /* BCS +2; DEC $11 */
    r[j_l_clamp + 1] = (uint8_t)(p - (j_l_clamp + 2));
    r[j_no_l + 1] = (uint8_t)(p - (j_no_l + 2));

    /* Jump physics: if Button I (bit 0 of $03) and y == 120 -> vel_y = -8 ($F8) */
    EM(0xA5); EM(0x12); EM(0xC9); EM(0x78);     /* CMP #120 */
    int j_in_air = p; EM(0xD0); EM(0x00);
    EM(0xA5); EM(0x03); EM(0x29); EM(0x01);     /* Button I */
    int j_no_jmp = p; EM(0xF0); EM(0x00);
    EM(0xA9); EM(0xF8); EM(0x85); EM(0x13);     /* vel_y = -8 */
    r[j_no_jmp + 1] = (uint8_t)(p - (j_no_jmp + 2));
    r[j_in_air + 1] = (uint8_t)(p - (j_in_air + 2));

    /* Apply vertical velocity + gravity (+1/frame), clamp at ground y=120 */
    EM(0x18); EM(0xA5); EM(0x12); EM(0x65); EM(0x13); EM(0x85); EM(0x12); /* y += vel_y */
    EM(0xE6); EM(0x13);                         /* vel_y++ (gravity) */
    EM(0xA5); EM(0x12); EM(0xC9); EM(0x78);     /* CMP #120 */
    int j_above = p; EM(0x90); EM(0x00);        /* BCC above_ground */
    EM(0xA9); EM(0x78); EM(0x85); EM(0x12);     /* y = 120 */
    EM(0x64); EM(0x13);                         /* vel_y = 0 */
    r[j_above + 1] = (uint8_t)(p - (j_above + 2));

    /* Coin collection: slot = (x_lo >> 5) | ((x_hi & 1) << 3) -> 0..15 */
    EM(0xA5); EM(0x10); EM(0x4A); EM(0x4A); EM(0x4A); EM(0x4A); EM(0x4A); /* x_lo >> 5 */
    EM(0xA6); EM(0x11); int j_hi0 = p; EM(0xF0); EM(0x00);
    EM(0x09); EM(0x08);                         /* ORA #8 */
    r[j_hi0 + 1] = (uint8_t)(p - (j_hi0 + 2));
    EM(0x29); EM(0x0F); EM(0xAA);               /* AND #$0F; TAX */
    EM(0xB5); EM(0x40);                         /* LDA $40,X */
    int j_nocoin = p; EM(0xF0); EM(0x00);
    EM(0x74); EM(0x40);                         /* STZ $40,X (collect coin!) */
    EM(0xE6); EM(0x14);                         /* INC coins */
    EM(0x18); EM(0xA5); EM(0x16); EM(0x69); EM(0x64); EM(0x85); EM(0x16); /* score += 100 */
    int j_sc_nc = p; EM(0x90); EM(0x00);
    EM(0xE6); EM(0x17);                         /* INC score_hi */
    r[j_sc_nc + 1] = (uint8_t)(p - (j_sc_nc + 2));
    r[j_nocoin + 1] = (uint8_t)(p - (j_nocoin + 2));

    /* Goal check: x >= 384 (x_hi >= 1 && x_lo >= 128) */
    EM(0xA5); EM(0x11); EM(0xC9); EM(0x01);
    int j_nogoal = p; EM(0x90); EM(0x00);
    EM(0xA5); EM(0x10); EM(0xC9); EM(0x80);
    int j_nogoal2 = p; EM(0x90); EM(0x00);
    EM(0xA9); EM(0x01); EM(0x85); EM(0x18);     /* goal_reached = 1 */
    r[j_nogoal + 1] = (uint8_t)(p - (j_nogoal + 2));
    r[j_nogoal2 + 1] = (uint8_t)(p - (j_nogoal2 + 2));

    /* Write live player telemetry to HuC6270 VDC VRAM (MAWR=0 -> VRAM[0] = (y<<8)|x_lo) */
    EM(0x03); EM(0x00); EM(0x13); EM(0x00); EM(0x23); EM(0x00); /* MAWR = 0 */
    EM(0x03); EM(0x02);                                         /* Select VWR */
    EM(0xA5); EM(0x10); EM(0x8D); EM16(0x0002);                 /* VWR lo = x_lo */
    EM(0xA5); EM(0x12); EM(0x8D); EM16(0x0003);                 /* VWR hi = y (commits VRAM[0]) */

    /* Loop back to lbl_wait */
    EM(0x4C); EM16(0xE000u + (uint16_t)lbl_wait);

    /* $E200: IRQ1 VBlank Handler */
    p = 0x0200;
    EM(0x48);                   /* PHA */
    EM(0xAD); EM16(0x0000);     /* LDA $0000 (read VDC status, ack IRQ1!) */
    EM(0xA9); EM(0x01);
    EM(0x85); EM(0x00);         /* vblank_flag = 1 */
    EM(0xE6); EM(0x01);         /* frame_lo++ */
    EM(0x68);                   /* PLA */
    EM(0x40);                   /* RTI */

    /* Hardware Vectors at $FFF6-$FFFF (bank offset $1FF6-$1FFF) */
    r[0x1FF6] = 0x00; r[0x1FF7] = 0xE2; /* IRQ2 */
    r[0x1FF8] = 0x00; r[0x1FF9] = 0xE2; /* IRQ1 (VDC VBlank) -> $E200 */
    r[0x1FFA] = 0x00; r[0x1FFB] = 0xE2; /* TIQ */
    r[0x1FFC] = 0x00; r[0x1FFD] = 0xE2; /* NMI */
    r[0x1FFE] = 0x00; r[0x1FFF] = 0xE0; /* RESET -> $E000 */
    #undef EM
    #undef EM16
}

static inline int cpce_load_rom_file(CPceRom* rom, const char* path) {
    if (!path || !path[0]) { cpce_build_builtin_rom(rom); return 0; }
    FILE* f = fopen(path, "rb");
    if (!f) { cpce_build_builtin_rom(rom); return -1; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    /* Auto-strip 512-byte copier header if present (sz % 8192 == 512) */
    if ((sz & 8191L) == 512L) { fseek(f, 512, SEEK_SET); sz -= 512; }
    if (sz <= 0 || sz > CPCE_MAX_ROM_BYTES) { fclose(f); cpce_build_builtin_rom(rom); return -1; }
    memset(rom, 0, sizeof(CPceRom));
    size_t nr = fread(rom->data, 1, (size_t)sz, f);
    fclose(f);
    rom->rom_size = (uint32_t)nr;
    rom->num_banks = (uint8_t)((nr + 8191u) >> 13);
    if (rom->num_banks == 0) rom->num_banks = 1;
    rom->built_in = 0;
    return 0;
}

static CPCE_HD inline uint8_t cpce_action_to_buttons(int action) {
    switch (action) {
        case 1: return CPCE_BTN_LEFT;
        case 2: return CPCE_BTN_RIGHT;
        case 3: return CPCE_BTN_UP;
        case 4: return CPCE_BTN_DOWN;
        case 5: return CPCE_BTN_I;
        case 6: return CPCE_BTN_II;
        case 7: return CPCE_BTN_RIGHT | CPCE_BTN_I;
        case 8: return CPCE_BTN_LEFT  | CPCE_BTN_I;
        case 9: return CPCE_BTN_RIGHT | CPCE_BTN_II;
        default: return 0u;
    }
}

static CPCE_HD inline void cpce_reset(CPceState* st, const CPceRom* rom, uint32_t seed, int profile) {
    memset(st, 0, sizeof(CPceState));
    st->rng_state = seed ? seed : 0x6280CAFEu;
    st->profile = (uint8_t)(profile & 3);
    st->max_steps = 256;

    /* Authentic HuC6280 hardware reset state: MPR7 = $00, P = I flag set, S = $FF */
    st->mpr[7] = 0x00u;
    st->mpr[1] = 0xF8u;
    st->mpr[0] = 0xFFu;
    st->S = 0xFFu;
    st->P = CPCE_F_I;
    st->irq_disable = 0x07u;
    st->PC = cpce_read16(st, rom, 0xFFFEu);

    /* Boot 4 frames so ROM finishes init + first VBlank */
    for (int f = 0; f < 4; f++) cpce_step_frame(st, rom);

    /* Seed slight deterministic horizontal start offset in built-in ROM for RL diversity */
    if (rom->built_in) {
        uint8_t off = (uint8_t)(cpce_rng_next(&st->rng_state) & 0x0Fu);
        st->wram[0x10] = (uint8_t)(16u + off);
    }
    st->prev_x = (int32_t)st->wram[0x10] | ((int32_t)st->wram[0x11] << 8);
    st->prev_coins = st->wram[0x14];
    st->prev_lives = st->wram[0x15];
    st->prev_score = (uint32_t)st->wram[0x16] | ((uint32_t)st->wram[0x17] << 8);
}

static CPCE_HD inline void cpce_write_obs(const CPceState* st, float* obs) {
    for (int i = 0; i < CPCE_OBS_SIZE; i++) obs[i] = 0.0f;
    /* 0..127: Direct WRAM zero-page observation window ($2000-$207F) */
    for (int i = 0; i < 128; i++) obs[i] = (float)st->wram[i] * (1.0f / 255.0f);
    /* 128..159: First 32 VDC VRAM tile words */
    for (int i = 0; i < 32; i++) obs[128 + i] = (float)(st->vram[i] & 0xFFu) * (1.0f / 255.0f);
    /* 160..191: CPU/VDC hardware telemetry & game progress */
    int32_t px = (int32_t)st->wram[0x10] | ((int32_t)st->wram[0x11] << 8);
    obs[160] = (float)px * (1.0f / 400.0f);
    obs[161] = (float)st->wram[0x12] * (1.0f / 128.0f);
    obs[162] = (float)(int8_t)st->wram[0x13] * 0.1f;
    obs[163] = (float)st->wram[0x14] * (1.0f / 16.0f);
    obs[164] = (float)st->wram[0x15] * 0.25f;
    obs[165] = (float)((uint32_t)st->wram[0x16] | ((uint32_t)st->wram[0x17] << 8)) * 0.0005f;
    obs[166] = (float)st->step_count / (float)(st->max_steps ? st->max_steps : 256);
    obs[167] = (float)st->vdc_regs[7] * (1.0f / 512.0f); /* BXR scroll */
    obs[168] = (float)st->vdc_regs[8] * (1.0f / 512.0f); /* BYR scroll */
    obs[169] = (float)st->A * (1.0f / 255.0f);
    obs[170] = (float)st->X * (1.0f / 255.0f);
    obs[171] = (float)st->Y * (1.0f / 255.0f);
    obs[172 + (st->profile & 3)] = 1.0f;
}

static CPCE_HD inline float cpce_step(CPceState* st, const CPceRom* rom, int action) {
    if (st->done) return 0.0f;
    if (action < 0 || action >= CPCE_NUM_ACTIONS) action = 0;

    st->joy_buttons = cpce_action_to_buttons(action);
    /* Frameskip = 4 authentic PC Engine NTSC frames per RL step */
    for (int f = 0; f < 4; f++) cpce_step_frame(st, rom);
    st->step_count++;

    int32_t rew_m = -5;
    if (rom->built_in) {
        int32_t px = (int32_t)st->wram[0x10] | ((int32_t)st->wram[0x11] << 8);
        uint8_t coins = st->wram[0x14];
        uint32_t score = (uint32_t)st->wram[0x16] | ((uint32_t)st->wram[0x17] << 8);
        int32_t dx = px - st->prev_x;
        if (dx > 0) rew_m += dx * 20;
        else if (dx < 0) rew_m += dx * 10;
        if (coins > st->prev_coins) rew_m += (int32_t)(coins - st->prev_coins) * 450;
        st->prev_x = px;
        st->prev_coins = coins;
        st->prev_score = score;

        if (st->wram[0x18] != 0) {
            st->done = 1;
            st->won = 1;
            rew_m += 4000;
        }
    } else {
        /* Generic RAM-change exploration / profile shaping for external .pce ROMs */
        uint32_t h = 0;
        for (int i = 0; i < 64; i++) h += st->wram[i];
        if (h != st->prev_score) {
            rew_m += 25;
            st->prev_score = h;
        }
    }

    if (st->step_count >= st->max_steps) st->done = 1;
    float reward = (float)rew_m * 0.001f;
    st->ep_return += reward;
    return reward;
}

static CPCE_HD inline float cpce_score(const CPceState* st) {
    int32_t px = (int32_t)st->wram[0x10] | ((int32_t)st->wram[0x11] << 8);
    uint32_t sc = (uint32_t)st->wram[0x16] | ((uint32_t)st->wram[0x17] << 8);
    return (float)sc + (float)px;
}
