#ifndef CS_TYPES_H
#define CS_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#ifdef __CUDACC__
#define CS_HD __host__ __device__ __forceinline__
#else
#define CS_HD static inline
#endif

#define CS_MAX_UNITS     10   /* Up to 10 allies vs 10 enemies (MMM, 10v10, 8m_vs_9m, 5v5) */
#define CS_NUM_ACTIONS   16   /* 0=NOOP, 1=STOP, 2=N, 3=S, 4=E, 5=W, 6..15=TARGET 0..9 */
#define CS_OBS_SIZE      160  /* Egocentric unit obs: self(12) + 9 allies*6(54) + 10 enemies*7(70) + mask(16) + meta(8) */
#define CS_NUM_SCENARIOS 6
#define CS_SCEN_ALL      -1
#define CS_MAX_TICKS     200
#define CS_MAP_SIZE      32.0f
#define CS_SIGHT_RANGE   9.0f

/* Actions */
#define CS_ACT_NOOP   0
#define CS_ACT_STOP   1
#define CS_ACT_NORTH  2
#define CS_ACT_SOUTH  3
#define CS_ACT_EAST   4
#define CS_ACT_WEST   5
#define CS_ACT_ATK0   6  /* 6..15: attack enemy (idx = act-6), or for Medivac heal ally (idx = act-6) */

/* Unit Types (exact SMACv2 Terran / Protoss / Zerg archetypes) */
enum CSUnitType {
    CS_U_MARINE    = 0,
    CS_U_MARAUDER  = 1,
    CS_U_MEDIVAC   = 2,
    CS_U_STALKER   = 3,
    CS_U_ZEALOT    = 4,
    CS_U_COLOSSUS  = 5,
    CS_U_ZERGLING  = 6,
    CS_U_BANELING  = 7,
    CS_U_HYDRALISK = 8,
    CS_NUM_UTYPES  = 9
};

enum CSScenarioId {
    CS_SCEN_TERRAN_5V5  = 0,
    CS_SCEN_PROTOSS_5V5 = 1,
    CS_SCEN_ZERG_5V5    = 2,
    CS_SCEN_MMM         = 3, /* 1 Medivac + 2 Marauders + 7 Marines vs mirror */
    CS_SCEN_8M_VS_9M    = 4, /* Classic asymmetric 8 Marines vs 9 Marines */
    CS_SCEN_TERRAN_10V10= 5  /* Procedural 10v10 Terran */
};

typedef struct {
    float max_hp;
    float max_shield;
    float armor;
    float dmg;
    float bonus_armored;
    float range;
    float speed;
    float splash_r;
    uint8_t cooldown;
    uint8_t is_armored;
    uint8_t is_healer;
    uint8_t is_suicide;
} CSUnitStats;

/* Compact unit record (24 bytes) */
typedef struct {
    float   x, y;
    float   hp;
    float   shield;
    uint8_t type;
    uint8_t alive;
    uint8_t cd;             /* Attack cooldown ticks remaining */
    uint8_t hit_timer;      /* Ticks since last damage (Protoss shield regen after 10) */
    uint8_t pending_act;    /* Queued action for simultaneous tick resolution */
    uint8_t pad[3];
} CSUnit;

/* Compact POD battle state (544 bytes, 16-byte aligned!) */
typedef struct {
    CSUnit   ally[CS_MAX_UNITS];   /* 240 B */
    CSUnit   enemy[CS_MAX_UNITS];  /* 240 B */
    uint32_t rng;
    uint32_t legal_mask;
    float    ep_return;
    float    tick_reward_accum;    /* Team reward accumulated on simultaneous physics tick */
    float    total_enemy_hp0;      /* Initial enemy HP+shield sum for reward normalization */
    int16_t  tick;                 /* Simulation ticks elapsed */
    int16_t  decision_steps;       /* Total decentralized agent decisions */
    uint8_t  n_allies;
    uint8_t  n_enemies;
    uint8_t  cur_ally;             /* Active ally index (0..n_allies-1) for decentralized CTDE */
    uint8_t  scen_id;
    uint8_t  terminal;
    uint8_t  battle_won;
    uint8_t  allies_alive;
    uint8_t  enemies_alive;
    uint32_t pad[8];
} CSmacState;

CS_HD CSUnitStats cs_unit_stats(uint8_t type) {
    /* Exact SMACv2 balance parameters */
    CSUnitStats s;
    switch (type) {
        case CS_U_MARINE:    { CSUnitStats t = {  45.f,   0.f, 0.f,  6.f,  0.f, 6.0f, 0.85f, 0.0f,  5, 0, 0, 0 }; s = t; break; }
        case CS_U_MARAUDER:  { CSUnitStats t = { 125.f,   0.f, 1.f, 10.f, 10.f, 6.0f, 0.85f, 0.0f,  9, 1, 0, 0 }; s = t; break; }
        case CS_U_MEDIVAC:   { CSUnitStats t = { 150.f,   0.f, 1.f,  6.f,  0.f, 4.5f, 1.05f, 0.0f,  2, 1, 1, 0 }; s = t; break; }
        case CS_U_STALKER:   { CSUnitStats t = {  80.f,  80.f, 1.f, 13.f,  5.f, 6.0f, 1.05f, 0.0f,  9, 1, 0, 0 }; s = t; break; }
        case CS_U_ZEALOT:    { CSUnitStats t = { 100.f,  50.f, 1.f, 16.f,  0.f, 1.4f, 0.90f, 0.0f,  7, 0, 0, 0 }; s = t; break; }
        case CS_U_COLOSSUS:  { CSUnitStats t = { 200.f, 150.f, 1.f, 20.f,  0.f, 7.0f, 0.70f, 1.8f, 11, 1, 0, 0 }; s = t; break; }
        case CS_U_ZERGLING:  { CSUnitStats t = {  35.f,   0.f, 0.f,  5.f,  0.f, 1.3f, 1.25f, 0.0f,  4, 0, 0, 0 }; s = t; break; }
        case CS_U_BANELING:  { CSUnitStats t = {  30.f,   0.f, 0.f, 20.f,  0.f, 1.5f, 1.15f, 2.2f,  1, 0, 0, 1 }; s = t; break; }
        case CS_U_HYDRALISK: { CSUnitStats t = {  80.f,   0.f, 0.f, 12.f,  0.f, 5.5f, 0.85f, 0.0f,  5, 0, 0, 0 }; s = t; break; }
        default:             { CSUnitStats t = {  45.f,   0.f, 0.f,  6.f,  0.f, 6.0f, 0.85f, 0.0f,  5, 0, 0, 0 }; s = t; break; }
    }
    return s;
}

CS_HD int cs_ctz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffs(x) - 1) : 32;
#else
    return x ? __builtin_ctz(x) : 32;
#endif
}

CS_HD uint32_t cs_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CS_HD float cs_randf(uint32_t* rng) {
    return (float)(cs_xorshift32(rng) >> 8) * (1.0f / 16777216.0f);
}

CS_HD float cs_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline const char* cs_scen_name(int id) {
    static const char* names[CS_NUM_SCENARIOS] = {
        "terran_5v5", "protoss_5v5", "zerg_5v5", "mmm", "8m_vs_9m", "terran_10v10"
    };
    if (id == CS_SCEN_ALL) return "all";
    if (id < 0 || id >= CS_NUM_SCENARIOS) return "terran_5v5";
    return names[id];
}

static inline int cs_scen_from_name(const char* name) {
    if (!name || !name[0]) return CS_SCEN_TERRAN_5V5;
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
    if (strncmp(s, "smac_", 5) == 0) s += 5;
    if (strcmp(s, "all") == 0) return CS_SCEN_ALL;
    for (int i = 0; i < CS_NUM_SCENARIOS; i++) {
        if (strcmp(s, cs_scen_name(i)) == 0) return i;
    }
    return CS_SCEN_TERRAN_5V5;
}

#endif /* CS_TYPES_H */
