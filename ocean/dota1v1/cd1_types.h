#ifndef CD1_TYPES_H
#define CD1_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CD1_HD __host__ __device__ __forceinline__
#else
#define CD1_HD static inline
#endif

#define CD1_NUM_ACTIONS  16   /* 0..7=8-way move, 8=LH creep, 9=Deny creep, 10=Atk Hero, 11=Atk Tower, 12..14=Raze S/M/L, 15=Requiem/Heal */
#define CD1_OBS_SIZE     192
#define CD1_MAX_CREEPS   16   /* 8 Radiant + 8 Dire active lane creeps */
#define CD1_NUM_SCENS    4
#define CD1_SCEN_ALL     -1
#define CD1_MAX_TICKS    1200 /* 300s @ 4 ticks/sec (0.25s per tick) */

/* Arena geometry in integer Dota units:
 *   x in [-1600, +1600] along mid lane (Radiant left = -, Dire right = +)
 *   y in [-600, +600] perpendicular to lane
 *   River: |x| <= 220 (low ground -> 25% uphill miss chance shooting onto high ground!)
 *   Radiant T1 Tower: (-1200, 0), Dire T1 Tower: (+1200, 0)
 *   Fountain / Respawn: (-1550, 0) / (+1550, 0)
 */
#define CD1_X_MIN        -1600
#define CD1_X_MAX         1600
#define CD1_Y_MIN         -600
#define CD1_Y_MAX          600
#define CD1_RIVER_HALF     220
#define CD1_TOWER_X       1200
#define CD1_TOWER_MAX_HP  1800
#define CD1_TOWER_RANGE    700
#define CD1_TOWER_DMG      110
#define CD1_HERO_RANGE     500
#define CD1_HERO_SPEED      78  /* 312 units/sec -> 78 units per 0.25s tick */

enum CD1ScenId {
    CD1_SCEN_SF_EASY     = 0,  /* 1v1 Shadow Fiend vs Novice bot (curriculum) */
    CD1_SCEN_SF_STANDARD = 1,  /* 1v1 Shadow Fiend vs Tactical bot (LH/Deny/Raze/Kite) */
    CD1_SCEN_SF_HARD     = 2,  /* 1v1 Shadow Fiend vs Aggressive Pro bot (Triple-Raze + Runes) */
    CD1_SCEN_SF_LASTHIT  = 3   /* Pure Last-Hit & Deny Mid-Lane Farming Challenge (720 ticks) */
};

/* Compact Hero Struct (48 bytes) */
typedef struct {
    int16_t  x, y;            /* Position in Dota units */
    int16_t  hp, max_hp;
    int16_t  mp, max_mp;
    int16_t  gold;
    int16_t  xp;
    int16_t  facing_x;        /* Facing unit vector * 100 (-100..100) */
    int16_t  facing_y;
    uint8_t  level;           /* 1..12 */
    uint8_t  souls;           /* Necromastery souls: 0..20 (+2 dmg/soul!) */
    uint8_t  kills;           /* Hero kills (2 wins!) */
    uint8_t  deaths;
    uint8_t  cs;              /* Creep last-hits */
    uint8_t  denies;          /* Creep denies */
    uint8_t  atk_cd;          /* Attack cooldown ticks */
    uint8_t  raze_cd[3];      /* Shadowraze Q/W/E cooldown ticks (40 = 10s) */
    uint8_t  ult_cd;          /* Requiem of Souls cooldown ticks */
    uint8_t  raze_stacks;     /* Incoming Shadowraze bonus damage stacks (0..4) */
    uint8_t  raze_stack_timer;/* Ticks until raze stacks expire (32 = 8s) */
    uint8_t  respawn_timer;   /* 0 if alive, >0 ticks until respawn */
    uint8_t  salve_charges;   /* Healing Salve / Bottle charges (0..3) */
    uint8_t  salve_active;    /* Active heal ticks remaining */
    uint8_t  dd_timer;        /* Double Damage rune ticks remaining */
    uint8_t  haste_timer;     /* Haste rune ticks remaining */
    uint8_t  tower_aggro;     /* Remaining ticks of enemy tower aggro on this hero */
    uint8_t  pad[9];          /* 20 + 28 = 48 bytes exact */
} CD1Hero;

/* Compact Creep Struct (16 bytes) */
typedef struct {
    int16_t  x, y;
    int16_t  hp, max_hp;
    uint8_t  team;            /* 0 = Radiant, 1 = Dire */
    uint8_t  is_ranged;       /* 0 = Melee (550 HP), 1 = Ranged (300 HP) */
    uint8_t  alive;
    uint8_t  atk_cd;
    uint8_t  pad[4];          /* 16 bytes exact */
} CD1Creep;

/* Full Dota 2 1v1 Solo Mid POD State (400 bytes, 16-byte aligned!) */
typedef struct {
    CD1Hero  hero[2];                /* 96 B: 0=Radiant(Learner), 1=Dire(Bot) */
    CD1Creep creeps[CD1_MAX_CREEPS]; /* 256 B */
    int16_t  tower_hp[2];            /* 4 B: 0=Radiant T1, 1=Dire T1 */
    uint8_t  tower_cd[2];            /* 2 B */
    uint8_t  rune_active;            /* 0=none, 1=Water/Regen, 2=DoubleDmg, 3=Haste */
    int8_t   rune_side;              /* -1=top river (y=+380), +1=bot river (y=-380) */
    uint16_t tick;                   /* 0..1200 */
    uint16_t max_ticks;
    uint8_t  scen_id;
    uint8_t  terminal;
    uint8_t  won;
    uint8_t  wave_timer;             /* Spawns wave every 120 ticks (30s) */
    uint32_t rng;
    uint32_t legal_mask;
    int32_t  ep_return_milli;
    uint32_t pad[5];                 /* 96+256+4+2+2+4+4+12+20 = 400 bytes, 16-byte aligned */
} CDota1v1State;

CD1_HD uint32_t cd1_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CD1_HD int cd1_ctz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffs(x) - 1) : 32;
#else
    return x ? __builtin_ctz(x) : 32;
#endif
}

CD1_HD int32_t cd1_dist2(int x0, int y0, int x1, int y1) {
    int32_t dx = x1 - x0;
    int32_t dy = y1 - y0;
    return dx * dx + dy * dy;
}

CD1_HD int cd1_on_highground(int x) {
    return (x < -CD1_RIVER_HALF) ? -1 : ((x > CD1_RIVER_HALF) ? 1 : 0);
}

static inline const char* cd1_scen_name(int id) {
    static const char* names[CD1_NUM_SCENS] = {
        "sf_easy", "sf_standard", "sf_hard", "sf_lasthit"
    };
    if (id == CD1_SCEN_ALL) return "all";
    if (id < 0 || id >= CD1_NUM_SCENS) return "sf_standard";
    return names[id];
}

static inline int cd1_scen_from_name(const char* name) {
    if (!name || !name[0]) return CD1_SCEN_SF_STANDARD;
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
    if (strncmp(s, "dota1v1_", 8) == 0) s += 8;
    if (strncmp(s, "dota_", 5) == 0) s += 5;
    if (strcmp(s, "all") == 0) return CD1_SCEN_ALL;
    if (strcmp(s, "easy") == 0) return CD1_SCEN_SF_EASY;
    if (strcmp(s, "standard") == 0 || strcmp(s, "mid") == 0 || strcmp(s, "sf") == 0) return CD1_SCEN_SF_STANDARD;
    if (strcmp(s, "hard") == 0 || strcmp(s, "pro") == 0) return CD1_SCEN_SF_HARD;
    if (strcmp(s, "lasthit") == 0 || strcmp(s, "cs") == 0) return CD1_SCEN_SF_LASTHIT;
    for (int i = 0; i < CD1_NUM_SCENS; i++) {
        if (strcmp(s, cd1_scen_name(i)) == 0) return i;
    }
    return CD1_SCEN_SF_STANDARD;
}

#endif /* CD1_TYPES_H */
