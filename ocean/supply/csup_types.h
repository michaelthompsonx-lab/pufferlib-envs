#pragma once
#include <stdint.h>

#ifndef CSUP_HD
#ifdef __CUDACC__
#define CSUP_HD __host__ __device__
#else
#define CSUP_HD
#endif
#endif

#define CSUP_STAGES      4
#define CSUP_MAX_LEAD    4
#define CSUP_NUM_ACTIONS 28
#define CSUP_OBS_SIZE    160

/* Actions for active echelon st->cur_stage (0=Retailer..3=Factory):
 *  0..15: Standard order quantity q = a * 2 (0..30 units)
 * 16..23: Expedited express order q = (a - 15) * 2 (2..16 units, 1-tick lead, 1.6x cost)
 * 24:     Normal retail pricing + order 10
 * 25:     Promo discount (+25% demand, -15% margin) + order 14
 * 26:     Surge price (-25% demand, +25% margin) + order 6
 * 27:     Emergency transshipment / safety buffer hold (order 4, transfer 4 from upstream)
 */
enum CSupScenario {
    CSUP_SCEN_BEER_GAME       = 0,
    CSUP_SCEN_PERISHABLE_COLD = 1,
    CSUP_SCEN_DISRUPTION_NET  = 2,
    CSUP_SCEN_SEASONAL_SURGE  = 3,
    CSUP_NUM_SCENARIOS        = 4
};

typedef struct CSupState {
    uint32_t rng_state;
    float    ep_return;
    int32_t  profit_cents;
    uint32_t total_demand;
    uint32_t total_sales;
    uint32_t total_lost;
    uint32_t total_spoil;
    uint32_t bullwhip_sq;

    int16_t  inv[CSUP_STAGES];
    int16_t  backlog[CSUP_STAGES];
    int16_t  pipe[CSUP_STAGES][CSUP_MAX_LEAD];
    int16_t  age[CSUP_STAGES][3]; /* Perishable freshness buckets: 0=fresh, 1=mid, 2=expiring */
    int16_t  last_order[CSUP_STAGES];
    int16_t  last_demand;
    int16_t  prev_demand;
    uint16_t tick;
    uint16_t max_ticks;

    uint8_t  lead_time[CSUP_STAGES];
    uint8_t  disrupted_ticks[CSUP_STAGES];
    uint8_t  price_mode; /* 0=normal, 1=promo, 2=surge */
    uint8_t  cur_stage;
    uint8_t  scen_id;
    uint8_t  multi_task;
    uint8_t  done;
    uint8_t  won;
    uint8_t  pad[10];
} CSupState;
