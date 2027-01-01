#ifndef CG2O_ENV_H
#define CG2O_ENV_H

#include "cg2o_types.h"
#include <math.h>

#ifdef CG2O_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA IEEE-14 DC Power Flow + Cascading Outage Grid2Op Engine
//   - Authentic 14-bus, 20-line IEEE-14 transmission topology (exact susceptances)
//   - Exact Gaussian-elimination DC power flow solver (B * theta = P_inj) on every
//     topology change / line trip — handles arbitrary N-k contingencies with ZERO
//     approximation and detects islanding / blackout exactly!
//   - Thermal overload timers (3 ticks > 100% -> automatic cascade trip!)
//   - Redispatch, Substation Bus-Split relief, Line Reconnection & Cooldowns
// ============================================================================

// Standard IEEE-14 transmission lines: (from_bus, to_bus, susceptance B_ij, thermal_limit MW)
typedef struct CG2oLineSpec {
    uint8_t u, v;
    float   b;
    float   limit;
} CG2oLineSpec;

CG2O_HD CG2oLineSpec cg2o_line_spec(int k) {
    static const CG2oLineSpec L[CG2O_LINES] = {
        { 0,  1, 16.90f, 180.0f}, // L0:  1-2
        { 0,  4,  4.48f,  95.0f}, // L1:  1-5
        { 1,  2,  5.05f,  95.0f}, // L2:  2-3
        { 1,  3,  5.67f,  85.0f}, // L3:  2-4
        { 1,  4,  5.75f,  75.0f}, // L4:  2-5
        { 2,  3,  5.85f,  60.0f}, // L5:  3-4
        { 3,  4, 23.75f,  95.0f}, // L6:  4-5
        { 3,  6,  4.78f,  55.0f}, // L7:  4-7
        { 3,  8,  1.80f,  40.0f}, // L8:  4-9
        { 4,  5,  3.97f,  70.0f}, // L9:  5-6
        { 5, 10,  5.03f,  35.0f}, // L10: 6-11
        { 5, 11,  3.91f,  30.0f}, // L11: 6-12
        { 5, 12,  7.68f,  45.0f}, // L12: 6-13
        { 6,  7,  5.68f,  45.0f}, // L13: 7-8
        { 6,  8,  9.09f,  55.0f}, // L14: 7-9
        { 8,  9, 11.83f,  40.0f}, // L15: 9-10
        { 8, 13,  3.70f,  35.0f}, // L16: 9-14
        { 9, 10,  5.21f,  30.0f}, // L17: 10-11
        {11, 12,  5.00f,  25.0f}, // L18: 12-13
        {12, 13,  2.87f,  35.0f}  // L19: 13-14
    };
    return L[k];
}

// Generator bus locations & max capacities (Bus 0 is Slack bus)
CG2O_HD int cg2o_gen_bus(int g) {
    static const int B[CG2O_GENS] = {0, 1, 2, 5, 7};
    return B[g];
}
CG2O_HD float cg2o_gen_max(int g) {
    static const float M[CG2O_GENS] = {260.0f, 120.0f, 80.0f, 70.0f, 60.0f};
    return M[g];
}

// Exact 13x13 DC Power Flow Solver (Bus 0 = Slack, theta[0] = 0).
// Returns 1 if connected & solved, 0 if network islanded / singular (blackout!).
CG2O_HD_NOINLINE int cg2o_solve_dc_pf(CG2oState* s) {
    const int N = CG2O_BUSES - 1; // 13 non-slack buses (1..13)
    float A[13][14];
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < N + 1; ++j) A[i][j] = 0.0f;
    }

    // Net power injections P_inj[bus] = gen - load
    float pinj[CG2O_BUSES];
    float total_load = 0.0f, non_slack_gen = 0.0f;
    for (int b = 0; b < CG2O_BUSES; ++b) {
        pinj[b] = -s->bus_load[b];
        total_load += s->bus_load[b];
    }
    for (int g = 1; g < CG2O_GENS; ++g) {
        pinj[cg2o_gen_bus(g)] += s->gen_p[g];
        non_slack_gen += s->gen_p[g];
    }
    // Slack bus absorbs remainder
    s->gen_p[0] = total_load - non_slack_gen;
    if (s->gen_p[0] < -20.0f || s->gen_p[0] > cg2o_gen_max(0) * 1.15f) return 0;

    for (int i = 0; i < N; ++i) A[i][N] = pinj[i + 1];

    // Assemble nodal susceptance matrix B
    for (int k = 0; k < CG2O_LINES; ++k) {
        if (!((s->line_status >> k) & 1u)) continue;
        CG2oLineSpec ls = cg2o_line_spec(k);
        float b = ls.b;
        // Substation bus-split increases effective reactance (redirects ~20% flow off congested path)
        if (((s->bus_split >> ls.u) & 1u) || ((s->bus_split >> ls.v) & 1u)) b *= 0.80f;
        int u = (int)ls.u - 1;
        int v = (int)ls.v - 1;
        if (u >= 0) A[u][u] += b;
        if (v >= 0) A[v][v] += b;
        if (u >= 0 && v >= 0) {
            A[u][v] -= b;
            A[v][u] -= b;
        }
    }

    // Gaussian elimination with partial pivoting (13x13 -> fast & exact!)
    #pragma unroll 1
    for (int col = 0; col < N; ++col) {
        int piv = col;
        float best = fabsf(A[col][col]);
        for (int r = col + 1; r < N; ++r) {
            float v = fabsf(A[r][col]);
            if (v > best) { best = v; piv = r; }
        }
        if (best < 1e-4f) return 0; // Islanded bus -> blackout!
        if (piv != col) {
            for (int c = col; c <= N; ++c) {
                float tmp = A[col][c]; A[col][c] = A[piv][c]; A[piv][c] = tmp;
            }
        }
        float inv = 1.0f / A[col][col];
        for (int r = col + 1; r < N; ++r) {
            float f = A[r][col] * inv;
            if (f == 0.0f) continue;
            for (int c = col + 1; c <= N; ++c) A[r][c] -= f * A[col][c];
        }
    }

    float theta[CG2O_BUSES];
    theta[0] = 0.0f;
    for (int i = N - 1; i >= 0; --i) {
        float sum = A[i][N];
        for (int j = i + 1; j < N; ++j) sum -= A[i][j] * theta[j + 1];
        theta[i + 1] = sum / A[i][i];
    }

    // Compute line flows and thermal loading ratios rho
    for (int k = 0; k < CG2O_LINES; ++k) {
        if (!((s->line_status >> k) & 1u)) {
            s->line_flow[k] = 0.0f;
            s->line_rho[k] = 0.0f;
            continue;
        }
        CG2oLineSpec ls = cg2o_line_spec(k);
        float b = ls.b;
        if (((s->bus_split >> ls.u) & 1u) || ((s->bus_split >> ls.v) & 1u)) b *= 0.80f;
        float flow = b * (theta[ls.u] - theta[ls.v]);
        s->line_flow[k] = flow;
        s->line_rho[k] = fabsf(flow) / ls.limit;
    }
    return 1;
}

CG2O_HD void cg2o_update_loads(CG2oState* s) {
    static const float BASE_LOAD[CG2O_BUSES] = {
        0.0f, 21.7f, 64.2f, 47.8f, 7.6f, 11.2f, 0.0f, 0.0f, 29.5f, 9.0f, 3.5f, 6.1f, 13.5f, 14.9f
    };
    // Diurnal wave over 288 ticks
    float phase = (float)s->tick * (6.2831853f / 288.0f);
    float scale = 0.88f + 0.22f * sinf(phase - 1.2f);
    if (s->active_scen == CG2O_SCEN_CASCADE) scale += 0.14f;
    for (int b = 0; b < CG2O_BUSES; ++b) {
        if (BASE_LOAD[b] == 0.0f) { s->bus_load[b] = 0.0f; continue; }
        uint32_t r = cg2o_xorshift32(&s->rng);
        float jitter = ((float)(r & 255u) / 255.0f - 0.5f) * (s->active_scen == CG2O_SCEN_RENEWABLE ? 0.30f : 0.08f);
        float l = BASE_LOAD[b] * (scale + jitter);
        s->bus_load[b] = l > 1.0f ? l : 1.0f;
    }
}

CG2O_HD uint32_t cg2o_compute_legal(const CG2oState* s) {
    uint32_t mask = 1u; // Action 0 (NOOP) always legal
    for (int k = 0; k < CG2O_LINES; ++k) {
        if (s->cooldown[k] == 0) mask |= (1u << (1 + k));
    }
    // Actions 21..25: Redispatch & Bus-Split always legal
    mask |= (0x1Fu << 21);
    return mask;
}

CG2O_HD_NOINLINE void cg2o_reset(CG2oState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CG2oState));
    s->rng = seed ? seed : 0x621D0001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CG2O_SCEN_ALL) ? scenario : CG2O_SCEN_BASE);
    s->active_scen = (s->scenario == CG2O_SCEN_ALL) ? (uint8_t)(cg2o_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_ticks = CG2O_MAX_TICKS;
    s->line_status = (1u << CG2O_LINES) - 1u; // All 20 lines online

    // Initial balanced generator dispatch
    s->gen_p[1] = 45.0f;
    s->gen_p[2] = 35.0f;
    s->gen_p[3] = 30.0f;
    s->gen_p[4] = 25.0f;
    cg2o_update_loads(s);
    cg2o_solve_dc_pf(s);
    s->legal_mask = cg2o_compute_legal(s);
}

CG2O_HD_NOINLINE float cg2o_step(CG2oState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CG2O_NUM_ACTIONS) action = 0;
    if (!((s->legal_mask >> action) & 1u)) action = 0;

    int32_t r_milli = 0;

    // 1. Apply operator action
    if (action >= 1 && action <= CG2O_LINES) {
        int k = action - 1;
        s->line_status ^= (1u << k);
        s->cooldown[k] = 4;
        if ((s->line_status >> k) & 1u) {
            s->overload_cnt[k] = 0;
            r_milli += 30; // Reconnecting a tripped line helps stability!
        } else {
            r_milli -= 15; // Small switching cost
        }
    } else if (action == 21) { // Redispatch Gen 1 +10 MW, Gen 3 -5 MW
        s->gen_p[1] = fminf(cg2o_gen_max(1), s->gen_p[1] + 10.0f);
        s->gen_p[3] = fmaxf(5.0f, s->gen_p[3] - 5.0f);
        r_milli -= 5;
    } else if (action == 22) { // Redispatch Gen 2 +10 MW, Gen 1 -5 MW
        s->gen_p[2] = fminf(cg2o_gen_max(2), s->gen_p[2] + 10.0f);
        s->gen_p[1] = fmaxf(5.0f, s->gen_p[1] - 5.0f);
        r_milli -= 5;
    } else if (action == 23) { // Redispatch Gen 3/4 +10 MW (east/south relief!)
        s->gen_p[3] = fminf(cg2o_gen_max(3), s->gen_p[3] + 8.0f);
        s->gen_p[4] = fminf(cg2o_gen_max(4), s->gen_p[4] + 6.0f);
        r_milli -= 5;
    } else if (action == 24) { // Toggle bus-split on heavily loaded substation 3/4/5
        s->bus_split ^= (1u << 3) | (1u << 4);
        r_milli -= 5;
    } else if (action == 25) { // Toggle bus-split on substation 5/8
        s->bus_split ^= (1u << 5) | (1u << 8);
        r_milli -= 5;
    }

    // 2. Advance cooldowns & stochastic N-1 weather outages
    for (int k = 0; k < CG2O_LINES; ++k) {
        if (s->cooldown[k] > 0) s->cooldown[k]--;
    }
    cg2o_update_loads(s);

    // Stochastic storm outage in N-1 / Cascade scenarios (only non-bridge lines!)
    if ((s->active_scen == CG2O_SCEN_N1_STORM || s->active_scen == CG2O_SCEN_CASCADE) &&
        s->tick > 4 && (s->tick % 24 == 0)) {
        static const int SAFE_N1[10] = {1, 2, 3, 4, 5, 7, 10, 14, 15, 17};
        int k = SAFE_N1[cg2o_xorshift32(&s->rng) % 10u];
        if ((s->line_status >> k) & 1u) {
            s->line_status &= ~(1u << k);
            s->cooldown[k] = 6;
        }
    }

    // 3. Solve DC Power Flow + Cascade thermal protection loop (up to 3 cascade rounds)
    int ok = cg2o_solve_dc_pf(s);
    if (ok) {
        int tripped = 0;
        for (int k = 0; k < CG2O_LINES; ++k) {
            if (!((s->line_status >> k) & 1u)) continue;
            if (s->line_rho[k] > 1.0f) {
                s->overload_cnt[k]++;
                if (s->overload_cnt[k] >= 3 || s->line_rho[k] > 1.6f) {
                    s->line_status &= ~(1u << k);
                    s->overload_cnt[k] = 0;
                    s->cooldown[k] = 8;
                    s->cascades++;
                    tripped = 1;
                    r_milli -= 150;
                }
            } else {
                s->overload_cnt[k] = 0;
            }
        }
        if (tripped) ok = cg2o_solve_dc_pf(s);
    }

    s->tick++;
    if (!ok) {
        // Blackout!
        s->terminal = 1;
        s->won = 0;
        r_milli -= 3000;
    } else {
        // Grid2Op L2RPN efficiency reward: reward safe thermal margins across all 20 lines!
        float max_rho = 0.0f;
        float margin_sum = 0.0f;
        int n_online = 0;
        for (int k = 0; k < CG2O_LINES; ++k) {
            if ((s->line_status >> k) & 1u) {
                n_online++;
                float rho = s->line_rho[k];
                if (rho > max_rho) max_rho = rho;
                float m = 1.0f - fminf(rho, 1.0f);
                margin_sum += m * m;
            }
        }
        int32_t step_pts = 40 + (int32_t)(margin_sum * 4.0f) - (max_rho > 0.95f ? (int32_t)((max_rho - 0.95f) * 300.0f) : 0);
        r_milli += step_pts;
        s->score += (uint32_t)(n_online);
        if (s->tick >= s->max_ticks) {
            s->terminal = 1;
            s->won = 1;
            r_milli += 4000;
        }
    }

    s->legal_mask = cg2o_compute_legal(s);
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// 160-float structured Grid2Op observation
CG2O_HD_NOINLINE void cg2o_write_obs_f32(const CG2oState* s, float* out) {
    int k = 0;
    for (int i = 0; i < CG2O_LINES; ++i) out[k++] = s->line_rho[i];
    for (int i = 0; i < CG2O_LINES; ++i) out[k++] = s->line_flow[i] / 150.0f;
    for (int i = 0; i < CG2O_LINES; ++i) out[k++] = ((s->line_status >> i) & 1u) ? 1.0f : 0.0f;
    for (int i = 0; i < CG2O_LINES; ++i) out[k++] = (float)s->overload_cnt[i] / 3.0f;
    for (int i = 0; i < CG2O_LINES; ++i) out[k++] = (float)s->cooldown[i] / 12.0f;
    for (int b = 0; b < CG2O_BUSES; ++b) out[k++] = s->bus_load[b] / 100.0f;
    for (int b = 0; b < CG2O_BUSES; ++b) out[k++] = ((s->bus_split >> b) & 1u) ? 1.0f : 0.0f;
    for (int g = 0; g < CG2O_GENS; ++g)  out[k++] = s->gen_p[g] / cg2o_gen_max(g);
    out[k++] = (float)s->tick / (float)CG2O_MAX_TICKS;
    out[k++] = (float)s->cascades / 10.0f;
    out[k++] = (float)s->score / 5000.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    // Pad remaining to 160 with legal mask bits (20 floats -> 160)
    for (int a = 0; a < 20; ++a) out[k++] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
}

#ifdef CG2O_GPU_BUILD
CG2O_HD void cg2o_write_obs_bf16(const CG2oState* s, __nv_bfloat16* out) {
    float tmp[CG2O_OBS_SIZE];
    cg2o_write_obs_f32(s, tmp);
    for (int i = 0; i < CG2O_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CG2O_ENV_H
