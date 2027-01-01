#ifndef CNES_TYPES_H
#define CNES_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CNES_HD __host__ __device__ static inline
#define CNES_HD_NOINLINE __host__ __device__ __noinline__ static
#define CNES_NOINLINE __noinline__
#else
#define CNES_HD static inline
#define CNES_HD_NOINLINE static inline
#define CNES_NOINLINE
#endif

#define CNES_OBS_SIZE       192   /* Compact structured RAM + PPU + game-profile obs */
#define CNES_NUM_ACTIONS    12    /* 0=NOOP,1=R,2=L,3=U,4=D,5=A,6=B,7=R+A,8=R+B,9=R+A+B,10=L+A,11=START */
#define CNES_MAX_ROM_BYTES  (512 * 1024) /* Up to 512 KB iNES ROM (covers SMB, Zelda, Metroid, Contra, SMB3!) */
#define CNES_FRAME_SKIP     4
#define CNES_MAX_STEPS      1500

/* NES Controller Bitmask (standard $4016 serial read order: bit 0=A .. bit 7=Right) */
#define CNES_BTN_A      0x01u
#define CNES_BTN_B      0x02u
#define CNES_BTN_SELECT 0x04u
#define CNES_BTN_START  0x08u
#define CNES_BTN_UP     0x10u
#define CNES_BTN_DOWN   0x20u
#define CNES_BTN_LEFT   0x40u
#define CNES_BTN_RIGHT  0x80u

enum CNesProfile {
    CNES_PROF_BUILTIN = 0, /* Built-in real 6502 machine-code NES game ROM (zero external ROM needed!) */
    CNES_PROF_SMB     = 1, /* Super Mario Bros. (Mapper 0 NROM) exact RAM reward/done hooks */
    CNES_PROF_ZELDA   = 2, /* The Legend of Zelda (Mapper 1 MMC1) exact RAM hooks */
    CNES_PROF_TETRIS  = 3, /* NES Tetris (Mapper 1 MMC1) exact RAM hooks */
    CNES_PROF_GENERIC = 4  /* Any external .nes ROM (Mappers 0/1/2/3/4) with RAM exploration reward */
};

/* Shared read-only iNES Cartridge ROM (lives once in GPU global memory, shared across all N envs!) */
typedef struct {
    uint8_t  prg[CNES_MAX_ROM_BYTES];
    uint32_t prg_size;      /* Bytes (multiple of 16384) */
    uint32_t chr_size;      /* Bytes (multiple of 8192; 0 => CHR-RAM) */
    uint8_t  chr[128 * 1024]; /* Up to 128 KB CHR ROM */
    uint8_t  mapper;        /* 0=NROM, 1=MMC1, 2=UxROM, 3=CNROM, 4=MMC3 */
    uint8_t  mirroring;     /* 0=Horizontal, 1=Vertical */
    uint8_t  profile;       /* CNesProfile */
    uint8_t  valid;
} CNesRom;

/* Ricoh 2A03 CPU State (16 bytes) */
typedef struct {
    uint16_t pc;
    uint8_t  a, x, y, sp, p;
    uint8_t  nmi_pending;
    uint8_t  irq_pending;
    uint8_t  pad[3];
    uint32_t cycles;
} CNesCpu;

/* 2C02 PPU State (timing + registers + VRAM/OAM/Pal) */
typedef struct {
    uint8_t  ctrl;        /* $2000 */
    uint8_t  mask;        /* $2001 */
    uint8_t  status;      /* $2002 (bit7=VBlank, bit6=Sprite0Hit) */
    uint8_t  oam_addr;    /* $2003 */
    uint8_t  scroll_x;
    uint8_t  scroll_y;
    uint8_t  addr_latch;  /* Write toggle w */
    uint8_t  read_buf;    /* $2007 delayed read buffer */
    uint16_t vram_addr;   /* Current v */
    uint16_t scanline;    /* 0..261 */
    uint8_t  oam[256];
    uint8_t  pal[32];
    uint8_t  vram[2048];  /* 2 KB Nametable VRAM */
} CNesPpu;

/* Mapper Register State (24 bytes, supports NROM / MMC1 / UxROM / CNROM / MMC3) */
typedef struct {
    uint8_t  prg_bank0;
    uint8_t  prg_bank1;
    uint8_t  chr_bank0;
    uint8_t  chr_bank1;
    uint8_t  mmc1_shift;
    uint8_t  mmc1_ctrl;
    uint8_t  mmc3_cmd;
    uint8_t  mmc3_irq_latch;
    uint8_t  mmc3_irq_cnt;
    uint8_t  mmc3_irq_en;
    uint8_t  mmc3_regs[8];
    uint8_t  mirroring;
    uint8_t  pad[5];
} CNesMapper;

/* Full Per-Env Hardware NES Console POD State (6,656 bytes = 6.5 KB, 16-byte aligned!) */
typedef struct {
    uint8_t    ram[2048];     /* 2 KB CPU Internal RAM ($0000-$07FF) */
    uint8_t    sram[2048];    /* 2 KB Cartridge PRG-RAM window ($6000-$7FFF) */
    CNesPpu    ppu;           /* 2,348 B */
    CNesCpu    cpu;           /* 16 B */
    CNesMapper map;           /* 24 B */
    uint8_t    joy_state;     /* Current 8-bit controller buttons */
    uint8_t    joy_shift;     /* Shift register for $4016 reads */
    uint8_t    joy_strobe;
    uint8_t    profile;
    uint8_t    terminal;
    uint8_t    won;
    uint16_t   step_count;
    uint16_t   max_steps;
    uint16_t   prev_metric;   /* Previous X-pos / score / metric for reward delta */
    uint16_t   max_metric;    /* High-water mark (e.g. SMB furthest X) */
    uint16_t   prev_lives;
    uint32_t   score;
    uint32_t   ram_hash_prev;
    uint32_t   rng;
    int32_t    ep_return_milli;
    uint8_t    pad[188];      /* Exact 6,704 bytes (419 * 16, 16-byte aligned!) */
} CNesState;

CNES_HD uint32_t cnes_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CNES_HD uint8_t cnes_action_to_buttons(int act) {
    const uint8_t tbl[CNES_NUM_ACTIONS] = {
        0x00u,                                     /* 0: NOOP */
        CNES_BTN_RIGHT,                            /* 1: RIGHT */
        CNES_BTN_LEFT,                             /* 2: LEFT */
        CNES_BTN_UP,                               /* 3: UP */
        CNES_BTN_DOWN,                             /* 4: DOWN */
        CNES_BTN_A,                                /* 5: A (Jump) */
        CNES_BTN_B,                                /* 6: B (Run/Fire) */
        CNES_BTN_RIGHT | CNES_BTN_A,               /* 7: RIGHT+A */
        CNES_BTN_RIGHT | CNES_BTN_B,               /* 8: RIGHT+B */
        CNES_BTN_RIGHT | CNES_BTN_A | CNES_BTN_B,  /* 9: RIGHT+A+B */
        CNES_BTN_LEFT  | CNES_BTN_A,               /* 10: LEFT+A */
        CNES_BTN_START                             /* 11: START */
    };
    return tbl[(act >= 0 && act < CNES_NUM_ACTIONS) ? act : 0];
}

#endif /* CNES_TYPES_H */
