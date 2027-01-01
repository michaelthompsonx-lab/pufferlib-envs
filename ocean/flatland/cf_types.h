#ifndef CF_TYPES_H
#define CF_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#ifdef __CUDACC__
#define CF_HD __host__ __device__ __forceinline__
#else
#define CF_HD static inline
#endif

#define CF_W             16
#define CF_H             16
#define CF_CELLS         256
#define CF_MAX_TRAINS    12
#define CF_NUM_ACTIONS   5    /* 0=NOOP, 1=LEFT, 2=FORWARD, 3=RIGHT, 4=STOP */
#define CF_OBS_SIZE      128  /* Compact Flatland TreeObs + own/target/local-grid/mask features */
#define CF_NUM_SCENARIOS 4
#define CF_SCEN_ALL      -1
#define CF_MAX_TICKS     120

/* Directions: 0=North(y-1), 1=East(x+1), 2=South(y+1), 3=West(x-1) */
#define CF_DIR_N 0
#define CF_DIR_E 1
#define CF_DIR_S 2
#define CF_DIR_W 3

/* Actions (exact official Flatland RailEnvActions) */
#define CF_ACT_NOOP    0
#define CF_ACT_LEFT    1
#define CF_ACT_FORWARD 2
#define CF_ACT_RIGHT   3
#define CF_ACT_STOP    4

enum CFScenarioId {
    CF_SCEN_SMALL_5       = 0,
    CF_SCEN_MEDIUM_8      = 1,
    CF_SCEN_DENSE_12      = 2,
    CF_SCEN_MALFUNCTION_8 = 3
};

/* Train state (12 bytes) */
typedef struct {
    uint8_t x, y;           /* Current cell (0..15) */
    uint8_t dir;            /* Current heading (0..3) */
    uint8_t tx, ty;         /* Target station cell (0..15) */
    uint8_t arrived;        /* 1 if reached target station */
    uint8_t moving;         /* 1 if moving, 0 if stopped */
    uint8_t malfunction;    /* Breakdown ticks remaining (0 = healthy) */
    uint8_t pending_act;    /* Queued action for simultaneous tick */
    uint8_t prev_dist;      /* Previous Manhattan distance to target */
    uint8_t pad[2];
} CFTrain;

/* Flat POD railway state (736 bytes, 16-byte aligned!) */
typedef struct {
    uint16_t grid[CF_CELLS];          /* 512 B: exact Flatland 16-bit transition bitmasks (in_dir*4 + out_dir) */
    CFTrain  trains[CF_MAX_TRAINS];   /* 144 B */
    uint32_t rng;                     /* 4 B */
    uint32_t legal_mask;              /* 4 B */
    float    ep_return;               /* 4 B */
    int16_t  tick;                    /* 2 B */
    int16_t  decision_steps;          /* 2 B */
    uint8_t  n_trains;
    uint8_t  n_arrived;
    uint8_t  cur_train;
    uint8_t  scen_id;
    uint8_t  terminal;
    uint8_t  all_arrived;
    uint8_t  malf_prob_milli;         /* Malfunction probability per tick in 0..1000 */
    uint8_t  pad0;
    uint32_t pad[14];                 /* Total = 512 + 144 + 24 + 56 = 736 bytes */
} CFlatlandState;

CF_HD int cf_dx(int dir) { return (dir == 1) ? 1 : ((dir == 3) ? -1 : 0); }
CF_HD int cf_dy(int dir) { return (dir == 2) ? 1 : ((dir == 0) ? -1 : 0); }
CF_HD int cf_opp(int dir) { return (dir + 2) & 3; }

/* Add bidirectional rail connection between (x,y) in direction out_dir and its neighbor */
CF_HD void cf_add_trans(uint16_t* grid, int x, int y, int in_dir, int out_dir) {
    if (x < 0 || x >= CF_W || y < 0 || y >= CF_H) return;
    grid[y * CF_W + x] |= (uint16_t)(1u << (in_dir * 4 + out_dir));
    /* Mirror reverse direction so rail is symmetric/bidirectional */
    grid[y * CF_W + x] |= (uint16_t)(1u << (cf_opp(out_dir) * 4 + cf_opp(in_dir)));
}

CF_HD int cf_has_trans(uint16_t cell, int in_dir, int out_dir) {
    return (cell >> (in_dir * 4 + out_dir)) & 1u;
}

CF_HD int cf_popc32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return __popc(x);
#else
    return __builtin_popcount(x);
#endif
}

CF_HD int cf_ctz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffs(x) - 1) : 32;
#else
    return x ? __builtin_ctz(x) : 32;
#endif
}

CF_HD uint32_t cf_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CF_HD int cf_manhattan(int x0, int y0, int x1, int y1) {
    int dx = x0 > x1 ? x0 - x1 : x1 - x0;
    int dy = y0 > y1 ? y0 - y1 : y1 - y0;
    return dx + dy;
}

static inline const char* cf_scen_name(int id) {
    static const char* names[CF_NUM_SCENARIOS] = {
        "small_5", "medium_8", "dense_12", "malfunction_8"
    };
    if (id == CF_SCEN_ALL) return "all";
    if (id < 0 || id >= CF_NUM_SCENARIOS) return "small_5";
    return names[id];
}

static inline int cf_scen_from_name(const char* name) {
    if (!name || !name[0]) return CF_SCEN_SMALL_5;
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
    if (strncmp(s, "flatland_", 9) == 0) s += 9;
    if (strcmp(s, "all") == 0) return CF_SCEN_ALL;
    for (int i = 0; i < CF_NUM_SCENARIOS; i++) {
        if (strcmp(s, cf_scen_name(i)) == 0) return i;
    }
    return CF_SCEN_SMALL_5;
}

#endif /* CF_TYPES_H */
