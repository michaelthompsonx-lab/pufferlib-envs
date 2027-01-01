#ifndef CPG_TYPES_H
#define CPG_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CPG_HD __host__ __device__ static inline
#else
#define CPG_HD static inline
#endif

#define CPG_W            13
#define CPG_H            13
#define CPG_CELLS        169
#define CPG_MAX_ENTS     12
#define CPG_NUM_ACTIONS  15   /* Official Procgen 15 discrete actions (3x3 dirs + 6 special/fire/jump) */
#define CPG_OBS_SIZE     192
#define CPG_NUM_GAMES    16
#define CPG_GAME_ALL     -1
#define CPG_MAX_TICKS    300
#define CPG_FP           16   /* Fixed-point scale: 1 tile = 16 units (100% integer -> bit-exact!) */

/* Grid Tile Types */
#define CPG_T_EMPTY   0
#define CPG_T_WALL    1
#define CPG_T_HAZARD  2  /* Lava / Spikes / River */
#define CPG_T_GOAL    3  /* Coin / Cheese / Gem / Carrot / Exit */
#define CPG_T_DIRT    4  /* Diggable dirt (Miner) / Orb (Chaser) */
#define CPG_T_KEY_R   5
#define CPG_T_KEY_G   6
#define CPG_T_DOOR_R  7
#define CPG_T_DOOR_G  8
#define CPG_T_PLAT    9  /* One-way platform (Climber/CoinRun) */

/* Entity Types */
#define CPG_E_NONE     0
#define CPG_E_ENEMY    1
#define CPG_E_BULLET_P 2  /* Player projectile */
#define CPG_E_BULLET_E 3  /* Enemy projectile */
#define CPG_E_GOOD     4  /* Fruit / Diamond / Star / Small fish / Log / Powerup */
#define CPG_E_BAD      5  /* Junk / Boulder / Car / Big fish / Friendly ship / Saw */
#define CPG_E_BOSS     6

enum CPGGameId {
    CPG_COINRUN   = 0,
    CPG_STARPILOT = 1,
    CPG_CAVEFLYER = 2,
    CPG_DODGEBALL = 3,
    CPG_FRUITBOT  = 4,
    CPG_CHASER    = 5,
    CPG_MINER     = 6,
    CPG_JUMPER    = 7,
    CPG_LEAPER    = 8,
    CPG_MAZE      = 9,
    CPG_BIGFISH   = 10,
    CPG_HEIST     = 11,
    CPG_CLIMBER   = 12,
    CPG_PLUNDER   = 13,
    CPG_NINJA     = 14,
    CPG_BOSSFIGHT = 15
};

/* Compact Entity (12 bytes) */
typedef struct {
    int16_t x, y;     /* Fixed-point [0 .. 13*16] */
    int16_t vx, vy;
    uint8_t type;
    uint8_t hp;
    uint8_t aux;      /* Size / patrol dir / shielded flag */
    uint8_t alive;
} CPGEnt;

/* Compact POD State (368 bytes, 16-byte aligned!) */
typedef struct {
    uint8_t  grid[CPG_CELLS];      /* 169 B: 13x13 procedural tile map */
    uint8_t  game_id;
    uint8_t  terminal;
    uint8_t  won;
    uint8_t  keys_mask;            /* Bit 0=Red, Bit 1=Green */
    uint8_t  player_hp;
    uint8_t  player_size;          /* BigFish size / Climber stars / Miner diamonds */
    uint8_t  grounded;
    uint8_t  fire_cd;
    uint8_t  jump_left;            /* Double jump counter */
    uint8_t  invuln;
    uint8_t  boss_phase;
    int16_t  px, py;               /* Player fixed-point pos */
    int16_t  pvx, pvy;             /* Player velocity */
    int8_t   face_x, face_y;       /* Last aim dir (-1, 0, +1) */
    uint16_t tick;
    uint16_t max_ticks;
    uint16_t score_pts;
    uint16_t goal_needed;          /* Orbs / enemies / diamonds needed */
    CPGEnt   ents[CPG_MAX_ENTS];   /* 144 B */
    uint32_t rng;
    int32_t  ep_return_milli;
    uint32_t pad[8];               /* 384 bytes, 16-byte aligned */
} CProcgenState;

CPG_HD uint32_t cpg_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CPG_HD int cpg_clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
CPG_HD int cpg_abs(int v) { return v < 0 ? -v : v; }

static inline const char* cpg_game_name(int id) {
    static const char* names[CPG_NUM_GAMES] = {
        "coinrun", "starpilot", "caveflyer", "dodgeball",
        "fruitbot", "chaser", "miner", "jumper",
        "leaper", "maze", "bigfish", "heist",
        "climber", "plunder", "ninja", "bossfight"
    };
    if (id == CPG_GAME_ALL) return "all";
    if (id < 0 || id >= CPG_NUM_GAMES) return "coinrun";
    return names[id];
}

static inline int cpg_game_from_name(const char* name) {
    if (!name || !name[0]) return CPG_COINRUN;
    char buf[64];
    int n = 0;
    for (int i = 0; name[i] && n < 62; i++) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c == '-') c = '_';
        buf[n++] = c;
    }
    buf[n] = '\0';
    const char* s = buf;
    if (strncmp(s, "procgen_", 8) == 0) s += 8;
    if (strcmp(s, "all") == 0) return CPG_GAME_ALL;
    for (int i = 0; i < CPG_NUM_GAMES; i++) {
        if (strcmp(s, cpg_game_name(i)) == 0) return i;
    }
    return CPG_COINRUN;
}

#endif /* CPG_TYPES_H */
