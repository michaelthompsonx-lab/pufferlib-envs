#pragma once
#include <stdint.h>

#ifndef CMJ_HD
#ifdef __CUDACC__
#define CMJ_HD __host__ __device__
#else
#define CMJ_HD
#endif
#endif

/* 34 tile types:
 *  0..8:   1m..9m (Manzu / Characters)
 *  9..17:  1p..9p (Pinzu / Circles)
 * 18..26:  1s..9s (Souzu / Bamboo)
 * 27..30:  East, South, West, North (Winds)
 * 31..33:  White, Green, Red (Dragons)
 */
#define CMJ_NUM_TILES    34
#define CMJ_WALL_LEN     136
#define CMJ_NUM_PLAYERS  4
#define CMJ_NUM_ACTIONS  42
#define CMJ_OBS_SIZE     192

/* Actions:
 *  0..33: Discard tile type 0..33
 * 34: Tsumo (self-draw win)
 * 35: Ron   (claim discard win)
 * 36: Riichi (declare ready + auto-discard best wait tile)
 * 37: Pon   (claim triplet)
 * 38: Chi-L (claim sequence t, t+1, t+2 using t+1, t+2)
 * 39: Chi-M (claim sequence t-1, t, t+1 using t-1, t+1)
 * 40: Chi-R (claim sequence t-2, t-1, t using t-2, t-1)
 * 41: Pass  (decline call)
 */
#define CMJ_ACT_TSUMO  34
#define CMJ_ACT_RON    35
#define CMJ_ACT_RIICHI 36
#define CMJ_ACT_PON    37
#define CMJ_ACT_CHI_L  38
#define CMJ_ACT_CHI_M  39
#define CMJ_ACT_CHI_R  40
#define CMJ_ACT_PASS   41

enum CMjScenario {
    CMJ_SCEN_RIICHI_4P      = 0,
    CMJ_SCEN_CHINITSU_FLUSH = 1,
    CMJ_SCEN_SPEED_TENPAI   = 2,
    CMJ_SCEN_DEFENSE_RIICHI = 3,
    CMJ_NUM_SCENARIOS       = 4
};

typedef struct CMjState {
    uint32_t rng_state;
    float    ep_return;
    int32_t  scores[CMJ_NUM_PLAYERS];

    uint8_t  hand[CMJ_NUM_PLAYERS][CMJ_NUM_TILES];
    uint8_t  meld_types[CMJ_NUM_PLAYERS][4];
    uint8_t  discards[CMJ_NUM_TILES];
    uint8_t  p0_discards[CMJ_NUM_TILES];
    uint8_t  wall[CMJ_WALL_LEN];

    uint8_t  melds[CMJ_NUM_PLAYERS];
    uint8_t  wall_pos;
    uint8_t  wall_end;
    uint8_t  dora_tile;
    uint8_t  last_discard;
    uint8_t  last_discarder;
    uint8_t  turn_seat;
    uint8_t  riichi_mask;
    uint8_t  furiten;
    uint8_t  pending_call;
    uint8_t  drawn_tile;
    uint8_t  round_wind;
    uint8_t  dealer;
    uint8_t  steps;
    uint8_t  max_steps;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;
    uint8_t  best_shanten;
    uint8_t  hand_han;
    uint8_t  pad[12];
} CMjState;
