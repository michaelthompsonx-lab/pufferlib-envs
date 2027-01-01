#pragma once
#include <stdint.h>

#ifndef CSAT_HD
#ifdef __CUDACC__
#define CSAT_HD __host__ __device__
#else
#define CSAT_HD
#endif
#endif

#define CSAT_MAX_VARS       16
#define CSAT_ORIG_CLAUSES   64
#define CSAT_LEARNED_MAX    16
#define CSAT_MAX_CLAUSES    (CSAT_ORIG_CLAUSES + CSAT_LEARNED_MAX)
#define CSAT_NUM_ACTIONS    32
#define CSAT_OBS_SIZE       192

enum CSatScenario {
    CSAT_SCEN_3SAT     = 0,
    CSAT_SCEN_UNSAT    = 1,
    CSAT_SCEN_COLORING = 2,
    CSAT_SCEN_MAXSAT   = 3,
    CSAT_NUM_SCENARIOS = 4
};

typedef struct CSatState {
    uint32_t rng_state;
    float    ep_return;
    uint16_t cl_pos[CSAT_MAX_CLAUSES];
    uint16_t cl_neg[CSAT_MAX_CLAUSES];
    uint16_t val_true;
    uint16_t val_false;
    uint16_t planted_sol;
    uint16_t best_sat_clauses;
    uint16_t orig_clauses;
    uint16_t learned_clauses;
    uint16_t conflicts;
    uint16_t propagations;
    uint16_t steps;
    uint16_t max_steps;
    uint8_t  dec_var[CSAT_MAX_VARS];
    uint8_t  dec_val[CSAT_MAX_VARS];
    uint8_t  dec_flipped[CSAT_MAX_VARS];
    uint8_t  trail_var[CSAT_MAX_VARS];
    uint8_t  trail_lvl[CSAT_MAX_VARS];
    uint8_t  var_act[CSAT_MAX_VARS];
    uint8_t  cl_weight[CSAT_ORIG_CLAUSES];
    uint8_t  dec_level;
    uint8_t  trail_len;
    uint8_t  num_vars;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;
    uint8_t  learned_head;
    uint8_t  pad[12];
} CSatState;
