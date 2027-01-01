#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CPCE_HD __host__ __device__
#else
#define CPCE_HD
#endif

#define CPCE_MAX_ROM_BYTES  (1024 * 1024)  /* 1 MB HuCard (128 x 8KB banks) */
#define CPCE_WRAM_BYTES     8192           /* 8 KB Main Work RAM (MPR $F8) */
#define CPCE_VRAM_WORDS     32768          /* 64 KB HuC6270 VDC VRAM */
#define CPCE_SATB_WORDS     256            /* 512 B Sprite Attribute Table */
#define CPCE_CRAM_WORDS     512            /* 1 KB HuC6260 VCE Color Palette */

#define CPCE_OBS_SIZE       192
#define CPCE_NUM_ACTIONS    10  /* 0:NOOP, 1:L, 2:R, 3:U, 4:D, 5:I(Jump), 6:II(Dash), 7:R+I, 8:L+I, 9:R+II */

/* Joypad bits (internal active-high before active-low $1000 mux) */
#define CPCE_BTN_UP     0x01u
#define CPCE_BTN_RIGHT  0x02u
#define CPCE_BTN_DOWN   0x04u
#define CPCE_BTN_LEFT   0x08u
#define CPCE_BTN_I      0x10u
#define CPCE_BTN_II     0x20u
#define CPCE_BTN_SELECT 0x40u
#define CPCE_BTN_RUN    0x80u

/* HuC6280 P flags: N V T B D I Z C */
#define CPCE_F_C 0x01u
#define CPCE_F_Z 0x02u
#define CPCE_F_I 0x04u
#define CPCE_F_D 0x08u
#define CPCE_F_B 0x10u
#define CPCE_F_T 0x20u
#define CPCE_F_V 0x40u
#define CPCE_F_N 0x80u

#define CPCE_PROF_BONK      0
#define CPCE_PROF_RYGAR     1
#define CPCE_PROF_BOMBERMAN 2
#define CPCE_PROF_GENERIC   3

typedef struct {
    uint8_t  data[CPCE_MAX_ROM_BYTES];
    uint32_t rom_size;
    uint8_t  num_banks;  /* 8 KB banks (1..128) */
    uint8_t  built_in;
    uint8_t  _pad[2];
} CPceRom;

typedef struct __attribute__((aligned(16))) {
    /* HuC6280 CPU registers */
    uint16_t PC;
    uint8_t  A, X, Y, S, P;
    uint8_t  cpu_speed;     /* 0 = 1.79MHz, 1 = 7.16MHz */
    uint8_t  mpr[8];        /* 8-slot 8KB MMU page registers */

    /* Hardware Timer & IRQ Controller ($0C00, $1402-$1403) */
    uint16_t timer_prescale;
    uint8_t  timer_reload;
    uint8_t  timer_counter;
    uint8_t  timer_enabled;
    uint8_t  irq_disable;   /* bit0=IRQ2, bit1=IRQ1(VDC), bit2=TIQ */
    uint8_t  irq_status;    /* bit0=IRQ2, bit1=IRQ1(VDC), bit2=TIQ */
    uint8_t  joy_port;      /* Last written $1000 control bits (SEL=bit0, CLR=bit1) */

    uint8_t  joy_buttons;   /* Active-high pressed buttons */
    uint8_t  vdc_reg;       /* Selected HuC6270 register (0..19) */
    uint8_t  vdc_status;    /* bit2=RCR, bit3=DS, bit5=VBlank */
    uint8_t  vdc_latch;     /* Low byte latch for 16-bit VDC writes */
    uint16_t vdc_read_buf;
    uint16_t vce_addr;
    uint16_t vdc_regs[20];  /* 40 B */

    /* Timing & RL state */
    uint32_t frame_count;
    uint32_t step_count;
    uint32_t max_steps;
    uint32_t rng_state;
    uint16_t scanline;
    uint8_t  profile;
    uint8_t  done;
    uint8_t  won;
    uint8_t  prev_coins;
    uint8_t  prev_lives;
    uint8_t  waiting_irq;
    uint32_t prev_score;
    int32_t  prev_x;
    float    ep_return;
    uint32_t _pad1[2];

    /* Console RAMs */
    uint8_t  wram[CPCE_WRAM_BYTES];      /* 8 KB Main WRAM */
    uint16_t satb[CPCE_SATB_WORDS];      /* 512 B Sprite Attribute Table */
    uint16_t cram[CPCE_CRAM_WORDS];      /* 1 KB VCE Color RAM */
    uint16_t vram[CPCE_VRAM_WORDS];      /* 64 KB VDC VRAM */
} CPceState;

#ifdef __cplusplus
static_assert((sizeof(CPceState) % 16) == 0, "CPceState must be 16-byte aligned");
#endif
