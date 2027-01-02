#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CWS_HD __host__ __device__
#else
#define CWS_HD
#endif

#define CWS_MAX_ROM_BYTES (1024 * 1024) /* 1 MB WonderSwan / WSC Cartridge */
#define CWS_RAM_BYTES     65536         /* 64 KB Internal RAM (WSC mode: IVT, WRAM, Tile VRAM $2000-$3FFF, Maps, OAM) */
#define CWS_SRAM_BYTES    4096          /* 4 KB Cart Battery SRAM */

#define CWS_OBS_SIZE      192
#define CWS_NUM_ACTIONS   10 /* 0:NOOP, 1:X4(L), 2:X2(R), 3:X1(U), 4:X3(D), 5:A, 6:B, 7:R+A, 8:L+A, 9:R+B */

/* Internal button bitmask */
#define CWS_BTN_X1    0x0001u /* Up */
#define CWS_BTN_X2    0x0002u /* Right */
#define CWS_BTN_X3    0x0004u /* Down */
#define CWS_BTN_X4    0x0008u /* Left */
#define CWS_BTN_Y1    0x0010u
#define CWS_BTN_Y2    0x0020u
#define CWS_BTN_Y3    0x0040u
#define CWS_BTN_Y4    0x0080u
#define CWS_BTN_START 0x0200u
#define CWS_BTN_A     0x0400u
#define CWS_BTN_B     0x0800u

/* x86 / NEC V30MZ FLAGS bits */
#define CWS_F_CF 0x0001u
#define CWS_F_PF 0x0004u
#define CWS_F_AF 0x0010u
#define CWS_F_ZF 0x0040u
#define CWS_F_SF 0x0080u
#define CWS_F_TF 0x0100u
#define CWS_F_IF 0x0200u
#define CWS_F_DF 0x0400u
#define CWS_F_OF 0x0800u

#define CWS_PROF_GUNPEY  0
#define CWS_PROF_FF1_WS  1
#define CWS_PROF_KLONOA  2
#define CWS_PROF_GENERIC 3

typedef struct {
    uint8_t  data[CWS_MAX_ROM_BYTES];
    uint32_t rom_size;
    uint8_t  num_banks; /* 64 KB banks (1..16) */
    uint8_t  built_in;
    uint8_t  _pad[2];
} CWsRom;

typedef struct __attribute__((aligned(16))) {
    /* NEC V30MZ (16-bit x86 / 80186) register file */
    uint16_t regs[8];   /* 0:AX, 1:CX, 2:DX, 3:BX, 4:SP, 5:BP, 6:SI, 7:DI */
    uint16_t sregs[4];  /* 0:ES, 1:CS, 2:SS, 3:DS */
    uint16_t IP;
    uint16_t FLAGS;

    uint8_t  halted;
    uint8_t  scanline;
    uint16_t buttons;   /* Active-high pressed buttons */

    /* WonderSwan Hardware I/O Ports ($00..$FF) */
    uint8_t  io[256];

    /* Timing & RL state */
    uint32_t frame_count;
    uint32_t step_count;
    uint32_t max_steps;
    uint32_t rng_state;
    uint8_t  profile;
    uint8_t  done;
    uint8_t  won;
    uint8_t  prev_coins;
    uint32_t prev_score;
    int32_t  prev_x;
    float    ep_return;
    uint32_t _pad0[1];

    /* 64 KB Internal RAM + 4 KB Cart SRAM */
    uint8_t  ram[CWS_RAM_BYTES];
    uint8_t  sram[CWS_SRAM_BYTES];
} CWsState;

#ifdef __cplusplus
static_assert((sizeof(CWsState) % 16) == 0, "CWsState must be 16-byte aligned");
#endif
