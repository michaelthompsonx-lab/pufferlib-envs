#ifndef CARC_ENV_H
#define CARC_ENV_H

#include "carc_types.h"

/* ============================================================================
 * Pure-C / CUDA ARC-AGI / ARCLE Interactive Grid Synthesis Suite
 *
 * In-Context Abstract Reasoning + Interactive 8x8 Canvas Editing:
 *   - Every episode procedurally samples a fresh ARC puzzle with an explicit
 *     (demo_in -> demo_out) in-context demonstration pair and a test canvas!
 *   - 6 reasoning families (symmetry, gravity, flood, pattern, denoise, recolor) + "all"
 *   - 16 ARCLE actions: Cursor move, 6-color paint, Flood-Fill, FlipH, FlipV,
 *     Rotate90, Gravity macro, and Submit!
 *   - 100% integer math -> BIT-EXACT CPU == GPU parity!
 * ============================================================================ */

CARC_HD void carc_flip_h(const uint8_t* src, uint8_t* dst) {
    uint8_t tmp[CARC_CELLS];
    for (int y = 0; y < CARC_G; y++)
        for (int x = 0; x < CARC_G; x++)
            tmp[y * CARC_G + x] = src[y * CARC_G + (CARC_G - 1 - x)];
    for (int i = 0; i < CARC_CELLS; i++) dst[i] = tmp[i];
}

CARC_HD void carc_flip_v(const uint8_t* src, uint8_t* dst) {
    uint8_t tmp[CARC_CELLS];
    for (int y = 0; y < CARC_G; y++)
        for (int x = 0; x < CARC_G; x++)
            tmp[y * CARC_G + x] = src[(CARC_G - 1 - y) * CARC_G + x];
    for (int i = 0; i < CARC_CELLS; i++) dst[i] = tmp[i];
}

CARC_HD void carc_rot90(const uint8_t* src, uint8_t* dst) {
    uint8_t tmp[CARC_CELLS];
    for (int y = 0; y < CARC_G; y++)
        for (int x = 0; x < CARC_G; x++)
            tmp[x * CARC_G + (CARC_G - 1 - y)] = src[y * CARC_G + x];
    for (int i = 0; i < CARC_CELLS; i++) dst[i] = tmp[i];
}

CARC_HD void carc_gravity_down(const uint8_t* src, uint8_t* dst) {
    uint8_t tmp[CARC_CELLS];
    for (int i = 0; i < CARC_CELLS; i++) tmp[i] = 0;
    for (int x = 0; x < CARC_G; x++) {
        int wr = CARC_G - 1;
        for (int y = CARC_G - 1; y >= 0; y--) {
            uint8_t v = src[y * CARC_G + x];
            if (v != 0) tmp[(wr--) * CARC_G + x] = v;
        }
    }
    for (int i = 0; i < CARC_CELLS; i++) dst[i] = tmp[i];
}

/* Bitboard 64-bit iterative flood-fill (zero recursion, branch-light on GPU!) */
CARC_HD void carc_flood_fill(uint8_t* grid, int sx, int sy, uint8_t new_col) {
    uint8_t orig = grid[sy * CARC_G + sx];
    if (orig == new_col) return;
    uint64_t same = 0ULL;
    for (int i = 0; i < CARC_CELLS; i++) {
        if (grid[i] == orig) same |= (1ULL << i);
    }
    uint64_t vis = 1ULL << (sy * CARC_G + sx);
    const uint64_t NOT_L = 0xFEFEFEFEFEFEFEFEULL;
    const uint64_t NOT_R = 0x7F7F7F7F7F7F7F7FULL;
    for (int it = 0; it < 20; it++) {
        uint64_t nxt = vis | ((vis & NOT_R) << 1) | ((vis & NOT_L) >> 1) | (vis << 8) | (vis >> 8);
        nxt &= same;
        if (nxt == vis) break;
        vis = nxt;
    }
    for (int i = 0; i < CARC_CELLS; i++) {
        if (vis & (1ULL << i)) grid[i] = new_col;
    }
}

CARC_HD int carc_count_match(const uint8_t* a, const uint8_t* b) {
    int m = 0;
    for (int i = 0; i < CARC_CELLS; i++) if (a[i] == b[i]) m++;
    return m;
}

/* Generate one (in, out) ARC grid pair for task_id & sub_rule */
CARC_HD void carc_gen_pair(uint32_t* rng, int task_id, int sub_rule, uint8_t* gin, uint8_t* gout) {
    for (int i = 0; i < CARC_CELLS; i++) { gin[i] = 0; gout[i] = 0; }

    if (task_id == CARC_TASK_SYMMETRY) {
        /* Place 2-3 asymmetric colored shapes */
        int n_shapes = 2 + (int)(carc_xorshift32(rng) & 1u);
        for (int s = 0; s < n_shapes; s++) {
            uint8_t col = (uint8_t)(1 + (carc_xorshift32(rng) % 5u));
            int rx = (int)(carc_xorshift32(rng) % 5u);
            int ry = (int)(carc_xorshift32(rng) % 5u);
            int rw = 1 + (int)(carc_xorshift32(rng) % 3u);
            int rh = 1 + (int)(carc_xorshift32(rng) % 3u);
            for (int y = ry; y < ry + rh && y < CARC_G; y++)
                for (int x = rx; x < rx + rw && x < CARC_G; x++)
                    gin[y * CARC_G + x] = col;
        }
        if (sub_rule == 0) carc_flip_h(gin, gout);
        else if (sub_rule == 1) carc_flip_v(gin, gout);
        else carc_rot90(gin, gout);
    } else if (task_id == CARC_TASK_GRAVITY) {
        /* Scatter 8..14 floating colored pixels in upper rows -> gravity drop down (or flip+drop) */
        int n_px = 8 + (int)(carc_xorshift32(rng) % 7u);
        for (int k = 0; k < n_px; k++) {
            int x = (int)(carc_xorshift32(rng) & 7u);
            int y = (int)(carc_xorshift32(rng) % 6u);
            uint8_t col = (uint8_t)(1 + (carc_xorshift32(rng) % 5u));
            gin[y * CARC_G + x] = col;
        }
        carc_gravity_down(gin, gout);
        if (sub_rule == 1) carc_flip_v(gout, gout); /* Upward gravity! */
    } else if (task_id == CARC_TASK_FLOOD) {
        /* Draw a hollow 4x4..6x6 rectangle border of color c1 -> flood interior with color c2 */
        uint8_t c1 = (uint8_t)(1 + (sub_rule % 5));
        uint8_t c2 = (uint8_t)(1 + ((sub_rule + 2) % 5));
        int x0 = 1 + (int)(carc_xorshift32(rng) % 2u);
        int y0 = 1 + (int)(carc_xorshift32(rng) % 2u);
        int w  = 4 + (int)(carc_xorshift32(rng) % 2u);
        int h  = 4 + (int)(carc_xorshift32(rng) % 2u);
        for (int y = y0; y < y0 + h; y++) {
            for (int x = x0; x < x0 + w; x++) {
                if (x == x0 || x == x0 + w - 1 || y == y0 || y == y0 + h - 1) {
                    gin[y * CARC_G + x] = c1;
                    gout[y * CARC_G + x] = c1;
                } else {
                    gout[y * CARC_G + x] = c2;
                }
            }
        }
    } else if (task_id == CARC_TASK_PATTERN) {
        /* 4x4 motif in top-left quadrant -> mirror into all 4 quadrants (4-way mandala!) */
        for (int y = 0; y < 4; y++) {
            for (int x = 0; x < 4; x++) {
                uint32_t r = carc_xorshift32(rng);
                uint8_t col = ((r % 100u) < 45u) ? (uint8_t)(1 + ((r >> 8) % 4u)) : 0;
                gin[y * CARC_G + x] = col;
                gout[y * CARC_G + x] = col;
                gout[y * CARC_G + (7 - x)] = col;
                gout[(7 - y) * CARC_G + x] = col;
                gout[(7 - y) * CARC_G + (7 - x)] = col;
            }
        }
    } else if (task_id == CARC_TASK_DENOISE) {
        /* Solid 3x3..4x4 clean block + 3..5 isolated single-pixel noise specks -> remove noise! */
        uint8_t col = (uint8_t)(1 + (carc_xorshift32(rng) % 5u));
        int x0 = 1 + (int)(carc_xorshift32(rng) % 3u);
        int y0 = 1 + (int)(carc_xorshift32(rng) % 3u);
        for (int y = y0; y < y0 + 3; y++)
            for (int x = x0; x < x0 + 3; x++) {
                gin[y * CARC_G + x] = col;
                gout[y * CARC_G + x] = col;
            }
        int n_noise = 3 + (int)(carc_xorshift32(rng) % 3u);
        for (int k = 0; k < n_noise; k++) {
            int nx = (int)(carc_xorshift32(rng) & 7u);
            int ny = (int)(carc_xorshift32(rng) & 7u);
            if (gout[ny * CARC_G + nx] == 0) {
                gin[ny * CARC_G + nx] = (uint8_t)(1 + (carc_xorshift32(rng) % 5u));
            }
        }
    } else {
        /* CARC_TASK_RECOLOR: swap/recolor two connected 2x2..3x2 blobs according to sub_rule */
        uint8_t src_c = (uint8_t)(1 + (sub_rule % 5));
        uint8_t dst_c = (uint8_t)(1 + ((sub_rule + 1) % 5));
        uint8_t keep_c = (uint8_t)(1 + ((sub_rule + 3) % 5));
        int x0 = 1 + (int)(carc_xorshift32(rng) % 2u);
        int y0 = 1 + (int)(carc_xorshift32(rng) % 2u);
        int x1 = 4 + (int)(carc_xorshift32(rng) % 2u);
        int y1 = 4 + (int)(carc_xorshift32(rng) % 2u);
        for (int dy = 0; dy < 2; dy++) {
            for (int dx = 0; dx < 2; dx++) {
                gin[(y0 + dy) * CARC_G + (x0 + dx)] = src_c;
                gout[(y0 + dy) * CARC_G + (x0 + dx)] = dst_c;
                gin[(y1 + dy) * CARC_G + (x1 + dx)] = keep_c;
                gout[(y1 + dy) * CARC_G + (x1 + dx)] = keep_c;
            }
        }
    }
}

CARC_HD void carc_reset(CArcState* s, int requested_task, uint32_t seed) {
    uint32_t rng = seed ? seed : 0xA8C12345u;
    memset(s, 0, sizeof(CArcState));
    s->rng = rng;

    int tid = requested_task;
    if (tid == CARC_TASK_ALL || tid < 0 || tid >= CARC_NUM_TASKS) {
        tid = (int)(carc_xorshift32(&s->rng) % (uint32_t)CARC_NUM_TASKS);
    }
    s->task_id = (uint8_t)tid;
    s->sub_rule = (uint8_t)(carc_xorshift32(&s->rng) % (tid == CARC_TASK_SYMMETRY ? 3u : (tid == CARC_TASK_GRAVITY ? 2u : 5u)));
    s->max_steps = CARC_MAX_STEPS;
    s->cx = 3;
    s->cy = 3;
    s->brush = 1;

    carc_gen_pair(&s->rng, tid, s->sub_rule, s->demo_in, s->demo_out);
    carc_gen_pair(&s->rng, tid, s->sub_rule, s->canvas, s->target);
    s->prev_matched = (uint8_t)carc_count_match(s->canvas, s->target);
}

CARC_HD float carc_step(CArcState* s, int act) {
    if (s->terminal) return 0.0f;
    if (act < 0 || act >= CARC_NUM_ACTIONS) act = 0;

    int32_t r_milli = -5; /* Small step cost (-0.005) */

    if (act == 0 && s->cy > 0) s->cy--;
    else if (act == 1 && s->cy < CARC_G - 1) s->cy++;
    else if (act == 2 && s->cx < CARC_G - 1) s->cx++;
    else if (act == 3 && s->cx > 0) s->cx--;
    else if (act >= 4 && act <= 9) {
        uint8_t col = (uint8_t)(act - 4);
        s->brush = col;
        s->canvas[s->cy * CARC_G + s->cx] = col;
    } else if (act == 10) {
        carc_flood_fill(s->canvas, s->cx, s->cy, s->brush);
    } else if (act == 11) {
        carc_flip_h(s->canvas, s->canvas);
    } else if (act == 12) {
        carc_flip_v(s->canvas, s->canvas);
    } else if (act == 13) {
        carc_rot90(s->canvas, s->canvas);
    } else if (act == 14) {
        carc_gravity_down(s->canvas, s->canvas);
    } else if (act == 15) {
        /* SUBMIT */
        int matched = carc_count_match(s->canvas, s->target);
        s->terminal = 1;
        if (matched == CARC_CELLS) {
            s->solved = 1;
            r_milli += 5000;
        } else {
            r_milli -= 1000;
        }
        s->prev_matched = (uint8_t)matched;
        s->step_count++;
        s->ep_return_milli += r_milli;
        return (float)r_milli * 0.001f;
    }

    int matched = carc_count_match(s->canvas, s->target);
    int diff = matched - (int)s->prev_matched;
    r_milli += diff * 40; /* Dense pixel-accuracy shaping (+0.04 per improved cell!) */
    s->prev_matched = (uint8_t)matched;

    if (matched == CARC_CELLS) {
        /* Auto-solve on exact match too! */
        s->solved = 1;
        s->terminal = 1;
        r_milli += 5000;
    }

    s->step_count++;
    if (!s->terminal && s->step_count >= s->max_steps) {
        s->terminal = 1;
    }
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

CARC_HD void carc_write_obs_f32(const CArcState* s, float* out) {
    const float inv_c = 1.0f / 5.0f;
    for (int i = 0; i < CARC_CELLS; i++) {
        out[0   + i] = (float)s->canvas[i] * inv_c;
        out[64  + i] = (float)s->demo_in[i] * inv_c;
        out[128 + i] = (float)s->demo_out[i] * inv_c;
    }
    for (int i = 192; i < CARC_OBS_SIZE; i++) out[i] = 0.0f;
    out[192] = (float)s->cx / 7.0f;
    out[193] = (float)s->cy / 7.0f;
    out[194 + (s->brush % 6)] = 1.0f;
    out[200] = (float)s->step_count / (float)CARC_MAX_STEPS;
    out[201] = (float)s->canvas[s->cy * CARC_G + s->cx] * inv_c;
    out[202 + (s->task_id % 6)] = 1.0f;
    /* 1-hot cursor row/col indicators for sharper spatial perception */
    out[208 + (s->cx & 7)] = 1.0f;
    out[216 + (s->cy & 7)] = 1.0f;
}

#ifdef CARC_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void carc_write_obs_bf16(const CArcState* s, __nv_bfloat16* out) {
    float tmp[CARC_OBS_SIZE];
    carc_write_obs_f32(s, tmp);
    for (int i = 0; i < CARC_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CARC_ENV_H */
