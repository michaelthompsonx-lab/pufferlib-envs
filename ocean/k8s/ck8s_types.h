#pragma once
#include <stdint.h>

#ifndef CK8S_HD
#ifdef __CUDACC__
#define CK8S_HD __host__ __device__
#else
#define CK8S_HD
#endif
#endif

#define CK8S_NODES        4
#define CK8S_QUEUE        8
#define CK8S_NUM_ACTIONS  36
#define CK8S_OBS_SIZE     192

enum CK8sScenario {
    CK8S_SCEN_GPU_DAG      = 0,
    CK8S_SCEN_THERMAL_DC   = 1,
    CK8S_SCEN_SLO_BURST    = 2,
    CK8S_SCEN_CARBON_AWARE = 3,
    CK8S_NUM_SCENARIOS     = 4
};

/* Job states */
#define CK8S_JOB_EMPTY   0
#define CK8S_JOB_QUEUED  1
#define CK8S_JOB_RUNNING 2
#define CK8S_JOB_DONE    3

typedef struct CK8sState {
    uint32_t rng_state;
    float    ep_return;
    uint32_t total_it_wh;
    uint32_t total_cool_wh;
    uint32_t total_carbon;
    uint32_t total_jct;

    int16_t  node_temp[CK8S_NODES];      /* tenths of deg C (e.g. 420 = 42.0C) */
    uint16_t node_power[CK8S_NODES];     /* Watts */
    uint16_t job_deadline[CK8S_QUEUE];
    uint16_t job_arrival[CK8S_QUEUE];
    uint16_t tick;
    uint16_t max_ticks;
    uint16_t jobs_done;
    uint16_t jobs_target;
    uint16_t slo_misses;
    uint16_t throttle_ticks;
    uint16_t peak_temp;
    uint16_t ambient_temp;

    uint8_t  node_cpu_cap[CK8S_NODES];
    uint8_t  node_gpu_cap[CK8S_NODES];
    uint8_t  node_mem_cap[CK8S_NODES];
    uint8_t  node_cpu_used[CK8S_NODES];
    uint8_t  node_gpu_used[CK8S_NODES];
    uint8_t  node_mem_used[CK8S_NODES];

    uint8_t  job_state[CK8S_QUEUE];
    uint8_t  job_node[CK8S_QUEUE];
    uint8_t  job_cpu[CK8S_QUEUE];
    uint8_t  job_gpu[CK8S_QUEUE];
    uint8_t  job_mem[CK8S_QUEUE];
    uint8_t  job_rem[CK8S_QUEUE];
    uint8_t  job_dur[CK8S_QUEUE];
    uint8_t  job_deps[CK8S_QUEUE];
    uint8_t  job_prio[CK8S_QUEUE];

    uint8_t  crac_mode;       /* 0=ECO, 1=NORMAL, 2=TURBO */
    uint8_t  carbon_phase;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;
    uint8_t  completed_mask;
    uint8_t  wave_idx;
} CK8sState;
