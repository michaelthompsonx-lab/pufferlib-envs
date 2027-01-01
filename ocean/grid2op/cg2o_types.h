#ifndef CG2O_TYPES_H
#define CG2O_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CG2O_HD __host__ __device__ static inline
#define CG2O_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CG2O_HD static inline
#define CG2O_HD_NOINLINE static inline
#endif

// IEEE 14-Bus Power Transmission Network (NeurIPS L2RPN / Grid2Op Benchmark!)
#define CG2O_BUSES       14
#define CG2O_LINES       20
#define CG2O_GENS        5
#define CG2O_OBS_SIZE    160
#define CG2O_NUM_ACTIONS 26   // 0=NOOP, 1..20=toggle/reconnect line k, 21..25=redispatch/curtail/bus-split
#define CG2O_MAX_TICKS   288  // 1 full 24-hour day at 5-minute Grid2Op intervals!

enum CG2oScenario {
    CG2O_SCEN_BASE      = 0, // Standard IEEE-14 daily load/solar cycle
    CG2O_SCEN_N1_STORM  = 1, // Stochastic N-1 weather line trips!
    CG2O_SCEN_RENEWABLE = 2, // High-volatility wind & solar ramps
    CG2O_SCEN_CASCADE   = 3, // Peak stressed grid near thermal limits
    CG2O_SCEN_ALL       = 4
};

// Full Per-Environment Grid2Op IEEE-14 POD State (336 bytes exact, 16-byte aligned!)
typedef struct CG2oState {
    float    gen_p[CG2O_GENS];        // 20B  Active generator dispatch (MW)
    float    bus_load[CG2O_BUSES];    // 56B  Current nodal demand (MW)
    float    line_flow[CG2O_LINES];   // 80B  Current DC power flow (MW)
    float    line_rho[CG2O_LINES];    // 80B  Thermal loading ratio |flow| / limit
    uint32_t line_status;             // 4B   20-bit bitmask (1=connected, 0=tripped)
    uint32_t bus_split;               // 4B   Substation bus-split relief bitmask
    uint32_t legal_mask;              // 4B   26-bit legal action mask
    uint32_t rng;                     // 4B
    uint32_t score;                   // 4B
    int32_t  ep_return_milli;         // 4B
    uint8_t  overload_cnt[CG2O_LINES];// 20B  Consecutive ticks rho > 1.0 (trips at 3!)
    uint8_t  cooldown[CG2O_LINES];    // 20B  Reconnect cooldown ticks (0..12)
    uint16_t tick;                    // 2B
    uint16_t max_ticks;               // 2B
    uint8_t  scenario;                // 1B
    uint8_t  active_scen;             // 1B
    uint8_t  terminal;                // 1B
    uint8_t  won;                     // 1B
    uint8_t  cascades;                // 1B
    uint8_t  pad[27];                 // 236+24+40+4+5+27 = 336 bytes exact (21 * 16)!
} CG2oState;

CG2O_HD uint32_t cg2o_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int cg2o_scen_from_name(const char* name) {
    if (!name || !name[0]) return CG2O_SCEN_BASE;
    if (strcmp(name, "ieee14_base") == 0 || strcmp(name, "base") == 0) return CG2O_SCEN_BASE;
    if (strcmp(name, "ieee14_n1") == 0 || strcmp(name, "n1") == 0) return CG2O_SCEN_N1_STORM;
    if (strcmp(name, "ieee14_renewable") == 0 || strcmp(name, "renewable") == 0) return CG2O_SCEN_RENEWABLE;
    if (strcmp(name, "ieee14_cascade") == 0 || strcmp(name, "cascade") == 0) return CG2O_SCEN_CASCADE;
    if (strcmp(name, "all") == 0) return CG2O_SCEN_ALL;
    return CG2O_SCEN_BASE;
}

#endif // CG2O_TYPES_H
