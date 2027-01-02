#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CWIR_HD __host__ __device__
#else
#define CWIR_HD
#endif

#define CWIR_UES  8          /* 8 Mobile Users (UE 0..1 = URLLC priority, UE 2..7 = eMBB) */
#define CWIR_PRBS 4          /* 4 Orthogonal 5G NR Resource Blocks per TTI */
#define CWIR_OBS_SIZE 160
#define CWIR_NUM_ACTIONS 33  /* 0..31: (ue << 2) | pwr_mode (0=LOW,1=MED,2=HIGH,3=BEAM_NULL); 32: PRB_SLEEP */

#define CWIR_SCEN_EMBB_THROUGHPUT  0
#define CWIR_SCEN_URLLC_LATENCY    1
#define CWIR_SCEN_INTERFERENCE_JAM 2
#define CWIR_SCEN_GREEN_RAN        3
#define CWIR_NUM_SCENARIOS         4

typedef struct __attribute__((aligned(16))) {
    uint32_t rng_state;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;

    uint16_t tti;             /* Transmission Time Interval (0..32) -> 128 agent steps */
    uint16_t max_ttis;
    uint8_t  cur_prb;         /* 0..3 within current TTI */
    uint8_t  alloc_mask;      /* Bitmask of UEs already scheduled this TTI */
    uint16_t energy_used;     /* Cumulative BS energy units */

    /* Per-UE state */
    uint8_t  queue[CWIR_UES];        /* Buffered packets (0..32) */
    uint8_t  hol_age[CWIR_UES];      /* Head-of-line packet age in TTIs */
    uint8_t  ue_served[CWIR_UES];    /* Packets served to UE (fairness tracking) */
    uint8_t  interf[CWIR_PRBS];      /* Co-channel interference level per PRB (8..120) */
    uint8_t  _pad0[4];

    /* Channel gain matrix h[ue][prb] (Q8 scale 16..240) */
    uint8_t  chan[CWIR_UES][CWIR_PRBS]; /* 32 B */

    uint32_t total_delivered;
    uint32_t total_arrived;
    uint32_t urllc_drops;
    uint32_t slo_hits;
    float    ep_return;
    uint32_t _pad1[3];
} CWirState;

#ifdef __cplusplus
static_assert((sizeof(CWirState) % 16) == 0, "CWirState must be 16-byte aligned");
#endif
