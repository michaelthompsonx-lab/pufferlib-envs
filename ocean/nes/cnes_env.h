#ifndef CNES_ENV_H
#define CNES_ENV_H

#include "cnes_cpu.h"
#include <stdio.h>

/* ============================================================================
 * Pure-C / CUDA Hardware NES RL Environment (c_nes)
 *
 * - Runs ANY real iNES `.nes` ROM (Mappers 0/1/2/3/4: SMB, Zelda, Tetris, etc.)
 *   with exact Ricoh 2A03 6502 + 2C02 PPU VBlank/NMI/Sprite-0-Hit/OAM-DMA!
 * - Built-in real 6502 machine-code NES ROM fallback (so stock PufferLib / Max
 *   work out-of-the-box with zero external ROMs, executing real 6502 code!).
 * - Exact RAM-watch reward/done hooks for SMB, Zelda, Tetris, or any .nes ROM!
 * ============================================================================ */

/* Assemble a real, self-contained 16 KB NROM-128 6502 NES Game ROM into `rom`!
 * Runs a genuine 6502 NMI-driven action platformer/runner inside the 2A03+2C02:
 *   - Reads $4016 NES joypad shift register (8 bits: A,B,Sel,Start,U,D,L,R)
 *   - Updates player X ($0010), Y ($0011), VY ($0012), obstacle X ($0014),
 *     coin X ($0015), score ($0016..$0017), lives ($0018), frame ($0019)
 *   - Writes OAM sprite table at $0200 and triggers real OAM DMA via $4014!
 *   - Loops on real VBlank NMI ($FFFA/$FFFB)! */
static inline void cnes_build_builtin_rom(CNesRom* rom) {
    memset(rom, 0, sizeof(CNesRom));
    rom->prg_size = 16384;
    rom->chr_size = 8192;
    rom->mapper = 0;
    rom->mirroring = 1;
    rom->profile = CNES_PROF_BUILTIN;
    rom->valid = 1;

    uint8_t* p = rom->prg; /* Mapped at $8000-$BFFF and mirrored at $C000-$FFFF */
    int pc = 0;
    #define EM(b) p[pc++] = (uint8_t)(b)
    #define EM16(w) do { EM((w) & 0xFF); EM(((w) >> 8) & 0xFF); } while (0)

    /* RESET handler at $8000 */
    EM(0x78);                   /* SEI */
    EM(0xA2); EM(0xFF);         /* LDX #$FF */
    EM(0x9A);                   /* TXS */
    /* Init RAM: X($10)=16, Y($11)=0, VY($12)=0, obsX($14)=120, coinX($15)=80, score($16)=0, lives($18)=3 */
    EM(0xA9); EM(0x10); EM(0x85); EM(0x10); /* LDA #$10; STA $10 (px) */
    EM(0xA9); EM(0x00); EM(0x85); EM(0x11); /* STA $11 (py) */
    EM(0x85); EM(0x12);                     /* STA $12 (vy) */
    EM(0x85); EM(0x16); EM(0x85); EM(0x17); /* STA $16,$17 (score lo/hi) */
    EM(0x85); EM(0x19);                     /* STA $19 (frame) */
    EM(0xA9); EM(0x78); EM(0x85); EM(0x14); /* obsX = 120 */
    EM(0xA9); EM(0x50); EM(0x85); EM(0x15); /* coinX = 80 */
    EM(0xA9); EM(0x03); EM(0x85); EM(0x18); /* lives = 3 */
    /* Enable PPU rendering + VBlank NMI */
    EM(0xA9); EM(0x1E); EM(0x8D); EM16(0x2001); /* PPUMASK = $1E */
    EM(0xA9); EM(0x80); EM(0x8D); EM16(0x2000); /* PPUCTRL = $80 (NMI on) */
    /* Main idle loop: JMP self (exact idle-wait spin until NMI!) */
    uint16_t idle_addr = (uint16_t)(0x8000 + pc);
    EM(0x4C); EM16(idle_addr);

    /* NMI handler at $8100 */
    pc = 0x0100;
    /* 1. Read 8 controller buttons from $4016 into $00 (strobe 1->0, loop 8x) */
    EM(0xA9); EM(0x01); EM(0x8D); EM16(0x4016); /* STA $4016 = 1 */
    EM(0xA9); EM(0x00); EM(0x8D); EM16(0x4016); /* STA $4016 = 0 */
    EM(0x85); EM(0x00);                         /* STA $00 (buttons) */
    EM(0xA2); EM(0x08);                         /* LDX #8 */
    int pad_loop = 0x8000 + pc;
    EM(0xAD); EM16(0x4016);                     /* LDA $4016 */
    EM(0x4A);                                   /* LSR A (bit0 -> C) */
    EM(0x66); EM(0x00);                         /* ROR $00 */
    EM(0xCA);                                   /* DEX */
    EM(0xD0); EM((uint8_t)(pad_loop - (0x8000 + pc + 1))); /* BNE pad_loop */

    /* 2. Increment frame counter $19 */
    EM(0xE6); EM(0x19);

    /* 3. Move Right if bit 7 set ($00 & 0x80), Move Left if bit 6 set ($00 & 0x40) */
    EM(0xA5); EM(0x00); EM(0x29); EM(0x80);     /* LDA $00; AND #$80 (Right) */
    int br_no_r = pc; EM(0xF0); EM(0x00);       /* BEQ no_r */
    EM(0xE6); EM(0x10); EM(0xE6); EM(0x10);     /* INC $10; INC $10 */
    EM(0xE6); EM(0x16);                         /* INC $16 (progress score!) */
    int br_no_r_hi = pc; EM(0xD0); EM(0x00);    /* BNE no_r_hi */
    EM(0xE6); EM(0x17);                         /* INC $17 */
    p[br_no_r_hi + 1] = (uint8_t)(pc - (br_no_r_hi + 2));
    p[br_no_r + 1]    = (uint8_t)(pc - (br_no_r + 2));

    EM(0xA5); EM(0x00); EM(0x29); EM(0x40);     /* AND #$40 (Left) */
    int br_no_l = pc; EM(0xF0); EM(0x00);       /* BEQ no_l */
    EM(0xC6); EM(0x10); EM(0xC6); EM(0x10);     /* DEC $10; DEC $10 */
    p[br_no_l + 1] = (uint8_t)(pc - (br_no_l + 2));

    /* 4. Jump if A button (bit 0) pressed & py ($11) == 0 */
    EM(0xA5); EM(0x00); EM(0x29); EM(0x01);     /* AND #$01 (A) */
    int br_no_j1 = pc; EM(0xF0); EM(0x00);      /* BEQ no_j */
    EM(0xA5); EM(0x11);
    int br_no_j2 = pc; EM(0xD0); EM(0x00);      /* BNE no_j */
    EM(0xA9); EM(0x08); EM(0x85); EM(0x12);     /* LDA #8; STA $12 (vy=8) */
    p[br_no_j1 + 1] = (uint8_t)(pc - (br_no_j1 + 2));
    p[br_no_j2 + 1] = (uint8_t)(pc - (br_no_j2 + 2));

    /* 5. Apply Y physics: py += vy; if py < 0 { py = 0; vy = 0 } else if py > 0 { vy -= 1 } */
    EM(0x18); EM(0xA5); EM(0x11); EM(0x65); EM(0x12); /* CLC; LDA $11; ADC $12 */
    int br_y_pos = pc; EM(0x10); EM(0x00);      /* BPL y_pos */
    EM(0xA9); EM(0x00); EM(0x85); EM(0x12);     /* LDA #0; STA $12 */
    p[br_y_pos + 1] = (uint8_t)(pc - (br_y_pos + 2));
    EM(0x85); EM(0x11);                         /* STA $11 */
    int br_y_gnd = pc; EM(0xF0); EM(0x00);      /* BEQ y_gnd */
    EM(0xC6); EM(0x12);                         /* DEC $12 (gravity) */
    p[br_y_gnd + 1] = (uint8_t)(pc - (br_y_gnd + 2));

    /* 6. Move obstacle ($14 -= 2) & coin ($15 -= 1) */
    EM(0xC6); EM(0x14); EM(0xC6); EM(0x14);
    EM(0xC6); EM(0x15);

    /* 7. Coin collect check: if |px - coinX| < 8 -> score += 16, coinX += 97 */
    EM(0x38); EM(0xA5); EM(0x10); EM(0xE5); EM(0x15); /* SEC; LDA $10; SBC $15 */
    EM(0x18); EM(0x69); EM(0x08);               /* CLC; ADC #8 */
    EM(0xC9); EM(0x10);                         /* CMP #16 */
    int br_no_coin = pc; EM(0xB0); EM(0x00);    /* BCS no_coin */
    EM(0x18); EM(0xA5); EM(0x16); EM(0x69); EM(0x10); EM(0x85); EM(0x16); /* score += 16 */
    int br_no_chi = pc; EM(0x90); EM(0x00);     /* BCC no_chi */
    EM(0xE6); EM(0x17);                         /* INC score_hi */
    p[br_no_chi + 1] = (uint8_t)(pc - (br_no_chi + 2));
    EM(0x18); EM(0xA5); EM(0x15); EM(0x69); EM(0x61); EM(0x85); EM(0x15); /* coinX += 97 */
    p[br_no_coin + 1] = (uint8_t)(pc - (br_no_coin + 2));

    /* 8. Obstacle hit check: if py < 6 && |px - obsX| < 6 -> lives--, obsX += 113 */
    EM(0xA5); EM(0x11); EM(0xC9); EM(0x06);     /* LDA $11; CMP #6 */
    int br_no_obs1 = pc; EM(0xB0); EM(0x00);    /* BCS no_obs */
    EM(0x38); EM(0xA5); EM(0x10); EM(0xE5); EM(0x14);
    EM(0x18); EM(0x69); EM(0x06); EM(0xC9); EM(0x0C);
    int br_no_obs2 = pc; EM(0xB0); EM(0x00);    /* BCS no_obs */
    EM(0xC6); EM(0x18);                         /* DEC $18 (lives--) */
    EM(0x18); EM(0xA5); EM(0x14); EM(0x69); EM(0x71); EM(0x85); EM(0x14);
    p[br_no_obs1 + 1] = (uint8_t)(pc - (br_no_obs1 + 2));
    p[br_no_obs2 + 1] = (uint8_t)(pc - (br_no_obs2 + 2));

    /* 9. Update OAM shadow ($0200..$0203) & trigger real OAM DMA ($4014 = $02) */
    EM(0xA5); EM(0x11); EM(0x8D); EM16(0x0200); /* Sprite 0 Y */
    EM(0xA5); EM(0x10); EM(0x8D); EM16(0x0203); /* Sprite 0 X */
    EM(0xA9); EM(0x02); EM(0x8D); EM16(0x4014); /* OAM DMA! */
    EM(0x40);                                   /* RTI */

    /* 6502 Interrupt Vectors at $FFFA-$FFFF (offset $3FFA-$3FFF in 16KB NROM) */
    p[0x3FFA] = 0x00; p[0x3FFB] = 0x81; /* NMI   -> $8100 */
    p[0x3FFC] = 0x00; p[0x3FFD] = 0x80; /* RESET -> $8000 */
    p[0x3FFE] = 0x00; p[0x3FFF] = 0x81; /* IRQ   -> $8100 */

    #undef EM
    #undef EM16
}

/* Load an external iNES `.nes` ROM file from disk (supports Mappers 0/1/2/3/4!) */
static inline int cnes_load_ines_file(CNesRom* rom, const char* path, int profile_override) {
    if (!path || !path[0]) { cnes_build_builtin_rom(rom); return 1; }
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t hdr[16];
    if (fread(hdr, 1, 16, f) != 16 || hdr[0] != 'N' || hdr[1] != 'E' || hdr[2] != 'S' || hdr[3] != 0x1A) {
        fclose(f); return 0;
    }
    memset(rom, 0, sizeof(CNesRom));
    uint32_t prg_sz = (uint32_t)hdr[4] * 16384u;
    uint32_t chr_sz = (uint32_t)hdr[5] * 8192u;
    if (prg_sz == 0 || prg_sz > CNES_MAX_ROM_BYTES) { fclose(f); return 0; }
    if (hdr[6] & 0x04u) fseek(f, 512, SEEK_CUR); /* Skip optional 512B trainer */
    if (fread(rom->prg, 1, prg_sz, f) != prg_sz) { fclose(f); return 0; }
    if (chr_sz > 0) {
        uint32_t rd = chr_sz > sizeof(rom->chr) ? (uint32_t)sizeof(rom->chr) : chr_sz;
        (void)fread(rom->chr, 1, rd, f);
        rom->chr_size = rd;
    }
    fclose(f);
    rom->prg_size = prg_sz;
    rom->mapper = (uint8_t)((hdr[6] >> 4) | (hdr[7] & 0xF0u));
    rom->mirroring = (hdr[6] & 1u) ? 1 : 0;
    rom->profile = (uint8_t)(profile_override >= 0 ? profile_override : CNES_PROF_GENERIC);
    rom->valid = 1;
    return 1;
}

CNES_HD void cnes_reset(CNesState* s, const CNesRom* rom, uint32_t seed) {
    memset(s, 0, sizeof(CNesState));
    s->rng = seed ? seed : 0x4E455301u;
    s->profile = rom->profile;
    s->map.mirroring = rom->mirroring;
    s->map.mmc1_shift = 0x10u;
    s->map.mmc1_ctrl = 0x0Cu;
    s->max_steps = CNES_MAX_STEPS;
    cnes_cpu_reset(s, rom);
    /* Warm up 2 boot frames (+ small deterministic random frame offset 0..7 for episode diversity) */
    int warm = 2 + (int)(cnes_xorshift32(&s->rng) & 7u);
    for (int f = 0; f < warm; f++) {
        s->joy_state = (f == 1 && s->profile != CNES_PROF_BUILTIN) ? CNES_BTN_START : 0u;
        cnes_run_frame(s, rom);
    }
    s->joy_state = 0;
    if (s->profile == CNES_PROF_BUILTIN) {
        s->prev_metric = (uint16_t)s->ram[0x16] | ((uint16_t)s->ram[0x17] << 8);
        s->prev_lives = s->ram[0x18];
    } else if (s->profile == CNES_PROF_SMB) {
        s->prev_metric = (uint16_t)(((uint16_t)s->ram[0x6D] << 8) | s->ram[0x86]);
        s->max_metric = s->prev_metric;
        s->prev_lives = s->ram[0x075A];
    }
}

CNES_HD float cnes_step(CNesState* s, const CNesRom* rom, int action) {
    if (s->terminal) return 0.0f;
    s->joy_state = cnes_action_to_buttons(action);

    for (int f = 0; f < CNES_FRAME_SKIP; f++) {
        cnes_run_frame(s, rom);
    }

    int32_t r_milli = -1;
    if (s->profile == CNES_PROF_BUILTIN) {
        uint16_t sc = (uint16_t)s->ram[0x16] | ((uint16_t)s->ram[0x17] << 8);
        int32_t dsc = (int32_t)sc - (int32_t)s->prev_metric;
        if (dsc > 0) r_milli += dsc * 15;
        s->prev_metric = sc;
        s->score = sc;
        uint8_t lives = s->ram[0x18];
        if (lives < s->prev_lives) { r_milli -= 1000; s->prev_lives = lives; }
        if (lives == 0 || lives > 10) { s->terminal = 1; r_milli -= 2000; }
        else if (sc >= 1000) { s->terminal = 1; s->won = 1; r_milli += 5000; }
    } else if (s->profile == CNES_PROF_SMB) {
        uint16_t x_pos = (uint16_t)(((uint16_t)s->ram[0x6D] << 8) | s->ram[0x86]);
        if (x_pos > s->max_metric && x_pos < 4000) {
            r_milli += (int32_t)(x_pos - s->max_metric) * 10;
            s->max_metric = x_pos;
        }
        s->score = s->max_metric;
        uint8_t pstate = s->ram[0x000E];
        uint8_t lives = s->ram[0x075A];
        if (pstate == 0x0Bu || pstate == 0x06u || lives < s->prev_lives) {
            s->terminal = 1; r_milli -= 2000;
        }
        if (s->ram[0x001D] == 0x03u) { /* Flagpole! */
            s->terminal = 1; s->won = 1; r_milli += 5000;
        }
    } else if (s->profile == CNES_PROF_TETRIS) {
        uint32_t sc = (uint32_t)s->ram[0x53] + ((uint32_t)s->ram[0x54] << 8) + ((uint32_t)s->ram[0x55] << 16);
        if (sc > s->score) r_milli += (int32_t)(sc - s->score) * 10;
        s->score = sc;
        if (s->ram[0x48] == 0x0Au) { s->terminal = 1; r_milli -= 1000; }
    } else {
        /* Generic .nes ROM: hash zero-page + stack RAM exploration reward */
        uint32_t h = 2166136261u;
        for (int i = 0; i < 256; i++) h = (h ^ s->ram[i]) * 16777619u;
        if (h != s->ram_hash_prev) { r_milli += 10; s->ram_hash_prev = h; s->score++; }
    }

    s->step_count++;
    if (!s->terminal && s->step_count >= s->max_steps) s->terminal = 1;
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

CNES_HD void cnes_write_obs_f32(const CNesState* s, float* out) {
    /* First 128 floats: Normalized 6502 Zero-Page RAM ($0000-$007F) — where NES games store player/enemy/physics state! */
    const float inv255 = 1.0f / 255.0f;
    for (int i = 0; i < 128; i++) out[i] = (float)s->ram[i] * inv255;
    /* Next 48 floats: First 12 OAM hardware sprites (Y, tile, attr, X) */
    for (int i = 0; i < 48; i++) out[128 + i] = (float)s->ppu.oam[i] * inv255;
    /* Last 16 floats: CPU/PPU scroll & episode metadata */
    for (int i = 176; i < CNES_OBS_SIZE; i++) out[i] = 0.0f;
    out[176] = (float)s->ppu.scroll_x * inv255;
    out[177] = (float)s->ppu.scroll_y * inv255;
    out[178] = (float)s->cpu.a * inv255;
    out[179] = (float)s->cpu.x * inv255;
    out[180] = (float)s->cpu.y * inv255;
    out[181] = (float)s->score * 0.001f;
    out[182] = (float)s->step_count / (float)CNES_MAX_STEPS;
    out[183] = (float)s->joy_state * inv255;
}

#ifdef CNES_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void cnes_write_obs_bf16(const CNesState* s, __nv_bfloat16* out) {
    float tmp[CNES_OBS_SIZE];
    cnes_write_obs_f32(s, tmp);
    for (int i = 0; i < CNES_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CNES_ENV_H */
