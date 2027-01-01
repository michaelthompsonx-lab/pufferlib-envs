#ifndef CPDE_TYPES_H
#define CPDE_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>

#ifdef __CUDACC__
#define CPDE_HD __host__ __device__ __forceinline__
#else
#define CPDE_HD static inline
#endif

#define CPDE_N           64
#define CPDE_NS_GRID     8      /* 8x8 = 64 periodic grid for 2D Navier-Stokes */
#define CPDE_CGL_N       32     /* 32 complex points = 64 real components */
#define CPDE_ACT_DIM     8
#define CPDE_OBS_SIZE    72     /* 64 field values + 8 summary/diagnostic features */
#define CPDE_MAX_STEPS   200
#define CPDE_NUM_TASKS   8

#ifndef CPDE_PI
#define CPDE_PI 3.14159265358979323846
#endif

typedef enum {
    CPDE_BURGERS          = 0,  /* 1D Viscous Burgers shock stabilization */
    CPDE_KS               = 1,  /* 1D Kuramoto-Sivashinsky chaotic flame front */
    CPDE_ALLEN_CAHN       = 2,  /* 1D Allen-Cahn bistable reaction-diffusion */
    CPDE_CONV_DIFF        = 3,  /* 1D Unstable advection-diffusion-reaction tracking */
    CPDE_WAVE             = 4,  /* 1D Nonlinear Sine-Gordon wave suppression */
    CPDE_FISHER_KPP       = 5,  /* 1D Fisher-KPP nonlinear traveling wave */
    CPDE_GINZBURG_LANDAU  = 6,  /* 1D Complex Ginzburg-Landau defect turbulence */
    CPDE_NAVIER_STOKES_2D = 7   /* 2D Incompressible Kolmogorov Navier-Stokes (8x8) */
} CPdeTaskId;

typedef struct {
    int32_t id;
    const char* name;
    float L;            /* Domain length */
    float dt;           /* Inner substep size */
    int32_t substeps;   /* Inner IMEX substeps per RL action */
    float nu;           /* Viscosity / diffusion / wave speed^2 */
    float p1;           /* Task-specific parameter 1 (advection c, gamma, damping, etc.) */
    float p2;           /* Task-specific parameter 2 (reaction alpha, c2, forcing amp, etc.) */
    float act_scale;    /* Control actuator amplitude */
    float ctrl_cost;    /* LQR action penalty weight lambda_a */
    float obs_scale;    /* Normalization divisor for observation field */
    int32_t has_v;      /* 1 if uses velocity field v[64] (Wave) */
    int32_t is_2d;      /* 1 if 2D 8x8 periodic grid (Navier-Stokes) */
    int32_t has_ref;    /* 1 if non-zero reference tracking profile */
} CPdeTaskSpec;

/* Precomputed exact spectral linear operators (host-computed in FP64, stored FP32).
 * R[i][j]: implicit linear resolvent matrix applied as u_new[i] = sum_j R[i][j] * rhs[j].
 * P[i][j]: secondary operator:
 *   - For NAVIER_STOKES_2D: exact 2D periodic Poisson inverse (-laplacian)^+ (psi = P * omega)
 *   - For WAVE: exact spectral second-derivative c^2 * dt * D2 (for v_rhs = v + dt*(c^2*D2*u - ...))
 *   - Unused for other 1D tasks.
 * B[i][a]: localized Gaussian actuator matrix (64 x 8).
 */
typedef struct {
    float R[CPDE_N][CPDE_N];
    float dR[CPDE_N][CPDE_N];     /* Residual resolvent: R - I (preserves FP32 accuracy in TF32 MMA!) */
    float P[CPDE_N][CPDE_N];
    float B[CPDE_N][CPDE_ACT_DIM];
    float dx;
    float dt;
    int32_t substeps;
    int32_t task_id;
    float nu;
    float p1;
    float p2;
    float act_scale;
    float ctrl_cost;
    float obs_scale;
    int32_t has_v;
    int32_t is_2d;
    int32_t has_ref;
    int32_t pad[3];
} CPdeOperators;

/* Flat POD per-environment PDE state (832 bytes, 16-byte aligned). */
typedef struct {
    float u[CPDE_N];          /* Primary PDE state (256B) */
    float v[CPDE_N];          /* Velocity field for Wave / scratch (256B) */
    float u_ref[CPDE_N];      /* Reference profile for tracking (256B) */
    float last_act[CPDE_ACT_DIM]; /* Last applied action (32B) */
    float ep_return;
    float last_mse;
    uint32_t rng;
    int32_t step;
    int32_t task_id;
    float ref_phase;
    float init_mse;
    int32_t pad;
} CPdeState;

/* Fast deterministic xorshift32 + uniform/normal helpers */
CPDE_HD uint32_t cpde_xorshift32(uint32_t* state) {
    uint32_t x = *state;
    if (x == 0u) x = 0x6d2b79f5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

CPDE_HD float cpde_randf(uint32_t* rng) {
    return (float)(cpde_xorshift32(rng) >> 8) * (1.0f / 16777216.0f);
}

CPDE_HD float cpde_rand_uniform(uint32_t* rng, float lo, float hi) {
    return lo + (hi - lo) * cpde_randf(rng);
}

CPDE_HD float cpde_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

#endif /* CPDE_TYPES_H */
