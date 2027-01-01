#ifndef CD_TYPES_H
#define CD_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CD_HD __host__ __device__ __forceinline__
#else
#define CD_HD static inline
#endif

#define CD_NUM_ACTIONS 18   /* Cube3 HTM: 6 faces x {CW, CCW, 180}; 15-puzzle: 0..3; LightsOut4: 0..15 */
#define CD_OBS_SIZE    192  /* Compact one-hot/normalized state + scramble info + legal mask */
#define CD_NUM_TASKS   4
#define CD_TASK_ALL    -1
#define CD_MAX_STEPS   60

enum CDTaskId {
    CD_TASK_CUBE3      = 0, /* 3x3x3 Rubik's Cube (curriculum scramble depth 1..20) */
    CD_TASK_CUBE3_HARD = 1, /* 3x3x3 Rubik's Cube (full 26-move deep scramble) */
    CD_TASK_PUZZLE15   = 2, /* 4x4 15-Puzzle (solvable reverse-walk scrambles) */
    CD_TASK_LIGHTSOUT  = 3  /* 4x4 LightsOut GF(2) toggle puzzle */
};

/* Compact POD state (112 bytes, 16-byte aligned!) */
typedef struct {
    uint8_t  stickers[54];   /* 3x3x3 Rubik's Cube (54 stickers, 0..5) or 15-puzzle (tiles[0..15]) */
    uint8_t  blank_pos;      /* 15-puzzle blank tile index (0..15) */
    uint8_t  task_id;
    uint16_t lights;         /* 4x4 LightsOut 16-bit board */
    uint8_t  scramble_depth; /* Current scramble depth for episode */
    uint8_t  max_curriculum; /* Rolling curriculum depth (increases on solves!) */
    uint8_t  step_count;
    uint8_t  max_steps;
    uint8_t  terminal;
    uint8_t  solved;
    uint8_t  last_move;      /* Last move (255 = none) */
    uint8_t  prev_matched;   /* Previous solved stickers/tiles count (optional metric) */
    uint32_t rng;
    uint32_t legal_mask;
    float    ep_return;
    uint32_t pad[8];         /* 54+2+2+8+2(pad)+12+32 = 112 bytes, 16-byte aligned */
} CDeepCubeState;

CD_HD int cd_popc32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return __popc(x);
#else
    return __builtin_popcount(x);
#endif
}

CD_HD int cd_ctz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffs(x) - 1) : 32;
#else
    return x ? __builtin_ctz(x) : 32;
#endif
}

CD_HD uint32_t cd_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

static inline const char* cd_task_name(int id) {
    static const char* names[CD_NUM_TASKS] = {
        "cube3", "cube3_hard", "puzzle15", "lightsout"
    };
    if (id == CD_TASK_ALL) return "all";
    if (id < 0 || id >= CD_NUM_TASKS) return "cube3";
    return names[id];
}

static inline int cd_task_from_name(const char* name) {
    if (!name || !name[0]) return CD_TASK_CUBE3;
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
    if (strncmp(s, "deepcube_", 9) == 0) s += 9;
    if (strcmp(s, "all") == 0) return CD_TASK_ALL;
    if (strcmp(s, "rubiks") == 0 || strcmp(s, "cube") == 0 || strcmp(s, "cube3x3") == 0) return CD_TASK_CUBE3;
    if (strcmp(s, "15puzzle") == 0 || strcmp(s, "sliding15") == 0) return CD_TASK_PUZZLE15;
    if (strcmp(s, "lightsout4") == 0) return CD_TASK_LIGHTSOUT;
    for (int i = 0; i < CD_NUM_TASKS; i++) {
        if (strcmp(s, cd_task_name(i)) == 0) return i;
    }
    return CD_TASK_CUBE3;
}

#endif /* CD_TYPES_H */
