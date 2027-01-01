#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CWLD_HD __host__ __device__
#else
#define CWLD_HD
#endif

#define CWLD_H 12
#define CWLD_W 12
#define CWLD_CELLS 144
#define CWLD_SECTORS 16      /* 4x4 grid of 3x3 tactical sectors */
#define CWLD_OBS_SIZE 192
#define CWLD_NUM_ACTIONS 34  /* 0..15: aerial water/retardant drop on sector s; 16..31: bulldozer firebreak on sector s; 32: refill tanker; 33: wait/monitor */

/* Cell states */
#define CWLD_EMPTY     0
#define CWLD_GRASS     1
#define CWLD_FOREST    2
#define CWLD_BURNING   3
#define CWLD_ASH       4
#define CWLD_FIREBREAK 5
#define CWLD_TOWN      6

#define CWLD_SCEN_FOREST_FRONT  0
#define CWLD_SCEN_WIND_SHIFT    1
#define CWLD_SCEN_CROWN_EMBER   2
#define CWLD_SCEN_DUAL_IGNITION 3
#define CWLD_NUM_SCENARIOS      4

typedef struct __attribute__((aligned(16))) {
    uint32_t rng_state;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;

    uint16_t tick;
    uint16_t max_ticks;
    int8_t   wind_x;       /* -1, 0, +1 */
    int8_t   wind_y;       /* -1, 0, +1 */
    uint8_t  water_drops;  /* Remaining tanker retardant loads (0..6) */
    uint8_t  dozer_budget; /* Remaining firebreak cuts (0..8) */

    uint8_t  grid[CWLD_CELLS];  /* 144 B: cell terrain/fire state */
    uint8_t  wet[CWLD_CELLS];   /* 144 B: retardant protection ticks remaining (0..5) */

    uint16_t town_init;
    uint16_t town_alive;
    uint16_t burning_cnt;
    uint16_t burned_cnt;
    uint16_t extinguished_cnt;
    uint16_t breaks_cut;
    float    ep_return;
    uint32_t _pad[1];
} CWldState;

#ifdef __cplusplus
static_assert((sizeof(CWldState) % 16) == 0, "CWldState must be 16-byte aligned");
#endif
