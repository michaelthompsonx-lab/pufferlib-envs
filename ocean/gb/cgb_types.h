#ifndef CGB_TYPES_H
#define CGB_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CGB_HD __host__ __device__ static inline
#define CGB_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CGB_HD static inline
#define CGB_HD_NOINLINE static
#endif

// Max ROM size: 2 MB (covers ROM-only, MBC1, MBC3 Pokemon Red/Blue/Yellow/Gold/Silver/Crystal, MBC5)
#define CGB_MAX_ROM (2 * 1024 * 1024)
#define CGB_WRAM_SIZE 32768 // 8 x 4 KB CGB WRAM banks (DMG uses banks 0..1 = 8 KB)
#define CGB_VRAM_SIZE 16384 // 2 x 8 KB CGB VRAM banks (DMG uses bank 0 = 8 KB)
#define CGB_ERAM_SIZE 32768
#define CGB_OAM_SIZE  160
#define CGB_HRAM_SIZE 127
#define CGB_IO_SIZE   128
#define CGB_PAL_SIZE  64    // 64 B BG palette RAM + 64 B OBJ palette RAM (CGB)

// DMG frame timing: 154 scanlines x 456 T-cycles = 70224 T-cycles (~59.7275 Hz)
#define CGB_DOTS_PER_LINE  456
#define CGB_LINES_VISIBLE  144
#define CGB_LINES_TOTAL    154
#define CGB_FRAME_CYCLES   70224

// CPU Flag bits (F register high nibble)
#define CGB_FLAG_Z 0x80
#define CGB_FLAG_N 0x40
#define CGB_FLAG_H 0x20
#define CGB_FLAG_C 0x10

// Interrupt bit masks (IF $FF0F / IE $FFFF)
#define CGB_INT_VBLANK 0x01
#define CGB_INT_STAT   0x02
#define CGB_INT_TIMER  0x04
#define CGB_INT_SERIAL 0x08
#define CGB_INT_JOYPAD 0x10

// Joypad button bit masks (internal active-high state)
#define CGB_BTN_RIGHT  0x01
#define CGB_BTN_LEFT   0x02
#define CGB_BTN_UP     0x04
#define CGB_BTN_DOWN   0x08
#define CGB_BTN_A      0x10
#define CGB_BTN_B      0x20
#define CGB_BTN_SELECT 0x40
#define CGB_BTN_START  0x80

// RL Interface constants
#define CGB_OBS_SIZE    192
#define CGB_NUM_ACTIONS 10

// Cartridge MBC types
enum CGbMbcType {
    CGB_MBC_NONE = 0,
    CGB_MBC_1    = 1,
    CGB_MBC_2    = 2,
    CGB_MBC_3    = 3,
    CGB_MBC_5    = 5
};

// RAM-watch reward/observation profiles
enum CGbProfile {
    CGB_PROF_BUILTIN         = 0,
    CGB_PROF_POKEMON_RED     = 1,
    CGB_PROF_TETRIS          = 2,
    CGB_PROF_MARIO_LAND      = 3,
    CGB_PROF_GENERIC         = 4,
    CGB_PROF_POKEMON_CRYSTAL = 5
};

// Shared read-only cartridge ROM (allocated ONCE on host/device across all consoles)
typedef struct CGbRom {
    uint8_t  rom[CGB_MAX_ROM];
    uint32_t rom_size;
    uint16_t rom_banks;
    uint8_t  mbc_type;
    uint8_t  ram_banks;
    uint8_t  has_battery;
    uint8_t  has_rtc;
    uint8_t  is_builtin;
    uint8_t  is_cgb;        // 1 if CGB-enhanced (0x80) or CGB-only (0xC0) cartridge
    uint8_t  pad[4];
} CGbRom;

// Sharp SM83 (LR35902) CPU state
typedef struct CGbCpu {
    uint8_t  a, f;
    uint8_t  b, c;
    uint8_t  d, e;
    uint8_t  h, l;
    uint16_t sp;
    uint16_t pc;
    uint8_t  ime;
    uint8_t  ime_delay;
    uint8_t  halted;
    uint8_t  halt_bug;
    uint32_t total_cycles;
} CGbCpu;

// Per-console complete Game Boy / Game Boy Color (DMG + CGB-001) state (POD, 16-byte aligned)
typedef struct CGbState {
    CGbCpu   cpu;                       // 20 bytes
    uint32_t rng;                       // 24
    uint32_t frame;                     // 28
    uint32_t step_count;                // 32
    uint32_t max_steps;                 // 36
    float    prev_metric;               // 40
    float    ep_return;                 // 44
    uint16_t div_counter;               // 46
    uint16_t ppu_dot;                   // 48
    uint16_t mbc_rom_bank;              // 50
    uint8_t  ppu_ly;                    // 51
    uint8_t  ppu_mode;                  // 52
    uint8_t  ppu_stat_irq_line;         // 53
    uint8_t  joypad_state;              // 54
    uint8_t  mbc_ram_en;                // 55
    uint8_t  mbc_ram_bank;              // 56
    uint8_t  mbc_mode;                  // 57
    uint8_t  rtc_latch;                 // 58
    uint8_t  rtc_regs[5];               // 63
    uint8_t  ie;                        // 64
    uint8_t  profile;                   // 65
    uint8_t  frameskip;                 // 66
    uint8_t  done;                      // 67
    uint8_t  last_action;               // 68
    uint8_t  prev_map_id;               // 69
    uint8_t  prev_badges;               // 70
    uint8_t  cgb_mode;                  // 71  1 = Game Boy Color hardware active
    uint8_t  cgb_double_speed;          // 72  1 = 8.388 MHz CGB double-speed CPU
    uint8_t  cgb_vram_bank;             // 73  $FF4F VBK (0..1)
    uint8_t  cgb_wram_bank;             // 74  $FF70 SVBK (1..7)
    uint8_t  hdma_active;               // 75  1 = HBlank DMA active
    uint8_t  hdma_blocks;               // 76  Remaining 16-byte HDMA blocks
    uint8_t  prev_badges_kanto;         // 77  Crystal Kanto badges ($D57D)
    uint8_t  prev_qwilfish;             // 78  1 if Qwilfish (0xD3) caught in party
    uint8_t  pad_cgb[1];                // 79 -> pad to 80
    uint16_t hdma_src;                  // 82
    uint16_t hdma_dst;                  // 84
    uint8_t  pad_hdr2[4];               // 88
    uint8_t  hram[CGB_HRAM_SIZE];       // 88 + 127 = 215
    uint8_t  pad_hram[1];               // 216
    uint8_t  io[CGB_IO_SIZE];           // 344
    uint8_t  oam[CGB_OAM_SIZE];         // 504
    uint8_t  pad_oam[8];                // 512 (multiple of 16)
    uint8_t  bg_pal[CGB_PAL_SIZE];      // 576
    uint8_t  obj_pal[CGB_PAL_SIZE];     // 640
    uint32_t visited[64];               // 640 + 256 = 896 (2048-bit novelty bitset)
    uint8_t  wram[CGB_WRAM_SIZE];       // 896 + 32768 = 33664
    uint8_t  vram[CGB_VRAM_SIZE];       // 33664 + 16384 = 50048
    uint8_t  eram[CGB_ERAM_SIZE];       // 50048 + 32768 = 82816 (82816 % 16 == 0)
} CGbState;

CGB_HD uint32_t cgb_xorshift32(uint32_t* state) {
    uint32_t x = *state;
    if (x == 0) x = 0xA511E9B3u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

#endif // CGB_TYPES_H
