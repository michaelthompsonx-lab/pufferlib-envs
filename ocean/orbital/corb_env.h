#pragma once
#include "corb_types.h"
#include <math.h>
#include <string.h>

static CORB_HD inline uint32_t corb_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x0AB17001u;
    return *s;
}

static CORB_HD inline float corb_rng_f(uint32_t* s) {
    return (float)(corb_rng_next(s) & 0xFFFFu) * (1.0f / 65536.0f);
}

static CORB_HD inline int corb_scen_from_name(const char* name) {
    if (!name) return CORB_SCEN_CW_DOCK;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'c') return CORB_SCEN_CW_DOCK;
    if (name[0] == 'd') return CORB_SCEN_DEBRIS_DODGE;
    if (name[0] == 't') return CORB_SCEN_TUMBLE_CAPTURE;
    if (name[0] == 'f') return CORB_SCEN_FUEL_OPTIMAL;
    return CORB_SCEN_CW_DOCK;
}

static CORB_HD inline void corb_reset(COrbState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(COrbState));
    st->rng_state = seed ? seed : 0x0AB1CAFEu;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(corb_rng_next(&st->rng_state) % CORB_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CORB_NUM_SCENARIOS);
    st->max_ticks = 200;
    st->fuel = (st->scen_id == CORB_SCEN_FUEL_OPTIMAL) ? 0.55f : 1.0f;

    /* Initial relative offset in LVLH: ~18-28m along-track + radial/cross-track offset */
    st->pos[0] = (corb_rng_f(&st->rng_state) - 0.5f) * 10.0f;
    st->pos[1] = 18.0f + corb_rng_f(&st->rng_state) * 10.0f;
    st->pos[2] = (corb_rng_f(&st->rng_state) - 0.5f) * 8.0f;
    st->vel[0] = (corb_rng_f(&st->rng_state) - 0.5f) * 0.4f;
    st->vel[1] = -0.25f + (corb_rng_f(&st->rng_state) - 0.5f) * 0.3f;
    st->vel[2] = (corb_rng_f(&st->rng_state) - 0.5f) * 0.3f;

    for (int k = 0; k < 3; k++) {
        st->att[k] = (corb_rng_f(&st->rng_state) - 0.5f) * 0.7f;
        st->omega[k] = (corb_rng_f(&st->rng_state) - 0.5f) * 0.12f;
    }

    if (st->scen_id == CORB_SCEN_TUMBLE_CAPTURE) {
        st->tgt_omega[0] = 0.04f;
        st->tgt_omega[1] = -0.05f;
        st->tgt_omega[2] = 0.03f;
    }

    if (st->scen_id == CORB_SCEN_DEBRIS_DODGE) {
        st->deb_pos[0][0] = 1.5f;  st->deb_pos[0][1] = 10.0f; st->deb_pos[0][2] = -1.0f;
        st->deb_vel[0][0] = -0.08f; st->deb_vel[0][1] = 0.0f; st->deb_vel[0][2] = 0.05f;
        st->deb_pos[1][0] = -2.0f; st->deb_pos[1][1] = 6.0f;  st->deb_pos[1][2] = 1.5f;
        st->deb_vel[1][0] = 0.07f; st->deb_vel[1][1] = 0.0f;  st->deb_vel[1][2] = -0.06f;
    } else {
        st->deb_pos[0][1] = -100.0f;
        st->deb_pos[1][1] = -100.0f;
    }

    float d = sqrtf(st->pos[0]*st->pos[0] + st->pos[1]*st->pos[1] + st->pos[2]*st->pos[2]);
    st->prev_dist = d;
    st->min_dist = d;
}

static CORB_HD inline void corb_write_obs(const COrbState* st, float* obs) {
    for (int i = 0; i < CORB_OBS_SIZE; i++) obs[i] = 0.0f;
    for (int k = 0; k < 3; k++) {
        obs[0 + k]  = st->pos[k] * 0.04f;
        obs[3 + k]  = st->vel[k] * 0.5f;
        obs[6 + k]  = (st->att[k] - st->tgt_att[k]);
        obs[9 + k]  = (st->omega[k] - st->tgt_omega[k]) * 2.0f;
        obs[12 + k] = st->tgt_att[k];
        obs[15 + k] = st->tgt_omega[k] * 5.0f;
    }
    float dist = sqrtf(st->pos[0]*st->pos[0] + st->pos[1]*st->pos[1] + st->pos[2]*st->pos[2]);
    float speed = sqrtf(st->vel[0]*st->vel[0] + st->vel[1]*st->vel[1] + st->vel[2]*st->vel[2]);
    float radial_lat = sqrtf(st->pos[0]*st->pos[0] + st->pos[2]*st->pos[2]);
    obs[18] = dist * 0.04f;
    obs[19] = speed * 0.5f;
    obs[20] = radial_lat * 0.05f;
    obs[21] = st->fuel;
    obs[22] = (float)st->tick / (float)st->max_ticks;
    obs[23] = (float)st->dock_dwell * 0.2f;
    /* Unit direction vector to docking port */
    float inv_d = 1.0f / (dist + 1e-4f);
    obs[24] = -st->pos[0] * inv_d;
    obs[25] = -st->pos[1] * inv_d;
    obs[26] = -st->pos[2] * inv_d;
    /* Keep-out approach cone margin (positive inside 30-deg cone) */
    obs[27] = (st->pos[1] * 0.577f - radial_lat) * 0.05f;

    /* Debris relative positions & velocities (28..41) */
    for (int j = 0; j < 2; j++) {
        float dx = st->deb_pos[j][0] - st->pos[0];
        float dy = st->deb_pos[j][1] - st->pos[1];
        float dz = st->deb_pos[j][2] - st->pos[2];
        float dd = sqrtf(dx*dx + dy*dy + dz*dz);
        obs[28 + j*7 + 0] = dx * 0.05f;
        obs[28 + j*7 + 1] = dy * 0.05f;
        obs[28 + j*7 + 2] = dz * 0.05f;
        obs[28 + j*7 + 3] = st->deb_vel[j][0] * 2.0f;
        obs[28 + j*7 + 4] = st->deb_vel[j][1] * 2.0f;
        obs[28 + j*7 + 5] = st->deb_vel[j][2] * 2.0f;
        obs[28 + j*7 + 6] = 1.0f / (dd + 0.5f);
    }
    for (int k = 0; k < 6; k++) obs[42 + k] = st->last_act[k];
    if (st->scen_id < CORB_NUM_SCENARIOS) obs[48 + st->scen_id] = 1.0f;
}

static CORB_HD inline float corb_step(COrbState* st, const float act[CORB_NUM_ACTIONS]) {
    if (st->done) return 0.0f;
    st->tick++;

    float u[3], tau[3];
    float thrust_l1 = 0.0f;
    for (int k = 0; k < 3; k++) {
        float uk = act[k];
        if (uk > 1.0f) uk = 1.0f; else if (uk < -1.0f) uk = -1.0f;
        float tk = act[3 + k];
        if (tk > 1.0f) tk = 1.0f; else if (tk < -1.0f) tk = -1.0f;
        if (st->fuel <= 0.0f) uk = 0.0f;
        u[k] = uk;
        tau[k] = tk;
        st->last_act[k] = uk;
        st->last_act[3 + k] = tk;
        thrust_l1 += fabsf(uk);
    }

    /* Integrate Clohessy-Wiltshire / Hill orbital equations with 4 RK/Euler substeps (dt_total = 0.5s) */
    const float n_orb = 0.045f; /* Scaled orbital rate so Coriolis & tidal gravity are strongly felt in 200 ticks */
    const float dt = 0.125f;
    const float a_max = 0.45f;
    const float alpha_max = 0.35f;
    const float mass_inv = 1.0f / (0.65f + 0.35f * st->fuel);

    for (int sub = 0; sub < 4; sub++) {
        float ax = 3.0f * n_orb * n_orb * st->pos[0] + 2.0f * n_orb * st->vel[1] + u[0] * a_max * mass_inv;
        float ay = -2.0f * n_orb * st->vel[0] + u[1] * a_max * mass_inv;
        float az = -n_orb * n_orb * st->pos[2] + u[2] * a_max * mass_inv;

        st->vel[0] += ax * dt; st->pos[0] += st->vel[0] * dt;
        st->vel[1] += ay * dt; st->pos[1] += st->vel[1] * dt;
        st->vel[2] += az * dt; st->pos[2] += st->vel[2] * dt;

        for (int k = 0; k < 3; k++) {
            st->omega[k] += tau[k] * alpha_max * dt;
            if (st->omega[k] > 1.5f) st->omega[k] = 1.5f;
            else if (st->omega[k] < -1.5f) st->omega[k] = -1.5f;
            st->att[k] += st->omega[k] * dt;
            st->tgt_att[k] += st->tgt_omega[k] * dt;
        }
    }

    /* Propellant consumption */
    st->fuel -= thrust_l1 * 0.0022f;
    if (st->fuel < 0.0f) st->fuel = 0.0f;

    /* Move orbital debris */
    int debris_hit = 0;
    if (st->scen_id == CORB_SCEN_DEBRIS_DODGE) {
        for (int j = 0; j < 2; j++) {
            for (int k = 0; k < 3; k++) st->deb_pos[j][k] += st->deb_vel[j][k] * 0.5f;
            float dx = st->deb_pos[j][0] - st->pos[0];
            float dy = st->deb_pos[j][1] - st->pos[1];
            float dz = st->deb_pos[j][2] - st->pos[2];
            if (dx*dx + dy*dy + dz*dz < 1.6f * 1.6f) debris_hit = 1;
        }
    }

    float dist = sqrtf(st->pos[0]*st->pos[0] + st->pos[1]*st->pos[1] + st->pos[2]*st->pos[2]);
    float speed = sqrtf(st->vel[0]*st->vel[0] + st->vel[1]*st->vel[1] + st->vel[2]*st->vel[2]);
    float att_err = 0.0f, rate_err = 0.0f;
    for (int k = 0; k < 3; k++) {
        float ae = st->att[k] - st->tgt_att[k];
        float re = st->omega[k] - st->tgt_omega[k];
        att_err += ae * ae;
        rate_err += re * re;
    }
    att_err = sqrtf(att_err);
    rate_err = sqrtf(rate_err);
    if (dist < st->min_dist) st->min_dist = dist;

    /* Dense shaping: approach progress + attitude alignment + fuel efficiency */
    float progress = st->prev_dist - dist;
    st->prev_dist = dist;
    float fuel_pen = (st->scen_id == CORB_SCEN_FUEL_OPTIMAL) ? 0.025f : 0.008f;
    float reward = 0.22f * progress - 0.008f * dist - 0.025f * att_err - fuel_pen * thrust_l1 - 0.005f;

    /* Keep-out cone violation check when within 12m (must stay in front y > -0.5) */
    if (dist < 12.0f && st->pos[1] < -1.0f) {
        reward -= 0.08f;
    }

    /* Soft docking check: within 0.65m, speed < 0.35 m/s, attitude error < 0.25 rad */
    if (dist < 0.65f && speed < 0.35f && att_err < 0.25f && rate_err < 0.25f) {
        st->dock_dwell++;
        reward += 0.45f;
        if (st->dock_dwell >= 5) {
            st->done = 1;
            st->won = 1;
            reward += 8.0f + 4.0f * st->fuel;
        }
    } else {
        st->dock_dwell = 0;
    }

    /* Collision / debris hit / out-of-bounds */
    if (debris_hit || (dist < 0.45f && speed >= 0.85f) || dist > 60.0f) {
        st->done = 1;
        reward -= 6.0f;
    } else if (st->tick >= st->max_ticks) {
        st->done = 1;
    }

    st->ep_return += reward;
    return reward;
}

static CORB_HD inline float corb_score(const COrbState* st) {
    return (st->won ? 100.0f : 0.0f) + (30.0f - st->min_dist) + 20.0f * st->fuel;
}
