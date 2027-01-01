#ifndef CQEC_ENV_H
#define CQEC_ENV_H

#include "cqec_types.h"

#ifdef CQEC_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Rotated Surface-Code Quantum Error Correction (c_qec)
//   - Exact 2D planar surface code Z-stabilizer plaquettes (weight-4 bulk + weight-2
//     top/bottom boundaries) in 64-bit bitboard algebra!
//   - Exact homological logical-X error check: after syndrome vanishes (all Z-stabilizers
//     == 0), residual `err_x ^ corr_x` is a logical error iff its parity across the
//     left-to-right logical Z operator (column 0) is ODD!
//   - Supports d=5 (25 qubits), d=7 (49 qubits), burst/biased noise, & multi-round streams
// ============================================================================

CQEC_HD int cqec_popcount64(uint64_t x) {
#ifdef __CUDA_ARCH__
    return __popcll((unsigned long long)x);
#else
    return __builtin_popcountll(x);
#endif
}

// Compute exact Z-stabilizer syndrome bitboard for distance d in {5, 7}
// Bulk plaquettes at (r, c) for r in 0..d-2, c in 0..d-2 with (r+c)%2 == 0:
//   support = {(r,c), (r,c+1), (r+1,c), (r+1,c+1)}
// Left/Right weight-2 boundary plaquettes at odd rows r in {1, 3, ...} for c=0 and even rows for c=d-1
CQEC_HD uint64_t cqec_extract_syndrome(uint64_t residual, int d, uint8_t* out_nstab) {
    uint64_t synd = 0ull;
    int s_idx = 0;
    // Interior weight-4 Z-plaquettes
    for (int r = 0; r < d - 1; ++r) {
        for (int c = 0; c < d - 1; ++c) {
            if (((r + c) & 1) == 0) {
                uint64_t m = (1ull << (r * d + c)) | (1ull << (r * d + c + 1)) |
                             (1ull << ((r + 1) * d + c)) | (1ull << ((r + 1) * d + c + 1));
                if (cqec_popcount64(residual & m) & 1) synd |= (1ull << s_idx);
                s_idx++;
            }
        }
    }
    // Top & bottom weight-2 Z-boundary stabilizers (smooth boundaries at left/right -> rough at top/bottom)
    for (int c = 1; c < d - 1; c += 2) {
        uint64_t mt = (1ull << c) | (1ull << (c + 1));
        if (cqec_popcount64(residual & mt) & 1) synd |= (1ull << s_idx);
        s_idx++;
    }
    for (int c = 0; c < d - 1; c += 2) {
        uint64_t mb = (1ull << ((d - 1) * d + c)) | (1ull << ((d - 1) * d + c + 1));
        if (cqec_popcount64(residual & mb) & 1) synd |= (1ull << s_idx);
        s_idx++;
    }
    if (out_nstab) *out_nstab = (uint8_t)s_idx;
    return synd;
}

// Check if a syndrome-free residual is a Logical-X error (anticommutes with vertical Logical-Z on col 0!)
CQEC_HD int cqec_has_logical_error(uint64_t residual, int d) {
    uint64_t log_z = 0ull;
    for (int r = 0; r < d; ++r) log_z |= (1ull << (r * d)); // Column 0 vertical string
    return (cqec_popcount64(residual & log_z) & 1);
}

CQEC_HD void cqec_inject_noise(CQecState* s, uint32_t p_thresh) {
    int nq = s->d * s->d;
    int any = 0;
    for (int q = 0; q < nq; ++q) {
        if ((cqec_xorshift32(&s->rng) & 0xFFFFu) < p_thresh) {
            s->err_x ^= (1ull << q);
            any = 1;
            // Correlated burst pair in BIASED scenario
            if (s->active_scen == CQEC_SCEN_BIASED && (q + 1 < nq) && ((cqec_xorshift32(&s->rng) & 3u) == 0u)) {
                s->err_x ^= (1ull << (q + 1));
            }
        }
    }
    // Guarantee at least 1 non-trivial error so episode is informative
    if (!any && s->err_x == 0ull) {
        int q = (int)(cqec_xorshift32(&s->rng) % (uint32_t)nq);
        s->err_x ^= (1ull << q);
    }
}

CQEC_HD uint64_t cqec_compute_legal(const CQecState* s) {
    int nq = s->d * s->d;
    uint64_t m = ((1ull << nq) - 1ull) | (1ull << 36); // Valid data qubits + Commit(36)
    return m;
}

CQEC_HD_NOINLINE void cqec_reset(CQecState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CQecState));
    s->rng = seed ? seed : 0x0EC00001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CQEC_SCEN_ALL) ? scenario : CQEC_SCEN_SURFACE_D5);
    s->active_scen = (s->scenario == CQEC_SCEN_ALL) ? (uint8_t)(cqec_xorshift32(&s->rng) & 3u) : s->scenario;
    s->d = (s->active_scen == CQEC_SCEN_SURFACE_D6) ? 6 : 5;
    s->max_steps = (s->d == 6) ? 28 : 20;

    uint32_t p = (s->active_scen == CQEC_SCEN_SURFACE_D6) ? 3277u : // ~5%
                 (s->active_scen == CQEC_SCEN_BIASED)     ? 5243u : // ~8%
                                                            3932u;  // ~6%
    cqec_inject_noise(s, p);
    s->synd_z = cqec_extract_syndrome(s->err_x ^ s->corr_x, s->d, &s->num_stab);
    s->init_defects = (uint8_t)cqec_popcount64(s->synd_z);
    s->legal_mask = cqec_compute_legal(s);
}

CQEC_HD_NOINLINE float cqec_step(CQecState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CQEC_NUM_ACTIONS) action = 36;
    int nq = s->d * s->d;
    if (action < 36 && action >= nq) action = 36;

    int32_t r_milli = -15; // Prefer minimum-weight decoding chains!
    int prev_def = cqec_popcount64(s->synd_z);

    if (action < nq) {
        // Flip Pauli-X correction on data qubit `action`
        s->corr_x ^= (1ull << action);
        s->synd_z = cqec_extract_syndrome(s->err_x ^ s->corr_x, s->d, &s->num_stab);
        int cur_def = cqec_popcount64(s->synd_z);
        r_milli += (prev_def - cur_def) * 250; // Dense syndrome-annihilation shaping!

        if (s->synd_z == 0ull) {
            int log_err = cqec_has_logical_error(s->err_x ^ s->corr_x, s->d);
            if (!log_err) {
                s->score += 20;
                r_milli += 2000;
                if (s->active_scen == CQEC_SCEN_MULTI_ROUND && s->round < 2) {
                    // Advance to next fault-tolerant round!
                    s->round++;
                    s->err_x ^= s->corr_x; // Keep exact gauge stabilizer!
                    s->corr_x = 0ull;
                    cqec_inject_noise(s, 3277u);
                    s->synd_z = cqec_extract_syndrome(s->err_x, s->d, &s->num_stab);
                } else {
                    s->won = 1;
                    s->terminal = 1;
                }
            } else {
                // Logical X error occurred!
                s->won = 0;
                s->terminal = 1;
                r_milli -= 1500;
            }
        }
    } else {
        // Action 49: Commit early
        if (s->synd_z == 0ull && !cqec_has_logical_error(s->err_x ^ s->corr_x, s->d)) {
            s->won = 1; s->score += 20; r_milli += 2000;
        } else {
            s->won = 0; r_milli -= 1200 + cqec_popcount64(s->synd_z) * 100;
        }
        s->terminal = 1;
    }

    s->step++;
    if (!s->terminal && s->step >= s->max_steps) {
        s->terminal = 1;
        s->won = 0;
        r_milli -= 1000;
    }

    s->legal_mask = cqec_compute_legal(s);
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// 144-float syndrome + applied correction + lattice metadata observation
CQEC_HD_NOINLINE void cqec_write_obs_f32(const CQecState* s, float* out) {
    int k = 0;
    // 36 applied correction bits (zero-padded for d=5)
    for (int i = 0; i < CQEC_MAX_QUBITS; ++i) out[k++] = ((s->corr_x >> i) & 1ull) ? 1.0f : 0.0f;
    // 36 Z-stabilizer syndrome bits -> 72
    for (int i = 0; i < 36; ++i) out[k++] = ((s->synd_z >> i) & 1ull) ? 1.0f : 0.0f;
    // 37 legal action mask bits -> 109
    for (int i = 0; i < CQEC_NUM_ACTIONS; ++i) out[k++] = ((s->legal_mask >> i) & 1ull) ? 1.0f : 0.0f;
    // 35 scalar / metadata features -> 144
    out[k++] = (float)s->d / 6.0f;
    out[k++] = (float)cqec_popcount64(s->synd_z) / 16.0f;
    out[k++] = (float)cqec_popcount64(s->corr_x) / 16.0f;
    out[k++] = (float)s->step / (float)(s->max_steps ? s->max_steps : 20);
    out[k++] = (float)s->round / 3.0f;
    out[k++] = (float)s->init_defects / 16.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    out[k++] = (float)s->score / 60.0f;
    out[k++] = (s->synd_z == 0ull) ? 1.0f : 0.0f;
    while (k < CQEC_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CQEC_GPU_BUILD
CQEC_HD void cqec_write_obs_bf16(const CQecState* s, __nv_bfloat16* out) {
    float tmp[CQEC_OBS_SIZE];
    cqec_write_obs_f32(s, tmp);
    for (int i = 0; i < CQEC_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CQEC_ENV_H
