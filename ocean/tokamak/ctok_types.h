#pragma once
#include <stdint.h>

#ifndef CTOK_HD
#ifdef __CUDACC__
#define CTOK_HD __host__ __device__
#else
#define CTOK_HD
#endif
#endif

#define CTOK_NUM_COILS   8
#define CTOK_NUM_ACTIONS 8
#define CTOK_OBS_SIZE    96

enum CTokScenario {
    CTOK_SCEN_VDE_STABILIZE    = 0,
    CTOK_SCEN_SHAPE_TRACK      = 1,
    CTOK_SCEN_DROPLET_DIVERTOR = 2,
    CTOK_SCEN_ELM_MITIGATE     = 3,
    CTOK_NUM_SCENARIOS         = 4
};

/* 8 PF/OH Magnetic Coils (TCV-inspired symmetric upper/lower poloidal field coil set):
 *  0,1: Upper/Lower Vertical Field (E1, E8) -> Radial R control & vertical balance
 *  2,3: Upper/Lower Shaping Pair (E2, E7)   -> Vertical Z stabilization & elongation kappa
 *  4,5: Upper/Lower Outer Shaping (F1, F8)  -> Triangularity delta & X-point strike
 *  6:   Central Solenoid (OH)               -> Plasma current Ip inductive drive
 *  7:   Fast In-Vessel Vertical Coil (G)    -> High-bandwidth VDE vertical stabilization & ELM kick
 */
typedef struct CTokState {
    uint32_t rng_state;
    float    ep_return;

    float    coil_i[CTOK_NUM_COILS];
    float    last_v[CTOK_NUM_COILS];

    float    r;             /* Major radius R (m, nominal 0.88, wall [0.64, 1.12]) */
    float    vr;
    float    z;             /* Vertical position Z (m, nominal 0.0, wall [-0.28, +0.28]) */
    float    vz;
    float    ip;            /* Plasma current Ip (MA normalized, nominal 1.0) */
    float    kappa;         /* Elongation kappa (1.1..2.1, nominal 1.65) */
    float    delta;         /* Triangularity delta (-0.2..0.65, nominal 0.35) */
    float    beta_n;        /* Normalized beta (Troyon limit 3.2) */
    float    elm_energy;    /* Edge pedestal pressure buildup (ELM triggers > 1.0) */
    float    target_r;
    float    target_z;
    float    target_ip;
    float    target_kappa;
    float    target_delta;
    float    mean_track_err;
    float    wall_clearance;

    uint16_t tick;
    uint16_t max_ticks;
    uint16_t elm_count;
    uint16_t stable_ticks;
    uint8_t  disrupted;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;
    uint8_t  pad[11];
} CTokState;
