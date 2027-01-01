#ifndef CALE_TYPES_H
#define CALE_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#if defined(__CUDACC__) && defined(CALE_GPU_BUILD)
#define CALE_HD __host__ __device__
#define CALE_NOINLINE __noinline__
#else
#define CALE_HD
#define CALE_NOINLINE
#endif

#define CALE_RAM_SIZE      128
#define CALE_MAX_ROM_SIZE  32768
#define CALE_CART_RAM_MAX  256
#define CALE_SCREEN_WIDTH  160
#define CALE_MAX_HEIGHT    300
#define CALE_NUM_ACTIONS   18

#define CALE_PADDLE_DELTA         23000
#define CALE_PADDLE_MIN           27450
#define CALE_PADDLE_MAX           790196
#define CALE_PADDLE_DEFAULT_VALUE (((CALE_PADDLE_MAX - CALE_PADDLE_MIN) / 2) + CALE_PADDLE_MIN)
#define CALE_RESISTANCE_MAX       0x7FFFFFFF
#define CALE_RESISTANCE_MIN       0

enum CAleAction {
    CALE_ACT_NOOP          = 0,
    CALE_ACT_FIRE          = 1,
    CALE_ACT_UP            = 2,
    CALE_ACT_RIGHT         = 3,
    CALE_ACT_LEFT          = 4,
    CALE_ACT_DOWN          = 5,
    CALE_ACT_UPRIGHT       = 6,
    CALE_ACT_UPLEFT        = 7,
    CALE_ACT_DOWNRIGHT     = 8,
    CALE_ACT_DOWNLEFT      = 9,
    CALE_ACT_UPFIRE        = 10,
    CALE_ACT_RIGHTFIRE     = 11,
    CALE_ACT_LEFTFIRE      = 12,
    CALE_ACT_DOWNFIRE      = 13,
    CALE_ACT_UPRIGHTFIRE   = 14,
    CALE_ACT_UPLEFTFIRE    = 15,
    CALE_ACT_DOWNRIGHTFIRE = 16,
    CALE_ACT_DOWNLEFTFIRE  = 17,
    CALE_ACT_B_NOOP        = 18,
    CALE_ACT_RESET         = 40
};

enum CAleCartType {
    CALE_CART_2K = 0,
    CALE_CART_4K,
    CALE_CART_F8,
    CALE_CART_F8_SWAP,
    CALE_CART_F8SC,
    CALE_CART_F6,
    CALE_CART_F6SC,
    CALE_CART_F4,
    CALE_CART_F4SC,
    CALE_CART_E0,
    CALE_CART_E7,
    CALE_CART_FE,
    CALE_CART_3F,
    CALE_CART_FASC,
    CALE_CART_DPC,
    CALE_CART_CV,
    CALE_CART_UA
};

enum CAleCtrlType {
    CALE_CTRL_JOYSTICK = 0,
    CALE_CTRL_PADDLES  = 1
};

enum CAleExecFlags {
    CALE_EXEC_IRQ   = 0x01,
    CALE_EXEC_NMI   = 0x02,
    CALE_EXEC_STOP  = 0x04,
    CALE_EXEC_FATAL = 0x08
};

enum CAleTiaBits {
    CALE_BIT_P0       = 0x01,
    CALE_BIT_M0       = 0x02,
    CALE_BIT_P1       = 0x04,
    CALE_BIT_M1       = 0x08,
    CALE_BIT_BL       = 0x10,
    CALE_BIT_PF       = 0x20,
    CALE_BIT_SCORE    = 0x40,
    CALE_BIT_PRIORITY = 0x80
};

/* Read-only ROM descriptor shared across all environment instances. */
typedef struct CAleRom {
    uint8_t  data[CALE_MAX_ROM_SIZE];
    uint32_t size;
    uint8_t  cart_type;
    uint8_t  left_ctrl;
    uint8_t  right_ctrl;
    uint8_t  swap_ports;
    uint8_t  swap_paddles;
    uint8_t  use_paddles;
    uint8_t  is_pal;
    uint8_t  allow_hmove_blanks;
    uint8_t  ystart;
    uint16_t height;
    uint8_t  init_switches;     /* Initial SWCHB bits (diff A/B, color/bw) */
    uint16_t game_id;           /* Index into CAleGameTable (0 = generic) */
    uint32_t minimal_act_mask;  /* Bitmask over actions 0..17 */
    uint8_t  minimal_acts[18];  /* Compact list of minimal action IDs */
    uint8_t  num_minimal_acts;
    uint8_t  num_start_acts;
    uint16_t start_noop_prefix;
    int32_t  default_paddle_max;
    uint8_t  start_acts[24];
    char     md5[33];
    char     name[64];
} CAleRom;

/* CPU 6507 (M6502Low) flat state */
typedef struct CAleCpu {
    uint8_t  A, X, Y, SP, IR;
    uint8_t  N, V, B, D, I, notZ, C;
    uint8_t  exec_status;
    uint8_t  last_access_was_read;
    uint16_t PC;
} CAleCpu;

/* M6532 PIA / RIOT flat state */
typedef struct CAlePia {
    uint8_t  ram[CALE_RAM_SIZE];
    uint32_t timer;
    uint32_t interval_shift;
    uint32_t cycles_when_timer_set;
    uint32_t cycles_when_irq_reset;
    uint8_t  timer_read_after_irq;
    uint8_t  ddra;
    uint8_t  ddrb;
} CAlePia;

/* TIA flat state (no raw pointers — 100% memcpy relocatable!) */
typedef struct CAleTia {
    int32_t  clock_when_frame_started;
    int32_t  clock_start_display;
    int32_t  clock_stop_display;
    int32_t  clock_at_last_update;
    int32_t  clocks_to_end_of_scanline;
    int32_t  scanline_count_last_frame;
    int32_t  current_scanline;
    int32_t  vsync_finish_clock;
    int32_t  last_hmove_clock;
    int32_t  dump_disabled_cycle;
    int32_t  start_display_offset;
    int32_t  stop_display_offset;
    int32_t  max_scanlines;
    int32_t  frame_counter;
    int32_t  frame_pixel_offset;

    uint16_t collision;
    uint32_t pf;                /* 20-bit playfield */
    uint8_t  color[4];          /* BK, PF, P0, P1 */

    int16_t  pos_p0, pos_p1, pos_m0, pos_m1, pos_bl;

    uint8_t  enabled_objects;
    uint8_t  vsync;
    uint8_t  vblank;
    uint8_t  nusiz0, nusiz1;
    uint8_t  ctrlpf;
    uint8_t  pf_prio_score;
    uint8_t  refp0, refp1;
    uint8_t  grp0, grp1, dgrp0, dgrp1;
    uint8_t  cur_grp0, cur_grp1;
    uint8_t  enam0, enam1, enabl, denabl;
    uint8_t  hmp0, hmp1, hmm0, hmm1, hmbl;
    uint8_t  vdelp0, vdelp1, vdelbl;
    uint8_t  resmp0, resmp1;

    /* Relocatable mask states instead of raw pointers */
    uint8_t  p0_skip_first;     /* 0 or 1 (enable dim of ourPlayerMaskTable) */
    uint8_t  p1_skip_first;
    uint8_t  pf_reflect_cur;    /* 0 or 1 (latched mid-line vs end-of-line) */
    uint8_t  m0_mode;           /* 0=normal, 1=cosmic_ark_stretch, 2=disabled */

    uint8_t  hmove_blank_enabled;
    uint8_t  m0_cosmic_ark_enabled;
    uint8_t  m0_cosmic_ark_counter;
    uint8_t  dump_enabled;
    uint8_t  allow_hmove_blanks;
    uint8_t  color_loss_enabled;
    uint8_t  partial_frame_flag;
} CAleTia;

/* DPC chip state (Pitfall II) */
typedef struct CAleDpc {
    uint8_t  tops[8];
    uint8_t  bottoms[8];
    uint16_t counters[8];
    uint8_t  flags[8];
    uint8_t  music_mode[3];
    uint8_t  rng;
    uint32_t sys_cycles;
    double   frac_clocks;
} CAleDpc;

/* Cartridge mutable state */
typedef struct CAleCart {
    uint8_t  current_bank;
    uint8_t  e0_slices[4];
    uint8_t  e7_ram_bank;
    uint8_t  ram[CALE_CART_RAM_MAX];
    CAleDpc  dpc;
} CAleCart;

/* Input / console switches state (flat replacement for Stella Event + Switches) */
typedef struct CAleInput {
    uint8_t  joy0_bits;   /* bit0=up, 1=down, 2=left, 3=right, 4=fire (1=pressed) */
    uint8_t  joy1_bits;
    uint8_t  pad_fire;    /* bit0=P0, 1=P1, 2=P2, 3=P3 (1=pressed) */
    uint8_t  switches;    /* latched SWCHB bits */
    uint8_t  console_reset;
    uint8_t  console_select;
    int32_t  paddle_res[4];
} CAleInput;

/* Per-game RomSettings mutable state (flat union-like block covering all Atari games) */
typedef struct CAleGameState {
    int32_t  reward;
    int32_t  score;
    int32_t  lives;
    int32_t  prev_lives;
    int32_t  aux[8];
    uint8_t  terminal;
    uint8_t  started;
    uint8_t  flags[6];
} CAleGameState;

/* Complete, flat, pointer-free ALE emulator state (~3 KB; memcpy = exact snapshot!) */
typedef struct CAleState {
    CAleCpu       cpu;
    CAlePia       pia;
    CAleTia       tia;
    CAleCart      cart;
    CAleInput     input;
    CAleGameState game;

    uint32_t sys_cycles;
    uint8_t  data_bus_state;
    uint8_t  player_a_action;
    uint8_t  player_b_action;
    uint8_t  _pad0;

    int32_t  left_paddle;
    int32_t  right_paddle;
    int32_t  paddle_min;
    int32_t  paddle_max;
    int32_t  frame_number;
    int32_t  episode_frame_number;
    int32_t  max_lives;
    int32_t  mode;
    int32_t  difficulty;

    /* Fast deterministic PRNG (xoshiro128++ / splitmix) */
    uint32_t rng[4];
} CAleState;

static inline CALE_HD uint32_t cale_rotl32(uint32_t x, int k) {
    return (x << k) | (x >> (32 - k));
}

static inline CALE_HD uint32_t cale_rng_next(CAleState *s) {
    uint32_t *st = s->rng;
    uint32_t res = cale_rotl32(st[0] + st[3], 7) + st[0];
    uint32_t t = st[1] << 9;
    st[2] ^= st[0];
    st[3] ^= st[1];
    st[1] ^= st[2];
    st[0] ^= st[3];
    st[2] ^= t;
    st[3] = cale_rotl32(st[3], 11);
    return res;
}

static inline CALE_HD double cale_rng_double(CAleState *s) {
    return (double)cale_rng_next(s) * (1.0 / 4294967296.0);
}

static inline CALE_HD void cale_rng_seed(CAleState *s, uint32_t seed) {
    uint64_t z = (uint64_t)seed + UINT64_C(0x9e3779b97f4a7c15);
    for (int i = 0; i < 4; i++) {
        z += UINT64_C(0x9e3779b97f4a7c15);
        uint64_t x = z;
        x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
        x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
        x = x ^ (x >> 31);
        s->rng[i] = (uint32_t)x;
    }
    if ((s->rng[0] | s->rng[1] | s->rng[2] | s->rng[3]) == 0) s->rng[0] = 1;
}

#endif /* CALE_TYPES_H */
