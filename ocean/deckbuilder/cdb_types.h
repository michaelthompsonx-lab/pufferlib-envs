#ifndef CDB_TYPES_H
#define CDB_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CDB_HD __host__ __device__ __forceinline__
#else
#define CDB_HD static inline
#endif

#define CDB_NUM_ACTIONS  16
#define CDB_OBS_SIZE     224
#define CDB_NUM_TASKS    4
#define CDB_TASK_ALL     -1
#define CDB_MAX_STEPS    400

/* Balatro Constants */
#define CDB_BAL_MAX_HAND   8
#define CDB_BAL_MAX_JOKERS 5
#define CDB_BAL_NUM_JOKERS 16

/* Slay the Spire Constants */
#define CDB_STS_MAX_DECK   32
#define CDB_STS_MAX_HAND   10
#define CDB_STS_NUM_CARDS  16

enum CDBTaskId {
    CDB_TASK_BALATRO      = 0,  /* Balatro Poker Deckbuilder (Antes 1..4) */
    CDB_TASK_BALATRO_HARD = 1,  /* Balatro High-Stakes (Antes 1..8, Boss debuffs) */
    CDB_TASK_STS_IRONCLAD = 2,  /* Slay the Spire Ironclad (6-floor climb + Elite) */
    CDB_TASK_STS_BOSS     = 3   /* Slay the Spire Ironclad Full Act (10 floors + Act Boss) */
};

/* Unified Compact POD State (272 bytes, 16-byte aligned!) */
typedef struct {
    /* Shared header (16 B) */
    uint8_t  task_id;
    uint8_t  phase;          /* 0=Play/Combat, 1=Shop/Reward */
    uint8_t  terminal;
    uint8_t  won;
    uint16_t step_count;
    uint16_t max_steps;
    uint32_t rng;
    uint32_t legal_mask;

    /* Deck / Hand buffers (64 B + 12 B) */
    uint8_t  deck[52];       /* Balatro 52-card order OR STS draw/discard card IDs (up to 32) */
    uint8_t  hand[10];       /* Current hand cards */
    uint8_t  hand_size;
    uint8_t  deck_pos;       /* Balatro draw cursor OR STS draw pile count */

    /* Balatro state fields (48 B) */
    uint8_t  selected_mask;  /* 8-bit mask of selected cards in hand */
    uint8_t  ante;           /* 1..8 */
    uint8_t  blind_idx;      /* 0=Small, 1=Big, 2=Boss */
    uint8_t  hands_left;
    uint8_t  discards_left;
    uint8_t  n_jokers;
    uint8_t  jokers[CDB_BAL_MAX_JOKERS]; /* Active Joker IDs (1..16) */
    uint8_t  hand_levels[9];             /* Planet levels for 9 poker hand types */
    uint8_t  shop_items[3];              /* 3 shop offers: 1..16=Joker, 17..25=Planet */
    uint8_t  shop_bought;                /* 3-bit bought mask */
    uint8_t  last_hand_cat;              /* For Card Sharp x3 repeat bonus */
    uint8_t  green_mult;                 /* Scaling Green Joker mult */
    uint8_t  pad_b[2];
    int32_t  chips_scored;
    int32_t  chips_target;
    int32_t  money;
    int32_t  total_score;                /* Total blinds cleared or spire score */

    /* Slay the Spire state fields (64 B) */
    uint8_t  sts_pile[CDB_STS_MAX_DECK]; /* 0=Draw, 1=Hand, 2=Discard, 3=Exhaust */
    uint8_t  sts_deck_len;
    uint8_t  sts_floor;                  /* 1..10 */
    uint8_t  sts_max_floors;
    uint8_t  sts_energy;
    uint8_t  sts_max_energy;
    uint8_t  sts_potions;                /* Remaining combat healing/str potions */
    int16_t  sts_hp;
    int16_t  sts_max_hp;
    int16_t  sts_block;
    int8_t   sts_strength;
    uint8_t  sts_vulnerable;
    uint8_t  sts_weak;
    uint8_t  sts_metallicize;
    uint8_t  sts_demon_form;
    uint8_t  sts_flame_barrier;
    /* Enemy state */
    int16_t  enemy_hp;
    int16_t  enemy_max_hp;
    int16_t  enemy_block;
    int8_t   enemy_str;
    uint8_t  enemy_vuln;
    uint8_t  enemy_weak;
    uint8_t  enemy_intent;   /* 0=Atk, 1=MultiAtk, 2=Atk+Blk, 3=Buff, 4=Debuff */
    uint8_t  enemy_val;      /* Intent damage / buff amount */
    uint8_t  enemy_turn;
    uint8_t  sts_rewards[3]; /* 3 draftable card IDs after combat */
    uint8_t  sts_is_rest;

    /* Return & alignment tail */
    int32_t  ep_return_milli;
    uint32_t pad[11];        /* 240 bytes, 16-byte aligned */
} CDeckBuilderState;

CDB_HD uint32_t cdb_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CDB_HD int cdb_popc32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return __popc(x);
#else
    return __builtin_popcount(x);
#endif
}

CDB_HD int cdb_ctz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffs(x) - 1) : 32;
#else
    return x ? __builtin_ctz(x) : 32;
#endif
}

CDB_HD int cdb_msb32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return 31 - __clz(x);
#else
    return 31 - __builtin_clz(x);
#endif
}

static inline const char* cdb_task_name(int id) {
    static const char* names[CDB_NUM_TASKS] = {
        "balatro", "balatro_hard", "sts_ironclad", "sts_boss"
    };
    if (id == CDB_TASK_ALL) return "all";
    if (id < 0 || id >= CDB_NUM_TASKS) return "balatro";
    return names[id];
}

static inline int cdb_task_from_name(const char* name) {
    if (!name || !name[0]) return CDB_TASK_BALATRO;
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
    if (strncmp(s, "deckbuilder_", 12) == 0) s += 12;
    if (strncmp(s, "roguelike_", 10) == 0) s += 10;
    if (strcmp(s, "all") == 0) return CDB_TASK_ALL;
    if (strcmp(s, "sts") == 0 || strcmp(s, "slay_the_spire") == 0 || strcmp(s, "ironclad") == 0) return CDB_TASK_STS_IRONCLAD;
    if (strcmp(s, "boss") == 0) return CDB_TASK_STS_BOSS;
    for (int i = 0; i < CDB_NUM_TASKS; i++) {
        if (strcmp(s, cdb_task_name(i)) == 0) return i;
    }
    return CDB_TASK_BALATRO;
}

#endif /* CDB_TYPES_H */
