#ifndef CROUT_TYPES_H
#define CROUT_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CROUT_HD __host__ __device__ static inline
#define CROUT_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CROUT_HD static inline
#define CROUT_HD_NOINLINE static inline
#endif

// Vehicle Routing Problem Suite (RL4CO / POMO / Kool et al.: CVRP, VRPTW, PDP, Dynamic VRP)
//   - 32 customer nodes + 1 central depot (0 = Depot, 1..32 = Customers) -> 33 exact masked actions!
//   - Integer fixed-point coordinates [0..1000] (guarantees 100% GPU==CPU byte-exact parity!)
//   - Vehicle capacity, hard time windows [ready, due], Pickup-and-Delivery precedence, dynamic arrivals!
#define CROUT_NODES       33   // 0=Depot, 1..32=Customers
#define CROUT_OBS_SIZE    224
#define CROUT_NUM_ACTIONS 33   // 0=Return to Depot (refill), 1..32=Visit Customer i
#define CROUT_MAX_STEPS   64

enum CRoutScenario {
    CROUT_SCEN_CVRP_32     = 0, // Capacitated VRP (32 customers, capacity 40)
    CROUT_SCEN_VRPTW_32    = 1, // VRP with Time Windows (ready/due delivery windows!)
    CROUT_SCEN_PDP_16      = 2, // Pickup-and-Delivery (16 paired pickup->delivery precedence constraints!)
    CROUT_SCEN_DYNAMIC_VRP = 3, // Dynamic VRP (new urgent customer requests arrive mid-route!)
    CROUT_SCEN_ALL         = 4
};

// Full Per-Environment Routing POD State (384 bytes exact, 16-byte aligned!)
typedef struct CRoutState {
    uint16_t node_x[CROUT_NODES];     // 66B [0..1000] fixed-point X
    uint16_t node_y[CROUT_NODES];     // 66B [0..1000] fixed-point Y
    uint16_t tw_ready[CROUT_NODES];   // 66B Earliest service start time (VRPTW)
    uint16_t tw_due[CROUT_NODES];     // 66B Latest service deadline (VRPTW)
    uint8_t  demand[CROUT_NODES];     // 33B Customer demand (1..12; 0 for depot)
    uint8_t  cur_node;                // 1B  Current vehicle node (0..32)
    uint8_t  rem_cap;                 // 1B  Remaining vehicle capacity
    uint8_t  max_cap;                 // 1B
    uint64_t visited_mask;            // 8B  Bit i=1 if customer i visited (1..32)
    uint64_t revealed_mask;           // 8B  Bit i=1 if customer i known/available (for Dynamic VRP)
    uint64_t legal_mask;              // 8B  33-bit exact legal action mask
    uint32_t cur_time;                // 4B  Current route clock (fixed-point)
    uint32_t total_dist;              // 4B  Cumulative tour distance (fixed-point)
    uint32_t late_pen;                // 4B  Cumulative tardiness
    uint32_t rng;                     // 4B
    uint32_t score;                   // 4B
    int32_t  ep_return_milli;         // 4B
    uint16_t step;                    // 2B
    uint16_t max_steps;               // 2B
    uint8_t  served;                  // 1B
    uint8_t  total_cust;              // 1B  32
    uint8_t  trips;                   // 1B  Depot refill trips
    uint8_t  scenario;                // 1B
    uint8_t  active_scen;             // 1B
    uint8_t  terminal;                // 1B
    uint8_t  won;                     // 1B
    uint8_t  pad[37];                 // Exact 400 bytes (25 * 16)!
} CRoutState;

CROUT_HD uint32_t crout_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x50770001u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int crout_scen_from_name(const char* name) {
    if (!name || !name[0]) return CROUT_SCEN_CVRP_32;
    if (strcmp(name, "cvrp_32") == 0 || strcmp(name, "cvrp") == 0) return CROUT_SCEN_CVRP_32;
    if (strcmp(name, "vrptw_32") == 0 || strcmp(name, "vrptw") == 0) return CROUT_SCEN_VRPTW_32;
    if (strcmp(name, "pdp_16") == 0 || strcmp(name, "pdp") == 0) return CROUT_SCEN_PDP_16;
    if (strcmp(name, "dynamic_vrp") == 0 || strcmp(name, "dynamic") == 0) return CROUT_SCEN_DYNAMIC_VRP;
    if (strcmp(name, "all") == 0) return CROUT_SCEN_ALL;
    return CROUT_SCEN_CVRP_32;
}

#endif // CROUT_TYPES_H
