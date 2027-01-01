#ifndef CGBA_TYPES_H
#define CGBA_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CGBA_HD __host__ __device__ static inline
#define CGBA_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CGBA_HD static inline
#define CGBA_HD_NOINLINE static
#endif

// Hardware Game Boy Advance (ARM7TDMI @ 16.78 MHz) constants
#define CGBA_MAX_ROM        (32 * 1024 * 1024) // 32 MB max Game Pak ROM (shared read-only on GPU)
#define CGBA_EWRAM_SIZE     262144             // 256 KB Work RAM (0x02000000)
#define CGBA_IWRAM_SIZE     32768              // 32 KB Fast Internal WRAM (0x03000000)
#define CGBA_IO_SIZE        1024               // 1 KB I/O Registers (0x04000000)
#define CGBA_PRAM_SIZE      1024               // 1 KB Palette RAM (0x05000000)
#define CGBA_VRAM_SIZE      98304              // 96 KB Video RAM (0x06000000)
#define CGBA_OAM_SIZE       1024               // 1 KB Object Attribute Memory (0x07000000)
#define CGBA_SRAM_SIZE      65536              // 64 KB Flash / SRAM Save (0x0E000000)

// GBA PPU Frame Timing: 228 scanlines (160 visible + 68 VBlank) x 1232 cycles = 280,896 cycles/frame (~59.73 Hz)
#define CGBA_CYCLES_PER_LINE 1232
#define CGBA_LINES_VISIBLE   160
#define CGBA_LINES_TOTAL     228
#define CGBA_FRAME_CYCLES    (CGBA_CYCLES_PER_LINE * CGBA_LINES_TOTAL)

// ARM CPSR bits
#define CGBA_CPSR_N     0x80000000u
#define CGBA_CPSR_Z     0x40000000u
#define CGBA_CPSR_C     0x20000000u
#define CGBA_CPSR_V     0x10000000u
#define CGBA_CPSR_I     0x00000080u
#define CGBA_CPSR_F     0x00000040u
#define CGBA_CPSR_T     0x00000020u
#define CGBA_MODE_MASK  0x0000001Fu
#define CGBA_MODE_USR   0x10u
#define CGBA_MODE_FIQ   0x11u
#define CGBA_MODE_IRQ   0x12u
#define CGBA_MODE_SVC   0x13u
#define CGBA_MODE_ABT   0x17u
#define CGBA_MODE_UND   0x1Bu
#define CGBA_MODE_SYS   0x1Fu

// GBA IRQ bit masks (IE 0x04000200 / IF 0x04000202)
#define CGBA_IRQ_VBLANK  (1u << 0)
#define CGBA_IRQ_HBLANK  (1u << 1)
#define CGBA_IRQ_VCOUNT  (1u << 2)
#define CGBA_IRQ_TIMER0  (1u << 3)
#define CGBA_IRQ_TIMER1  (1u << 4)
#define CGBA_IRQ_TIMER2  (1u << 5)
#define CGBA_IRQ_TIMER3  (1u << 6)
#define CGBA_IRQ_DMA0    (1u << 8)
#define CGBA_IRQ_DMA1    (1u << 9)
#define CGBA_IRQ_DMA2    (1u << 10)
#define CGBA_IRQ_DMA3    (1u << 11)
#define CGBA_IRQ_KEYPAD  (1u << 12)

// GBA KEYINPUT active-high internal masks (inverted on read at 0x04000130!)
#define CGBA_KEY_A       (1u << 0)
#define CGBA_KEY_B       (1u << 1)
#define CGBA_KEY_SELECT  (1u << 2)
#define CGBA_KEY_START   (1u << 3)
#define CGBA_KEY_RIGHT   (1u << 4)
#define CGBA_KEY_LEFT    (1u << 5)
#define CGBA_KEY_UP      (1u << 6)
#define CGBA_KEY_DOWN    (1u << 7)
#define CGBA_KEY_R       (1u << 8)
#define CGBA_KEY_L       (1u << 9)

// RL Interface constants
#define CGBA_OBS_SIZE    192
#define CGBA_NUM_ACTIONS 12

enum CGbaProfile {
    CGBA_PROF_BUILTIN         = 0,
    CGBA_PROF_POKEMON_EMERALD = 1,
    CGBA_PROF_POKEMON_FIRERED = 2,
    CGBA_PROF_ADVANCE_WARS    = 3,
    CGBA_PROF_GENERIC         = 4
};

// Shared read-only Game Pak ROM (allocated ONCE on host/device across all parallel GBAs)
typedef struct CGbaRom {
    uint8_t  rom[CGBA_MAX_ROM];
    uint32_t rom_size;
    uint8_t  is_builtin;
    uint8_t  pad[11];
} CGbaRom;

// ARM7TDMI CPU Core State (128 bytes exact)
typedef struct CGbaCpu {
    uint32_t r[16];         // 64B  R0..R15 (R13=SP, R14=LR, R15=PC)
    uint32_t cpsr;          // 68B
    uint32_t spsr;          // 72B  Active SPSR for current privileged mode
    // Banked SP/LR/SPSR for USR/SYS, IRQ, SVC, ABT, UND
    uint32_t r13_usr, r14_usr;            // 80B
    uint32_t r13_irq, r14_irq, spsr_irq;  // 92B
    uint32_t r13_svc, r14_svc, spsr_svc;  // 104B
    uint32_t r13_abt, r14_abt, spsr_abt;  // 116B
    uint32_t r13_und, r14_und, spsr_und;  // 128B
} CGbaCpu;

// Per-console complete Hardware Game Boy Advance state (POD, 16-byte aligned)
// Header + Timers/DMA + Visited = 512 bytes; RAMs = 461,312 bytes -> Total = 461,824 bytes (mod16 == 0)!
typedef struct CGbaState {
    CGbaCpu  cpu;                       // 128B
    uint32_t rng;                       // 132
    uint32_t frame;                     // 136
    uint32_t step_count;                // 140
    uint32_t max_steps;                 // 144
    uint32_t total_cycles;              // 148
    float    prev_metric;               // 152
    float    ep_return;                 // 156
    uint16_t ppu_dot;                   // 158
    uint16_t ppu_vcount;                // 160
    uint16_t key_state;                 // 162  Active-high pressed buttons (bits 0..9)
    uint16_t ie;                        // 164
    uint16_t if_reg;                    // 166
    uint16_t ime;                       // 168
    uint16_t tm_cnt[4];                 // 176  Timer counters
    uint16_t tm_reload[4];              // 184  Timer reload values
    uint16_t tm_ctrl[4];                // 192  Timer control registers
    uint16_t tm_sub[4];                 // 200  Timer prescaler accumulator
    uint32_t dma_sad[4];                // 216  DMA source addresses
    uint32_t dma_dad[4];                // 232  DMA destination addresses
    uint16_t dma_cnt_l[4];              // 240  DMA word count
    uint16_t dma_cnt_h[4];              // 248  DMA control
    uint8_t  halted;                    // 249  0=run, 1=Halt, 2=VBlankIntrWait
    uint8_t  profile;                   // 250
    uint8_t  frameskip;                 // 251
    uint8_t  done;                      // 252
    uint8_t  last_action;               // 253
    uint8_t  prev_map_id;               // 254
    uint8_t  prev_badges;               // 255
    uint8_t  pad_hdr[1];                // 256 (multiple of 16)
    uint32_t visited[64];               // 256 + 256 = 512 (2048-bit novelty bitset)
    uint8_t  iwram[CGBA_IWRAM_SIZE];    // 512 + 32768 = 33280
    uint8_t  io[CGBA_IO_SIZE];          // 33280 + 1024 = 34304
    uint8_t  pram[CGBA_PRAM_SIZE];      // 34304 + 1024 = 35328
    uint8_t  oam[CGBA_OAM_SIZE];        // 35328 + 1024 = 36352
    uint8_t  vram[CGBA_VRAM_SIZE];      // 36352 + 98304 = 134656
    uint8_t  sram[CGBA_SRAM_SIZE];      // 134656 + 65536 = 200192
    uint8_t  ewram[CGBA_EWRAM_SIZE];    // 200192 + 262144 = 462336 (462336 % 16 == 0!)
} CGbaState;

CGBA_HD uint32_t cgba_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x6BA77D11u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline uint8_t cgba_profile_from_name(const char* name) {
    if (!name || !name[0]) return CGBA_PROF_BUILTIN;
    if (strcmp(name, "pokemon_emerald") == 0 || strcmp(name, "emerald") == 0) return CGBA_PROF_POKEMON_EMERALD;
    if (strcmp(name, "pokemon_firered") == 0 || strcmp(name, "firered") == 0) return CGBA_PROF_POKEMON_FIRERED;
    if (strcmp(name, "advance_wars") == 0 || strcmp(name, "aw") == 0) return CGBA_PROF_ADVANCE_WARS;
    if (strcmp(name, "generic") == 0) return CGBA_PROF_GENERIC;
    return CGBA_PROF_BUILTIN;
}

#endif // CGBA_TYPES_H
