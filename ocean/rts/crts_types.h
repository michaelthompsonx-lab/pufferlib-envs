#ifndef CRTS_TYPES_H
#define CRTS_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CRTS_HD __host__ __device__ static inline
#else
#define CRTS_HD static inline
#endif

#define CRTS_G           8
#define CRTS_CELLS       64
#define CRTS_MAX_UNITS   24
#define CRTS_NUM_ACTIONS 16   /* 0=Wait, 1..4=Move N/S/E/W, 5=Harvest/Return, 6=AttackNearest, 7=BuildBarracks, 8=TrainWorker, 9=TrainLight, 10=TrainHeavy, 11=TrainRanged, 12..15=AttackMove N/S/E/W */
#define CRTS_OBS_SIZE    224
#define CRTS_NUM_SCENS   4
#define CRTS_SCEN_ALL    -1
#define CRTS_MAX_TICKS   300

/* Unit Types */
#define CRTS_U_BASE      1
#define CRTS_U_BARRACKS  2
#define CRTS_U_WORKER    3
#define CRTS_U_LIGHT     4
#define CRTS_U_HEAVY     5
#define CRTS_U_RANGED    6

enum CRtsScenId {
    CRTS_SCEN_BASES_WORKERS = 0, /* Classic MicroRTS basesWorkers8x8: full economy + barracks + army */
    CRTS_SCEN_COMBAT_RUSH   = 1, /* Mid-game mixed army + production tactical battle */
    CRTS_SCEN_FOG_SKIRMISH  = 2, /* Full RTS with 64-bit Fog of War scouting */
    CRTS_SCEN_LUX_HARVEST   = 3  /* Lux AI central crystal race & territory control */
};

/* Compact Unit Struct (8 bytes) */
typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t hp;
    uint8_t type;    /* 1..6 */
    uint8_t team;    /* 0=Learner, 1=AI */
    uint8_t carry;   /* Worker carried crystals (0..1) */
    uint8_t cd;      /* Action cooldown */
    uint8_t alive;
} CRtsUnit;

/* Compact POD State (304 bytes, 16-byte aligned!) */
typedef struct {
    CRtsUnit units[CRTS_MAX_UNITS]; /* 192 B */
    uint8_t  res[CRTS_CELLS];       /* 64 B: remaining crystal resources per tile */
    uint64_t vis_mask;              /* 8 B: 64-bit Fog of War bitboard for Team 0 */
    uint16_t crystals[2];           /* 4 B: banked resources per team */
    uint16_t tick;                  /* 2 B */
    uint16_t max_ticks;             /* 2 B */
    uint8_t  scen_id;
    uint8_t  fog_enabled;
    uint8_t  cur_unit;              /* Currently active Team-0 unit index (0..23) */
    uint8_t  terminal;
    uint8_t  won;
    uint8_t  units_killed;
    uint8_t  harvested_total;
    uint8_t  pad0;
    uint32_t rng;
    uint32_t legal_mask;
    int32_t  ep_return_milli;
    uint32_t pad[3];                /* 192+64+8+4+4+8+12+12 = 304 bytes exact! */
} CRtsState;

CRTS_HD uint32_t crts_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CRTS_HD int crts_ctz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffs(x) - 1) : 32;
#else
    return x ? __builtin_ctz(x) : 32;
#endif
}

CRTS_HD int crts_dx(int d) { return (d == 2) ? 1 : ((d == 3) ? -1 : 0); }
CRTS_HD int crts_dy(int d) { return (d == 1) ? 1 : ((d == 0) ? -1 : 0); }

static inline const char* crts_scen_name(int id) {
    static const char* names[CRTS_NUM_SCENS] = {
        "bases_workers", "combat_rush", "fog_skirmish", "lux_harvest"
    };
    if (id == CRTS_SCEN_ALL) return "all";
    if (id < 0 || id >= CRTS_NUM_SCENS) return "bases_workers";
    return names[id];
}

static inline int crts_scen_from_name(const char* name) {
    if (!name || !name[0]) return CRTS_SCEN_BASES_WORKERS;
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
    if (strncmp(s, "rts_", 4) == 0) s += 4;
    if (strncmp(s, "microrts_", 9) == 0) s += 9;
    if (strncmp(s, "lux_", 4) == 0 && strcmp(s, "lux_harvest") != 0) s += 4;
    if (strcmp(s, "all") == 0) return CRTS_SCEN_ALL;
    if (strcmp(s, "microrts") == 0 || strcmp(s, "bases") == 0) return CRTS_SCEN_BASES_WORKERS;
    if (strcmp(s, "rush") == 0) return CRTS_SCEN_COMBAT_RUSH;
    if (strcmp(s, "fog") == 0) return CRTS_SCEN_FOG_SKIRMISH;
    if (strcmp(s, "lux") == 0 || strcmp(s, "harvest") == 0) return CRTS_SCEN_LUX_HARVEST;
    for (int i = 0; i < CRTS_NUM_SCENS; i++) {
        if (strcmp(s, crts_scen_name(i)) == 0) return i;
    }
    return CRTS_SCEN_BASES_WORKERS;
}

#endif /* CRTS_TYPES_H */
