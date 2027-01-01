#ifndef CPDE_OPS_H
#define CPDE_OPS_H

#include "cpde_types.h"
#include <string.h>
#include <ctype.h>

static const CPdeTaskSpec CPDE_TASK_SPECS[CPDE_NUM_TASKS] = {
    /* 0: burgers */
    { CPDE_BURGERS, "burgers",
      6.283185307179586f, 0.02f, 4, 0.05f, 0.0f, 0.0f,
      1.5f, 0.05f, 2.0f, 0, 0, 0 },
    /* 1: kuramoto_sivashinsky (chaotic L=22) */
    { CPDE_KS, "ks",
      22.0f, 0.025f, 4, 1.0f, 0.0f, 0.0f,
      1.2f, 0.05f, 3.0f, 0, 0, 0 },
    /* 2: allen_cahn (bistable reaction-diffusion, eps=0.005, gamma=2.0) */
    { CPDE_ALLEN_CAHN, "allen_cahn",
      2.0f, 0.02f, 4, 0.005f, 2.0f, 0.0f,
      2.0f, 0.05f, 1.5f, 0, 0, 0 },
    /* 3: convection_diffusion (unstable open-loop c=1.5, nu=0.05, alpha=0.5, tracking) */
    { CPDE_CONV_DIFF, "conv_diff",
      6.283185307179586f, 0.02f, 4, 0.05f, 1.5f, 0.5f,
      2.0f, 0.05f, 2.0f, 0, 0, 1 },
    /* 4: wave (nonlinear Sine-Gordon damped wave, c^2=1.0, zeta=0.1, beta=0.5) */
    { CPDE_WAVE, "wave",
      6.283185307179586f, 0.02f, 4, 1.0f, 0.1f, 0.5f,
      2.0f, 0.05f, 2.0f, 1, 0, 0 },
    /* 5: fisher_kpp (traveling wave suppression, D=0.1, r=1.5) */
    { CPDE_FISHER_KPP, "fisher_kpp",
      10.0f, 0.025f, 4, 0.1f, 1.5f, 0.0f,
      2.0f, 0.05f, 1.5f, 0, 0, 0 },
    /* 6: ginzburg_landau (1D Complex Ginzburg-Landau, c1=1.5, c2=-1.5, mu=1.0) */
    { CPDE_GINZBURG_LANDAU, "ginzburg_landau",
      20.0f, 0.02f, 4, 1.0f, 1.5f, -1.5f,
      1.5f, 0.05f, 2.0f, 0, 0, 0 },
    /* 7: navier_stokes_2d (2D Kolmogorov forced vorticity on 8x8 periodic [0,2pi)^2) */
    { CPDE_NAVIER_STOKES_2D, "ns2d",
      6.283185307179586f, 0.02f, 4, 0.04f, 0.6f, 2.0f,
      2.0f, 0.05f, 3.0f, 0, 1, 0 }
};

static inline const CPdeTaskSpec* cpde_task_spec(int task_id) {
    if (task_id < 0 || task_id >= CPDE_NUM_TASKS) task_id = 0;
    return &CPDE_TASK_SPECS[task_id];
}

static inline int cpde_task_from_name(const char* name) {
    if (!name || !name[0]) return CPDE_BURGERS;
    char buf[64];
    int n = 0;
    for (int i = 0; name[i] && n < 62; i++) {
        char c = name[i];
        if (c == '-') c = '_';
        buf[n++] = (char)tolower((unsigned char)c);
    }
    buf[n] = '\0';
    const char* s = buf;
    if (strncmp(s, "pde_", 4) == 0) s += 4;
    if (strcmp(s, "burgers") == 0 || strcmp(s, "burgers_1d") == 0) return CPDE_BURGERS;
    if (strcmp(s, "ks") == 0 || strcmp(s, "kuramoto_sivashinsky") == 0) return CPDE_KS;
    if (strcmp(s, "allen_cahn") == 0 || strcmp(s, "ac") == 0) return CPDE_ALLEN_CAHN;
    if (strcmp(s, "conv_diff") == 0 || strcmp(s, "convection_diffusion") == 0 || strcmp(s, "adr") == 0) return CPDE_CONV_DIFF;
    if (strcmp(s, "wave") == 0 || strcmp(s, "sine_gordon") == 0) return CPDE_WAVE;
    if (strcmp(s, "fisher_kpp") == 0 || strcmp(s, "fisher") == 0 || strcmp(s, "kpp") == 0) return CPDE_FISHER_KPP;
    if (strcmp(s, "ginzburg_landau") == 0 || strcmp(s, "cgl") == 0) return CPDE_GINZBURG_LANDAU;
    if (strcmp(s, "ns2d") == 0 || strcmp(s, "navier_stokes") == 0 || strcmp(s, "navier_stokes_2d") == 0) return CPDE_NAVIER_STOKES_2D;
    return CPDE_BURGERS;
}

/* Precompute exact periodic spectral linear resolvent R[64][64], secondary operator P[64][64],
 * and localized Gaussian actuator matrix B[64][8] in FP64, stored as FP32. */
static inline void cpde_init_operators(int task_id, CPdeOperators* ops) {
    if (task_id < 0 || task_id >= CPDE_NUM_TASKS) task_id = 0;
    const CPdeTaskSpec* sp = &CPDE_TASK_SPECS[task_id];
    memset(ops, 0, sizeof(CPdeOperators));
    ops->task_id = task_id;
    ops->dt = sp->dt;
    ops->substeps = sp->substeps;
    ops->nu = sp->nu;
    ops->p1 = sp->p1;
    ops->p2 = sp->p2;
    ops->act_scale = sp->act_scale;
    ops->ctrl_cost = sp->ctrl_cost;
    ops->obs_scale = sp->obs_scale;
    ops->has_v = sp->has_v;
    ops->is_2d = sp->is_2d;
    ops->has_ref = sp->has_ref;
    ops->dx = sp->is_2d ? (sp->L / (float)CPDE_NS_GRID)
                        : (task_id == CPDE_GINZBURG_LANDAU ? (sp->L / (float)CPDE_CGL_N)
                                                           : (sp->L / (float)CPDE_N));

    const double dt = (double)sp->dt;
    const double L  = (double)sp->L;

    /* 1. Build localized Gaussian actuator matrix B[64][8] */
    if (task_id == CPDE_NAVIER_STOKES_2D) {
        /* 8 localized 2D vorticity jets arranged in a 4x2 staggered grid on [0, 2pi)^2 */
        const double sigma = 0.85;
        for (int a = 0; a < CPDE_ACT_DIM; a++) {
            double cx = ((double)(a % 4) + 0.5) * (L / 4.0);
            double cy = ((double)(a / 4) + 0.5) * (L / 2.0);
            for (int y = 0; y < CPDE_NS_GRID; y++) {
                double py = (double)y * (L / (double)CPDE_NS_GRID);
                double dy = py - cy;
                if (dy > 0.5 * L) dy -= L;
                if (dy < -0.5 * L) dy += L;
                for (int x = 0; x < CPDE_NS_GRID; x++) {
                    double px = (double)x * (L / (double)CPDE_NS_GRID);
                    double dx = px - cx;
                    if (dx > 0.5 * L) dx -= L;
                    if (dx < -0.5 * L) dx += L;
                    double g = exp(-0.5 * (dx * dx + dy * dy) / (sigma * sigma));
                    ops->B[y * CPDE_NS_GRID + x][a] = (float)(sp->act_scale * g);
                }
            }
        }
    } else if (task_id == CPDE_GINZBURG_LANDAU) {
        /* 4 real actuators (a=0..3) + 4 imag actuators (a=4..7) on 32 complex sites */
        const double sigma = L / 10.0;
        for (int a = 0; a < CPDE_ACT_DIM; a++) {
            int is_imag = (a >= 4) ? 1 : 0;
            int slot = a & 3;
            double cx = ((double)slot + 0.5) * (L / 4.0);
            for (int i = 0; i < CPDE_CGL_N; i++) {
                double x = (double)i * (L / (double)CPDE_CGL_N);
                double dx = x - cx;
                if (dx > 0.5 * L) dx -= L;
                if (dx < -0.5 * L) dx += L;
                double g = exp(-0.5 * (dx * dx) / (sigma * sigma));
                ops->B[is_imag * CPDE_CGL_N + i][a] = (float)(sp->act_scale * g);
            }
        }
    } else {
        /* 8 evenly spaced localized Gaussian actuators on [0, L) */
        const double sigma = L / 16.0;
        for (int a = 0; a < CPDE_ACT_DIM; a++) {
            double cx = ((double)a + 0.5) * (L / (double)CPDE_ACT_DIM);
            for (int i = 0; i < CPDE_N; i++) {
                double x = (double)i * (L / (double)CPDE_N);
                double dx = x - cx;
                if (dx > 0.5 * L) dx -= L;
                if (dx < -0.5 * L) dx += L;
                double g = exp(-0.5 * (dx * dx) / (sigma * sigma));
                ops->B[i][a] = (float)(sp->act_scale * g);
            }
        }
    }

    /* 2. Build exact periodic spectral resolvent R[64][64] and secondary operator P[64][64] */
    if (task_id == CPDE_NAVIER_STOKES_2D) {
        /* 2D periodic DFT on 8x8 grid:
         *   R = (I - dt * nu * laplacian)^(-1) -> eigenvalue 1 / (1 + dt * nu * (kx^2 + ky^2))
         *   P = (-laplacian)^+                 -> eigenvalue 1 / (kx^2 + ky^2) for (kx,ky) != (0,0)
         */
        const int G = CPDE_NS_GRID;
        const double invN = 1.0 / (double)(G * G);
        for (int iy = 0; iy < G; iy++) {
            for (int ix = 0; ix < G; ix++) {
                int i = iy * G + ix;
                for (int jy = 0; jy < G; jy++) {
                    for (int jx = 0; jx < G; jx++) {
                        int j = jy * G + jx;
                        double sumR = 0.0;
                        double sumP = 0.0;
                        for (int ky_i = 0; ky_i < G; ky_i++) {
                            int ky = (ky_i <= G / 2) ? ky_i : (ky_i - G);
                            double wy = (2.0 * CPDE_PI / L) * (double)ky;
                            for (int kx_i = 0; kx_i < G; kx_i++) {
                                int kx = (kx_i <= G / 2) ? kx_i : (kx_i - G);
                                double wx = (2.0 * CPDE_PI / L) * (double)kx;
                                double k2 = wx * wx + wy * wy;
                                double ang = 2.0 * CPDE_PI * ((double)(kx * (ix - jx) + ky * (iy - jy)) / (double)G);
                                double c = cos(ang);
                                double eigR = 1.0 / (1.0 + dt * (double)sp->nu * k2);
                                sumR += eigR * c;
                                if (kx != 0 || ky != 0) {
                                    sumP += (1.0 / k2) * c;
                                }
                            }
                        }
                        ops->R[i][j] = (float)(invN * sumR);
                        ops->P[i][j] = (float)(invN * sumP);
                    }
                }
            }
        }
    } else if (task_id == CPDE_GINZBURG_LANDAU) {
        /* 1D Complex Ginzburg-Landau on N=32 complex points:
         *   dA/dt = (1 + i*c1) d_xx A + mu * A - (1 + i*c2) |A|^2 A + B*a
         *   Linear operator in Fourier mode k: L_k = (mu - w_k^2) + i * (-c1 * w_k^2)
         *   Implicit resolvent: 1 / (1 - dt * L_k) = (a_k + i * b_k) / (a_k^2 + b_k^2)
         *   where a_k = 1 - dt*(mu - w_k^2), b_k = dt * c1 * w_k^2.
         *   Packed in 64x64 real block form: [Re(A); Im(A)]
         */
        const int M = CPDE_CGL_N;
        const double invM = 1.0 / (double)M;
        const double mu = (double)sp->nu;   /* 1.0 */
        const double c1 = (double)sp->p1;   /* 1.5 */
        for (int i = 0; i < M; i++) {
            for (int j = 0; j < M; j++) {
                double reSum = 0.0;
                double imSum = 0.0;
                for (int ki = 0; ki < M; ki++) {
                    int k = (ki <= M / 2) ? ki : (ki - M);
                    double w = (2.0 * CPDE_PI / L) * (double)k;
                    double w2 = w * w;
                    double ak = 1.0 - dt * (mu - w2);
                    double bk = dt * c1 * w2;
                    double denom = ak * ak + bk * bk;
                    /* 1 / (ak - i*bk) = (ak + i*bk) / denom? Check:
                     * 1 - dt*L_k = (1 - dt*(mu - w2)) - i*(dt*(-c1*w2)) = ak + i*bk.
                     * So 1 / (1 - dt*L_k) = (ak - i*bk) / (ak^2 + bk^2)! */
                    double gr = ak / denom;
                    double gi = -bk / denom;
                    double ang = 2.0 * CPDE_PI * (double)(k * (i - j)) / (double)M;
                    double ca = cos(ang), sa = sin(ang);
                    /* (gr + i*gi) * (ca + i*sa) */
                    reSum += gr * ca - gi * sa;
                    imSum += gr * sa + gi * ca;
                }
                float r_re = (float)(invM * reSum);
                float r_im = (float)(invM * imSum);
                ops->R[i][j]         =  r_re;
                ops->R[i][M + j]     = -r_im;
                ops->R[M + i][j]     =  r_im;
                ops->R[M + i][M + j] =  r_re;
            }
        }
    } else if (task_id == CPDE_WAVE) {
        /* 1D Nonlinear Sine-Gordon damped wave:
         *   du/dt = v
         *   dv/dt = c^2 * d_xx u - zeta * v - beta * sin(u) + B*a
         * Semi-implicit IMEX step:
         *   P = dt * c^2 * D2  (exact spectral 2nd-derivative scaled by dt * c^2)
         *   R = (1 / (1 + dt * zeta)) * I  (or mild hyper-damping (1 / (1 + dt*zeta + dt*0.002*w^2)))
         *   v_new = R * (v + P * u + dt * (-beta * sin(u) + B*a))
         *   u_new = u + dt * v_new
         */
        const double invN = 1.0 / (double)CPDE_N;
        const double c2   = (double)sp->nu;
        const double zeta = (double)sp->p1;
        for (int i = 0; i < CPDE_N; i++) {
            for (int j = 0; j < CPDE_N; j++) {
                double sumR = 0.0;
                double sumP = 0.0;
                for (int ki = 0; ki < CPDE_N; ki++) {
                    int k = (ki <= CPDE_N / 2) ? ki : (ki - CPDE_N);
                    double w = (2.0 * CPDE_PI / L) * (double)k;
                    double w2 = w * w;
                    double ang = 2.0 * CPDE_PI * (double)(k * (i - j)) / (double)CPDE_N;
                    double ca = cos(ang);
                    /* Mild spectral damping + linear friction guarantees unconditional stability */
                    double eigR = 1.0 / (1.0 + dt * (zeta + 0.005 * w2));
                    double eigP = -dt * c2 * w2;
                    /* Zero out Nyquist cosine inconsistency? cos(pi*(i-j)) is real & symmetric. */
                    sumR += eigR * ca;
                    sumP += eigP * ca;
                }
                ops->R[i][j] = (float)(invN * sumR);
                ops->P[i][j] = (float)(invN * sumP);
            }
        }
    } else {
        /* 1D periodic scalar PDEs:
         *   BURGERS / ALLEN_CAHN / FISHER_KPP: L_k = -nu * w^2
         *   KS:                                L_k = +w^2 - w^4
         *   CONV_DIFF:                         L_k = -i*c*w - nu*w^2 + alpha (exact Crank-Nicolson!)
         */
        const double invN = 1.0 / (double)CPDE_N;
        for (int i = 0; i < CPDE_N; i++) {
            for (int j = 0; j < CPDE_N; j++) {
                double sumR = 0.0;
                for (int ki = 0; ki < CPDE_N; ki++) {
                    int k = (ki <= CPDE_N / 2) ? ki : (ki - CPDE_N);
                    double w = (2.0 * CPDE_PI / L) * (double)k;
                    double w2 = w * w;
                    double ang = 2.0 * CPDE_PI * (double)(k * (i - j)) / (double)CPDE_N;
                    double ca = cos(ang), sa = sin(ang);
                    if (task_id == CPDE_CONV_DIFF) {
                        /* Exact IMEX backward-Euler resolvent: 1 / (1 - dt * (-nu*w^2 + alpha - i*c*w))
                         * Set Nyquist imag part to 0 to keep operator strictly real. */
                        double c_adv = (ki == CPDE_N / 2) ? 0.0 : (double)sp->p1;
                        double alpha = (double)sp->p2;
                        double re_d = 1.0 - dt * (-(double)sp->nu * w2 + alpha);
                        double im_d = dt * c_adv * w; /* 1 - dt*(-i*c*w) = 1 + i*dt*c*w */
                        double denom = re_d * re_d + im_d * im_d;
                        double gr = re_d / denom;
                        double gi = -im_d / denom;
                        sumR += gr * ca - gi * sa;
                    } else if (task_id == CPDE_KS) {
                        /* Kuramoto-Sivashinsky: L_k = w^2 - w^4 */
                        double eig = 1.0 / (1.0 - dt * (w2 - w2 * w2));
                        sumR += eig * ca;
                    } else {
                        /* Burgers, Allen-Cahn, Fisher-KPP: L_k = -nu * w^2 */
                        double eig = 1.0 / (1.0 + dt * (double)sp->nu * w2);
                        sumR += eig * ca;
                    }
                }
                ops->R[i][j] = (float)(invN * sumR);
            }
        }
    }

    /* 3. Precompute residual resolvent dR = R - I for FP32-accurate TF32 Tensor Core accumulation:
     *    u_new = rhs + TF32(rhs) * TF32(R - I)^T  (keeps O(1) identity in full 24-bit FP32!) */
    for (int i = 0; i < CPDE_N; i++) {
        for (int j = 0; j < CPDE_N; j++) {
            ops->dR[i][j] = ops->R[i][j] - ((i == j) ? 1.0f : 0.0f);
        }
    }
}

#endif /* CPDE_OPS_H */
