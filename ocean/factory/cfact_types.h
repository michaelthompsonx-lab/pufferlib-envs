#ifndef CFACT_TYPES_H
#define CFACT_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CFACT_HD __host__ __device__ static inline
#define CFACT_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CFACT_HD static inline
#define CFACT_HD_NOINLINE static inline
#endif

// Grid dimensions: 10 x 10 = 100 tiles
#define CFACT_W 10
#define CFACT_H 10
#define CFACT_CELLS (CFACT_W * CFACT_H)

// RL Interface constants
#define CFACT_OBS_SIZE    224
#define CFACT_NUM_ACTIONS 20
#define CFACT_MAX_TICKS   300

// Scenarios
enum CFactScenario {
    CFACT_SCEN_IRON_SMELTING   = 0, // Mine Iron Ore -> Smelt Iron Plates -> Deliver to Lab
    CFACT_SCEN_GEAR_AUTOMATION = 1, // Iron + Copper -> Gears -> Red Science Packs
    CFACT_SCEN_GREEN_SCIENCE   = 2, // Full Iron + Copper + Coal -> Cables + Circuits + Gears -> Green Science
    CFACT_SCEN_ROCKET_PART     = 3, // High-throughput Steel + Circuits + Science factory
    CFACT_SCEN_ALL             = 4  // Multi-task cycling all 4 scenarios
};

// Terrain tile types
enum CFactTerrain {
    CFACT_TER_EMPTY      = 0,
    CFACT_TER_IRON_ORE   = 1,
    CFACT_TER_COPPER_ORE = 2,
    CFACT_TER_COAL_ORE   = 3,
    CFACT_TER_LAB_SINK   = 4,
    CFACT_TER_ROCK       = 5
};

// Placeable factory entities
enum CFactEntity {
    CFACT_ENT_NONE       = 0,
    CFACT_ENT_MINER      = 1, // Electric/Burner Mining Drill (on ore)
    CFACT_ENT_FURNACE    = 2, // Stone/Steel Furnace (ore -> plate, plate -> steel)
    CFACT_ENT_ASM_GEAR   = 3, // Assembling Machine: 2 Iron Plate -> 1 Gear
    CFACT_ENT_ASM_CABLE  = 4, // Assembling Machine: 1 Copper Plate -> 2 Cable
    CFACT_ENT_ASM_CIRC   = 5, // Assembling Machine: 1 Iron Plate + 2 Cable -> 1 Circuit
    CFACT_ENT_ASM_RED    = 6, // Assembling Machine: 1 Copper Plate + 1 Gear -> 1 Red Science
    CFACT_ENT_ASM_GREEN  = 7, // Assembling Machine: 1 Gear + 1 Circuit -> 1 Green Science
    CFACT_ENT_BELT       = 8, // Transport Belt (moves items in dir)
    CFACT_ENT_INSERTER   = 9, // Inserter (moves item from behind to front)
    CFACT_ENT_POWER      = 10 // Boiler + Steam Engine (generates power, coal boosts 2x)
};

// Item IDs (4 bits: 0..11)
enum CFactItem {
    CFACT_IT_NONE         = 0,
    CFACT_IT_COAL         = 1,
    CFACT_IT_IRON_ORE     = 2,
    CFACT_IT_COPPER_ORE   = 3,
    CFACT_IT_IRON_PLATE   = 4,
    CFACT_IT_COPPER_PLATE = 5,
    CFACT_IT_GEAR         = 6,
    CFACT_IT_CABLE        = 7,
    CFACT_IT_CIRCUIT      = 8,
    CFACT_IT_RED_SCI      = 9,
    CFACT_IT_GREEN_SCI    = 10,
    CFACT_IT_STEEL        = 11,
    CFACT_NUM_ITEMS       = 12
};

// Directions: 0=N(0,-1), 1=E(+1,0), 2=S(0,+1), 3=W(-1,0)
#define CFACT_DIR_N 0
#define CFACT_DIR_E 1
#define CFACT_DIR_S 2
#define CFACT_DIR_W 3

// Packing helpers for ent_meta[cell]:
//   bits 0..1: dir (0..3)
//   bits 2..5: output/belt item_id (0..11)
//   bits 6..7: craft timer (0..3)
CFACT_HD uint8_t cfact_pack_meta(uint8_t dir, uint8_t item, uint8_t prog) {
    return (uint8_t)((dir & 3u) | ((item & 0x0Fu) << 2) | ((prog & 3u) << 6));
}
CFACT_HD uint8_t cfact_meta_dir(uint8_t m)  { return m & 3u; }
CFACT_HD uint8_t cfact_meta_item(uint8_t m) { return (m >> 2) & 0x0Fu; }
CFACT_HD uint8_t cfact_meta_prog(uint8_t m) { return (m >> 6) & 3u; }

// Packing helpers for in_buf[cell]:
//   bits 0..3: input slot A count (0..15)
//   bits 4..7: input slot B count (0..15)
CFACT_HD uint8_t cfact_buf_a(uint8_t b) { return b & 0x0Fu; }
CFACT_HD uint8_t cfact_buf_b(uint8_t b) { return (b >> 4) & 0x0Fu; }
CFACT_HD uint8_t cfact_pack_buf(uint8_t a, uint8_t b) {
    if (a > 15) a = 15;
    if (b > 15) b = 15;
    return (uint8_t)(a | (b << 4));
}

// Actions (20 discrete Factorio engineer commands)
enum CFactAction {
    CFACT_ACT_MOVE_N      = 0,
    CFACT_ACT_MOVE_E      = 1,
    CFACT_ACT_MOVE_S      = 2,
    CFACT_ACT_MOVE_W      = 3,
    CFACT_ACT_ROTATE      = 4,
    CFACT_ACT_PLACE_BELT  = 5,
    CFACT_ACT_PLACE_INS   = 6,
    CFACT_ACT_PLACE_MINER = 7,
    CFACT_ACT_PLACE_FURN  = 8,
    CFACT_ACT_PLACE_GEAR  = 9,
    CFACT_ACT_PLACE_CABLE = 10,
    CFACT_ACT_PLACE_CIRC  = 11,
    CFACT_ACT_PLACE_RED   = 12,
    CFACT_ACT_PLACE_GREEN = 13,
    CFACT_ACT_PLACE_POWER = 14,
    CFACT_ACT_MINE_DECON  = 15,
    CFACT_ACT_CRAFT_FEED  = 16,
    CFACT_ACT_JUMP_ORE    = 17,
    CFACT_ACT_JUMP_LAB    = 18,
    CFACT_ACT_WAIT_RUN    = 19
};

// Full Per-Environment Factorio Logistics POD State (512 bytes exact, 16-byte aligned!)
typedef struct CFactState {
    uint8_t  terrain[CFACT_CELLS];    // 0..99   (100B)
    uint8_t  ent_type[CFACT_CELLS];   // 100..199 (100B)
    uint8_t  ent_meta[CFACT_CELLS];   // 200..299 (100B)
    uint8_t  in_buf[CFACT_CELLS];     // 300..399 (100B)
    uint16_t delivered[CFACT_NUM_ITEMS]; // 400..423 (24B) delivered to LAB_SINK
    uint16_t produced[CFACT_NUM_ITEMS];  // 424..447 (24B) total crafted/mined
    uint8_t  inv[CFACT_NUM_ITEMS];       // 448..459 (12B) engineer pocket inventory (0..255)
    uint32_t rng;                        // 460..463 (4B)
    uint32_t milestones;                 // 464..467 (4B) one-time structural/craft milestone bits
    uint32_t score;                      // 468..471 (4B)
    int32_t  ep_return_milli;            // 472..475 (4B)
    uint16_t tick;                       // 476..477 (2B)
    uint16_t max_ticks;                  // 478..479 (2B)
    uint16_t sim_ticks;                  // 480..481 (2B)
    uint16_t power_gen;                  // 482..483 (2B) kW
    uint16_t power_dem;                  // 484..485 (2B) kW
    uint8_t  cx;                         // 486
    uint8_t  cy;                         // 487
    uint8_t  cdir;                       // 488
    uint8_t  scenario;                   // 489
    uint8_t  active_scen;                // 490
    uint8_t  terminal;                   // 491
    uint8_t  won;                        // 492
    uint8_t  lab_x;                      // 493
    uint8_t  lab_y;                      // 494
    uint8_t  iron_x;                     // 495
    uint8_t  iron_y;                     // 496
    uint8_t  copper_x;                   // 497
    uint8_t  copper_y;                   // 498
    uint8_t  coal_x;                     // 499
    uint8_t  coal_y;                     // 500
    uint8_t  ore_jump_idx;               // 501
    uint8_t  pad[10];                    // 502..511 -> Exact 512 bytes (32 * 16)!
} CFactState;

CFACT_HD uint32_t cfact_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CFACT_HD int cfact_dx(uint8_t dir) {
    return (dir == CFACT_DIR_E) ? 1 : (dir == CFACT_DIR_W ? -1 : 0);
}

CFACT_HD int cfact_dy(uint8_t dir) {
    return (dir == CFACT_DIR_S) ? 1 : (dir == CFACT_DIR_N ? -1 : 0);
}

CFACT_HD int cfact_in_bounds(int x, int y) {
    return x >= 0 && x < CFACT_W && y >= 0 && y < CFACT_H;
}

static inline int cfact_scen_from_name(const char* name) {
    if (!name || !name[0]) return CFACT_SCEN_GEAR_AUTOMATION;
    if (strcmp(name, "iron_smelting") == 0 || strcmp(name, "iron") == 0) return CFACT_SCEN_IRON_SMELTING;
    if (strcmp(name, "gear_automation") == 0 || strcmp(name, "gears") == 0 || strcmp(name, "red_science") == 0) return CFACT_SCEN_GEAR_AUTOMATION;
    if (strcmp(name, "green_science") == 0 || strcmp(name, "green") == 0) return CFACT_SCEN_GREEN_SCIENCE;
    if (strcmp(name, "rocket_part") == 0 || strcmp(name, "rocket") == 0) return CFACT_SCEN_ROCKET_PART;
    if (strcmp(name, "all") == 0) return CFACT_SCEN_ALL;
    return CFACT_SCEN_GEAR_AUTOMATION;
}

#endif // CFACT_TYPES_H
