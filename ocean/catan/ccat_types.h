#ifndef CCAT_TYPES_H
#define CCAT_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CCAT_HD __host__ __device__ static inline
#define CCAT_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CCAT_HD static inline
#define CCAT_HD_NOINLINE static inline
#endif

// Settlers of Catan (Catanatron-inspired Pure-C/CUDA Board Strategy Engine)
// 19-hex Catan island modeled with 24 prime buildable settlement/city intersections
// (each touching 2..3 hexes with authentic dice numbers 2..12 & 5 resources: Wood, Brick, Sheep, Wheat, Ore),
// Road network, Robber on 7, 4:1 bank & 2:1 port trading, Dev Cards (Knight/VP/RoadBuild/Monopoly),
// Longest Road (+2 VP), Largest Army (+2 VP), and 10 VP win condition!
#define CCAT_HEXES       19
#define CCAT_NODES       24
#define CCAT_RESOURCES   5   // 0=Wood, 1=Brick, 2=Sheep, 3=Wheat, 4=Ore
#define CCAT_OBS_SIZE    192
#define CCAT_NUM_ACTIONS 36  // 0..23: Build/Upgrade node v, 24: Build Road, 25: Buy DevCard, 26: Play Knight, 27..31: Bank Trade->res r, 32..34: Move Robber, 35: End Turn
#define CCAT_MAX_TURNS   120

enum CCatScenario {
    CCAT_SCEN_STANDARD_2P = 0, // Classic 1v1 Catan to 10 VP
    CCAT_SCEN_STANDARD_4P = 1, // Crowded 4-player island competition (3 AI opponents)
    CCAT_SCEN_FAST_CITIES = 2, // High-ore/wheat economy racing to Cities & Dev Cards
    CCAT_SCEN_RICH_PORTS  = 3, // 2:1 port trading & Longest Road race
    CCAT_SCEN_ALL         = 4
};

// Full Per-Environment Settlers of Catan POD State (272 bytes exact, 16-byte aligned!)
typedef struct CCatState {
    uint8_t  hex_res[CCAT_HEXES];   // 19B Resource type per hex (0..4, 5=Desert)
    uint8_t  hex_num[CCAT_HEXES];   // 19B Dice number per hex (2..12, 0=Desert)
    uint8_t  node_owner[CCAT_NODES];// 24B 0=empty, 1=P1, 2..4=AI opponents
    uint8_t  node_level[CCAT_NODES];// 24B 0=none, 1=Settlement, 2=City
    uint8_t  res[4][CCAT_RESOURCES];// 20B Resources per player (0..3)
    uint8_t  vp[4];                 // 4B  Victory points per player
    uint8_t  roads[4];              // 4B  Road count per player
    uint8_t  knights[4];            // 4B  Played knights per player
    uint8_t  dev_knight[4];         // 4B  Unplayed knight cards
    uint8_t  dev_vp[4];             // 4B  Hidden VP dev cards
    uint64_t legal_mask;            // 8B  36-bit legal action mask
    uint32_t rng;                   // 4B
    uint32_t score;                 // 4B
    int32_t  ep_return_milli;       // 4B
    uint16_t turn;                  // 2B
    uint16_t max_ticks;             // 2B
    uint8_t  robber_hex;            // 1B
    uint8_t  longest_road_owner;    // 1B  0=none, 1..4=player
    uint8_t  largest_army_owner;    // 1B
    uint8_t  num_players;           // 1B  2 or 4
    uint8_t  last_roll;             // 1B  2..12
    uint8_t  actions_this_turn;     // 1B
    uint8_t  scenario;              // 1B
    uint8_t  active_scen;           // 1B
    uint8_t  terminal;              // 1B
    uint8_t  won;                   // 1B
    uint8_t  pad[104];              // Exact 272 bytes (17 * 16)!
} CCatState;

CCAT_HD uint32_t ccat_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int ccat_scen_from_name(const char* name) {
    if (!name || !name[0]) return CCAT_SCEN_STANDARD_2P;
    if (strcmp(name, "standard_2p") == 0 || strcmp(name, "2p") == 0) return CCAT_SCEN_STANDARD_2P;
    if (strcmp(name, "standard_4p") == 0 || strcmp(name, "4p") == 0) return CCAT_SCEN_STANDARD_4P;
    if (strcmp(name, "fast_cities") == 0 || strcmp(name, "cities") == 0) return CCAT_SCEN_FAST_CITIES;
    if (strcmp(name, "rich_ports") == 0 || strcmp(name, "ports") == 0) return CCAT_SCEN_RICH_PORTS;
    if (strcmp(name, "all") == 0) return CCAT_SCEN_ALL;
    return CCAT_SCEN_STANDARD_2P;
}

#endif // CCAT_TYPES_H
