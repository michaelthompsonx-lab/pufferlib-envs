#ifndef CMG_TYPES_H
#define CMG_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#if defined(__CUDACC__) && defined(CMG_GPU_BUILD)
#define CMG_HD __host__ __device__
#define CMG_NOINLINE __noinline__
#else
#define CMG_HD
#define CMG_NOINLINE
#endif

/* Exact Farama MiniGrid object IDs (OBJECT_TO_IDX) */
enum CMgObj {
    CMG_UNSEEN = 0,
    CMG_EMPTY  = 1,
    CMG_WALL   = 2,
    CMG_FLOOR  = 3,
    CMG_DOOR   = 4,
    CMG_KEY    = 5,
    CMG_BALL   = 6,
    CMG_BOX    = 7,
    CMG_GOAL   = 8,
    CMG_LAVA   = 9,
    CMG_AGENT  = 10
};

/* Exact Farama MiniGrid color IDs (COLOR_TO_IDX) */
enum CMgColor {
    CMG_RED    = 0,
    CMG_GREEN  = 1,
    CMG_BLUE   = 2,
    CMG_PURPLE = 3,
    CMG_YELLOW = 4,
    CMG_GREY   = 5,
    CMG_NUM_COLORS = 6
};

/* Exact Farama MiniGrid door states (STATE_TO_IDX) */
enum CMgDoorState {
    CMG_DOOR_OPEN   = 0,
    CMG_DOOR_CLOSED = 1,
    CMG_DOOR_LOCKED = 2
};

/* Exact Farama MiniGrid 7 actions */
enum CMgAction {
    CMG_ACT_LEFT    = 0,
    CMG_ACT_RIGHT   = 1,
    CMG_ACT_FORWARD = 2,
    CMG_ACT_PICKUP  = 3,
    CMG_ACT_DROP    = 4,
    CMG_ACT_TOGGLE  = 5,
    CMG_ACT_DONE    = 6,
    CMG_NUM_ACTIONS = 7
};

/* Structured BabyAI / MiniGrid mission verbs */
enum CMgMissionVerb {
    CMG_VERB_GOAL    = 0, /* Reach GOAL tile */
    CMG_VERB_GOTO    = 1, /* Stand adjacent to target1 (facing or adjacent) */
    CMG_VERB_PICKUP  = 2, /* Carry target1 */
    CMG_VERB_OPEN    = 3, /* Open target1 door */
    CMG_VERB_PUTNEXT = 4, /* Drop target1 adjacent to target2 */
    CMG_VERB_MEMORY  = 5  /* Reach target1 object in Memory T-maze (wrong object = fail) */
};

/* 36 official MiniGrid + BabyAI tasks */
enum CMgTask {
    CMG_TASK_EMPTY_5X5 = 0,
    CMG_TASK_EMPTY_8X8,
    CMG_TASK_EMPTY_16X16,
    CMG_TASK_EMPTY_RANDOM_6X6,
    CMG_TASK_FOUR_ROOMS,
    CMG_TASK_DOORKEY_5X5,
    CMG_TASK_DOORKEY_6X6,
    CMG_TASK_DOORKEY_8X8,
    CMG_TASK_DOORKEY_16X16,
    CMG_TASK_UNLOCK,
    CMG_TASK_UNLOCK_PICKUP,
    CMG_TASK_BLOCKED_UNLOCK_PICKUP,
    CMG_TASK_LAVA_GAP_S5,
    CMG_TASK_LAVA_GAP_S7,
    CMG_TASK_LAVA_CROSSING_S9N1,
    CMG_TASK_LAVA_CROSSING_S9N2,
    CMG_TASK_LAVA_CROSSING_S9N3,
    CMG_TASK_SIMPLE_CROSSING_S9N1,
    CMG_TASK_SIMPLE_CROSSING_S9N2,
    CMG_TASK_DYNAMIC_OBSTACLES_5X5,
    CMG_TASK_DYNAMIC_OBSTACLES_8X8,
    CMG_TASK_MEMORY_S7,
    CMG_TASK_MEMORY_S11,
    CMG_TASK_MEMORY_S17,
    CMG_TASK_MULTIROOM_N2_S4,
    CMG_TASK_MULTIROOM_N4_S5,
    CMG_TASK_MULTIROOM_N6,
    CMG_TASK_KEY_CORRIDOR_S3R1,
    CMG_TASK_KEY_CORRIDOR_S3R2,
    CMG_TASK_KEY_CORRIDOR_S3R3,
    CMG_TASK_BABYAI_GOTO_RED_BALL,
    CMG_TASK_BABYAI_GOTO_OBJ,
    CMG_TASK_BABYAI_GOTO_LOCAL,
    CMG_TASK_BABYAI_PICKUP,
    CMG_TASK_BABYAI_OPEN_DOOR,
    CMG_TASK_BABYAI_PUTNEXT_LOCAL,
    CMG_NUM_TASKS
};

#define CMG_MAX_W        25
#define CMG_MAX_H        25
#define CMG_MAX_CELLS    (CMG_MAX_W * CMG_MAX_H)
#define CMG_VIEW_SIZE    7
#define CMG_OBS_SIZE     160 /* 7*7*3 (147) + dir_onehot (4) + mission/carry/meta (9) */
#define CMG_MAX_DYN_OBS  8

/* Compact 16-bit cell encoding:
 * bits 0..3:   type (0..10)
 * bits 4..6:   color (0..5)
 * bits 7..8:   state (0=open, 1=closed, 2=locked)
 * bits 9..12:  contained type (for BOX)
 * bits 13..15: contained color (for BOX)
 */
static inline CMG_HD uint16_t cmg_make_cell(uint8_t type, uint8_t color, uint8_t state) {
    return (uint16_t)((type & 0x0Fu) | ((color & 0x07u) << 4) | ((state & 0x03u) << 7));
}
static inline CMG_HD uint16_t cmg_make_box(uint8_t color, uint8_t inner_type, uint8_t inner_color) {
    return (uint16_t)((CMG_BOX & 0x0Fu) | ((color & 0x07u) << 4) |
                      ((inner_type & 0x0Fu) << 9) | ((inner_color & 0x07u) << 13));
}
static inline CMG_HD uint8_t cmg_cell_type(uint16_t c)        { return (uint8_t)(c & 0x0Fu); }
static inline CMG_HD uint8_t cmg_cell_color(uint16_t c)       { return (uint8_t)((c >> 4) & 0x07u); }
static inline CMG_HD uint8_t cmg_cell_state(uint16_t c)       { return (uint8_t)((c >> 7) & 0x03u); }
static inline CMG_HD uint8_t cmg_box_inner_type(uint16_t c)   { return (uint8_t)((c >> 9) & 0x0Fu); }
static inline CMG_HD uint8_t cmg_box_inner_color(uint16_t c)  { return (uint8_t)((c >> 13) & 0x07u); }

static inline CMG_HD int cmg_can_overlap(uint16_t c) {
    uint8_t t = cmg_cell_type(c);
    if (t == CMG_EMPTY || t == CMG_FLOOR || t == CMG_GOAL || t == CMG_LAVA) return 1;
    if (t == CMG_DOOR && cmg_cell_state(c) == CMG_DOOR_OPEN) return 1;
    return 0;
}

static inline CMG_HD int cmg_can_pickup(uint16_t c) {
    uint8_t t = cmg_cell_type(c);
    return (t == CMG_KEY || t == CMG_BALL || t == CMG_BOX);
}

static inline CMG_HD int cmg_see_behind(uint16_t c) {
    uint8_t t = cmg_cell_type(c);
    if (t == CMG_WALL) return 0;
    if (t == CMG_DOOR && cmg_cell_state(c) != CMG_DOOR_OPEN) return 0;
    return 1;
}

/* Complete, flat, pointer-free MiniGrid/BabyAI state (~1.3 KB; memcpy = exact snapshot!) */
typedef struct CMgState {
    uint16_t grid[CMG_MAX_CELLS];

    uint8_t  width;
    uint8_t  height;
    uint8_t  agent_x;
    uint8_t  agent_y;
    uint8_t  agent_dir;       /* 0=Right, 1=Down, 2=Left, 3=Up */
    uint8_t  task_id;
    uint8_t  mission_verb;
    uint8_t  target1_type;
    uint8_t  target1_color;
    uint8_t  target2_type;
    uint8_t  target2_color;
    uint8_t  num_dyn_obs;
    uint8_t  dyn_x[CMG_MAX_DYN_OBS];
    uint8_t  dyn_y[CMG_MAX_DYN_OBS];
    uint16_t carrying;        /* 0 if empty, else packed cell */

    uint16_t step_count;
    uint16_t max_steps;
    uint8_t  terminal;
    uint8_t  success;
    uint8_t  _pad[2];
    float    last_reward;

    uint32_t rng;
} CMgState;

/* Fast xorshift32 PRNG (identical on CPU & GPU) */
static inline CMG_HD uint32_t cmg_rng_next(CMgState *s) {
    uint32_t x = s->rng;
    if (x == 0) x = 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

static inline CMG_HD int cmg_rng_int(CMgState *s, int lo, int hi_excl) {
    if (hi_excl <= lo) return lo;
    return lo + (int)(cmg_rng_next(s) % (uint32_t)(hi_excl - lo));
}

static inline CMG_HD int cmg_dir_dx(int d) {
    return (d == 0) ? 1 : (d == 2 ? -1 : 0);
}
static inline CMG_HD int cmg_dir_dy(int d) {
    return (d == 1) ? 1 : (d == 3 ? -1 : 0);
}

static inline CMG_HD uint16_t cmg_get(const CMgState *s, int x, int y) {
    return s->grid[y * s->width + x];
}
static inline CMG_HD void cmg_set(CMgState *s, int x, int y, uint16_t c) {
    s->grid[y * s->width + x] = c;
}

/* Host-side task name resolver */
static const char *const CMG_TASK_NAMES[CMG_NUM_TASKS] = {
    "empty_5x5",
    "empty_8x8",
    "empty_16x16",
    "empty_random_6x6",
    "four_rooms",
    "doorkey_5x5",
    "doorkey_6x6",
    "doorkey_8x8",
    "doorkey_16x16",
    "unlock",
    "unlock_pickup",
    "blocked_unlock_pickup",
    "lava_gap_s5",
    "lava_gap_s7",
    "lava_crossing_s9n1",
    "lava_crossing_s9n2",
    "lava_crossing_s9n3",
    "simple_crossing_s9n1",
    "simple_crossing_s9n2",
    "dynamic_obstacles_5x5",
    "dynamic_obstacles_8x8",
    "memory_s7",
    "memory_s11",
    "memory_s17",
    "multiroom_n2_s4",
    "multiroom_n4_s5",
    "multiroom_n6",
    "key_corridor_s3r1",
    "key_corridor_s3r2",
    "key_corridor_s3r3",
    "babyai_goto_red_ball",
    "babyai_goto_obj",
    "babyai_goto_local",
    "babyai_pickup",
    "babyai_open_door",
    "babyai_putnext_local"
};

static inline int cmg_parse_task_name(const char *name) {
    if (!name || !name[0]) return CMG_TASK_DOORKEY_8X8;
    for (int i = 0; i < CMG_NUM_TASKS; i++) {
        if (strcmp(name, CMG_TASK_NAMES[i]) == 0) return i;
    }
    if (strcmp(name, "all") == 0 || strcmp(name, "multi") == 0) return -1; /* random task per episode */
    return CMG_TASK_DOORKEY_8X8;
}

#endif /* CMG_TYPES_H */
