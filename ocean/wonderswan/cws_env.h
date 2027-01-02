#pragma once
#include "cws_v30mz.h"
#include <stdio.h>
#include <stdlib.h>

static CWS_HD inline uint32_t cws_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x30861001u;
    return *s;
}

static CWS_HD inline int cws_profile_from_name(const char* name) {
    if (!name) return CWS_PROF_GUNPEY;
    if (name[0] == 'g' && name[1] == 'u') return CWS_PROF_GUNPEY;
    if (name[0] == 'f') return CWS_PROF_FF1_WS;
    if (name[0] == 'k') return CWS_PROF_KLONOA;
    return CWS_PROF_GENERIC;
}

/* ============================================================================
 * Original Built-in Assembled 16-bit x86 (NEC V30MZ) WonderSwan Cartridge
 * ============================================================================
 * 64 KB ROM mapped at F000:0000..F000:FFFF (Reset vector at FFFF:0000 = off $FFF0):
 *   - Reset ($FFF0): JMP FAR F000:0000
 *   - Boot (F000:0000): CLI; CLD; DS=ES=SS=0000, SP=1F00; REP STOSW zeros $0400-$04FF;
 *     CS: REP MOVSW copies 16 coin flags from F000:0300 -> 0000:0440;
 *     Installs VBlank ISR (F000:0200) at IVT 0x0E (0000:0038), sets INT_BASE=$08 ($B0),
 *     INT_EN=$40 ($B2, VBlank), STI; then enters HLT-paced real-time x86 speedrun loop!
 *   - RAM layout (0000:0400..045F):
 *       0400: vblank_cnt (16-bit)
 *       0410: player_x   (16-bit, starts 16, clamped [4, 420], goal >= 384)
 *       0412: player_y   (16-bit, ground=120)
 *       0414: vel_y      (16-bit signed)
 *       0416: coins      (16-bit, 0..16)
 *       0418: score      (16-bit)
 *       041A: goal_flag  (16-bit, 1 on clear!)
 *       0440..044F: 16 coin flags (copied via x86 REP MOVSW!)
 */
static inline void cws_build_builtin_rom(CWsRom* rom) {
    memset(rom, 0, sizeof(CWsRom));
    rom->rom_size = 65536;
    rom->num_banks = 1;
    rom->built_in = 1;
    uint8_t* r = rom->data;

    /* Coin table at F000:0300 (16 bytes of 1s) */
    for (int i = 0; i < 16; i++) r[0x0300 + i] = 1;

    int p = 0x0000;
    #define EM(b)   do { r[p++] = (uint8_t)(b); } while(0)
    #define EM16(w) do { r[p++] = (uint8_t)((w) & 0xFFu); r[p++] = (uint8_t)(((w) >> 8) & 0xFFu); } while(0)

    /* F000:0000 — Boot & Segment Setup */
    EM(0xFA); EM(0xFC);                         /* CLI; CLD */
    EM(0x31); EM(0xC0);                         /* XOR AX, AX */
    EM(0x8E); EM(0xD8);                         /* MOV DS, AX */
    EM(0x8E); EM(0xC0);                         /* MOV ES, AX */
    EM(0x8E); EM(0xD0);                         /* MOV SS, AX */
    EM(0xBC); EM16(0x1F00);                     /* MOV SP, 0x1F00 */

    /* REP STOSW: clear 0000:0400..04FF (128 words) */
    EM(0xBF); EM16(0x0400);                     /* MOV DI, 0x0400 */
    EM(0xB9); EM16(0x0080);                     /* MOV CX, 128 */
    EM(0xF3); EM(0xAB);                         /* REP STOSW */

    /* CS: REP MOVSW: copy 8 words (16 coin bytes) from F000:0300 -> 0000:0440 */
    EM(0xBE); EM16(0x0300);                     /* MOV SI, 0x0300 */
    EM(0xBF); EM16(0x0440);                     /* MOV DI, 0x0440 */
    EM(0xB9); EM16(0x0008);                     /* MOV CX, 8 */
    EM(0x2E); EM(0xF3); EM(0xA5);               /* CS: REP MOVSW */

    /* Initialize player_x = 16 ([0410]), player_y = 120 ([0412]) */
    EM(0xC7); EM(0x06); EM16(0x0410); EM16(16);
    EM(0xC7); EM(0x06); EM16(0x0412); EM16(120);

    /* Install VBlank ISR (F000:0200) at IVT 0x0E (addr 0x0038) */
    EM(0xC7); EM(0x06); EM16(0x0038); EM16(0x0200);
    EM(0xC7); EM(0x06); EM16(0x003A); EM16(0xF000);

    /* Configure WonderSwan Interrupt Controller: INT_BASE=0x08, INT_EN=0x40 (VBlank), STI */
    EM(0xB0); EM(0x08); EM(0xE6); EM(0xB0);     /* OUT 0xB0, 0x08 */
    EM(0xB0); EM(0x40); EM(0xE6); EM(0xB2);     /* OUT 0xB2, 0x40 */
    EM(0xFB);                                   /* STI */

    /* Main game loop */
    int lbl_loop = p;
    EM(0xF4);                                   /* HLT (wait for VBlank IRQ!) */

    /* Read WonderSwan Keypad Matrix ($B5): X1-X4 -> BL, Start/A/B -> BH */
    EM(0xB0); EM(0x20); EM(0xE6); EM(0xB5);     /* OUT 0xB5, 0x20 (select X-pad) */
    EM(0xE4); EM(0xB5); EM(0x88); EM(0xC3);     /* IN AL, 0xB5; MOV BL, AL */
    EM(0xB0); EM(0x40); EM(0xE6); EM(0xB5);     /* OUT 0xB5, 0x40 (select A/B/Start) */
    EM(0xE4); EM(0xB5); EM(0x88); EM(0xC7);     /* IN AL, 0xB5; MOV BH, AL */

    /* Load player_x into AX */
    EM(0xA1); EM16(0x0410);                     /* MOV AX, [0410] */

    /* Check Right (X2 = bit 1 of BL): +2 (or +4 if Dash B = bit 3 of BH) */
    EM(0xF6); EM(0xC3); EM(0x02);               /* TEST BL, 0x02 */
    int j_nor = p; EM(0x74); EM(0x00);          /* JZ no_right */
    EM(0x05); EM16(2);                          /* ADD AX, 2 */
    EM(0xF6); EM(0xC7); EM(0x08);               /* TEST BH, 0x08 (Button B Dash) */
    int j_nod = p; EM(0x74); EM(0x00);          /* JZ no_dash */
    EM(0x05); EM16(2);                          /* ADD AX, 2 (total +4) */
    r[j_nod + 1] = (uint8_t)(p - (j_nod + 2));
    r[j_nor + 1] = (uint8_t)(p - (j_nor + 2));

    /* Check Left (X4 = bit 3 of BL): subtract 2 only if AX >= 4 (anti-underflow clamp!) */
    EM(0xF6); EM(0xC3); EM(0x08);               /* TEST BL, 0x08 */
    int j_nol = p; EM(0x74); EM(0x00);          /* JZ no_left */
    EM(0x3D); EM16(4);                          /* CMP AX, 4 */
    int j_cll = p; EM(0x72); EM(0x00);          /* JB clamp_left */
    EM(0x2D); EM16(2);                          /* SUB AX, 2 */
    r[j_cll + 1] = (uint8_t)(p - (j_cll + 2));
    r[j_nol + 1] = (uint8_t)(p - (j_nol + 2));

    /* Store updated player_x */
    EM(0xA3); EM16(0x0410);                     /* MOV [0410], AX */

    /* Jump physics (Button A = bit 2 of BH): if y == 120 -> vel_y = -8 */
    EM(0x8B); EM(0x16); EM16(0x0412);           /* MOV DX, [0412] (y) */
    EM(0x81); EM(0xFA); EM16(120);              /* CMP DX, 120 */
    int j_air = p; EM(0x75); EM(0x00);          /* JNE in_air */
    EM(0xF6); EM(0xC7); EM(0x04);               /* TEST BH, 0x04 (Button A) */
    int j_nj = p; EM(0x74); EM(0x00);           /* JZ no_jump */
    EM(0xC7); EM(0x06); EM16(0x0414); EM16(0xFFF8); /* vel_y = -8 */
    r[j_nj + 1] = (uint8_t)(p - (j_nj + 2));
    r[j_air + 1] = (uint8_t)(p - (j_air + 2));

    /* Apply vertical velocity + gravity (+1), clamp at ground y = 120 */
    EM(0x03); EM(0x16); EM16(0x0414);           /* ADD DX, [0414] */
    EM(0xFF); EM(0x06); EM16(0x0414);           /* INC WORD [0414] */
    EM(0x81); EM(0xFA); EM16(120);              /* CMP DX, 120 */
    int j_abv = p; EM(0x7C); EM(0x00);          /* JL above_ground */
    EM(0xBA); EM16(120);                        /* MOV DX, 120 */
    EM(0xC7); EM(0x06); EM16(0x0414); EM16(0);  /* vel_y = 0 */
    r[j_abv + 1] = (uint8_t)(p - (j_abv + 2));
    EM(0x89); EM(0x16); EM16(0x0412);           /* MOV [0412], DX */

    /* Coin collection: SI = (AX >> 5) & 15; if [0440 + SI] != 0 -> collect! */
    EM(0x89); EM(0xC6);                         /* MOV SI, AX */
    EM(0xC1); EM(0xEE); EM(5);                  /* SHR SI, 5 */
    EM(0x83); EM(0xE6); EM(0x0F);               /* AND SI, 15 */
    EM(0x80); EM(0xBC); EM16(0x0440); EM(0);    /* CMP BYTE [SI+0440], 0 */
    int j_nc = p; EM(0x74); EM(0x00);           /* JZ no_coin */
    EM(0xC6); EM(0x84); EM16(0x0440); EM(0);    /* MOV BYTE [SI+0440], 0 */
    EM(0xFF); EM(0x06); EM16(0x0416);           /* INC WORD [0416] (coins) */
    EM(0x81); EM(0x06); EM16(0x0418); EM16(100);/* ADD WORD [0418], 100 (score) */
    r[j_nc + 1] = (uint8_t)(p - (j_nc + 2));

    /* Goal check: if AX >= 384 -> [041A] = 1 */
    EM(0x3D); EM16(384);                        /* CMP AX, 384 */
    int j_ng = p; EM(0x72); EM(0x00);           /* JB no_goal */
    EM(0xC7); EM(0x06); EM16(0x041A); EM16(1);  /* MOV WORD [041A], 1 */
    r[j_ng + 1] = (uint8_t)(p - (j_ng + 2));

    /* Write live tile telemetry into WonderSwan VRAM ($2000) */
    EM(0xA3); EM16(0x2000);                     /* MOV [2000], AX */
    EM(0x89); EM(0x16); EM16(0x2002);           /* MOV [2002], DX */

    /* Jump back to main loop */
    int16_t back = (int16_t)(lbl_loop - (p + 3));
    EM(0xE9); EM16((uint16_t)back);             /* JMP rel16 lbl_loop */

    /* F000:0200 — VBlank Interrupt Service Routine (INT 0x0E) */
    p = 0x0200;
    EM(0x50);                                   /* PUSH AX */
    EM(0xFF); EM(0x06); EM16(0x0400);           /* INC WORD [0400] (vblank_cnt) */
    EM(0xB0); EM(0x40); EM(0xE6); EM(0xB6);     /* OUT 0xB6, 0x40 (Ack VBlank IRQ) */
    EM(0x58);                                   /* POP AX */
    EM(0xCF);                                   /* IRET */

    /* Reset Vector at FFFF:0000 (offset 0xFFF0 in 64 KB ROM): JMP FAR F000:0000 */
    p = 0xFFF0;
    EM(0xEA); EM16(0x0000); EM16(0xF000);
    #undef EM
    #undef EM16
}

static inline int cws_load_rom_file(CWsRom* rom, const char* path) {
    if (!path || !path[0]) { cws_build_builtin_rom(rom); return 0; }
    FILE* f = fopen(path, "rb");
    if (!f) { cws_build_builtin_rom(rom); return -1; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > CWS_MAX_ROM_BYTES) { fclose(f); cws_build_builtin_rom(rom); return -1; }
    memset(rom, 0, sizeof(CWsRom));
    size_t nr = fread(rom->data, 1, (size_t)sz, f);
    fclose(f);
    rom->rom_size = (uint32_t)nr;
    rom->num_banks = (uint8_t)((nr + 65535u) >> 16);
    if (rom->num_banks == 0) rom->num_banks = 1;
    rom->built_in = 0;
    return 0;
}

static CWS_HD inline uint16_t cws_action_to_buttons(int action) {
    switch (action) {
        case 1: return CWS_BTN_X4;
        case 2: return CWS_BTN_X2;
        case 3: return CWS_BTN_X1;
        case 4: return CWS_BTN_X3;
        case 5: return CWS_BTN_A;
        case 6: return CWS_BTN_B;
        case 7: return CWS_BTN_X2 | CWS_BTN_A;
        case 8: return CWS_BTN_X4 | CWS_BTN_A;
        case 9: return CWS_BTN_X2 | CWS_BTN_B;
        default: return 0u;
    }
}

static CWS_HD inline void cws_reset(CWsState* st, const CWsRom* rom, uint32_t seed, int profile) {
    memset(st, 0, sizeof(CWsState));
    st->rng_state = seed ? seed : 0x3086CAFEu;
    st->profile = (uint8_t)(profile & 3);
    st->max_steps = 256;

    /* Authentic NEC V30MZ / 80186 hardware reset: CS = FFFF, IP = 0000 */
    st->sregs[CWS_CS] = 0xFFFFu;
    st->IP = 0x0000u;
    st->io[0xC2] = 0xFFu;
    st->io[0xC3] = 0xFFu;

    /* Boot 4 frames so ROM finishes init + first VBlank */
    for (int f = 0; f < 4; f++) cws_step_frame(st, rom);

    if (rom->built_in) {
        uint16_t x0 = (uint16_t)(16u + (cws_rng_next(&st->rng_state) & 0x0Fu));
        st->ram[0x0410] = (uint8_t)(x0 & 0xFFu);
        st->ram[0x0411] = (uint8_t)(x0 >> 8);
    }
    st->prev_x = (int32_t)((uint16_t)st->ram[0x0410] | ((uint16_t)st->ram[0x0411] << 8));
    st->prev_coins = st->ram[0x0416];
    st->prev_score = (uint32_t)((uint16_t)st->ram[0x0418] | ((uint16_t)st->ram[0x0419] << 8));
}

static CWS_HD inline void cws_write_obs(const CWsState* st, float* obs) {
    for (int i = 0; i < CWS_OBS_SIZE; i++) obs[i] = 0.0f;
    /* 0..127: Direct Work RAM observation window ($0400..$047F) */
    for (int i = 0; i < 128; i++) obs[i] = (float)st->ram[0x0400 + i] * (1.0f / 255.0f);
    /* 128..159: First 32 bytes of Tile VRAM ($2000..$201F) */
    for (int i = 0; i < 32; i++) obs[128 + i] = (float)st->ram[0x2000 + i] * (1.0f / 255.0f);
    /* 160..191: V30MZ CPU + game telemetry */
    uint16_t px = (uint16_t)st->ram[0x0410] | ((uint16_t)st->ram[0x0411] << 8);
    uint16_t py = (uint16_t)st->ram[0x0412] | ((uint16_t)st->ram[0x0413] << 8);
    int16_t  vy = (int16_t)((uint16_t)st->ram[0x0414] | ((uint16_t)st->ram[0x0415] << 8));
    uint16_t sc = (uint16_t)st->ram[0x0418] | ((uint16_t)st->ram[0x0419] << 8);
    obs[160] = (float)px * (1.0f / 400.0f);
    obs[161] = (float)py * (1.0f / 128.0f);
    obs[162] = (float)vy * 0.1f;
    obs[163] = (float)st->ram[0x0416] * (1.0f / 16.0f);
    obs[164] = (float)sc * 0.0005f;
    obs[165] = (float)st->step_count / (float)(st->max_steps ? st->max_steps : 256);
    obs[166] = (float)st->io[0x10] * (1.0f / 255.0f);
    obs[167] = (float)st->io[0x11] * (1.0f / 255.0f);
    for (int r = 0; r < 4; r++) obs[168 + r] = (float)(st->regs[r] & 0xFFu) * (1.0f / 255.0f);
    obs[172 + (st->profile & 3)] = 1.0f;
}

static CWS_HD inline float cws_step(CWsState* st, const CWsRom* rom, int action) {
    if (st->done) return 0.0f;
    if (action < 0 || action >= CWS_NUM_ACTIONS) action = 0;

    st->buttons = cws_action_to_buttons(action);
    /* Frameskip = 4 authentic WonderSwan 75Hz frames per RL step */
    for (int f = 0; f < 4; f++) cws_step_frame(st, rom);
    st->step_count++;

    int32_t rew_m = -5;
    if (rom->built_in) {
        int32_t px = (int32_t)((uint16_t)st->ram[0x0410] | ((uint16_t)st->ram[0x0411] << 8));
        uint8_t coins = st->ram[0x0416];
        uint32_t sc = (uint32_t)((uint16_t)st->ram[0x0418] | ((uint16_t)st->ram[0x0419] << 8));
        int32_t dx = px - st->prev_x;
        if (dx > 0) rew_m += dx * 20;
        else if (dx < 0) rew_m += dx * 10;
        if (coins > st->prev_coins) rew_m += (int32_t)(coins - st->prev_coins) * 450;
        st->prev_x = px;
        st->prev_coins = coins;
        st->prev_score = sc;

        if (st->ram[0x041A] != 0) {
            st->done = 1;
            st->won = 1;
            rew_m += 4000;
        }
    } else {
        uint32_t h = 0;
        for (int i = 0; i < 64; i++) h += st->ram[0x0400 + i];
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

static CWS_HD inline float cws_score(const CWsState* st) {
    uint16_t px = (uint16_t)st->ram[0x0410] | ((uint16_t)st->ram[0x0411] << 8);
    uint16_t sc = (uint16_t)st->ram[0x0418] | ((uint16_t)st->ram[0x0419] << 8);
    return (float)sc + (float)px;
}
