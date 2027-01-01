#ifndef CRET_TYPES_H
#define CRET_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __CUDACC__
#define CRET_HD __host__ __device__ static inline
#else
#define CRET_HD static inline
#endif

#define CRET_NUM_ACTIONS 12   /* 0=NOOP, 1=UP, 2=DOWN, 3=LEFT, 4=RIGHT, 5=A, 6=B, 7=RIGHT+A, 8=LEFT+A, 9=RIGHT+B, 10=RIGHT+A+B, 11=SELECT/HOLD */
#define CRET_OBS_SIZE    192
#define CRET_NUM_GAMES   4
#define CRET_GAME_ALL    -1
#define CRET_MAX_TICKS   500

enum CRetroGameId {
    CRET_MARIO   = 0, /* NES Super Mario Bros scrolling platformer (128-tile course, Flagpole) */
    CRET_TETRIS  = 1, /* Game Boy / NES 10x20 bitboard Tetris (7-bag, SRS kicks, Hold, HardDrop) */
    CRET_ZELDA   = 2, /* NES Legend of Zelda 3x3-room dungeon crawler + Sword + Keys + Triforce */
    CRET_POKEMON = 3  /* Game Boy Pokemon Red Kanto overworld + Gen-1 Type-Chart Gym Battles */
};

/* Compact POD State (336 bytes, 16-byte aligned!) */
typedef struct {
    /* Shared Header (24 B) */
    uint8_t  game_id;
    uint8_t  terminal;
    uint8_t  won;
    uint8_t  level;
    uint16_t tick;
    uint16_t max_ticks;
    uint32_t score;
    uint32_t rng;
    int32_t  ep_return_milli;
    uint32_t flags;

    /* Game-Specific Flat Buffers (288 B union -> zero wasted space!) */
    union {
        struct {
            /* Mario: 128-column procedural side-scrolling level */
            uint8_t  ground_h[128];   /* Ground height per col (0 = pit, 1..4 = height) */
            uint8_t  qblock[16];      /* ?-block column positions (bit 7 = hit) */
            int16_t  px, py;          /* Sub-pixel (16 units/tile): x in [0..2048], y in [0..192] */
            int16_t  vx, vy;
            int16_t  max_x;           /* Furthest x reached (progress reward!) */
            int16_t  ex[8], ey[8];    /* 8 enemies (Goombas/Koopas) */
            int8_t   evx[8];
            uint8_t  ealive[8];
            int16_t  fx, fy;          /* Fireball pos */
            int8_t   fvx, falive;
            uint8_t  power;           /* 0=Small, 1=Big, 2=Fire */
            uint8_t  grounded;
            uint8_t  coins;
            uint8_t  invuln;
        } m;
        struct {
            /* Tetris: 10x20 bitboard (uint16_t rows[20]!) */
            uint16_t rows[20];        /* 10 bits per row (bit 0..9) */
            uint8_t  bag[7];
            uint8_t  bag_idx;
            uint8_t  cur_piece;       /* 0..6: I,O,T,S,Z,J,L */
            uint8_t  cur_rot;         /* 0..3 */
            int8_t   cur_x, cur_y;
            uint8_t  hold_piece;      /* 255 = empty */
            uint8_t  hold_used;
            uint8_t  grav_cnt;
            uint8_t  lines_cleared;
            uint8_t  tetris_cnt;
            uint8_t  next_piece;
        } t;
        struct {
            /* Zelda: 3x3 dungeon rooms (9 rooms x 9x9 tiles? store current 9x9 + room bitmasks!) */
            uint8_t  room_x, room_y;  /* 0..2, 0..2 */
            uint8_t  px, py;          /* 1..7 inside 9x9 room */
            uint8_t  pdir;            /* 0=N,1=S,2=W,3=E */
            uint8_t  hp, max_hp;      /* Hearts (6..12) */
            uint8_t  keys;
            uint8_t  sword_cd;
            uint8_t  rooms_cleared;   /* 9-bit bitmask */
            uint8_t  key_taken;       /* 9-bit bitmask */
            uint8_t  boss_unlocked;
            uint8_t  ex[4], ey[4], ehp[4], ealive[4];
            uint8_t  bx, by, bdir, balive; /* Sword beam */
            uint8_t  rupees;
        } z;
        struct {
            /* Pokemon Red: 16x16 Kanto map + Gen-1 Turn-Based Battle State */
            uint8_t  px, py;          /* Overworld pos (0..15, 0..15) */
            uint8_t  in_battle;       /* 0=Overworld, 1=Wild, 2=Gym Leader */
            uint8_t  badges;          /* 0..4 Gym Badges */
            uint8_t  gyms_beaten;     /* 4-bit mask */
            uint8_t  mon_type;        /* 0=Fire, 1=Water, 2=Grass, 3=Electric */
            uint8_t  mon_lvl;         /* 5..50 */
            uint8_t  mon_xp;
            int16_t  mon_hp, mon_max_hp;
            uint8_t  potions;
            uint8_t  pokeballs;
            uint8_t  caught_cnt;
            uint8_t  opp_type;
            uint8_t  opp_lvl;
            int16_t  opp_hp, opp_max_hp;
            uint8_t  opp_gym_id;
            uint8_t  steps_since_enc;
            uint8_t  visited_mask[32];/* 256-bit exploration coverage bonus! */
        } p;
        uint8_t raw[288];
    } u;
    uint32_t pad[6]; /* 24 + 288 + 24 = 336 bytes exact (21 * 16)! */
} CRetroState;

CRET_HD uint32_t cret_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CRET_HD int cret_abs(int v) { return v < 0 ? -v : v; }
CRET_HD int cret_clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static inline const char* cret_game_name(int id) {
    static const char* names[CRET_NUM_GAMES] = {
        "mario", "tetris", "zelda", "pokemon"
    };
    if (id == CRET_GAME_ALL) return "all";
    if (id < 0 || id >= CRET_NUM_GAMES) return "mario";
    return names[id];
}

static inline int cret_game_from_name(const char* name) {
    if (!name || !name[0]) return CRET_MARIO;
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
    if (strncmp(s, "retro_", 6) == 0) s += 6;
    if (strncmp(s, "nes_", 4) == 0) s += 4;
    if (strncmp(s, "gb_", 3) == 0) s += 3;
    if (strcmp(s, "all") == 0) return CRET_GAME_ALL;
    if (strcmp(s, "smb") == 0 || strcmp(s, "super_mario_bros") == 0) return CRET_MARIO;
    if (strcmp(s, "pokemon_red") == 0) return CRET_POKEMON;
    for (int i = 0; i < CRET_NUM_GAMES; i++) {
        if (strcmp(s, cret_game_name(i)) == 0) return i;
    }
    return CRET_MARIO;
}

#endif /* CRET_TYPES_H */
