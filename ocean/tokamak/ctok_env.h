#pragma once
#include "ctok_types.h"
#include <math.h>
#include <string.h>

static CTOK_HD inline uint32_t ctok_rng_next(uint32_t* s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 0x70CA3A11u;
    return *s;
}

static CTOK_HD inline float ctok_randf(uint32_t* s) {
    return (float)(ctok_rng_next(s) & 0xFFFFu) * (1.0f / 65536.0f);
}

static CTOK_HD inline float ctok_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static CTOK_HD inline int ctok_scen_from_name(const char* name) {
    if (!name) return CTOK_SCEN_VDE_STABILIZE;
    if (name[0] == 'a' && name[1] == 'l' && name[2] == 'l') return -1;
    if (name[0] == 'v') return CTOK_SCEN_VDE_STABILIZE;
    if (name[0] == 's') return CTOK_SCEN_SHAPE_TRACK;
    if (name[0] == 'd') return CTOK_SCEN_DROPLET_DIVERTOR;
    if (name[0] == 'e') return CTOK_SCEN_ELM_MITIGATE;
    return CTOK_SCEN_VDE_STABILIZE;
}

static CTOK_HD inline void ctok_update_targets(CTokState* st) {
    float t = (float)st->tick * 0.05f;
    if (st->scen_id == CTOK_SCEN_VDE_STABILIZE) {
        st->target_r = 0.88f;
        st->target_z = 0.00f;
        st->target_ip = 1.00f;
        st->target_kappa = 1.65f;
        st->target_delta = 0.35f;
    } else if (st->scen_id == CTOK_SCEN_SHAPE_TRACK) {
        /* Smooth multi-phase TCV shape sculpting waveform */
        st->target_r = 0.88f + 0.04f * sinf(t * 0.6f);
        st->target_z = 0.06f * sinf(t * 0.8f);
        st->target_ip = 1.00f + 0.12f * sinf(t * 0.4f);
        st->target_kappa = 1.60f + 0.18f * sinf(t * 0.5f);
        st->target_delta = 0.32f + 0.15f * cosf(t * 0.5f);
    } else if (st->scen_id == CTOK_SCEN_DROPLET_DIVERTOR) {
        /* High-elongation diverted X-point configuration (harder vertical instability!) */
        st->target_r = 0.86f;
        st->target_z = -0.05f;
        st->target_ip = 1.10f;
        st->target_kappa = 1.85f;
        st->target_delta = 0.45f;
    } else {
        /* ELM mitigation: high-beta H-mode plasma */
        st->target_r = 0.88f;
        st->target_z = 0.02f;
        st->target_ip = 1.05f;
        st->target_kappa = 1.70f;
        st->target_delta = 0.40f;
    }
}

static CTOK_HD inline void ctok_reset(CTokState* st, uint32_t seed, int scen_id) {
    uint8_t multi = (scen_id < 0) ? 1 : 0;
    memset(st, 0, sizeof(CTokState));
    st->rng_state = seed ? seed : 0x70CAF051u;
    st->multi_task = multi;
    st->scen_id = multi ? (uint8_t)(ctok_rng_next(&st->rng_state) % CTOK_NUM_SCENARIOS)
                        : (uint8_t)(scen_id % CTOK_NUM_SCENARIOS);
    st->max_ticks = 200;
    ctok_update_targets(st);

    /* Perturbed initial equilibrium near target */
    st->r = st->target_r + (ctok_randf(&st->rng_state) - 0.5f) * 0.05f;
    st->vr = (ctok_randf(&st->rng_state) - 0.5f) * 0.08f;
    st->z = st->target_z + (ctok_randf(&st->rng_state) - 0.5f) * 0.06f;
    st->vz = (ctok_randf(&st->rng_state) - 0.5f) * 0.12f;
    st->ip = st->target_ip + (ctok_randf(&st->rng_state) - 0.5f) * 0.08f;
    st->kappa = st->target_kappa + (ctok_randf(&st->rng_state) - 0.5f) * 0.10f;
    st->delta = st->target_delta + (ctok_randf(&st->rng_state) - 0.5f) * 0.08f;
    st->beta_n = 1.8f;
    st->elm_energy = 0.2f;
    st->wall_clearance = 0.20f;
    /* Nominal equilibrium coil currents */
    st->coil_i[0] = 0.25f; st->coil_i[1] = 0.25f;
    st->coil_i[2] = 0.35f; st->coil_i[3] = 0.35f;
    st->coil_i[4] = 0.20f; st->coil_i[5] = 0.20f;
    st->coil_i[6] = 0.50f; st->coil_i[7] = 0.00f;
}

static CTOK_HD inline void ctok_write_obs(const CTokState* st, float* obs) {
    for (int i = 0; i < CTOK_OBS_SIZE; i++) obs[i] = 0.0f;
    /* 0..15: Coil currents & previous voltage commands */
    for (int c = 0; c < CTOK_NUM_COILS; c++) {
        obs[c] = st->coil_i[c] * 0.5f;
        obs[8 + c] = st->last_v[c];
    }
    /* 16..39: Core plasma state & tracking errors (magnetic diagnostics + flux loops) */
    obs[16] = (st->r - 0.88f) * 4.0f;
    obs[17] = st->vr * 2.0f;
    obs[18] = st->z * 4.0f;
    obs[19] = st->vz * 2.0f;
    obs[20] = st->ip - 1.0f;
    obs[21] = st->kappa - 1.65f;
    obs[22] = st->delta - 0.35f;
    obs[23] = st->beta_n * 0.3f;
    obs[24] = st->elm_energy;
    obs[25] = st->wall_clearance * 4.0f;
    /* Errors vs reference targets */
    obs[26] = (st->r - st->target_r) * 5.0f;
    obs[27] = (st->z - st->target_z) * 5.0f;
    obs[28] = (st->ip - st->target_ip) * 3.0f;
    obs[29] = (st->kappa - st->target_kappa) * 3.0f;
    obs[30] = (st->delta - st->target_delta) * 3.0f;
    obs[31] = (float)st->tick / (float)st->max_ticks;

    /* 32..63: Synthetic 32-channel Mirnov magnetic pickup probes around vessel contour */
    for (int p = 0; p < 32; p++) {
        float ang = (float)p * (6.2831853f / 32.0f);
        float ca = cosf(ang), sa = sinf(ang);
        float pr = 0.88f + 0.25f * ca;
        float pz = 0.35f * sa;
        float dr = pr - st->r;
        float dz = pz - st->z;
        float dist2 = dr * dr + dz * dz + 0.04f;
        /* Poloidal field B_p ~ Ip / dist modulated by elongation & triangularity */
        float bp = st->ip / dist2 * (1.0f + 0.15f * (st->kappa - 1.5f) * (sa * sa - ca * ca) + 0.12f * st->delta * ca * sa * sa);
        obs[32 + p] = ctok_clampf(bp * 0.15f, -3.0f, 3.0f);
    }

    /* 64..79: Synthetic 16-channel vessel flux loops & scenario one-hot */
    for (int k = 0; k < 8; k++) {
        obs[64 + k] = (st->coil_i[k] - st->last_v[k]) * 0.5f;
    }
    obs[72] = st->target_r - 0.88f;
    obs[73] = st->target_z;
    obs[74] = st->target_ip - 1.0f;
    obs[75] = st->target_kappa - 1.65f;
    obs[76] = st->target_delta - 0.35f;
    if (st->scen_id < CTOK_NUM_SCENARIOS) obs[80 + st->scen_id] = 1.0f;
}

static CTOK_HD inline float ctok_step(CTokState* st, const float act[CTOK_NUM_ACTIONS]) {
    if (st->done) return 0.0f;
    const float dt = 0.02f; /* 20ms control cycle -> 4 seconds plasma shot */

    float v[CTOK_NUM_COILS];
    float v_sq = 0.0f;
    for (int c = 0; c < CTOK_NUM_COILS; c++) {
        v[c] = ctok_clampf(act[c], -1.0f, 1.0f);
        st->last_v[c] = v[c];
        v_sq += v[c] * v[c];
    }

    /* 1. RL Coil Dynamics (fast in-vessel G-coil index 7 has 4x faster bandwidth) */
    for (int c = 0; c < CTOK_NUM_COILS; c++) {
        float tau_inv = (c == 7) ? 18.0f : 5.5f;
        float r_decay = (c == 6) ? 0.6f : 1.8f;
        float target_i = v[c] * ((c == 7) ? 1.5f : 2.2f);
        st->coil_i[c] += dt * (tau_inv * (target_i - st->coil_i[c]) - r_decay * st->coil_i[c] * 0.2f);
        st->coil_i[c] = ctok_clampf(st->coil_i[c], -2.5f, 2.5f);
    }

    /* 2. Coupled MHD Plasma Equilibrium & Vertical Instability (Grad-Shafranov reduced model) */
    /* Symmetric vs antisymmetric coil combinations */
    float f_rad   = 0.5f * (st->coil_i[0] + st->coil_i[1]); /* Vertical field Bz -> pushes R inward */
    float f_z_e   = st->coil_i[0] - st->coil_i[1];          /* Radial field Br -> vertical force */
    float f_z_s   = st->coil_i[2] - st->coil_i[3];          /* Shaping vertical force */
    float f_kappa = 0.5f * (st->coil_i[2] + st->coil_i[3]); /* Quadrupole elongation field */
    float f_delta = 0.5f * (st->coil_i[4] + st->coil_i[5]); /* Hexapole triangularity field */
    float f_z_f   = st->coil_i[4] - st->coil_i[5];          /* Outer vertical trim */
    float f_oh    = st->coil_i[6];                          /* Central solenoid loop voltage */
    float f_fast  = st->coil_i[7];                          /* Fast in-vessel vertical coil */

    /* Vertical Instability Growth Rate increases strongly with elongation kappa! */
    float gamma_z = 9.5f + 14.0f * ctok_clampf(st->kappa - 1.3f, 0.0f, 1.0f);
    if (st->scen_id == CTOK_SCEN_DROPLET_DIVERTOR) gamma_z += 3.5f;

    /* Stochastic MHD turbulence / noise kick */
    float n_z = (ctok_randf(&st->rng_state) - 0.5f) * 0.35f;
    float n_r = (ctok_randf(&st->rng_state) - 0.5f) * 0.20f;

    /* Vertical dynamics: d(vz)/dt = +gamma_z * z (UNSTABLE!) - eddy_damping*vz + coil_force */
    float az = gamma_z * st->z - 3.2f * st->vz - 4.5f * f_fast - 2.2f * f_z_e - 1.8f * f_z_s - 0.8f * f_z_f + n_z;
    st->vz += dt * az;
    st->z += dt * st->vz;

    /* Radial dynamics (Shafranov shift equilibrium): hoop force increases with Ip & beta_n */
    float r_eq = 0.88f + 0.04f * (st->ip - 1.0f) + 0.02f * (st->beta_n - 1.8f) - 0.14f * (f_rad - 0.25f);
    float ar = -18.0f * (st->r - r_eq) - 5.0f * st->vr + n_r;
    st->vr += dt * ar;
    st->r += dt * st->vr;

    /* Plasma current Ip dynamics (inductive OH drive vs resistive decay) */
    float dip = 2.4f * (f_oh - 0.50f) - 0.55f * (st->ip - 1.0f);
    st->ip = ctok_clampf(st->ip + dt * dip, 0.1f, 2.0f);

    /* Elongation kappa & triangularity delta shaping relaxation */
    float k_eq = 1.35f + 0.85f * f_kappa;
    st->kappa = ctok_clampf(st->kappa + dt * 4.5f * (k_eq - st->kappa), 1.05f, 2.25f);
    float d_eq = 0.15f + 0.95f * f_delta;
    st->delta = ctok_clampf(st->delta + dt * 4.5f * (d_eq - st->delta), -0.25f, 0.75f);

    /* Beta_N & Edge-Localized Modes (ELM bursts in elm_mitigate) */
    float beta_eq = 1.6f + 0.55f * st->ip * (st->kappa - 1.0f);
    st->beta_n = ctok_clampf(st->beta_n + dt * 1.5f * (beta_eq - st->beta_n), 0.2f, 4.0f);
    if (st->scen_id == CTOK_SCEN_ELM_MITIGATE) {
        /* Small vertical jogs from fast coil pace small benign ELMs instead of giant crashes */
        float pacing = fabsf(f_fast) * 0.6f;
        st->elm_energy += dt * (0.65f * st->beta_n - pacing);
        if (st->elm_energy < 0.0f) st->elm_energy = 0.0f;
        if (st->elm_energy >= 1.0f) {
            st->elm_count++;
            st->elm_energy = 0.15f;
            st->vz += (ctok_randf(&st->rng_state) - 0.5f) * 0.8f;
            st->beta_n *= 0.85f;
        }
    }

    st->tick++;
    ctok_update_targets(st);

    /* 3. Wall Clearance & Disruption Detection (VDE / Radial Wall / Current Quench / Troyon Beta) */
    float wall_r = 0.24f - fabsf(st->r - 0.88f);
    float wall_z = 0.28f - fabsf(st->z);
    st->wall_clearance = wall_r < wall_z ? wall_r : wall_z;

    if (st->wall_clearance <= 0.0f || st->ip < 0.35f || st->beta_n > 3.5f) {
        st->disrupted = 1;
        st->done = 1;
        float r_dis = -4.0f;
        st->ep_return += r_dis;
        return r_dis;
    }

    /* 4. Tracking Reward + Control Effort Regularization */
    float er = (st->r - st->target_r) * 12.0f;
    float ez = (st->z - st->target_z) * 12.0f;
    float eip = (st->ip - st->target_ip) * 5.0f;
    float ek = (st->kappa - st->target_kappa) * 5.0f;
    float ed = (st->delta - st->target_delta) * 4.0f;
    float err_sq = er * er + ez * ez + eip * eip + ek * ek + ed * ed;
    st->mean_track_err += sqrtf(err_sq);

    float reward = 0.12f * expf(-0.35f * err_sq) - 0.004f * v_sq;
    if (err_sq < 0.6f) {
        st->stable_ticks++;
        reward += 0.04f;
    }
    if (st->scen_id == CTOK_SCEN_ELM_MITIGATE && st->elm_energy > 0.85f) {
        reward -= 0.03f;
    }

    if (st->tick >= st->max_ticks) {
        st->done = 1;
        if (!st->disrupted && st->stable_ticks >= 120) {
            st->won = 1;
            reward += 3.0f;
        }
    }

    st->ep_return += reward;
    return reward;
}

static CTOK_HD inline float ctok_score(const CTokState* st) {
    return (float)st->stable_ticks * 0.5f + (st->disrupted ? 0.0f : 50.0f);
}
