#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CAUC_HD __host__ __device__
#else
#define CAUC_HD
#endif

#define CAUC_BANDS 6         /* 6 Spectrum / Ad-Slot categories (synergy pairs: 0-1, 2-3, 4-5) */
#define CAUC_RIVALS 3        /* 3 Strategic rival bidders */
#define CAUC_OBS_SIZE 128
#define CAUC_NUM_ACTIONS 25  /* 0:pass; 1..16:bid 10%..160% est_val; 17..22:synergy-bundle bid; 23:jump-bid; 24:reserve+5 */

#define CAUC_SCEN_FIRST_PRICE_RTB    0
#define CAUC_SCEN_SPECTRUM_COMBO     1
#define CAUC_SCEN_VICKREY_BUDGET     2
#define CAUC_SCEN_ADVERSARIAL_SNIPER 3
#define CAUC_NUM_SCENARIOS           4

typedef struct __attribute__((aligned(16))) {
    uint32_t rng_state;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;

    uint16_t round;
    uint16_t max_rounds;
    uint8_t  cur_band;         /* 0..5 lot category */
    uint8_t  lots_won;
    uint8_t  synergies_hit;
    uint8_t  held_mask;        /* Bitmask of bands owned (0..5) */

    int32_t  budget;           /* Remaining cash ($) */
    int32_t  init_budget;
    int32_t  cur_true_val;     /* Hidden true value ($) */
    int32_t  cur_est_val;      /* Noisy private signal ($) */
    int32_t  cur_reserve;      /* Auction reserve price ($) */

    int32_t  rival_budget[CAUC_RIVALS];
    int32_t  rival_last_bid[CAUC_RIVALS];
    uint8_t  band_counts[CAUC_BANDS];
    uint8_t  _pad0[2];

    int32_t  total_surplus;    /* Realized value + synergy - spend ($) */
    int32_t  total_spend;
    int32_t  last_win_price;
    float    ep_return;
    uint32_t _pad1[3];
} CAucState;

#ifdef __cplusplus
static_assert((sizeof(CAucState) % 16) == 0, "CAucState must be 16-byte aligned");
#endif
