#ifndef CB_ENV_H
#define CB_ENV_H

#include "cb_types.h"
#include "cb_rules.h"
#include "cb_gen.h"

/* ============================================================================
 * Bitboard Baba Is You Step & Zero-Spill Observation Engine
 * ============================================================================ */

CB_HD float cb_step(CBabaState* s, int action) {
    if (s->terminal) return 0.0f;
    s->step_count++;

    static const int8_t DX[5] = { 0,  0,  0, -1,  1 };
    static const int8_t DY[5] = { 0, -1,  1,  0,  0 };
    if (action < 0 || action >= CB_NUM_ACTIONS) action = 0;
    int dx = DX[action], dy = DY[action];

    /* 1. Move all YOU objects simultaneously (respecting STOP & PUSH chains) */
    if (dx != 0 || dy != 0) {
        uint64_t stop_bb = cb_prop_bb(s, CB_PROP_STOP);
        uint64_t push_bb = cb_prop_bb(s, CB_PROP_PUSH) | cb_all_text_bb(s);

        /* Snapshot which noun layers have YOU and their current positions */
        uint64_t new_you_bb[CB_NUM_NOUNS];
        uint8_t is_you[CB_NUM_NOUNS];
        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            is_you[n] = (s->prop[n] & CB_PROP_YOU) ? 1 : 0;
            new_you_bb[n] = 0;
        }

        /* Process cells in reverse movement order so adjacent YOU units don't collide! */
        int x_start = (dx > 0) ? 7 : 0, x_end = (dx > 0) ? -1 : 8, x_inc = (dx > 0) ? -1 : 1;
        int y_start = (dy > 0) ? 7 : 0, y_end = (dy > 0) ? -1 : 8, y_inc = (dy > 0) ? -1 : 1;

        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            if (!is_you[n] || !s->bb[n]) continue;
            uint64_t cur = s->bb[n];
            for (int y = y_start; y != y_end; y += y_inc) {
                for (int x = x_start; x != x_end; x += x_inc) {
                    uint64_t bit = cb_bit(x, y);
                    if (!(cur & bit)) continue;
                    int nx = x + dx, ny = y + dy;
                    int moved = 0;
                    if (nx >= 0 && nx < 8 && ny >= 0 && ny < 8) {
                        uint64_t nbit = cb_bit(nx, ny);
                        if (push_bb & nbit) {
                            if (cb_try_push_chain(s, nx, ny, dx, dy, stop_bb, push_bb)) {
                                moved = 1;
                                /* Refresh push_bb after text/object push! */
                                push_bb = cb_prop_bb(s, CB_PROP_PUSH) | cb_all_text_bb(s);
                            }
                        } else if (!(stop_bb & nbit)) {
                            moved = 1;
                        }
                    }
                    new_you_bb[n] |= moved ? cb_bit(nx, ny) : bit;
                }
            }
        }
        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            if (is_you[n]) s->bb[n] = new_you_bb[n];
        }
    }

    /* 2. Re-parse ALL rules immediately after movement (enables instant NOUN1 IS NOUN2 & BABA IS WIN!) */
    cb_parse_rules(s);

    /* 3. Resolve SINK (any cell with a SINK object AND another object destroys BOTH!) */
    uint64_t sink_bb = cb_prop_bb(s, CB_PROP_SINK);
    if (sink_bb) {
        uint64_t non_sink_bb = cb_all_text_bb(s);
        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            if (!(s->prop[n] & CB_PROP_SINK)) non_sink_bb |= s->bb[n];
        }
        uint64_t sunk = sink_bb & non_sink_bb;
        if (sunk) {
            for (int l = 0; l < CB_NUM_LAYERS; l++) s->bb[l] &= ~sunk;
            /* Re-parse in case a text block sank */
            if (sunk & cb_all_text_bb(s)) cb_parse_rules(s);
        }
    }

    /* 4. Resolve DEFEAT (kills any YOU object overlapping a DEFEAT cell!) */
    uint64_t defeat_bb = cb_prop_bb(s, CB_PROP_DEFEAT);
    if (defeat_bb) {
        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            if (s->prop[n] & CB_PROP_YOU) s->bb[n] &= ~defeat_bb;
        }
    }

    /* 5. Check WIN / DEFEAT / TIMEOUT + dense micro-shaping */
    uint64_t you_bb = cb_prop_bb(s, CB_PROP_YOU);
    uint64_t win_bb = cb_prop_bb(s, CB_PROP_WIN);
    float reward = -0.005f; /* Tiny step cost encourages optimal shortest solutions */

    int won = 0;
    if (s->sokoban_mode) {
        uint64_t rocks = s->bb[CB_OBJ_ROCK];
        uint64_t goals = s->bb[CB_OBJ_FLAG];
        if (rocks && ((rocks & goals) == rocks)) won = 1;
    } else {
        if (you_bb & win_bb) won = 1;
    }

    if (won) {
        s->terminal = 1;
        s->success = 1;
        reward = 1.0f;
    } else if (you_bb == 0) {
        s->terminal = 1;
        s->success = 0;
        reward = -0.5f;
    } else if (s->step_count >= s->max_steps) {
        s->terminal = 1;
        s->success = 0;
    } else {
        /* Gentle potential-based distance shaping toward WIN (if WIN exists) */
        uint64_t tgt = s->sokoban_mode ? s->bb[CB_OBJ_FLAG] : win_bb;
        int dist = cb_min_dist(you_bb, tgt);
        if (tgt && dist < (int)s->prev_dist) reward += 0.01f;
        s->prev_dist = (uint8_t)dist;
    }

    s->ep_return += reward;
    return reward;
}

/* Write compact 256-float lossless observation:
 *   [0..63]:    Primary physical object ID per cell (0=empty, 1..6=BABA..BOX) / 6.0
 *   [64..127]:  Text block ID per cell (0=empty, 1..13=TXT_BABA..TXT_SINK) / 13.0
 *   [128..191]: Active cell property flags packed (YOU=0.5, WIN=+0.25, STOP=-0.5, DEFEAT/SINK=-1.0, PUSH=+0.15)
 *   [192..227]: Exact 6x6 binary rule matrix: prop[n] & (1 << p) for n in 0..5, p in 0..5!
 *   [228..255]: Global coordinates, counts, task_id, step_frac, sokoban progress.
 */
CB_HD void cb_write_obs_f32(const CBabaState* s, float* obs) {
    uint64_t you_bb    = cb_prop_bb(s, CB_PROP_YOU);
    uint64_t win_bb    = s->sokoban_mode ? s->bb[CB_OBJ_FLAG] : cb_prop_bb(s, CB_PROP_WIN);
    uint64_t stop_bb   = cb_prop_bb(s, CB_PROP_STOP);
    uint64_t push_bb   = cb_prop_bb(s, CB_PROP_PUSH) | cb_all_text_bb(s);
    uint64_t hazard_bb = cb_prop_bb(s, CB_PROP_DEFEAT) | cb_prop_bb(s, CB_PROP_SINK);

    for (int i = 0; i < CB_CELLS; i++) {
        uint64_t bit = UINT64_C(1) << i;
        int obj = 0;
        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            if (s->bb[n] & bit) { obj = n + 1; break; }
        }
        int txt = 0;
        for (int l = CB_TXT_BABA; l < CB_NUM_LAYERS; l++) {
            if (s->bb[l] & bit) { txt = (l - CB_TXT_BABA) + 1; break; }
        }
        float pval = 0.0f;
        if (you_bb & bit)    pval += 0.50f;
        if (win_bb & bit)    pval += 0.35f;
        if (push_bb & bit)   pval += 0.15f;
        if (stop_bb & bit)   pval -= 0.50f;
        if (hazard_bb & bit) pval -= 0.80f;
        obs[i]       = (float)obj * (1.0f / 6.0f);
        obs[64 + i]  = (float)txt * (1.0f / 13.0f);
        obs[128 + i] = pval;
    }

    /* [192..227]: Exact 6x6 active rule matrix */
    for (int n = 0; n < CB_NUM_NOUNS; n++) {
        uint8_t pm = s->prop[n];
        for (int p = 0; p < CB_NUM_PROPS; p++) {
            obs[192 + n * 6 + p] = (pm & (1u << p)) ? 1.0f : 0.0f;
        }
    }

    /* [228..255]: Meta features */
    for (int k = 228; k < CB_OBS_SIZE; k++) obs[k] = 0.0f;
    int you_idx = you_bb ? cb_ctz64(you_bb) : 0;
    int win_idx = win_bb ? cb_ctz64(win_bb) : 0;
    int is_idx  = s->bb[CB_TXT_IS] ? cb_ctz64(s->bb[CB_TXT_IS]) : 0;
    obs[228] = (float)(you_idx & 7) * (1.0f / 7.0f);
    obs[229] = (float)(you_idx >> 3) * (1.0f / 7.0f);
    obs[230] = (float)(win_idx & 7) * (1.0f / 7.0f);
    obs[231] = (float)(win_idx >> 3) * (1.0f / 7.0f);
    obs[232] = (float)(is_idx & 7) * (1.0f / 7.0f);
    obs[233] = (float)(is_idx >> 3) * (1.0f / 7.0f);
    obs[234] = you_bb ? 1.0f : 0.0f;
    obs[235] = win_bb ? 1.0f : 0.0f;
    obs[236] = (float)s->n_rules * 0.1f;
    obs[237] = (float)s->step_count / (float)CB_MAX_STEPS;
    obs[238] = (float)s->sokoban_mode;
    obs[239] = (float)cb_popc64(s->bb[CB_OBJ_ROCK] & s->bb[CB_OBJ_FLAG]) * 0.5f;
    if (s->task_id < CB_NUM_TASKS) obs[240 + s->task_id] = 1.0f;
}

#if defined(__CUDACC__) && defined(CB_GPU_BUILD)
#include <cuda_bf16.h>
__device__ __forceinline__ void cb_write_obs_bf16(const CBabaState* s, __nv_bfloat16* dst) {
    uint64_t you_bb    = cb_prop_bb(s, CB_PROP_YOU);
    uint64_t win_bb    = s->sokoban_mode ? s->bb[CB_OBJ_FLAG] : cb_prop_bb(s, CB_PROP_WIN);
    uint64_t stop_bb   = cb_prop_bb(s, CB_PROP_STOP);
    uint64_t push_bb   = cb_prop_bb(s, CB_PROP_PUSH) | cb_all_text_bb(s);
    uint64_t hazard_bb = cb_prop_bb(s, CB_PROP_DEFEAT) | cb_prop_bb(s, CB_PROP_SINK);

    for (int i = 0; i < CB_CELLS; i += 2) {
        float o0 = 0.0f, o1 = 0.0f, t0 = 0.0f, t1 = 0.0f, p0 = 0.0f, p1 = 0.0f;
        uint64_t b0 = UINT64_C(1) << i;
        uint64_t b1 = UINT64_C(1) << (i + 1);
        for (int n = 0; n < CB_NUM_NOUNS; n++) {
            if (o0 == 0.0f && (s->bb[n] & b0)) o0 = (float)(n + 1) * (1.0f / 6.0f);
            if (o1 == 0.0f && (s->bb[n] & b1)) o1 = (float)(n + 1) * (1.0f / 6.0f);
        }
        for (int l = CB_TXT_BABA; l < CB_NUM_LAYERS; l++) {
            if (t0 == 0.0f && (s->bb[l] & b0)) t0 = (float)(l - CB_TXT_BABA + 1) * (1.0f / 13.0f);
            if (t1 == 0.0f && (s->bb[l] & b1)) t1 = (float)(l - CB_TXT_BABA + 1) * (1.0f / 13.0f);
        }
        if (you_bb & b0) p0 += 0.50f; if (win_bb & b0) p0 += 0.35f; if (push_bb & b0) p0 += 0.15f;
        if (stop_bb & b0) p0 -= 0.50f; if (hazard_bb & b0) p0 -= 0.80f;
        if (you_bb & b1) p1 += 0.50f; if (win_bb & b1) p1 += 0.35f; if (push_bb & b1) p1 += 0.15f;
        if (stop_bb & b1) p1 -= 0.50f; if (hazard_bb & b1) p1 -= 0.80f;
        reinterpret_cast<__nv_bfloat162*>(dst)[i >> 1]        = __floats2bfloat162_rn(o0, o1);
        reinterpret_cast<__nv_bfloat162*>(dst)[(64 + i) >> 1] = __floats2bfloat162_rn(t0, t1);
        reinterpret_cast<__nv_bfloat162*>(dst)[(128 + i) >> 1]= __floats2bfloat162_rn(p0, p1);
    }
    __nv_bfloat162* d2 = reinterpret_cast<__nv_bfloat162*>(dst);
    for (int n = 0; n < CB_NUM_NOUNS; n++) {
        uint8_t pm = s->prop[n];
        for (int p = 0; p < CB_NUM_PROPS; p += 2) {
            float f0 = (pm & (1u << p)) ? 1.0f : 0.0f;
            float f1 = (pm & (1u << (p + 1))) ? 1.0f : 0.0f;
            d2[(192 + n * 6 + p) >> 1] = __floats2bfloat162_rn(f0, f1);
        }
    }
    int you_idx = you_bb ? cb_ctz64(you_bb) : 0;
    int win_idx = win_bb ? cb_ctz64(win_bb) : 0;
    int is_idx  = s->bb[CB_TXT_IS] ? cb_ctz64(s->bb[CB_TXT_IS]) : 0;
    d2[114] = __floats2bfloat162_rn((float)(you_idx & 7) * (1.0f / 7.0f), (float)(you_idx >> 3) * (1.0f / 7.0f));
    d2[115] = __floats2bfloat162_rn((float)(win_idx & 7) * (1.0f / 7.0f), (float)(win_idx >> 3) * (1.0f / 7.0f));
    d2[116] = __floats2bfloat162_rn((float)(is_idx & 7)  * (1.0f / 7.0f), (float)(is_idx >> 3)  * (1.0f / 7.0f));
    d2[117] = __floats2bfloat162_rn(you_bb ? 1.0f : 0.0f, win_bb ? 1.0f : 0.0f);
    d2[118] = __floats2bfloat162_rn((float)s->n_rules * 0.1f, (float)s->step_count * (1.0f / (float)CB_MAX_STEPS));
    d2[119] = __floats2bfloat162_rn((float)s->sokoban_mode, (float)cb_popc64(s->bb[CB_OBJ_ROCK] & s->bb[CB_OBJ_FLAG]) * 0.5f);
    for (int k = 120; k < 128; k++) d2[k] = __floats2bfloat162_rn(0.0f, 0.0f);
    if (s->task_id < CB_NUM_TASKS) dst[240 + s->task_id] = __float2bfloat16_rn(1.0f);
}
#endif

#endif /* CB_ENV_H */
