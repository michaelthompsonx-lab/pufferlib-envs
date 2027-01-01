#ifndef CJSSP_TYPES_H
#define CJSSP_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CJSSP_HD __host__ __device__ static inline
#define CJSSP_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CJSSP_HD static inline
#define CJSSP_HD_NOINLINE static inline
#endif

// Job-Shop / Flexible JSSP & 2D Bin Packing Combinatorial Optimization Suite (c_jssp)
//   - 8 jobs x 8 operations (64 precedence-constrained ops) across 8 machines
//   - Exact Gantt machine availability & job completion calendars, exact makespan lower bound (C_max / LB)
//   - Flexible JSSP routing (primary vs secondary machine choice), Stochastic Machine Breakdowns, 2D Strip Packing!
#define CJSSP_JOBS        8
#define CJSSP_MACHINES    8
#define CJSSP_OBS_SIZE    192
#define CJSSP_NUM_ACTIONS 24 // 0..7: Schedule Job j on primary machine, 8..15: Schedule Job j on alt machine (FJSP)/rot (Pack), 16..23: Priority/Expedite Job j
#define CJSSP_MAX_STEPS   80

enum CJsspScenario {
    CJSSP_SCEN_TAILLARD_8X8  = 0, // Classic 8x8 Taillard Job-Shop Scheduling (minimize C_max)
    CJSSP_SCEN_FJSP_ROUTING  = 1, // Flexible JSSP (each op chooses fast/alt machine!)
    CJSSP_SCEN_BREAKDOWN     = 2, // Dynamic stochastic machine breakdowns & repairs
    CJSSP_SCEN_BIN_PACK_2D   = 3, // 2D Online Strip / Container Packing (16-wide bin, 24 items, rotate or place!)
    CJSSP_SCEN_ALL           = 4
};

// Full Per-Environment JSSP/Packing POD State (336 bytes exact, 16-byte aligned!)
typedef struct CJsspState {
    uint8_t  op_mach[CJSSP_JOBS][CJSSP_MACHINES]; // 64B Machine ID (0..7) for each job/op
    uint8_t  op_dur[CJSSP_JOBS][CJSSP_MACHINES];  // 64B Processing duration (2..20)
    uint16_t job_ready[CJSSP_JOBS];               // 16B Earliest start time of next op in job j
    uint16_t mach_free[CJSSP_MACHINES];           // 16B Earliest free time of machine m
    uint16_t sky_h[16];                           // 32B 16-column skyline heights (for 2D bin packing!)
    uint8_t  job_op[CJSSP_JOBS];                  // 8B  Next unscheduled operation index (0..8)
    uint16_t lower_bound;                         // 2B  Exact theoretical makespan lower bound max(max_j sum dur, max_m sum dur)
    uint16_t makespan;                            // 2B  Current C_max (or max skyline height)
    uint16_t prev_makespan;                       // 2B
    uint16_t total_work;                          // 2B
    uint32_t legal_mask;                          // 4B  24-bit exact legal action mask
    uint32_t rng;                                 // 4B
    uint32_t score;                               // 4B
    int32_t  ep_return_milli;                     // 4B
    uint16_t step;                                // 2B
    uint16_t max_steps;                           // 2B
    uint8_t  done_ops;                            // 1B
    uint8_t  total_ops;                           // 1B
    uint8_t  scenario;                            // 1B
    uint8_t  active_scen;                         // 1B
    uint8_t  terminal;                            // 1B
    uint8_t  won;                                 // 1B
    uint8_t  pad[102];                            // 234 + 102 = 336 bytes exact (21 * 16)!
} CJsspState;

CJSSP_HD uint32_t cjssp_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x15590001u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int cjssp_scen_from_name(const char* name) {
    if (!name || !name[0]) return CJSSP_SCEN_TAILLARD_8X8;
    if (strcmp(name, "taillard_8x8") == 0 || strcmp(name, "taillard") == 0) return CJSSP_SCEN_TAILLARD_8X8;
    if (strcmp(name, "fjsp_routing") == 0 || strcmp(name, "fjsp") == 0) return CJSSP_SCEN_FJSP_ROUTING;
    if (strcmp(name, "breakdown_shop") == 0 || strcmp(name, "breakdown") == 0) return CJSSP_SCEN_BREAKDOWN;
    if (strcmp(name, "bin_pack_2d") == 0 || strcmp(name, "pack") == 0) return CJSSP_SCEN_BIN_PACK_2D;
    if (strcmp(name, "all") == 0) return CJSSP_SCEN_ALL;
    return CJSSP_SCEN_TAILLARD_8X8;
}

#endif // CJSSP_TYPES_H
