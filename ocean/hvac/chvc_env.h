#pragma once
#include "chvc_types.h"
#include <math.h>
#include <string.h>

static CHVC_HD inline uint32_t chvc_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x47AC1001u;
    return *s;
}

static CHVC_HD inline float chvc_rng_f(uint32_t* s) {
    return (float)(chvc_rng_next(s) & 0xFFFFu) * (1.0f / 65536.0f);
}

static CHVC_HD inline int chvc_scen_from_name(const char* name) {
    if (!name) return CHVC_SCEN_SUMMER_PEAK;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 's' && name[1] == 'u') return CHVC_SCEN_SUMMER_PEAK;
    if (name[0] == 's' && name[1] == 'o') return CHVC_SCEN_SOLAR_MICROGRID;
    if (name[0] == 'h') return CHVC_SCEN_HEATWAVE_DR;
    if (name[0] == 'm') return CHVC_SCEN_MULTI_SEASON;
    return CHVC_SCEN_SUMMER_PEAK;
}

static CHVC_HD inline void chvc_update_weather(CHvcState* st) {
    /* Diurnal cycle: tick 0..95 -> hour 0..24 */
    float hr = (float)st->tick * 0.25f;
    float ang = (hr - 9.0f) * 0.26179939f; /* Peak temp around 15:00 */
    float s = sinf(ang);
    float base_t = 27.5f, amp_t = 7.5f;
    if (st->scen_id == CHVC_SCEN_HEATWAVE_DR) { base_t = 33.0f; amp_t = 8.5f; }
    else if (st->scen_id == CHVC_SCEN_MULTI_SEASON) { base_t = 18.0f; amp_t = 12.0f; }
    st->t_out = base_t + amp_t * s;

    /* Solar PV generation: 6:00..18:00 bell curve */
    float pv = 0.0f;
    if (hr > 6.0f && hr < 18.0f) {
        float ps = sinf((hr - 6.0f) * 0.26179939f);
        pv = 18.0f * ps * ps * st->cloud_factor;
    }
    st->solar_kw = pv;

    /* Time-of-Use tariff ($/kWh): Peak 14:00..20:00 */
    if (hr >= 14.0f && hr < 20.0f) {
        st->tariff = (st->scen_id == CHVC_SCEN_HEATWAVE_DR) ? 0.58f : 0.42f;
    } else if (hr >= 7.0f && hr < 22.0f) {
        st->tariff = 0.22f;
    } else {
        st->tariff = 0.11f;
    }
}

static CHVC_HD inline void chvc_reset(CHvcState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CHvcState));
    st->rng_state = seed ? seed : 0x47ACCAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(chvc_rng_next(&st->rng_state) % CHVC_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CHVC_NUM_SCENARIOS);
    st->max_ticks = 96; /* 24 hours at 15-min intervals */
    st->soc = 0.50f;
    st->co2_ppm = 480.0f;
    st->cloud_factor = 0.85f;
    for (int z = 0; z < CHVC_ZONES; z++) {
        st->setpoint[z] = (z == 1) ? 21.0f : 22.5f; /* Zone 1 = server/core runs cooler */
        st->temp[z] = st->setpoint[z] + (chvc_rng_f(&st->rng_state) - 0.5f) * 3.0f;
    }
    chvc_update_weather(st);
}

static CHVC_HD inline void chvc_write_obs(const CHvcState* st, float* obs) {
    for (int i = 0; i < CHVC_OBS_SIZE; i++) obs[i] = 0.0f;
    float hr = (float)st->tick * 0.25f;
    for (int z = 0; z < CHVC_ZONES; z++) {
        obs[0 + z]  = (st->temp[z] - 22.0f) * 0.1f;
        obs[4 + z]  = (st->temp[z] - st->setpoint[z]) * 0.2f;
        obs[8 + z]  = (st->setpoint[z] - 22.0f) * 0.2f;
    }
    obs[12] = (st->t_out - 22.0f) * 0.05f;
    obs[13] = st->solar_kw * 0.05f;
    obs[14] = st->soc;
    obs[15] = st->tariff * 2.0f;
    obs[16] = (st->co2_ppm - 400.0f) * 0.001f;
    obs[17] = st->cloud_factor;
    obs[18] = sinf(hr * 0.26179939f);
    obs[19] = cosf(hr * 0.26179939f);
    obs[20] = (float)st->tick / (float)st->max_ticks;
    obs[21] = st->peak_kw * 0.04f;
    obs[22] = st->total_cost * 0.02f;
    /* Lookahead tariff indicator (next 2 hours peak warning) */
    obs[23] = (hr >= 12.0f && hr < 20.0f) ? 1.0f : 0.0f;
    for (int k = 0; k < CHVC_NUM_ACTIONS; k++) obs[24 + k] = st->last_act[k];
    if (st->scen_id < CHVC_NUM_SCENARIOS) obs[30 + st->scen_id] = 1.0f;
}

static CHVC_HD inline float chvc_step(CHvcState* st, const float act[CHVC_NUM_ACTIONS]) {
    if (st->done) return 0.0f;
    float u[CHVC_NUM_ACTIONS];
    for (int k = 0; k < CHVC_NUM_ACTIONS; k++) {
        float v = act[k];
        if (v > 1.0f) v = 1.0f; else if (v < -1.0f) v = -1.0f;
        u[k] = v;
        st->last_act[k] = v;
    }

    float hr = (float)st->tick * 0.25f;
    float occ = (hr >= 8.0f && hr <= 18.0f) ? 1.0f : 0.2f;
    float vent = 0.5f * (u[5] + 1.0f); /* 0..1 fresh air damper */

    /* 1. RC-network thermal update across 4 coupled zones (dt = 0.25h) */
    float next_t[CHVC_ZONES];
    float hvac_elec_kw = 0.0f;
    static const float cap_inv[4] = {0.22f, 0.25f, 0.20f, 0.18f};
    static const float int_load[4] = {1.2f, 2.8f, 1.0f, 0.8f}; /* Zone 1 server rack heat */

    for (int z = 0; z < CHVC_ZONES; z++) {
        float q_out = 0.16f * (st->t_out - st->temp[z]);
        float q_adj = 0.0f;
        if (z > 0) q_adj += 0.08f * (st->temp[z - 1] - st->temp[z]);
        if (z < 3) q_adj += 0.08f * (st->temp[z + 1] - st->temp[z]);
        float q_sol = (z == 3 ? 0.18f : 0.06f) * st->solar_kw; /* Atrium gets strong sun */
        float q_occ = int_load[z] * occ;
        float q_vent = 0.12f * vent * (st->t_out - st->temp[z]);
        float q_hvac = u[z] * 8.5f; /* Positive = heat, negative = cool (kW thermal) */

        hvac_elec_kw += fabsf(q_hvac) * (1.0f / 3.4f); /* COP = 3.4 */
        next_t[z] = st->temp[z] + cap_inv[z] * (q_out + q_adj + q_sol + q_occ + q_vent + q_hvac);
        if (next_t[z] < 5.0f) next_t[z] = 5.0f;
        if (next_t[z] > 48.0f) next_t[z] = 48.0f;
    }
    for (int z = 0; z < CHVC_ZONES; z++) st->temp[z] = next_t[z];

    /* Indoor CO2 dynamics */
    st->co2_ppm += 55.0f * occ - 85.0f * vent * ((st->co2_ppm - 400.0f) * 0.002f);
    if (st->co2_ppm < 400.0f) st->co2_ppm = 400.0f;
    if (st->co2_ppm > 2000.0f) st->co2_ppm = 2000.0f;

    /* 2. Battery BESS dispatch (40 kWh capacity, +/-12 kW max power, 92% efficiency) */
    float bat_kw = u[4] * 12.0f; /* +charge, -discharge */
    float new_soc = st->soc + (bat_kw >= 0.0f ? (bat_kw * 0.96f) : (bat_kw * 1.04f)) * (0.25f / 40.0f);
    if (new_soc > 1.0f) { bat_kw = (1.0f - st->soc) * (40.0f / (0.25f * 0.96f)); new_soc = 1.0f; }
    if (new_soc < 0.05f) { bat_kw = (0.05f - st->soc) * (40.0f / (0.25f * 1.04f)); new_soc = 0.05f; }
    st->soc = new_soc;

    /* 3. Net grid power, ToU cost, peak demand, and thermal comfort */
    float base_load_kw = 2.0f + 2.5f * occ + 0.4f * vent;
    float net_grid_kw = hvac_elec_kw + base_load_kw + bat_kw - st->solar_kw;
    float step_cost = (net_grid_kw > 0.0f) ? (net_grid_kw * 0.25f * st->tariff) : (net_grid_kw * 0.25f * 0.05f);
    st->total_cost += step_cost;
    float peak_pen = 0.0f;
    if (net_grid_kw > st->peak_kw) {
        if (net_grid_kw > 12.0f) peak_pen = (net_grid_kw - st->peak_kw) * 0.05f;
        st->peak_kw = net_grid_kw;
    }

    float err_sum = 0.0f;
    int all_ok = 1;
    for (int z = 0; z < CHVC_ZONES; z++) {
        float dz = fabsf(st->temp[z] - st->setpoint[z]);
        err_sum += dz;
        if (dz > 2.2f) all_ok = 0;
    }
    if (all_ok) st->comfort_ok++;
    float co2_pen = (st->co2_ppm > 1000.0f) ? ((st->co2_ppm - 1000.0f) * 0.0005f) : 0.0f;

    float reward = (all_ok ? 0.16f : 0.0f) - 0.05f * err_sum - 0.18f * step_cost - peak_pen - co2_pen;

    /* 4. Advance clock & stochastic clouds */
    st->tick++;
    float dc = (chvc_rng_f(&st->rng_state) - 0.5f) * ((st->scen_id == CHVC_SCEN_SOLAR_MICROGRID) ? 0.35f : 0.12f);
    st->cloud_factor += dc;
    if (st->cloud_factor < 0.2f) st->cloud_factor = 0.2f;
    if (st->cloud_factor > 1.0f) st->cloud_factor = 1.0f;
    chvc_update_weather(st);

    if (st->tick >= st->max_ticks) {
        st->done = 1;
        float ok_frac = (float)st->comfort_ok / (float)st->max_ticks;
        if (ok_frac >= 0.85f && st->total_cost <= 36.0f) {
            st->won = 1;
            reward += 4.0f;
        }
    }
    st->ep_return += reward;
    return reward;
}

static CHVC_HD inline float chvc_score(const CHvcState* st) {
    return (float)st->comfort_ok * 2.0f - st->total_cost * 2.0f;
}
