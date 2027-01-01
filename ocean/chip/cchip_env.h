#ifndef CCHIP_ENV_H
#define CCHIP_ENV_H

#include "cchip_types.h"

#ifdef CCHIP_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA AlphaChip VLSI Macro Placement Engine (c_chip)
//   - Bitboard 7x7 die occupancy + O(1) zero-overlap footprint legal masking
//   - Exact Half-Perimeter Wirelength (HPWL) across macros + boundary I/O pads
//   - RUDY bounding-box routing congestion proxy + proxy cost reward
//   - 4 VLSI Floorplanning benchmarks + "all" multi-task mode
// ============================================================================

CCHIP_HD uint64_t cchip_footprint_mask(int x, int y, int w, int h) {
    uint64_t m = 0ull;
    for (int dy = 0; dy < h; ++dy) {
        for (int dx = 0; dx < w; ++dx) {
            m |= (1ull << ((y + dy) * CCHIP_W + (x + dx)));
        }
    }
    return m;
}

CCHIP_HD uint64_t cchip_compute_legal(const CChipState* s) {
    if (s->cur_macro >= s->num_macros) return 1ull;
    int mw = s->mac_w[s->cur_macro];
    int mh = s->mac_h[s->cur_macro];
    uint64_t legal = 0ull;
    for (int y = 0; y <= CCHIP_H - mh; ++y) {
        for (int x = 0; x <= CCHIP_W - mw; ++x) {
            uint64_t fp = cchip_footprint_mask(x, y, mw, mh);
            if ((fp & s->occ_mask) == 0ull) {
                legal |= (1ull << (y * CCHIP_W + x));
            }
        }
    }
    if (legal == 0ull) {
        // Fallback: allow any empty single cell if tightly blocked
        legal = (~s->occ_mask) & ((1ull << CCHIP_CELLS) - 1ull);
        if (legal == 0ull) legal = 1ull;
    }
    return legal;
}

// Get pin center in 2x integer units (avoids FP rounding for exact CPU==GPU parity!)
CCHIP_HD int cchip_pin_pos2(const CChipState* s, uint8_t node, int* x2, int* y2) {
    if (node < CCHIP_MAX_MACROS) {
        if (s->mac_x[node] == 255) return 0;
        *x2 = (int)s->mac_x[node] * 2 + (int)s->mac_w[node];
        *y2 = (int)s->mac_y[node] * 2 + (int)s->mac_h[node];
        return 1;
    }
    // Boundary I/O pads: 16=North, 17=East, 18=South, 19=West
    if (node == 16) { *x2 = 6;  *y2 = 0;  return 1; }
    if (node == 17) { *x2 = 12; *y2 = 6;  return 1; }
    if (node == 18) { *x2 = 6;  *y2 = 12; return 1; }
    if (node == 19) { *x2 = 0;  *y2 = 6;  return 1; }
    return 0;
}

CCHIP_HD_NOINLINE void cchip_reset(CChipState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CChipState));
    s->rng = seed ? seed : 0xC4190001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CCHIP_SCEN_ALL) ? scenario : CCHIP_SCEN_TPU_SMALL);
    s->active_scen = (s->scenario == CCHIP_SCEN_ALL) ? (uint8_t)(cchip_xorshift32(&s->rng) & 3u) : s->scenario;

    for (int i = 0; i < CCHIP_MAX_MACROS; ++i) { s->mac_x[i] = 255; s->mac_y[i] = 255; }

    if (s->active_scen == CCHIP_SCEN_TPU_SMALL) {
        s->num_macros = 10; s->num_nets = 22;
    } else if (s->active_scen == CCHIP_SCEN_SOC_DENSE) {
        s->num_macros = 14; s->num_nets = 28;
    } else if (s->active_scen == CCHIP_SCEN_MEMORY_RING) {
        s->num_macros = 12; s->num_nets = 26;
    } else {
        s->num_macros = 12; s->num_nets = 24;
    }

    // Macro sizes (largest placed first, fits cleanly inside 6x6 = 36 cells!)
    for (int i = 0; i < s->num_macros; ++i) {
        if (i < 2)       { s->mac_w[i] = 2; s->mac_h[i] = 2; }
        else if (i < 5)  { s->mac_w[i] = 2; s->mac_h[i] = 1; }
        else if (i < 8)  { s->mac_w[i] = 1; s->mac_h[i] = 2; }
        else             { s->mac_w[i] = 1; s->mac_h[i] = 1; }
    }

    // Generate structured VLSI netlist per scenario
    for (int n = 0; n < s->num_nets; ++n) {
        uint8_t a = 0, b = 1, w = 1;
        if (s->active_scen == CCHIP_SCEN_TPU_SMALL) {
            if (n < 8)       { a = (uint8_t)(n % s->num_macros); b = (uint8_t)(16 + (n & 3)); w = 2; }
            else if (n < 18) { a = (uint8_t)((n - 8) % s->num_macros); b = (uint8_t)((a + 1) % s->num_macros); w = 2; }
            else             { a = (uint8_t)(cchip_xorshift32(&s->rng) % s->num_macros); b = (uint8_t)(cchip_xorshift32(&s->rng) % s->num_macros); if (a == b) b = (uint8_t)((a + 1) % s->num_macros); w = 1; }
        } else if (s->active_scen == CCHIP_SCEN_MEMORY_RING) {
            if (n < 12)      { a = 0; b = (uint8_t)(1 + (n % (s->num_macros - 1))); w = 3; } // Central crossbar!
            else if (n < 22) { a = (uint8_t)(1 + ((n - 12) % (s->num_macros - 1))); b = (uint8_t)(1 + ((a) % (s->num_macros - 1))); w = 2; }
            else             { a = (uint8_t)(1 + (n % (s->num_macros - 1))); b = (uint8_t)(16 + (n & 3)); w = 2; }
        } else if (s->active_scen == CCHIP_SCEN_CLOCK_TREE) {
            if (n < s->num_macros - 1) { a = (uint8_t)(n / 2); b = (uint8_t)(n + 1); w = 3; } // Binary tree!
            else             { a = (uint8_t)(n % s->num_macros); b = (uint8_t)(16 + (n & 3)); w = 1; }
        } else {
            // SoC dense: clusters + I/O + cross-cluster buses
            if (n < 10)      { a = (uint8_t)(n % s->num_macros); b = (uint8_t)(16 + (n & 3)); w = 2; }
            else             {
                uint32_t r = cchip_xorshift32(&s->rng);
                a = (uint8_t)(r % s->num_macros);
                b = (uint8_t)(((r >> 8) % (s->num_macros - 1) + a + 1) % s->num_macros);
                w = (uint8_t)(1 + ((r >> 16) & 1u));
            }
        }
        s->net_a[n] = a;
        s->net_b[n] = b;
        s->net_w[n] = w;
    }

    s->legal_mask = cchip_compute_legal(s);
}

CCHIP_HD_NOINLINE float cchip_step(CChipState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CCHIP_NUM_ACTIONS) action = 0;
    if (!((s->legal_mask >> action) & 1ull)) {
        // Snap to first legal action
        for (int a = 0; a < CCHIP_NUM_ACTIONS; ++a) {
            if ((s->legal_mask >> a) & 1ull) { action = a; break; }
        }
    }

    int m = s->cur_macro;
    int px = action % CCHIP_W;
    int py = action / CCHIP_W;
    int mw = s->mac_w[m];
    int mh = s->mac_h[m];
    if (px + mw > CCHIP_W) px = CCHIP_W - mw;
    if (py + mh > CCHIP_H) py = CCHIP_H - mh;

    uint64_t fp = cchip_footprint_mask(px, py, mw, mh);
    int overlap = ((fp & s->occ_mask) != 0ull);
    s->occ_mask |= fp;
    s->mac_x[m] = (uint8_t)px;
    s->mac_y[m] = (uint8_t)py;

    // Incremental HPWL + RUDY congestion update for all newly completed nets touching macro m!
    int32_t delta_hpwl = 0;
    int32_t delta_cong_pen = 0;
    for (int n = 0; n < s->num_nets; ++n) {
        if (s->net_a[n] != m && s->net_b[n] != m) continue;
        int ax2, ay2, bx2, by2;
        if (!cchip_pin_pos2(s, s->net_a[n], &ax2, &ay2)) continue;
        if (!cchip_pin_pos2(s, s->net_b[n], &bx2, &by2)) continue;

        int dx = ax2 - bx2; if (dx < 0) dx = -dx;
        int dy = ay2 - by2; if (dy < 0) dy = -dy;
        int wl = (dx + dy) * (int)s->net_w[n]; // Half-perimeter in 2x units
        delta_hpwl += wl;

        // RUDY routing congestion along bounding box
        int x0 = (ax2 < bx2 ? ax2 : bx2) / 2;
        int x1 = (ax2 > bx2 ? ax2 : bx2) / 2;
        int y0 = (ay2 < by2 ? ay2 : by2) / 2;
        int y1 = (ay2 > by2 ? ay2 : by2) / 2;
        if (x1 >= CCHIP_W) x1 = CCHIP_W - 1;
        if (y1 >= CCHIP_H) y1 = CCHIP_H - 1;
        for (int cy = y0; cy <= y1; ++cy) {
            for (int cx = x0; cx <= x1; ++cx) {
                int idx = cy * CCHIP_W + cx;
                uint32_t nv = (uint32_t)s->cong[idx] + s->net_w[n];
                s->cong[idx] = (uint8_t)(nv > 255 ? 255 : nv);
                if (nv > s->max_cong) s->max_cong = nv;
                if (nv > 10) delta_cong_pen += 15;
            }
        }
    }

    s->total_hpwl += (uint32_t)delta_hpwl;
    // Dense per-macro incremental reward: reward short wirelength & low congestion!
    int32_t r_milli = 200 - delta_hpwl * 12 - delta_cong_pen - (overlap ? 800 : 0);

    s->cur_macro++;
    if (s->cur_macro >= s->num_macros) {
        s->terminal = 1;
        // Final AlphaChip proxy score: higher is tighter wirelength + lower congestion!
        int32_t target_hpwl = (int32_t)s->num_nets * 11;
        int32_t quality = (target_hpwl - (int32_t)s->total_hpwl) * 15 - (int32_t)s->max_cong * 40;
        r_milli += quality;
        int32_t sc = 500 - (int32_t)s->total_hpwl;
        s->score = (uint32_t)(sc > 0 ? sc : 0);
        if ((int32_t)s->total_hpwl <= target_hpwl && s->max_cong <= 16) {
            s->won = 1;
            r_milli += 2000;
        }
    }

    s->legal_mask = cchip_compute_legal(s);
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// 224-float AlphaChip observation: die occupancy (49), congestion (49), legal mask (49),
// netlist pull heatmap for current macro (49), macro & global features (28) = 224!
CCHIP_HD_NOINLINE void cchip_write_obs_f32(const CChipState* s, float* out) {
    int k = 0;
    for (int i = 0; i < CCHIP_CELLS; ++i) out[k++] = ((s->occ_mask >> i) & 1ull) ? 1.0f : 0.0f;
    for (int i = 0; i < CCHIP_CELLS; ++i) out[k++] = (float)s->cong[i] / 20.0f;
    for (int i = 0; i < CCHIP_CELLS; ++i) out[k++] = ((s->legal_mask >> i) & 1ull) ? 1.0f : 0.0f;

    // Exact wirelength affinity heatmap for the current macro at every candidate cell!
    int m = s->cur_macro;
    int px_sum = 0, py_sum = 0, w_sum = 0;
    if (m < s->num_macros) {
        for (int n = 0; n < s->num_nets; ++n) {
            uint8_t other = 255;
            if (s->net_a[n] == m) other = s->net_b[n];
            else if (s->net_b[n] == m) other = s->net_a[n];
            if (other == 255) continue;
            int ox2, oy2;
            if (cchip_pin_pos2(s, other, &ox2, &oy2)) {
                px_sum += ox2 * (int)s->net_w[n];
                py_sum += oy2 * (int)s->net_w[n];
                w_sum  += (int)s->net_w[n];
            }
        }
    }
    float cx_t = (w_sum > 0) ? ((float)px_sum / (2.0f * (float)w_sum)) : 3.0f;
    float cy_t = (w_sum > 0) ? ((float)py_sum / (2.0f * (float)w_sum)) : 3.0f;
    for (int y = 0; y < CCHIP_H; ++y) {
        for (int x = 0; x < CCHIP_W; ++x) {
            float d = fabsf((float)x - cx_t) + fabsf((float)y - cy_t);
            out[k++] = (w_sum > 0) ? (1.0f - d / 12.0f) : 0.0f;
        }
    }

    // 48 global / current macro features -> 192 total (4*36 + 48 = 192!)
    out[k++] = (float)s->cur_macro / (float)CCHIP_MAX_MACROS;
    out[k++] = (float)s->num_macros / (float)CCHIP_MAX_MACROS;
    out[k++] = (m < s->num_macros) ? (float)s->mac_w[m] / 2.0f : 0.0f;
    out[k++] = (m < s->num_macros) ? (float)s->mac_h[m] / 2.0f : 0.0f;
    out[k++] = cx_t / 6.0f;
    out[k++] = cy_t / 6.0f;
    out[k++] = (float)w_sum / 20.0f;
    out[k++] = (float)s->total_hpwl / 350.0f;
    out[k++] = (float)s->max_cong / 20.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    for (int i = 0; i < CCHIP_MAX_MACROS; ++i) {
        out[k++] = (i < s->num_macros && s->mac_x[i] != 255) ? ((float)s->mac_x[i] / 5.0f) : -1.0f;
        out[k++] = (i < s->num_macros && s->mac_y[i] != 255) ? ((float)s->mac_y[i] / 5.0f) : -1.0f;
    }
    while (k < CCHIP_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CCHIP_GPU_BUILD
CCHIP_HD void cchip_write_obs_bf16(const CChipState* s, __nv_bfloat16* out) {
    float tmp[CCHIP_OBS_SIZE];
    cchip_write_obs_f32(s, tmp);
    for (int i = 0; i < CCHIP_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CCHIP_ENV_H
