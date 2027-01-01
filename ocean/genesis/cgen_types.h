#pragma once
#include <stdint.h>

#ifndef CGEN_HD
#ifdef __CUDACC__
#define CGEN_HD __host__ __device__
#else
#define CGEN_HD
#endif
#endif

#define CGEN_MAX_ROM_SIZE   (4 * 1024 * 1024)
#define CGEN_WRAM_SIZE      65536
#define CGEN_VRAM_SIZE      65536
#define CGEN_SRAM_SIZE      4096
#define CGEN_NUM_ACTIONS    12
#define CGEN_OBS_SIZE       192
#define CGEN_FRAME_SKIP     4
#define CGEN_CYCLES_PER_LINE 488
#define CGEN_SCANLINES      262
#define CGEN_VBLANK_LINE    224

/* Active-high internal joypad bit positions */
#define CGEN_BTN_UP     (1u << 0)
#define CGEN_BTN_DOWN   (1u << 1)
#define CGEN_BTN_LEFT   (1u << 2)
#define CGEN_BTN_RIGHT  (1u << 3)
#define CGEN_BTN_B      (1u << 4)
#define CGEN_BTN_C      (1u << 5)
#define CGEN_BTN_A      (1u << 6)
#define CGEN_BTN_START  (1u << 7)

/* MC68000 Status Register (SR) flag bits */
#define M68K_SR_C  0x0001u
#define M68K_SR_V  0x0002u
#define M68K_SR_Z  0x0004u
#define M68K_SR_N  0x0008u
#define M68K_SR_X  0x0010u
#define M68K_SR_S  0x2000u

enum CGenProfile {
    CGEN_PROF_SONIC1   = 0,
    CGEN_PROF_SONIC2   = 1,
    CGEN_PROF_SOR      = 2,
    CGEN_PROF_GENERIC  = 3,
    CGEN_NUM_PROFILES  = 4
};

/* Shared read-only cartridge ROM (uploaded once to GPU global memory) */
typedef struct CGenRom {
    uint8_t  rom[CGEN_MAX_ROM_SIZE];
    uint32_t rom_size;
    uint8_t  is_builtin;
    uint8_t  pad[11];
} CGenRom;

/* Per-console hardware Sega Genesis / Mega Drive state (135,552 bytes, mod16 == 0) */
typedef struct CGenState {
    uint32_t d[8];
    uint32_t a[8];
    uint32_t usp;
    uint32_t ssp;
    uint32_t pc;
    uint32_t cycles;
    uint32_t frame_count;
    uint32_t rng_state;
    float    ep_return;
    uint32_t prev_score;
    uint32_t prev_x;
    uint32_t vdp_cmd_hi;
    uint32_t vdp_addr;
    uint32_t dma_len;

    uint16_t sr;
    uint16_t vdp_status;
    uint16_t scanline;
    uint16_t steps;
    uint16_t max_steps;
    uint16_t joy_state;
    uint16_t best_x;
    uint16_t best_rings;

    uint8_t  vdp_reg[24];
    uint8_t  vdp_code;
    uint8_t  vdp_pending;
    uint8_t  joy_ctrl;
    uint8_t  joy_th;
    uint8_t  z80_busreq;
    uint8_t  z80_reset;
    uint8_t  stopped;
    uint8_t  profile_id;
    uint8_t  done;
    uint8_t  won;
    uint8_t  irq_pending;
    uint8_t  pad0[13];

    uint16_t cram[64];
    uint16_t vsram[40];
    uint8_t  sram[CGEN_SRAM_SIZE];
    uint8_t  wram[CGEN_WRAM_SIZE];
    uint8_t  vram[CGEN_VRAM_SIZE];
} CGenState;
