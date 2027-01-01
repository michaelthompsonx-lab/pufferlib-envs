#ifndef CMP_TYPES_H
#define CMP_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CMP_HD __host__ __device__ __forceinline__
#else
#define CMP_HD static inline
#endif

#define CMP_W            11
#define CMP_H            11
#define CMP_CELLS        121
#define CMP_MAX_AGENTS   4
#define CMP_NUM_ACTIONS  7    /* 0=STAY, 1=N, 2=S, 3=E, 4=W, 5=CLEAN/CLAIM, 6=ZAP */
#define CMP_OBS_SIZE     192
#define CMP_NUM_SCENS    4
#define CMP_SCEN_ALL     -1
#define CMP_MAX_TICKS    300

/* Tile Types */
#define CMP_T_EMPTY      0
#define CMP_T_WALL       1
#define CMP_T_APPLE      2
#define CMP_T_APPLE_SEED 3   /* Empty orchard soil that can regrow apples */
#define CMP_T_RIVER      4   /* Clean river water */
#define CMP_T_WASTE      5   /* Polluted river cell */
#define CMP_T_RESOURCE   6   /* Claimable territory node */
#define CMP_T_DOOR       7   /* Narrow doorway in Commons */

/* Background Bot Social Archetypes (Melting Pot evaluation populations!) */
#define CMP_BOT_LEARNER      0
#define CMP_BOT_COOPERATOR   1  /* Cleans river / harvests sustainably / respects territory */
#define CMP_BOT_FREERIDER    2  /* Never cleans / greedily over-harvests / steals territory */
#define CMP_BOT_RECIPROCATOR 3  /* Cooperates unless zapped or river/orchard abused, then punishes */

enum CMPScenId {
    CMP_SCEN_CLEANUP   = 0,  /* Public goods: clean polluted river so orchard grows apples */
    CMP_SCEN_HARVEST   = 1,  /* Tragedy of the commons: apples regrow only near remaining apples */
    CMP_SCEN_COMMONS   = 2,  /* Gated partnership orchards: defend & sustainably share rooms */
    CMP_SCEN_TERRITORY = 3   /* Territorial claiming & resource defense with painting/zapping */
};

/* Compact POD state (288 bytes, 16-byte aligned!) */
typedef struct {
    uint8_t  tiles[CMP_CELLS];        /* 121 B */
    uint8_t  owner[CMP_CELLS];        /* 121 B: 0=unclaimed, 1..4=agent+1 */
    uint8_t  ax[CMP_MAX_AGENTS];      /* 4 B */
    uint8_t  ay[CMP_MAX_AGENTS];      /* 4 B */
    uint8_t  adir[CMP_MAX_AGENTS];    /* 4 B: 0=N,1=S,2=E,3=W */
    uint8_t  afrozen[CMP_MAX_AGENTS]; /* 4 B: zap freeze ticks remaining */
    uint8_t  atype[CMP_MAX_AGENTS];   /* 4 B: bot social archetype */
    uint8_t  scen_id;                 /* 1 B */
    uint8_t  terminal;                /* 1 B */
    uint16_t tick;                    /* 2 B */
    uint16_t max_ticks;               /* 2 B */
    uint16_t apples_eaten;            /* 2 B: learner apples / territory ticks */
    uint16_t waste_cleaned;           /* 2 B */
    uint16_t zaps_landed;             /* 2 B */
    uint16_t total_group_apples;      /* 2 B: social welfare metric */
    uint32_t rng;                     /* 4 B */
    int32_t  ep_return_milli;         /* 4 B: exact integer millipoints */
    uint32_t pad[1];                  /* Total = 288 bytes (18 * 16) */
} CMeltingPotState;

CMP_HD int cmp_dx(int dir) { return (dir == 2) ? 1 : ((dir == 3) ? -1 : 0); }
CMP_HD int cmp_dy(int dir) { return (dir == 1) ? 1 : ((dir == 0) ? -1 : 0); }

CMP_HD uint32_t cmp_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline const char* cmp_scen_name(int id) {
    static const char* names[CMP_NUM_SCENS] = {
        "cleanup", "harvest", "commons", "territory"
    };
    if (id == CMP_SCEN_ALL) return "all";
    if (id < 0 || id >= CMP_NUM_SCENS) return "cleanup";
    return names[id];
}

static inline int cmp_scen_from_name(const char* name) {
    if (!name || !name[0]) return CMP_SCEN_CLEANUP;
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
    if (strncmp(s, "meltingpot_", 11) == 0) s += 11;
    if (strncmp(s, "mp_", 3) == 0) s += 3;
    if (strcmp(s, "all") == 0) return CMP_SCEN_ALL;
    if (strcmp(s, "clean_up") == 0) return CMP_SCEN_CLEANUP;
    if (strcmp(s, "commons_harvest") == 0) return CMP_SCEN_COMMONS;
    if (strcmp(s, "territory_rooms") == 0) return CMP_SCEN_TERRITORY;
    for (int i = 0; i < CMP_NUM_SCENS; i++) {
        if (strcmp(s, cmp_scen_name(i)) == 0) return i;
    }
    return CMP_SCEN_CLEANUP;
}

#endif /* CMP_TYPES_H */
