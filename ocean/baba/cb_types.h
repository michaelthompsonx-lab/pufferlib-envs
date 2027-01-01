#ifndef CB_TYPES_H
#define CB_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CB_HD __host__ __device__ __forceinline__
#else
#define CB_HD static inline
#endif

#define CB_W            8
#define CB_H            8
#define CB_CELLS        64
#define CB_NUM_NOUNS    6
#define CB_NUM_PROPS    6
#define CB_NUM_LAYERS   19
#define CB_NUM_ACTIONS  5   /* 0=WAIT, 1=UP, 2=DOWN, 3=LEFT, 4=RIGHT */
#define CB_OBS_SIZE     256 /* 64*3 spatial + 36 active rules + 28 meta/pos features */
#define CB_NUM_TASKS    12
#define CB_TASK_ALL     -1
#define CB_MAX_STEPS    100

/* 19 Bitboard Layers (each is ONE uint64_t covering the entire 8x8 board!) */
enum CBLayer {
    /* Physical Objects (0..5) */
    CB_OBJ_BABA   = 0,
    CB_OBJ_FLAG   = 1,
    CB_OBJ_WALL   = 2,
    CB_OBJ_ROCK   = 3,
    CB_OBJ_WATER  = 4,
    CB_OBJ_BOX    = 5,
    /* Noun Text Blocks (6..11) — always match obj + 6 */
    CB_TXT_BABA   = 6,
    CB_TXT_FLAG   = 7,
    CB_TXT_WALL   = 8,
    CB_TXT_ROCK   = 9,
    CB_TXT_WATER  = 10,
    CB_TXT_BOX    = 11,
    /* Verb Text Block (12) */
    CB_TXT_IS     = 12,
    /* Property Text Blocks (13..18) — always match prop + 13 */
    CB_TXT_YOU    = 13,
    CB_TXT_WIN    = 14,
    CB_TXT_STOP   = 15,
    CB_TXT_PUSH   = 16,
    CB_TXT_DEFEAT = 17,
    CB_TXT_SINK   = 18
};

/* Property bit flags in prop_mask[noun] */
#define CB_PROP_YOU    (1u << 0)
#define CB_PROP_WIN    (1u << 1)
#define CB_PROP_STOP   (1u << 2)
#define CB_PROP_PUSH   (1u << 3)
#define CB_PROP_DEFEAT (1u << 4)
#define CB_PROP_SINK   (1u << 5)

/* 12 Procedural & Iconic Baba Is You / Rule-Grid Tasks */
enum CBTaskId {
    CB_TASK_MAKE_WIN         = 0,  /* Assemble FLAG IS WIN then touch FLAG */
    CB_TASK_BREAK_STOP       = 1,  /* Break WALL IS STOP to enter walled room & touch FLAG */
    CB_TASK_PUSH_ROCK        = 2,  /* Push ROCK obstacle out of corridor to reach FLAG */
    CB_TASK_MAKE_BRIDGE      = 3,  /* Push ROCK into SINK WATER moat to build a bridge to FLAG */
    CB_TASK_SWAP_YOU         = 4,  /* Push ROCK IS YOU to become the rock inside sealed room */
    CB_TASK_TRANSFORM_WIN    = 5,  /* Push ROCK IS FLAG (or BOX IS WIN) to create a win object */
    CB_TASK_SELF_WIN         = 6,  /* Assemble BABA IS WIN for instant meta-rule victory */
    CB_TASK_DEFEAT_DODGE     = 7,  /* Navigate around or dismantle WATER IS DEFEAT */
    CB_TASK_SOKOBAN          = 8,  /* Classic 2-box Sokoban: push ROCKs onto FLAGs */
    CB_TASK_DOUBLE_RULE      = 9,  /* Two-stage: break hazard rule & build win rule */
    CB_TASK_WALL_IS_YOU      = 10, /* Assemble WALL IS YOU so wall border touches FLAG */
    CB_TASK_CORRIDOR_REWRITE = 11  /* Push IS block through gap to form BOX IS WIN */
};

/* Column edge bitmasks for 8x8 bitboards (bit = y*8 + x) */
#define CB_NOT_COL0  UINT64_C(0xFEFEFEFEFEFEFEFE)
#define CB_NOT_COL7  UINT64_C(0x7F7F7F7F7F7F7F7F)
#define CB_MID_ROWS  UINT64_C(0x00FFFFFFFFFFFF00)

/* Compact POD state (192 bytes, 16-byte aligned!) */
typedef struct {
    uint64_t bb[CB_NUM_LAYERS];     /* 152 bytes: all 19 overlapping entity/word bitboards! */
    uint8_t  prop[CB_NUM_NOUNS];    /* 6 bytes: active property bitmask per physical noun */
    uint8_t  task_id;               /* Active puzzle task (0..11) */
    uint8_t  terminal;              /* 0 or 1 */
    uint8_t  success;               /* 0 or 1 */
    uint8_t  sokoban_mode;          /* 1 = win when all ROCKs sit on FLAGs */
    uint8_t  step_count;            /* Current step (0..CB_MAX_STEPS) */
    uint8_t  max_steps;             /* Episode step limit */
    uint8_t  n_rules;               /* Active rule count */
    uint8_t  prev_dist;             /* Previous Manhattan distance YOU->WIN (for shaping) */
    uint8_t  prev_rules_hit;        /* Shaping milestone flags */
    uint8_t  pad0;
    uint32_t rng;                   /* Deterministic PRNG */
    float    ep_return;             /* Cumulative return */
    uint32_t pad[4];                /* Pad to 192 bytes */
} CBabaState;

/* Portable fast 64-bit bit-ops (PTX popc.b64 / clz.b64 / ffsll on GPU) */
CB_HD int cb_popc64(uint64_t x) {
#ifdef __CUDA_ARCH__
    return __popcll((unsigned long long)x);
#else
    return __builtin_popcountll(x);
#endif
}

CB_HD int cb_ctz64(uint64_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffsll((long long)x) - 1) : 64;
#else
    return x ? __builtin_ctzll(x) : 64;
#endif
}

CB_HD uint64_t cb_bit(int x, int y) {
    return UINT64_C(1) << (y * 8 + x);
}

CB_HD uint32_t cb_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline const char* cb_task_name(int tid) {
    static const char* names[CB_NUM_TASKS] = {
        "make_win", "break_stop", "push_rock", "make_bridge",
        "swap_you", "transform_win", "self_win", "defeat_dodge",
        "sokoban", "double_rule", "wall_is_you", "corridor_rewrite"
    };
    if (tid == CB_TASK_ALL) return "all";
    if (tid < 0 || tid >= CB_NUM_TASKS) return "make_win";
    return names[tid];
}

static inline int cb_task_from_name(const char* name) {
    if (!name || !name[0]) return CB_TASK_ALL;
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
    if (strncmp(s, "baba_", 5) == 0) s += 5;
    if (strcmp(s, "all") == 0) return CB_TASK_ALL;
    for (int i = 0; i < CB_NUM_TASKS; i++) {
        if (strcmp(s, cb_task_name(i)) == 0) return i;
    }
    return CB_TASK_MAKE_WIN;
}

#endif /* CB_TYPES_H */
