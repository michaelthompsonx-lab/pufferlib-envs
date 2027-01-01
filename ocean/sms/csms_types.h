#pragma once
#include <stdint.h>

#ifndef CSMS_HD
#ifdef __CUDACC__
#define CSMS_HD __host__ __device__
#else
#define CSMS_HD
#endif
#endif

#define CSMS_MAX_ROM_SIZE    (1024 * 1024) /* 1 MB = 64 x 16KB Sega Mapper banks */
#define CSMS_RAM_SIZE        8192          /* 8 KB Main RAM ($C000-$DFFF) */
#define CSMS_VRAM_SIZE       16384         /* 16 KB VDP VRAM */
#define CSMS_NUM_ACTIONS     10
#define CSMS_OBS_SIZE        192
#define CSMS_FRAME_SKIP      4
#define CSMS_CYCLES_PER_LINE 228
#define CSMS_SCANLINES       262
#define CSMS_VBLANK_LINE     192

/* Active-high internal joypad bit positions */
#define CSMS_BTN_UP     (1u << 0)
#define CSMS_BTN_DOWN   (1u << 1)
#define CSMS_BTN_LEFT   (1u << 2)
#define CSMS_BTN_RIGHT  (1u << 3)
#define CSMS_BTN_1      (1u << 4)
#define CSMS_BTN_2      (1u << 5)
#define CSMS_BTN_START  (1u << 6)

/* Zilog Z80 Flag Bits */
#define Z80_F_C  0x01u
#define Z80_F_N  0x02u
#define Z80_F_PV 0x04u
#define Z80_F_H  0x10u
#define Z80_F_Z  0x40u
#define Z80_F_S  0x80u

enum CSmsProfile {
    CSMS_PROF_ALEX_KIDD     = 0,
    CSMS_PROF_SONIC_SMS     = 1,
    CSMS_PROF_PHANTASY_STAR = 2,
    CSMS_PROF_GENERIC       = 3,
    CSMS_NUM_PROFILES       = 4
};

/* Shared read-only cartridge ROM (uploaded once to GPU global memory) */
typedef struct CSmsRom {
    uint8_t  rom[CSMS_MAX_ROM_SIZE];
    uint32_t rom_size;
    uint8_t  num_banks;
    uint8_t  is_builtin;
    uint8_t  is_gg;
    uint8_t  pad[9];
} CSmsRom;

/* Per-console Hardware Sega Master System / Game Gear State (24,704 bytes, mod16 == 0) */
typedef struct CSmsState {
    uint8_t  a, f, b, c, d, e, h, l;
    uint8_t  a2, f2, b2, c2, d2, e2, h2, l2;
    uint16_t ix, iy, sp, pc;
    uint8_t  i_reg, r_reg, iff1, iff2, im, halted, irq_line, pad_cpu;

    uint32_t cycles;
    uint32_t frame_count;
    uint32_t rng_state;
    float    ep_return;

    uint32_t prev_score;
    uint16_t vdp_addr;
    uint16_t scanline;
    uint16_t steps;
    uint16_t max_steps;
    uint16_t best_x;
    uint16_t best_coins;

    uint8_t  vdp_reg[11];
    uint8_t  vdp_status;
    uint8_t  vdp_latch;
    uint8_t  vdp_latch_flag;
    uint8_t  vdp_code;
    uint8_t  vdp_read_buf;

    uint8_t  bank[4]; /* Sega Mapper $FFFC..$FFFF: ctrl, slot0, slot1, slot2 */
    uint8_t  joy_state;
    uint8_t  profile_id;
    uint8_t  done;
    uint8_t  won;

    uint8_t  cram[32];
    uint8_t  pad0[8];

    uint8_t  ram[CSMS_RAM_SIZE];
    uint8_t  vram[CSMS_VRAM_SIZE];
} CSmsState;
