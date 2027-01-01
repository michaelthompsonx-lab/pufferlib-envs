#ifndef CC_TYPES_H
#define CC_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#ifdef __CUDACC__
#define CC_HD __host__ __device__ __forceinline__
#else
#define CC_HD static inline
#endif

#define CC_OBS_SIZE     192
#define CC_NUM_ACTIONS  20
#define CC_NUM_GAMES    4

typedef enum {
    CC_GAME_KUHN   = 0,  /* 2P Kuhn Poker (3 cards, ante=1, bet=1) */
    CC_GAME_LEDUC  = 1,  /* 2P Leduc Hold'em (6 cards, 2 rounds, bet 2/4, max 2 raises) */
    CC_GAME_NLHE   = 2,  /* 2P Heads-Up No-Limit Texas Hold'em (52 cards, 100 BB) */
    CC_GAME_HANABI = 3   /* 2P Cooperative Hanabi (50 cards, 5 colors, 8 info, 3 life) */
} CCGameId;

/* NLHE actions (0..5) */
#define CC_NLHE_FOLD      0
#define CC_NLHE_CHECKCALL 1
#define CC_NLHE_BET_SMALL 2  /* 0.33x pot / min-raise */
#define CC_NLHE_BET_MED   3  /* 0.66x pot */
#define CC_NLHE_BET_POT   4  /* 1.00x pot */
#define CC_NLHE_ALLIN     5

/* Leduc actions (0..2) */
#define CC_LEDUC_FOLD      0
#define CC_LEDUC_CHECKCALL 1
#define CC_LEDUC_RAISE     2

/* Kuhn actions (0..1) */
#define CC_KUHN_PASS 0
#define CC_KUHN_BET  1

/* Hanabi actions (0..19) */
#define CC_HAN_DISCARD_BASE   0   /* 0..4 */
#define CC_HAN_PLAY_BASE      5   /* 5..9 */
#define CC_HAN_HINT_COL_BASE 10   /* 10..14 */
#define CC_HAN_HINT_RNK_BASE 15   /* 15..19 */

/* NLHE stack & blinds */
#define CC_NLHE_STACK 100
#define CC_NLHE_SB    1
#define CC_NLHE_BB    2

/* Hanabi constants */
#define CC_HAN_COLORS      5
#define CC_HAN_RANKS       5
#define CC_HAN_HAND_SIZE   5
#define CC_HAN_DECK_SIZE   50
#define CC_HAN_MAX_INFO    8
#define CC_HAN_MAX_LIFE    3

/* Compact POD state for all 4 card games (256 bytes, 16-byte aligned!) */
typedef struct {
    uint32_t rng;
    uint8_t  game_id;       /* CCGameId */
    uint8_t  hero_seat;     /* 0 or 1 (randomized per episode in poker; 0 in cooperative Hanabi) */
    uint8_t  cur_player;    /* 0 or 1 (active player to act) */
    uint8_t  terminal;      /* 0 or 1 */

    uint8_t  round;         /* Poker street (0..3) / Hanabi final-turn countdown */
    uint8_t  raises_round;  /* Raises made in current street */
    uint8_t  acted_round;   /* Actions taken in current street */
    uint8_t  deck_pos;      /* Current deck top index */

    uint8_t  info_tokens;   /* Hanabi info tokens (0..8) */
    uint8_t  life_tokens;   /* Hanabi life tokens (0..3) */
    uint8_t  score;         /* Hanabi fireworks score (0..25) / Poker winner flag */
    uint8_t  last_action;   /* Last action taken (0..19, 255=none) */

    int16_t  pot;           /* Poker total pot */
    int16_t  min_raise;     /* NLHE minimum raise increment */
    int16_t  contrib[2];    /* Poker total chips committed per player */
    int16_t  street_bet[2]; /* Poker chips committed this street per player */
    int16_t  stack[2];      /* Poker remaining stack per player */

    /* Deck & hands:
     *   Poker: deck[0..8] holds hole cards (p0: 0,1; p1: 2,3) + board (4..8).
     *   Hanabi: deck[0..49] holds card codes = color*5 + rank (0..24);
     *           hand[2][5] holds card codes (255 = empty slot). */
    uint8_t  deck[52];
    uint8_t  hand[2][5];
    /* Hanabi card knowledge masks (bits 0..4 = possible colors; bits 0..4 = possible ranks) */
    uint8_t  know_col[2][5];
    uint8_t  know_rnk[2][5];
    uint8_t  fireworks[5];     /* Current top played rank (0..5) per color */
    uint8_t  discard_cnt[25];  /* Discard count per (color*5+rank) */

    /* Betting history ring (last 12 actions, packed as (player<<5)|action) */
    uint8_t  hist[12];
    uint8_t  hist_len;
    uint8_t  final_turns;      /* Hanabi turns remaining after deck empty (255 = deck non-empty) */
    uint8_t  self_play;        /* 0 = Hero vs smart bot (poker) / unified (hanabi); 1 = pure 2P turn-by-turn */
    uint8_t  success;          /* Episode win flag (poker profit > 0; hanabi score >= 15) */

    uint32_t legal_mask;       /* Bitmask of legal actions for cur_player */
    float    ep_return;        /* Cumulative episode reward */
    int32_t  step_count;       /* Decision steps taken in episode */
    int32_t  pad;
} CCardsState;

/* Portable fast bit-ops (hardware PTX popc/clz on GPU, builtins on CPU) */
CC_HD int cc_popc32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return __popc(x);
#else
    return __builtin_popcount(x);
#endif
}

CC_HD int cc_clz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return __clz(x);
#else
    return x ? __builtin_clz(x) : 32;
#endif
}

CC_HD int cc_ctz32(uint32_t x) {
#ifdef __CUDA_ARCH__
    return x ? (__ffs(x) - 1) : 32;
#else
    return x ? __builtin_ctz(x) : 32;
#endif
}

/* Highest set bit index in 0..31 (assumes x != 0) */
CC_HD int cc_msb32(uint32_t x) {
    return 31 - cc_clz32(x);
}

CC_HD uint32_t cc_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x6d2b79f5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CC_HD float cc_randf(uint32_t* rng) {
    return (float)(cc_xorshift32(rng) >> 8) * (1.0f / 16777216.0f);
}

static inline int cc_game_from_name(const char* name) {
    if (!name || !name[0]) return CC_GAME_NLHE;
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
    if (strncmp(s, "cards_", 6) == 0) s += 6;
    if (strcmp(s, "kuhn") == 0 || strcmp(s, "kuhn_poker") == 0) return CC_GAME_KUHN;
    if (strcmp(s, "leduc") == 0 || strcmp(s, "leduc_holdem") == 0 || strcmp(s, "leduc_poker") == 0) return CC_GAME_LEDUC;
    if (strcmp(s, "nlhe") == 0 || strcmp(s, "holdem") == 0 || strcmp(s, "texas_holdem") == 0 || strcmp(s, "poker") == 0) return CC_GAME_NLHE;
    if (strcmp(s, "hanabi") == 0) return CC_GAME_HANABI;
    return CC_GAME_NLHE;
}

static inline const char* cc_game_name(int game_id) {
    static const char* names[CC_NUM_GAMES] = { "kuhn", "leduc", "nlhe", "hanabi" };
    if (game_id < 0 || game_id >= CC_NUM_GAMES) return "nlhe";
    return names[game_id];
}

#endif /* CC_TYPES_H */
