#ifndef CSNES_TYPES_H
#define CSNES_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CSNES_HD __host__ __device__ static inline
#define CSNES_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CSNES_HD static inline
#define CSNES_HD_NOINLINE static
#endif

// Hardware Super Nintendo (SNES / WDC 65C816 + S-PPU + 8-ch DMA + LoROM/HiROM)
#define CSNES_MAX_ROM        (6 * 1024 * 1024) // 6 MB max .sfc/.smc cartridge ROM (shared read-only on GPU)
#define CSNES_WRAM_SIZE      131072            // 128 KB Work RAM ($7E:0000-$7F:FFFF)
#define CSNES_VRAM_SIZE      65536             // 64 KB Video RAM
#define CSNES_SRAM_SIZE      32768             // 32 KB Cartridge Battery SRAM
#define CSNES_CGRAM_SIZE     512               // 512 B Palette RAM (256 x 15-bit BGR)
#define CSNES_OAM_SIZE       544               // 544 B OAM (128 sprites x 4B + 32B high table)

// NTSC SNES Frame Timing: 262 scanlines (224 visible + 38 VBlank) x 1364 master cycles (~60.098 Hz)
#define CSNES_CYCLES_PER_LINE 1364
#define CSNES_LINES_VISIBLE   224
#define CSNES_LINES_TOTAL     262
#define CSNES_FRAME_CYCLES    (CSNES_CYCLES_PER_LINE * CSNES_LINES_TOTAL)

// 65C816 Processor Status (P) bits
#define CSNES_FLAG_C 0x01
#define CSNES_FLAG_Z 0x02
#define CSNES_FLAG_I 0x04
#define CSNES_FLAG_D 0x08
#define CSNES_FLAG_X 0x10 // Index width (1=8-bit, 0=16-bit in native mode)
#define CSNES_FLAG_M 0x20 // Accumulator width (1=8-bit, 0=16-bit in native mode)
#define CSNES_FLAG_V 0x40
#define CSNES_FLAG_N 0x80

// SNES Auto-Joypad 16-bit layout ($4218 lo / $4219 hi)
#define CSNES_BTN_R      (1u << 4)
#define CSNES_BTN_L      (1u << 5)
#define CSNES_BTN_X      (1u << 6)
#define CSNES_BTN_A      (1u << 7)
#define CSNES_BTN_RIGHT  (1u << 8)
#define CSNES_BTN_LEFT   (1u << 9)
#define CSNES_BTN_DOWN   (1u << 10)
#define CSNES_BTN_UP     (1u << 11)
#define CSNES_BTN_START  (1u << 12)
#define CSNES_BTN_SELECT (1u << 13)
#define CSNES_BTN_Y      (1u << 14)
#define CSNES_BTN_B      (1u << 15)

// RL Interface constants
#define CSNES_OBS_SIZE    192
#define CSNES_NUM_ACTIONS 14

enum CSnesMapMode {
    CSNES_MAP_LOROM = 0,
    CSNES_MAP_HIROM = 1
};

enum CSnesProfile {
    CSNES_PROF_BUILTIN       = 0,
    CSNES_PROF_SMW           = 1,
    CSNES_PROF_ALTTP         = 2,
    CSNES_PROF_SUPER_METROID = 3,
    CSNES_PROF_GENERIC       = 4
};

// Shared read-only SNES ROM (allocated ONCE on host/device across all parallel consoles)
typedef struct CSnesRom {
    uint8_t  rom[CSNES_MAX_ROM];
    uint32_t rom_size;
    uint8_t  map_mode;   // 0=LoROM, 1=HiROM
    uint8_t  is_builtin;
    uint8_t  pad[10];
} CSnesRom;

// WDC 65C816 CPU State (24 bytes)
typedef struct CSnesCpu {
    uint16_t a;   // 16-bit Accumulator C = (B << 8) | A
    uint16_t x;   // 16-bit X
    uint16_t y;   // 16-bit Y
    uint16_t s;   // 16-bit Stack Pointer
    uint16_t d;   // 16-bit Direct Page Register
    uint16_t pc;  // 16-bit Program Counter
    uint8_t  pb;  // 8-bit Program Bank (K)
    uint8_t  db;  // 8-bit Data Bank (B)
    uint8_t  p;   // 8-bit Status Flags (NVMXDIZC)
    uint8_t  e;   // 1=Emulation mode (6502), 0=Native 16-bit mode
    uint8_t  wai; // 1=Waiting for NMI/IRQ
    uint8_t  stp; // 1=Stopped
    uint8_t  pad[6];
} CSnesCpu;

// Per-console complete Hardware SNES state (POD, 16-byte aligned)
// Header+DMA+PPU+Visited = 640B; CGRAM 512B + OAM 544B + WRAM 131072B + VRAM 65536B + SRAM 32768B = 231,072 bytes (mod16==0)!
typedef struct CSnesState {
    CSnesCpu cpu;                       // 24B
    uint32_t rng;                       // 28
    uint32_t frame;                     // 32
    uint32_t step_count;                // 36
    uint32_t max_steps;                 // 40
    uint32_t total_cycles;              // 44
    float    prev_metric;               // 48
    float    ep_return;                 // 52
    uint32_t wmadd;                     // 56   $2181-$2183 WRAM port address (17-bit)
    uint16_t joy1;                      // 58   16-bit SNES controller 1 state
    uint16_t ppu_dot;                   // 60
    uint16_t ppu_scanline;              // 62
    uint16_t vmadd;                     // 64   VRAM word address ($2116-$2117)
    uint16_t vmread_buf;                // 66   VRAM prefetch latch
    uint16_t oamadd;                    // 68   OAM byte address (0..543)
    uint16_t oam_reload;                // 70
    uint16_t cgadd;                     // 72   CGRAM byte address (0..511)
    uint16_t wrdiv;                     // 74   $4204-$4205 16-bit dividend
    uint16_t rddiv;                     // 76   $4214-$4215 quotient
    uint16_t rdmpy;                     // 78   $4216-$4217 product / remainder
    uint16_t htime;                     // 80
    uint16_t vtime;                     // 82
    uint8_t  vmain;                     // 84   $2115 VRAM increment control
    uint8_t  inidisp;                   // 85   $2100
    uint8_t  bgmode;                    // 86   $2105
    uint8_t  nmitimen;                  // 87   $4200 (bit7=NMI, bit5..4=IRQ, bit0=AutoJoy)
    uint8_t  rdnmi;                     // 88   $4210 bit 7 = NMI flag
    uint8_t  timeup;                    // 89   $4211 bit 7 = IRQ flag
    uint8_t  wrmpya;                    // 90   $4202
    uint8_t  wrmpyb;                    // 91   $4203
    uint8_t  wrdivb;                    // 92   $4206
    uint8_t  oam_latch;                 // 93
    uint8_t  cg_latch;                  // 94
    uint8_t  profile;                   // 95
    uint8_t  frameskip;                 // 96
    uint8_t  done;                      // 97
    uint8_t  last_action;               // 98
    uint8_t  prev_level;                // 99
    uint8_t  prev_lives;                // 100
    uint8_t  nmi_pending;               // 101
    uint8_t  irq_pending;               // 102
    uint8_t  pad_a[2];                  // 104
    // 8 SNES DMA Channels ($4300-$437F)
    uint8_t  dma_dmap[8];               // 112
    uint8_t  dma_bbad[8];               // 120
    uint16_t dma_a1t[8];                // 136
    uint8_t  dma_a1b[8];                // 144
    uint16_t dma_das[8];                // 160
    uint8_t  dma_dasb[8];               // 168
    uint16_t bg_hofs[4];                // 176
    uint16_t bg_vofs[4];                // 184
    uint8_t  bg_ofs_latch;              // 185
    uint8_t  pad_b[199];                // 185 + 199 = 384 (multiple of 16)
    uint32_t visited[64];               // 384 + 256 = 640 (2048-bit novelty bitset)
    uint8_t  cgram[CSNES_CGRAM_SIZE];   // 640 + 512 = 1152
    uint8_t  oam[CSNES_OAM_SIZE];       // 1152 + 544 = 1696
    uint8_t  wram[CSNES_WRAM_SIZE];     // 1696 + 131072 = 132768
    uint8_t  vram[CSNES_VRAM_SIZE];     // 132768 + 65536 = 198304
    uint8_t  sram[CSNES_SRAM_SIZE];     // 198304 + 32768 = 231072 (231072 % 16 == 0!)
} CSnesState;

CSNES_HD uint32_t csnes_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x5E516816u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline uint8_t csnes_profile_from_name(const char* name) {
    if (!name || !name[0]) return CSNES_PROF_BUILTIN;
    if (strcmp(name, "smw") == 0 || strcmp(name, "mario_world") == 0) return CSNES_PROF_SMW;
    if (strcmp(name, "alttp") == 0 || strcmp(name, "zelda") == 0) return CSNES_PROF_ALTTP;
    if (strcmp(name, "super_metroid") == 0 || strcmp(name, "metroid") == 0) return CSNES_PROF_SUPER_METROID;
    if (strcmp(name, "generic") == 0) return CSNES_PROF_GENERIC;
    return CSNES_PROF_BUILTIN;
}

#endif // CSNES_TYPES_H
