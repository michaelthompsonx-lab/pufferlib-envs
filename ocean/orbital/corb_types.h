#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CORB_HD __host__ __device__
#else
#define CORB_HD
#endif

#define CORB_OBS_SIZE 80
#define CORB_NUM_ACTIONS 6   /* Continuous 6-DOF: [ux, uy, uz] RCS thrust + [tx, ty, tz] attitude torque */

#define CORB_SCEN_CW_DOCK        0
#define CORB_SCEN_DEBRIS_DODGE   1
#define CORB_SCEN_TUMBLE_CAPTURE 2
#define CORB_SCEN_FUEL_OPTIMAL   3
#define CORB_NUM_SCENARIOS       4

typedef struct __attribute__((aligned(16))) {
    uint32_t rng_state;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;

    uint16_t tick;
    uint16_t max_ticks;
    uint16_t dock_dwell;
    uint16_t _pad0;

    /* 6-DOF LVLH relative state (meters, m/s, rad, rad/s) */
    float pos[3];       /* x (radial), y (along-track), z (cross-track) */
    float vel[3];
    float att[3];       /* roll, pitch, yaw error vs target docking port */
    float omega[3];     /* angular rates */

    /* Target tumble rates & propellant */
    float tgt_att[3];
    float tgt_omega[3];
    float fuel;         /* Remaining fuel (0..1) */
    float prev_dist;

    /* 2 orbital debris obstacles (pos xyz + radius) */
    float deb_pos[2][3];
    float deb_vel[2][3];

    float last_act[6];
    float ep_return;
    float min_dist;
} COrbState;

#ifdef __cplusplus
static_assert((sizeof(COrbState) % 16) == 0, "COrbState must be 16-byte aligned");
#endif
