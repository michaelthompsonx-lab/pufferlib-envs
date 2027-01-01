#ifndef CCHIP_TYPES_H
#define CCHIP_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CCHIP_HD __host__ __device__ static inline
#define CCHIP_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CCHIP_HD static inline
#define CCHIP_HD_NOINLINE static inline
#endif

// AlphaChip VLSI Macro Placement on a 6x6 die grid (36 actions -> fits Max [1,43] & uint64_t mask!)
#define CCHIP_W           6
#define CCHIP_H           6
#define CCHIP_CELLS       36
#define CCHIP_MAX_MACROS  14
#define CCHIP_MAX_NETS    32
#define CCHIP_OBS_SIZE    192
#define CCHIP_NUM_ACTIONS 36   // Cell index y*6 + x for placing current macro

enum CChipScenario {
    CCHIP_SCEN_TPU_SMALL   = 0, // Balanced compute + HBM boundary I/O
    CCHIP_SCEN_SOC_DENSE   = 1, // Dense 16-macro SoC with tight area packing
    CCHIP_SCEN_MEMORY_RING = 2, // Central crossbar connected to peripheral SRAM ring
    CCHIP_SCEN_CLOCK_TREE  = 3, // Hierarchical tree netlist with congestion hotspots
    CCHIP_SCEN_ALL         = 4
};

// Full Per-Environment AlphaChip VLSI Placement POD State (336 bytes exact, 16-byte aligned!)
typedef struct CChipState {
    uint64_t occ_mask;                  // 8B  49-bit die occupancy bitboard
    uint64_t legal_mask;                // 8B  49-bit exact zero-overlap legal placement mask
    uint8_t  mac_x[CCHIP_MAX_MACROS];   // 16B Placed X (0..6, 255=unplaced)
    uint8_t  mac_y[CCHIP_MAX_MACROS];   // 16B Placed Y (0..6, 255=unplaced)
    uint8_t  mac_w[CCHIP_MAX_MACROS];   // 16B Width (1 or 2)
    uint8_t  mac_h[CCHIP_MAX_MACROS];   // 16B Height (1 or 2)
    uint8_t  net_a[CCHIP_MAX_NETS];     // 32B Net endpoint A (0..15=macro, 16..19=boundary IO N/E/S/W)
    uint8_t  net_b[CCHIP_MAX_NETS];     // 32B Net endpoint B
    uint8_t  net_w[CCHIP_MAX_NETS];     // 32B Net bus weight (1..4)
    uint8_t  cong[CCHIP_CELLS];         // 49B RUDY routing congestion grid (0..255)
    uint8_t  num_macros;                // 1B
    uint8_t  num_nets;                  // 1B
    uint8_t  cur_macro;                 // 1B
    uint8_t  scenario;                  // 1B
    uint8_t  active_scen;               // 1B
    uint8_t  terminal;                  // 1B
    uint8_t  won;                       // 1B
    uint32_t rng;                       // 4B
    uint32_t total_hpwl;                // 4B
    uint32_t max_cong;                  // 4B
    uint32_t score;                     // 4B
    int32_t  ep_return_milli;           // 4B
    uint8_t  pad[97];                   // Exact 336 bytes (21 * 16)!
} CChipState;

CCHIP_HD uint32_t cchip_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int cchip_scen_from_name(const char* name) {
    if (!name || !name[0]) return CCHIP_SCEN_TPU_SMALL;
    if (strcmp(name, "tpu_small") == 0 || strcmp(name, "tpu") == 0) return CCHIP_SCEN_TPU_SMALL;
    if (strcmp(name, "soc_dense") == 0 || strcmp(name, "soc") == 0) return CCHIP_SCEN_SOC_DENSE;
    if (strcmp(name, "memory_ring") == 0 || strcmp(name, "ring") == 0) return CCHIP_SCEN_MEMORY_RING;
    if (strcmp(name, "clock_tree") == 0 || strcmp(name, "clock") == 0) return CCHIP_SCEN_CLOCK_TREE;
    if (strcmp(name, "all") == 0) return CCHIP_SCEN_ALL;
    return CCHIP_SCEN_TPU_SMALL;
}

#endif // CCHIP_TYPES_H
