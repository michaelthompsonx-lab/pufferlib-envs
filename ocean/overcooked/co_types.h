#ifndef CO_TYPES_H
#define CO_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CO_HD __host__ __device__ __forceinline__
#else
#define CO_HD static inline
#endif

#define CO_W            9
#define CO_H            5
#define CO_CELLS        45
#define CO_NUM_ACTIONS  6    /* 0=STAY, 1=NORTH, 2=SOUTH, 3=EAST, 4=WEST, 5=INTERACT */
#define CO_OBS_SIZE     160
#define CO_NUM_LAYOUTS  5
#define CO_LAYOUT_ALL   -1
#define CO_MAX_TICKS    400  /* Official Overcooked-AI horizon = 400 ticks */
#define CO_COOK_TIME    20   /* Official Overcooked-AI soup cook time = 20 ticks */
#define CO_MAX_POTS     2

/* Tile Types */
#define CO_T_EMPTY   0  /* Walkable floor */
#define CO_T_COUNTER 1  /* Counter (can hold 1 item) */
#define CO_T_ONION   2  /* Onion dispenser */
#define CO_T_DISH    3  /* Dish dispenser */
#define CO_T_POT     4  /* Cooking pot */
#define CO_T_SERVE   5  /* Serving window */
#define CO_T_WALL    6  /* Impassable void/outer wall */

/* Held / Counter Items */
#define CO_I_NONE    0
#define CO_I_ONION   1
#define CO_I_DISH    2
#define CO_I_SOUP    3

/* Directions */
#define CO_DIR_N 0
#define CO_DIR_S 1
#define CO_DIR_E 2
#define CO_DIR_W 3

/* Actions */
#define CO_ACT_STAY     0
#define CO_ACT_NORTH    1
#define CO_ACT_SOUTH    2
#define CO_ACT_EAST     3
#define CO_ACT_WEST     4
#define CO_ACT_INTERACT 5

enum COLayoutId {
    CO_L_CRAMPED_ROOM          = 0,
    CO_L_ASYMMETRIC_ADVANTAGES = 1,
    CO_L_COORDINATION_RING     = 2,
    CO_L_FORCED_COORDINATION   = 3,
    CO_L_COUNTER_CIRCUIT       = 4
};

/* Compact POD state (144 bytes, 16-byte aligned!) */
typedef struct {
    uint8_t  tiles[CO_CELLS];      /* 45 B: static layout tile type */
    uint8_t  items[CO_CELLS];      /* 45 B: item currently sitting on counter cell */
    uint8_t  pot_x[CO_MAX_POTS];   /* 2 B */
    uint8_t  pot_y[CO_MAX_POTS];   /* 2 B */
    uint8_t  pot_onions[CO_MAX_POTS]; /* 2 B: 0..3 */
    uint8_t  pot_timer[CO_MAX_POTS];  /* 2 B: 0..20 (20 = ready!) */
    uint8_t  chef_x[2];            /* 2 B */
    uint8_t  chef_y[2];            /* 2 B */
    uint8_t  chef_dir[2];          /* 2 B */
    uint8_t  chef_held[2];         /* 2 B */
    uint8_t  pending_act[2];       /* 2 B */
    uint8_t  n_pots;
    uint8_t  cur_chef;             /* 0 or 1 for decentralized CTDE */
    uint8_t  layout_id;
    uint8_t  terminal;
    uint16_t tick;                 /* 0..400 */
    uint16_t decision_steps;       /* 0..800 */
    uint16_t soups_delivered;      /* Total soups served (each = +20 score) */
    uint16_t pad0;
    uint32_t rng;
    float    ep_return;
    uint32_t pad[4];               /* Total = 144 bytes */
} COvercookedState;

CO_HD int co_dx(int dir) { return (dir == CO_DIR_E) ? 1 : ((dir == CO_DIR_W) ? -1 : 0); }
CO_HD int co_dy(int dir) { return (dir == CO_DIR_S) ? 1 : ((dir == CO_DIR_N) ? -1 : 0); }

CO_HD uint32_t co_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline const char* co_layout_name(int id) {
    static const char* names[CO_NUM_LAYOUTS] = {
        "cramped_room", "asymmetric_advantages", "coordination_ring",
        "forced_coordination", "counter_circuit"
    };
    if (id == CO_LAYOUT_ALL) return "all";
    if (id < 0 || id >= CO_NUM_LAYOUTS) return "cramped_room";
    return names[id];
}

static inline int co_layout_from_name(const char* name) {
    if (!name || !name[0]) return CO_L_CRAMPED_ROOM;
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
    if (strncmp(s, "overcooked_", 11) == 0) s += 11;
    if (strcmp(s, "all") == 0) return CO_LAYOUT_ALL;
    if (strcmp(s, "asymmetric") == 0) return CO_L_ASYMMETRIC_ADVANTAGES;
    if (strcmp(s, "coord_ring") == 0) return CO_L_COORDINATION_RING;
    if (strcmp(s, "forced_coord") == 0) return CO_L_FORCED_COORDINATION;
    for (int i = 0; i < CO_NUM_LAYOUTS; i++) {
        if (strcmp(s, co_layout_name(i)) == 0) return i;
    }
    return CO_L_CRAMPED_ROOM;
}

#endif /* CO_TYPES_H */
