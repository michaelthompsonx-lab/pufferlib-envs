#pragma once
#include <stdint.h>

#ifndef CCHEM_HD
#ifdef __CUDACC__
#define CCHEM_HD __host__ __device__
#else
#define CCHEM_HD
#endif
#endif

#define CCHEM_MAX_ATOMS    14
#define CCHEM_NUM_ELEMENTS 6
#define CCHEM_NUM_ACTIONS  32
#define CCHEM_OBS_SIZE     192

/* Elements: 0=C(val 4), 1=N(val 3), 2=O(val 2), 3=F(val 1), 4=S(val 2), 5=Cl(val 1) */
#define CCHEM_EL_C   0
#define CCHEM_EL_N   1
#define CCHEM_EL_O   2
#define CCHEM_EL_F   3
#define CCHEM_EL_S   4
#define CCHEM_EL_CL  5

enum CChemScenario {
    CCHEM_SCEN_QED_DRUG       = 0,
    CCHEM_SCEN_LOGP_OPT       = 1,
    CCHEM_SCEN_TPSA_TARGET    = 2,
    CCHEM_SCEN_SCAFFOLD_MATCH = 3,
    CCHEM_NUM_SCENARIOS       = 4
};

typedef struct CChemState {
    uint32_t rng_state;
    float    ep_return;
    int32_t  best_score_x1000;
    int32_t  cur_score_x1000;

    uint8_t  bond[CCHEM_MAX_ATOMS][CCHEM_MAX_ATOMS];
    uint8_t  atom_type[CCHEM_MAX_ATOMS];
    uint8_t  num_atoms;
    uint8_t  focus;
    uint8_t  prev_focus;
    uint8_t  rings5;
    uint8_t  rings6;
    uint8_t  steps;
    uint8_t  max_steps;
    uint8_t  target_type;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;
    uint8_t  pad[2];
} CChemState;
