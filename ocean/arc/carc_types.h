#ifndef CARC_TYPES_H
#define CARC_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CARC_HD __host__ __device__ static inline
#else
#define CARC_HD static inline
#endif

#define CARC_G           8
#define CARC_CELLS       64
#define CARC_NUM_COLORS  6    /* 0=black(bg), 1=blue, 2=red, 3=green, 4=yellow, 5=purple */
#define CARC_NUM_ACTIONS 16   /* 0..3=Move N/S/E/W, 4..9=Paint 0..5, 10=FloodFill, 11=FlipH, 12=FlipV, 13=Rot90, 14=Gravity, 15=Submit */
#define CARC_OBS_SIZE    224  /* canvas(64) + demo_in(64) + demo_out(64) + cursor/meta/stats(32) */
#define CARC_NUM_TASKS   6
#define CARC_TASK_ALL    -1
#define CARC_MAX_STEPS   80

enum CArcTaskId {
    CARC_TASK_SYMMETRY = 0, /* Infer & apply H/V/Rot90 symmetry from demo pair */
    CARC_TASK_GRAVITY  = 1, /* Slide colored objects under gravity onto floor/obstacles */
    CARC_TASK_FLOOD    = 2, /* Flood-fill target connected region / enclosed interior */
    CARC_TASK_PATTERN  = 3, /* Complete 4x4 quadrant tiling / reflection motif */
    CARC_TASK_DENOISE  = 4, /* Remove isolated noise pixels preserving coherent shapes */
    CARC_TASK_RECOLOR  = 5  /* Infer abstract color permutation / swap from demo pair */
};

/* Compact POD State (288 bytes, 16-byte aligned!) */
typedef struct {
    uint8_t  demo_in[CARC_CELLS];  /* 64 B */
    uint8_t  demo_out[CARC_CELLS]; /* 64 B */
    uint8_t  canvas[CARC_CELLS];   /* 64 B */
    uint8_t  target[CARC_CELLS];   /* 64 B */
    uint8_t  cx, cy;               /* Cursor position 0..7 */
    uint8_t  brush;                /* Last painted color 0..5 */
    uint8_t  task_id;
    uint8_t  sub_rule;             /* Latent rule variant for episode */
    uint8_t  step_count;
    uint8_t  max_steps;
    uint8_t  terminal;
    uint8_t  solved;
    uint8_t  prev_matched;         /* 0..64 exact cell matches */
    uint16_t pad0;
    uint32_t rng;
    int32_t  ep_return_milli;
    uint32_t pad[3];               /* 256 + 12 + 4 + 4 + 12 = 288 bytes exact! */
} CArcState;

CARC_HD uint32_t carc_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline const char* carc_task_name(int id) {
    static const char* names[CARC_NUM_TASKS] = {
        "symmetry", "gravity", "flood", "pattern", "denoise", "recolor"
    };
    if (id == CARC_TASK_ALL) return "all";
    if (id < 0 || id >= CARC_NUM_TASKS) return "symmetry";
    return names[id];
}

static inline int carc_task_from_name(const char* name) {
    if (!name || !name[0]) return CARC_TASK_SYMMETRY;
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
    if (strncmp(s, "arc_", 4) == 0) s += 4;
    if (strncmp(s, "arcle_", 6) == 0) s += 6;
    if (strcmp(s, "all") == 0) return CARC_TASK_ALL;
    for (int i = 0; i < CARC_NUM_TASKS; i++) {
        if (strcmp(s, carc_task_name(i)) == 0) return i;
    }
    return CARC_TASK_SYMMETRY;
}

#endif /* CARC_TYPES_H */
