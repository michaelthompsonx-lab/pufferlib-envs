#ifndef CLOB_TYPES_H
#define CLOB_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CLOB_HD __host__ __device__ static inline
#define CLOB_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CLOB_HD static inline
#define CLOB_HD_NOINLINE static inline
#endif

// Limit Order Book (ABIDES / Market Making & Optimal Execution)
#define CLOB_LEVELS      10   // 10 bid levels + 10 ask levels around mid-price
#define CLOB_OBS_SIZE    128
#define CLOB_NUM_ACTIONS 15   // 0=Cancel/Hold, 1..9=Quote (bid/ask spread pairs), 10..11=Market Buy/Sell, 12..14=Skewed MM
#define CLOB_MAX_TICKS   256

enum CLobScenario {
    CLOB_SCEN_MARKET_MAKING = 0, // Avellaneda-Stoikov two-sided spread capture + inventory control
    CLOB_SCEN_OPTIMAL_EXEC  = 1, // Almgren-Chriss liquidate 100-lot institutional block with minimal slippage
    CLOB_SCEN_FLASH_CRASH   = 2, // Hawkes volatility bursts + liquidity droughts + adverse selection
    CLOB_SCEN_MULTI_REGIME  = 3, // Hidden Markov regime shifts (calm -> trending -> volatile)
    CLOB_SCEN_ALL           = 4
};

// Full Per-Environment Limit Order Book POD State (256 bytes exact, 16-byte aligned!)
typedef struct CLobState {
    uint16_t bid_vol[CLOB_LEVELS]; // 20B Volume at mid - 1..10 ticks
    uint16_t ask_vol[CLOB_LEVELS]; // 20B Volume at mid + 1..10 ticks
    float    mid_price;            // 4B  Current mid price (starts 1000.0 ticks)
    float    init_mid;             // 4B
    float    fair_price;           // 4B  Latent fundamental value (drives adverse selection!)
    float    hawkes_buy;           // 4B  Buy-side Hawkes intensity
    float    hawkes_sell;          // 4B  Sell-side Hawkes intensity
    float    cash;                 // 4B  Realized cash (ticks * lots)
    float    prev_equity;          // 4B  Previous mark-to-market equity
    float    vwap_num;             // 4B  Execution VWAP numerator
    float    vwap_den;             // 4B  Execution VWAP denominator
    int32_t  inventory;            // 4B  Current net inventory (lots)
    int32_t  target_inv;           // 4B  Target terminal inventory (0)
    int16_t  my_bid_off;           // 2B  Active resting bid offset (1..5, 0=none)
    int16_t  my_ask_off;           // 2B  Active resting ask offset (1..5, 0=none)
    uint16_t my_bid_q;             // 2B  Queue ahead of our resting bid
    uint16_t my_ask_q;             // 2B  Queue ahead of our resting ask
    uint32_t fills;                // 4B
    uint32_t rng;                  // 4B
    uint32_t score;                // 4B
    int32_t  ep_return_milli;      // 4B
    uint16_t tick;                 // 2B
    uint16_t max_ticks;            // 2B
    uint8_t  regime;               // 1B  0=calm, 1=bull, 2=bear, 3=crash
    uint8_t  scenario;             // 1B
    uint8_t  active_scen;          // 1B
    uint8_t  terminal;             // 1B
    uint8_t  won;                  // 1B
    uint8_t  pad[139];             // Exact 256 bytes (16 * 16)!
} CLobState;

CLOB_HD uint32_t clob_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int clob_scen_from_name(const char* name) {
    if (!name || !name[0]) return CLOB_SCEN_MARKET_MAKING;
    if (strcmp(name, "market_making") == 0 || strcmp(name, "mm") == 0) return CLOB_SCEN_MARKET_MAKING;
    if (strcmp(name, "optimal_exec") == 0 || strcmp(name, "exec") == 0) return CLOB_SCEN_OPTIMAL_EXEC;
    if (strcmp(name, "flash_crash") == 0 || strcmp(name, "crash") == 0) return CLOB_SCEN_FLASH_CRASH;
    if (strcmp(name, "multi_regime") == 0 || strcmp(name, "regime") == 0) return CLOB_SCEN_MULTI_REGIME;
    if (strcmp(name, "all") == 0) return CLOB_SCEN_ALL;
    return CLOB_SCEN_MARKET_MAKING;
}

#endif // CLOB_TYPES_H
