#pragma once
#include <stdint.h>

#ifdef __CUDACC__
#define CHVC_HD __host__ __device__
#else
#define CHVC_HD
#endif

#define CHVC_ZONES 4
#define CHVC_OBS_SIZE 80
#define CHVC_NUM_ACTIONS 6   /* 6D continuous: hvac[0..3], battery_cmd, vent_damper */

#define CHVC_SCEN_SUMMER_PEAK     0
#define CHVC_SCEN_SOLAR_MICROGRID 1
#define CHVC_SCEN_HEATWAVE_DR     2
#define CHVC_SCEN_MULTI_SEASON    3
#define CHVC_NUM_SCENARIOS        4

typedef struct __attribute__((aligned(16))) {
    uint32_t rng_state;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;

    uint16_t tick;         /* 15-min intervals over 24h -> 96 ticks */
    uint16_t max_ticks;
    uint16_t comfort_ok;   /* Ticks where all zones inside [20.0, 24.5] C */
    uint16_t _pad0;

    float temp[CHVC_ZONES];      /* Indoor zone temps (C) */
    float setpoint[CHVC_ZONES];  /* Target comfort temp (C) */
    float co2_ppm;               /* Indoor CO2 concentration (400..1500 ppm) */
    float soc;                   /* Battery state-of-charge (0..1) */
    float t_out;                 /* Outdoor temperature (C) */
    float solar_kw;              /* Rooftop PV output (kW) */
    float tariff;                /* Electricity price ($/kWh) */
    float cloud_factor;          /* Stochastic cloud attenuation (0.2..1.0) */

    float total_cost;            /* Cumulative electricity cost ($) */
    float peak_kw;               /* Peak 15-min net grid draw (kW) */
    float last_act[CHVC_NUM_ACTIONS];
    float ep_return;
    float _pad1[1];
} CHvcState;

#ifdef __cplusplus
static_assert((sizeof(CHvcState) % 16) == 0, "CHvcState must be 16-byte aligned");
#endif
