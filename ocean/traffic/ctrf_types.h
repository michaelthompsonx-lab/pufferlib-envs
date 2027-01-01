#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CTRF_HD __host__ __device__
#else
#define CTRF_HD
#endif

#define CTRF_ROWS 2
#define CTRF_COLS 4
#define CTRF_NODES 8         /* 2x4 urban arterial grid = 8 signalized intersections */
#define CTRF_DIRS 4          /* 0:N (incoming from N->S), 1:S (S->N), 2:E (E->W), 3:W (W->E) */
#define CTRF_MAX_QUEUE 20
#define CTRF_OBS_SIZE 160
#define CTRF_NUM_ACTIONS 25  /* 0..7: toggle node NS<->EW; 8..15: set node Left-Turn; 16..19: corridor green-wave; 20..23: EV preempt; 24: hold */

#define CTRF_SCEN_GRID_4X4      0
#define CTRF_SCEN_RUSH_HOUR     1
#define CTRF_SCEN_SPILLBACK_JAM 2
#define CTRF_SCEN_EV_PREEMPT    3
#define CTRF_NUM_SCENARIOS      4

typedef struct __attribute__((aligned(16))) {
    uint32_t rng_state;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;

    uint16_t tick;
    uint16_t max_ticks;
    uint8_t  max_q;            /* Spillback capacity per lane (20 normal, 12 spillback_jam) */
    uint8_t  ev_active;        /* Emergency vehicle active flag */
    uint8_t  ev_node;          /* Current intersection of ambulance (0..7) */
    uint8_t  ev_progress;      /* Progress across corridor (0..8) */

    /* Per-intersection state (8 nodes) */
    uint8_t  queue[CTRF_NODES][CTRF_DIRS]; /* 32 B: vehicles waiting on N,S,E,W approaches */
    uint8_t  phase[CTRF_NODES];            /* 8 B: 0=NS-Thru, 1=EW-Thru, 2=NS-Left, 3=EW-Left */
    uint8_t  yellow[CTRF_NODES];           /* 8 B: clearance timer (1 tick lost when switching) */
    uint8_t  phase_age[CTRF_NODES];        /* 8 B: ticks spent in current phase */

    uint32_t total_served;
    uint32_t total_arrived;
    uint32_t total_wait;
    uint32_t spillback_events;
    uint32_t ev_cleared;
    float    ep_return;
    uint32_t _pad[2];
} CTrafState;

#ifdef __cplusplus
static_assert((sizeof(CTrafState) % 16) == 0, "CTrafState must be 16-byte aligned");
#endif
