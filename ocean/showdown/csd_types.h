#ifndef CSD_TYPES_H
#define CSD_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CSD_HD __host__ __device__ static inline
#define CSD_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CSD_HD static inline
#define CSD_HD_NOINLINE static inline
#endif

#define CSD_OBS_SIZE    224
#define CSD_NUM_ACTIONS 10   // 0..3: Moves 0..3, 4..8: Switch to non-active slot, 9: Terastallize + Move 0
#define CSD_MAX_TURNS   120
#define CSD_TEAM_SIZE   6

enum CSdScenario {
    CSD_SCEN_OU_6V6       = 0, // Competitive 6v6 Singles
    CSD_SCEN_VGC_4V4      = 1, // Fast 4v4 Bring-4 Format
    CSD_SCEN_RANDOM       = 2, // Random Battle Teams
    CSD_SCEN_QWILFISH_CUP = 3, // Qwilfish Lead / Hazard Stack Core!
    CSD_SCEN_ALL          = 4
};

// 18 Official Pokemon Types (0..17)
enum CSdType {
    CSD_T_NORMAL=0, CSD_T_FIRE=1, CSD_T_WATER=2, CSD_T_ELECTRIC=3, CSD_T_GRASS=4, CSD_T_ICE=5,
    CSD_T_FIGHT=6, CSD_T_POISON=7, CSD_T_GROUND=8, CSD_T_FLYING=9, CSD_T_PSYCHIC=10, CSD_T_BUG=11,
    CSD_T_ROCK=12, CSD_T_GHOST=13, CSD_T_DRAGON=14, CSD_T_DARK=15, CSD_T_STEEL=16, CSD_T_FAIRY=17,
    CSD_T_NONE=18
};

// Status conditions
enum CSdStatus { CSD_ST_NONE=0, CSD_ST_BURN=1, CSD_ST_PARA=2, CSD_ST_TOXIC=3, CSD_ST_SLEEP=4 };

// Weather
enum CSdWeather { CSD_W_NONE=0, CSD_W_SUN=1, CSD_W_RAIN=2, CSD_W_SAND=3 };

// Species IDs (16 iconic competitive species, including Qwilfish!)
enum CSdSpecies {
    CSD_SP_QWILFISH = 0,   // Water/Poison — Intimidate, Spikes, Waterfall, Poison Jab, Toxic!
    CSD_SP_GARCHOMP = 1,   // Dragon/Ground
    CSD_SP_CORVIKNIGHT = 2,// Flying/Steel
    CSD_SP_HEATRAN = 3,    // Fire/Steel (Flash Fire)
    CSD_SP_TOXAPEX = 4,    // Poison/Water (Regenerator)
    CSD_SP_KINGAMBIT = 5,  // Dark/Steel
    CSD_SP_DRAGAPULT = 6,  // Dragon/Ghost
    CSD_SP_IRONVALIANT = 7,// Fairy/Fighting
    CSD_SP_ZAPDOS = 8,     // Electric/Flying
    CSD_SP_TYRANITAR = 9,  // Rock/Dark (Sand Stream)
    CSD_SP_PELIPPER = 10,  // Water/Flying (Drizzle)
    CSD_SP_RILLABOOM = 11, // Grass
    CSD_SP_GREATTUSK = 12, // Ground/Fighting
    CSD_SP_FLUTTERMANE = 13,// Ghost/Fairy
    CSD_SP_INCINEROAR = 14,// Fire/Dark (Intimidate)
    CSD_SP_LANDORUS = 15,  // Ground/Flying (Intimidate)
    CSD_NUM_SPECIES = 16
};

// Compact per-mon runtime state (16 bytes)
typedef struct CSdMon {
    uint8_t  species;      // 0..15
    uint8_t  tera_type;    // 0..17
    uint8_t  terastallized;// 0/1
    uint8_t  status;       // CSdStatus
    int16_t  hp;
    int16_t  max_hp;
    int8_t   atk_stage;    // -6..+6
    int8_t   def_stage;
    int8_t   spa_stage;
    int8_t   spd_stage;
    int8_t   spe_stage;
    uint8_t  toxic_cnt;
    uint8_t  item_active;  // 1 if item intact (e.g. Focus Sash / Leftovers)
    uint8_t  alive;
} CSdMon;

// Full Per-Environment Pokemon Showdown Battle POD State (288 bytes exact, 16-byte aligned!)
typedef struct CSdState {
    CSdMon   p1[CSD_TEAM_SIZE]; // 96B
    CSdMon   p2[CSD_TEAM_SIZE]; // 96B
    uint32_t rng;               // 196
    uint32_t score;             // 200
    int32_t  ep_return_milli;   // 204
    uint16_t turn;              // 206
    uint16_t max_turns;         // 208
    uint8_t  p1_active;         // 209
    uint8_t  p2_active;         // 210
    uint8_t  p1_tera_used;      // 211
    uint8_t  p2_tera_used;      // 212
    uint8_t  p1_sr;             // 213 Stealth Rock on p1 side
    uint8_t  p2_sr;             // 214 Stealth Rock on p2 side
    uint8_t  p1_spikes;         // 215 0..3 layers on p1 side
    uint8_t  p2_spikes;         // 216 0..3 layers on p2 side
    uint8_t  weather;           // 217
    uint8_t  weather_turns;     // 218
    uint8_t  p1_fainted;        // 219
    uint8_t  p2_fainted;        // 220
    uint8_t  team_len;          // 221 (4 or 6)
    uint8_t  scenario;          // 222
    uint8_t  active_scen;       // 223
    uint8_t  terminal;          // 224
    uint8_t  won;               // 225
    uint8_t  p1_protect_streak; // 226
    uint8_t  p2_protect_streak; // 227
    uint32_t legal_mask;        // 232
    uint8_t  pad[56];           // 288 bytes exact (18 * 16)
} CSdState;

CSD_HD uint32_t csd_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int csd_scen_from_name(const char* name) {
    if (!name || !name[0]) return CSD_SCEN_OU_6V6;
    if (strcmp(name, "ou_6v6") == 0 || strcmp(name, "ou") == 0) return CSD_SCEN_OU_6V6;
    if (strcmp(name, "vgc_4v4") == 0 || strcmp(name, "vgc") == 0) return CSD_SCEN_VGC_4V4;
    if (strcmp(name, "random_battle") == 0 || strcmp(name, "random") == 0) return CSD_SCEN_RANDOM;
    if (strcmp(name, "qwilfish_cup") == 0 || strcmp(name, "qwilfish") == 0) return CSD_SCEN_QWILFISH_CUP;
    if (strcmp(name, "all") == 0) return CSD_SCEN_ALL;
    return CSD_SCEN_OU_6V6;
}

#endif // CSD_TYPES_H
