#ifndef CPDE_ENV_H
#define CPDE_ENV_H

#include "cpde_types.h"
#include "cpde_ops.h"

/* Reset a single PDE environment state with procedural multi-mode initial conditions. */
CPDE_HD void cpde_reset(CPdeState* s, int task_id, uint32_t seed) {
    if (task_id < 0 || task_id >= CPDE_NUM_TASKS) task_id = 0;
    s->rng = seed ? seed : 0x12345678u;
    s->task_id = task_id;
    s->step = 0;
    s->ep_return = 0.0f;
    s->ref_phase = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);

    for (int a = 0; a < CPDE_ACT_DIM; a++) s->last_act[a] = 0.0f;
    for (int i = 0; i < CPDE_N; i++) {
        s->u[i] = 0.0f;
        s->v[i] = 0.0f;
        s->u_ref[i] = 0.0f;
    }

    if (task_id == CPDE_NAVIER_STOKES_2D) {
        /* Random 2D multi-vortex initial vorticity field on 8x8 periodic grid */
        float a1 = cpde_rand_uniform(&s->rng, -1.2f, 1.2f);
        float a2 = cpde_rand_uniform(&s->rng, -1.0f, 1.0f);
        float a3 = cpde_rand_uniform(&s->rng, -0.8f, 0.8f);
        float p1 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        float p2 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        float p3 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        for (int y = 0; y < CPDE_NS_GRID; y++) {
            float py = (float)y * (6.2831853f / (float)CPDE_NS_GRID);
            for (int x = 0; x < CPDE_NS_GRID; x++) {
                float px = (float)x * (6.2831853f / (float)CPDE_NS_GRID);
                float w = a1 * sinf(px + py + p1)
                        + a2 * cosf(2.0f * px - py + p2)
                        + a3 * sinf(2.0f * py + p3);
                s->u[y * CPDE_NS_GRID + x] = w;
            }
        }
    } else if (task_id == CPDE_GINZBURG_LANDAU) {
        /* 32 complex sites: u[0..31] = Re(A), u[32..63] = Im(A) */
        float a1 = cpde_rand_uniform(&s->rng, 0.4f, 1.0f);
        float a2 = cpde_rand_uniform(&s->rng, -0.6f, 0.6f);
        float p1 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        float p2 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        for (int i = 0; i < CPDE_CGL_N; i++) {
            float th = (float)i * (6.2831853f / (float)CPDE_CGL_N);
            s->u[i]              = a1 * cosf(th + p1) + a2 * sinf(2.0f * th + p2);
            s->u[CPDE_CGL_N + i] = a1 * sinf(th + p1) + a2 * cosf(2.0f * th + p2);
        }
    } else {
        /* 1D periodic multi-mode smooth initial profile */
        float c1 = cpde_rand_uniform(&s->rng, -1.0f, 1.0f);
        float c2 = cpde_rand_uniform(&s->rng, -0.7f, 0.7f);
        float c3 = cpde_rand_uniform(&s->rng, -0.4f, 0.4f);
        float p1 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        float p2 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        float p3 = cpde_rand_uniform(&s->rng, 0.0f, 6.2831853f);
        float scale = (task_id == CPDE_ALLEN_CAHN || task_id == CPDE_FISHER_KPP) ? 0.6f : 1.0f;
        for (int i = 0; i < CPDE_N; i++) {
            float th = (float)i * (6.2831853f / (float)CPDE_N);
            float val = scale * (c1 * sinf(th + p1) + c2 * sinf(2.0f * th + p2) + c3 * cosf(3.0f * th + p3));
            if (task_id == CPDE_FISHER_KPP) {
                /* Non-negative initial population bump in [0.1, 0.9] */
                val = 0.45f + 0.35f * sinf(th + p1) + 0.15f * cosf(2.0f * th + p2);
            }
            s->u[i] = val;
            if (task_id == CPDE_WAVE) {
                s->v[i] = 0.4f * (c2 * cosf(th + p2) - c3 * sinf(2.0f * th + p3));
            }
            if (task_id == CPDE_CONV_DIFF) {
                s->u_ref[i] = 0.5f * sinf(th - s->ref_phase);
            }
        }
    }

    float mse = 0.0f;
    for (int i = 0; i < CPDE_N; i++) {
        float d = s->u[i] - s->u_ref[i];
        mse += d * d;
    }
    mse *= (1.0f / (float)CPDE_N);
    s->last_mse = mse;
    s->init_mse = (mse > 1e-4f) ? mse : 1e-4f;
}

/* Compute explicit nonlinear + forcing RHS elementwise for grid point i in [0..63].
 * u_in[64]: current field u (or vorticity omega for NS2D)
 * aux[64]:  for WAVE: current v; for NS2D: streamfunction psi = P * omega; else unused
 * ba_i:     precomputed (B * a)[i] control injection
 * Returns explicit rhs[i] ready for implicit Tensor Core resolvent R * rhs.
 */
CPDE_HD float cpde_explicit_rhs_point(
    int task_id, int i, const float* u_in, const float* aux,
    float ba_i, float dt, float dx, float p1, float p2)
{
    const float ui = u_in[i];
    if (task_id == CPDE_BURGERS || task_id == CPDE_KS) {
        /* Conservative centered flux: -d/dx(0.5 * u^2) = -(u_{i+1}^2 - u_{i-1}^2) / (4*dx)
         * Blended 2/3 conservative + 1/3 advective (skew-symmetric energy-conserving!) */
        int ip = (i + 1) & 63;
        int im = (i - 1) & 63;
        float up = u_in[ip];
        float um = u_in[im];
        float flux = -(up * up - um * um) / (4.0f * dx);
        float adv  = -ui * (up - um) / (2.0f * dx);
        float nl   = (2.0f / 3.0f) * flux + (1.0f / 3.0f) * adv;
        return ui + dt * (nl + ba_i);
    } else if (task_id == CPDE_ALLEN_CAHN) {
        /* Reaction: +gamma * (u - u^3) */
        float nl = p1 * (ui - ui * ui * ui);
        return ui + dt * (nl + ba_i);
    } else if (task_id == CPDE_CONV_DIFF) {
        /* Linear advection+diffusion+reaction handled implicitly in R; only control injection here */
        return ui + dt * ba_i;
    } else if (task_id == CPDE_WAVE) {
        /* aux[i] = (P * u)[i] = dt * c^2 * d_xx u; nonlinear term = -dt * beta * sin(u) */
        /* Note: caller passes v[i] separately; see cpde_wave path */
        return aux[i] + dt * (-p2 * sinf(ui) + ba_i);
    } else if (task_id == CPDE_FISHER_KPP) {
        /* Bounded logistic reaction: +r * u * (1 - |u|) (prevents finite-time -inf blowup under negative control) */
        float nl = p1 * ui * (1.0f - fabsf(ui));
        return ui + dt * (nl + ba_i);
    } else if (task_id == CPDE_GINZBURG_LANDAU) {
        /* Complex cubic saturation: -(1 + i*c2) * |A|^2 * A */
        int idx = i & 31;
        float ar = u_in[idx];
        float ai = u_in[32 + idx];
        float mag2 = ar * ar + ai * ai;
        float nl = (i < 32) ? (-mag2 * (ar - p2 * ai)) : (-mag2 * (ai + p2 * ar));
        return ui + dt * (nl + ba_i);
    } else {
        /* CPDE_NAVIER_STOKES_2D: 8x8 periodic grid
         * aux[64] = streamfunction psi = P * omega
         * vx = d(psi)/dy, vy = -d(psi)/dx
         * Advection: -(vx * dw/dx + vy * dw/dy) + f_kolm(y) + ba_i
         */
        int x = i & 7;
        int y = i >> 3;
        int xp = (x + 1) & 7, xm = (x - 1) & 7;
        int yp = (y + 1) & 7, ym = (y - 1) & 7;
        float inv2dx = 0.5f / dx;
        float vx = (aux[yp * 8 + x] - aux[ym * 8 + x]) * inv2dx;
        float vy = -(aux[y * 8 + xp] - aux[y * 8 + xm]) * inv2dx;
        float dwdx = (u_in[y * 8 + xp] - u_in[y * 8 + xm]) * inv2dx;
        float dwdy = (u_in[yp * 8 + x] - u_in[ym * 8 + x]) * inv2dx;
        /* Kolmogorov sinusoidal forcing: p1 * cos(p2 * y) */
        float py = (float)y * dx;
        float forcing = p1 * cosf(p2 * py);
        return ui + dt * (-(vx * dwdx + vy * dwdy) + forcing + ba_i);
    }
}

/* Write 72-float observation vector from current state. */
CPDE_HD void cpde_write_obs(const CPdeState* s, float obs_scale, float* out) {
    float inv_sc = 1.0f / obs_scale;
    float mse = 0.0f;
    float linf = 0.0f;
    float energy = 0.0f;
    for (int i = 0; i < CPDE_N; i++) {
        float u_i = s->u[i];
        float err = u_i - s->u_ref[i];
        out[i] = cpde_clampf(err * inv_sc, -5.0f, 5.0f);
        mse += err * err;
        float ae = fabsf(err);
        if (ae > linf) linf = ae;
        energy += u_i * u_i;
    }
    mse *= (1.0f / (float)CPDE_N);
    energy *= (1.0f / (float)CPDE_N);
    float act_e = 0.0f;
    for (int a = 0; a < CPDE_ACT_DIM; a++) act_e += s->last_act[a] * s->last_act[a];
    act_e *= (1.0f / (float)CPDE_ACT_DIM);

    out[64] = cpde_clampf(sqrtf(mse) * inv_sc, 0.0f, 5.0f);
    out[65] = cpde_clampf(linf * inv_sc, 0.0f, 5.0f);
    out[66] = cpde_clampf(sqrtf(energy) * inv_sc, 0.0f, 5.0f);
    out[67] = cpde_clampf(sqrtf(act_e), 0.0f, 2.0f);
    out[68] = (float)s->step * (1.0f / (float)CPDE_MAX_STEPS);
    out[69] = (float)s->task_id * (1.0f / (float)CPDE_NUM_TASKS);
    out[70] = sinf(s->ref_phase);
    out[71] = cosf(s->ref_phase);
}

/* Host reference CPU step using exact FP32 matmul (matches GPU Tensor Core math). */
static inline void cpde_step_cpu(
    CPdeState* s, const CPdeOperators* ops, const float* raw_act,
    float* reward_out, int* done_out, int auto_reset)
{
    float act[CPDE_ACT_DIM];
    float act_sq = 0.0f;
    for (int a = 0; a < CPDE_ACT_DIM; a++) {
        float c = cpde_clampf(raw_act[a], -1.0f, 1.0f);
        act[a] = c;
        s->last_act[a] = c;
        act_sq += c * c;
    }

    /* Precompute control forcing ba = B * act (constant across substeps) */
    float ba[CPDE_N];
    for (int i = 0; i < CPDE_N; i++) {
        float sum = 0.0f;
        for (int a = 0; a < CPDE_ACT_DIM; a++) sum += ops->B[i][a] * act[a];
        ba[i] = sum;
    }

    float rhs[CPDE_N];
    float aux[CPDE_N];
    float next_u[CPDE_N];

    const int tid = ops->task_id;
    for (int sub = 0; sub < ops->substeps; sub++) {
        if (tid == CPDE_NAVIER_STOKES_2D) {
            /* 1. Poisson streamfunction: psi = P * omega */
            for (int i = 0; i < CPDE_N; i++) {
                float acc = 0.0f;
                for (int j = 0; j < CPDE_N; j++) acc += ops->P[i][j] * s->u[j];
                aux[i] = acc;
            }
            /* 2. Explicit advection + forcing + control */
            for (int i = 0; i < CPDE_N; i++) {
                rhs[i] = cpde_explicit_rhs_point(tid, i, s->u, aux, ba[i], ops->dt, ops->dx, ops->p1, ops->p2);
            }
            /* 3. Implicit viscous solve: omega_new = R * rhs */
            for (int i = 0; i < CPDE_N; i++) {
                float acc = 0.0f;
                for (int j = 0; j < CPDE_N; j++) acc += ops->R[i][j] * rhs[j];
                s->u[i] = acc;
            }
        } else if (tid == CPDE_WAVE) {
            /* 1. Spectral Laplacian: aux = (dt * c^2 * D2) * u = P * u */
            for (int i = 0; i < CPDE_N; i++) {
                float acc = 0.0f;
                for (int j = 0; j < CPDE_N; j++) acc += ops->P[i][j] * s->u[j];
                aux[i] = acc;
            }
            /* 2. Explicit velocity update RHS */
            for (int i = 0; i < CPDE_N; i++) {
                rhs[i] = s->v[i] + cpde_explicit_rhs_point(tid, i, s->u, aux, ba[i], ops->dt, ops->dx, ops->p1, ops->p2);
            }
            /* 3. Implicit velocity damping: v_new = R * rhs, u_new = u + dt * v_new */
            for (int i = 0; i < CPDE_N; i++) {
                float acc = 0.0f;
                for (int j = 0; j < CPDE_N; j++) acc += ops->R[i][j] * rhs[j];
                s->v[i] = acc;
                s->u[i] += ops->dt * acc;
            }
        } else {
            /* 1. Explicit nonlinear + control RHS */
            for (int i = 0; i < CPDE_N; i++) {
                rhs[i] = cpde_explicit_rhs_point(tid, i, s->u, NULL, ba[i], ops->dt, ops->dx, ops->p1, ops->p2);
            }
            /* 2. Implicit linear spectral resolvent: u_new = R * rhs */
            for (int i = 0; i < CPDE_N; i++) {
                float acc = 0.0f;
                for (int j = 0; j < CPDE_N; j++) acc += ops->R[i][j] * rhs[j];
                next_u[i] = acc;
            }
            for (int i = 0; i < CPDE_N; i++) s->u[i] = next_u[i];
        }
    }

    /* Compute LQR tracking/stabilization cost & blowup check */
    float mse = 0.0f;
    int diverged = 0;
    for (int i = 0; i < CPDE_N; i++) {
        float ui = s->u[i];
        if (!(ui > -50.0f && ui < 50.0f)) { diverged = 1; break; }
        float d = ui - s->u_ref[i];
        mse += d * d;
    }
    mse *= (1.0f / (float)CPDE_N);
    if (tid == CPDE_WAVE && !diverged) {
        float ve = 0.0f;
        for (int i = 0; i < CPDE_N; i++) ve += s->v[i] * s->v[i];
        mse += 0.25f * ve * (1.0f / (float)CPDE_N);
    }

    s->step += 1;
    s->last_mse = diverged ? 25.0f : mse;
    float ctrl_pen = ops->ctrl_cost * act_sq * (1.0f / (float)CPDE_ACT_DIM);
    /* Smooth bounded per-step reward in [-5, +1]:
     * r = exp(-mse) - ctrl_pen (positive when field is stabilized near target,
     * classic ControlGym LQR reward shifted into [0,1]-friendly RL scale!) */
    float r = diverged ? -5.0f : (expf(-mse) - ctrl_pen);
    s->ep_return += r;

    int done = (diverged || s->step >= CPDE_MAX_STEPS) ? 1 : 0;
    if (reward_out) *reward_out = r;
    if (done_out) *done_out = done;

    if (done && auto_reset) {
        uint32_t next_seed = cpde_xorshift32(&s->rng);
        cpde_reset(s, s->task_id, next_seed);
    }
}

#endif /* CPDE_ENV_H */
