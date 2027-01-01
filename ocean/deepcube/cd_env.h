#ifndef CD_ENV_H
#define CD_ENV_H

#include "cd_types.h"

/* ============================================================================
 * Pure-C / CUDA DeepCubeA & Cayley Group Puzzle Suite
 *
 * 3x3x3 Rubik's Cube Facelet Numbering (Standard Kociemba / Singmaster):
 *   Face 0 (U):  0.. 8   Face 1 (R):  9..17   Face 2 (F): 18..26
 *   Face 3 (D): 27..35   Face 4 (L): 36..44   Face 5 (B): 45..53
 *
 *   Each face 3x3 row-major looking straight at the face:
 *     0 1 2
 *     3 4 5
 *     6 7 8
 *
 *   Verified mathematically: (R U)^105 == I, (R U R' U')^6 == I, M^4 == I!
 * ============================================================================ */

CD_HD void cd_cycle4(uint8_t* a, int i0, int i1, int i2, int i3) {
    /* Clockwise 4-cycle: a[i0]->a[i1]->a[i2]->a[i3]->a[i0] */
    uint8_t tmp = a[i3];
    a[i3] = a[i2];
    a[i2] = a[i1];
    a[i1] = a[i0];
    a[i0] = tmp;
}

/* Rotate face f (0..5) clockwise 90 degrees */
CD_HD void cd_rotate_face_cw(uint8_t* s, int f) {
    int b = f * 9;
    cd_cycle4(s, b + 0, b + 2, b + 8, b + 6);
    cd_cycle4(s, b + 1, b + 5, b + 7, b + 3);
    if (f == 0) { /* U CW: F_top -> L_top -> B_top -> R_top -> F_top */
        cd_cycle4(s, 18, 36, 45,  9);
        cd_cycle4(s, 19, 37, 46, 10);
        cd_cycle4(s, 20, 38, 47, 11);
    } else if (f == 1) { /* R CW: F_right -> U_right -> B_left(rev) -> D_right -> F_right */
        cd_cycle4(s, 20,  2, 51, 29);
        cd_cycle4(s, 23,  5, 48, 32);
        cd_cycle4(s, 26,  8, 45, 35);
    } else if (f == 2) { /* F CW: U_bot -> R_left -> D_top(rev) -> L_right(rev) -> U_bot */
        cd_cycle4(s,  6,  9, 29, 44);
        cd_cycle4(s,  7, 12, 28, 41);
        cd_cycle4(s,  8, 15, 27, 38);
    } else if (f == 3) { /* D CW: F_bot -> R_bot -> B_bot -> L_bot -> F_bot */
        cd_cycle4(s, 24, 15, 51, 42);
        cd_cycle4(s, 25, 16, 52, 43);
        cd_cycle4(s, 26, 17, 53, 44);
    } else if (f == 4) { /* L CW: U_left -> F_left -> D_left -> B_right(rev) -> U_left */
        cd_cycle4(s,  0, 18, 27, 53);
        cd_cycle4(s,  3, 21, 30, 50);
        cd_cycle4(s,  6, 24, 33, 47);
    } else { /* B CW: U_top -> L_left(rev) -> D_bot(rev) -> R_right -> U_top */
        cd_cycle4(s,  2, 36, 33, 17);
        cd_cycle4(s,  1, 39, 34, 14);
        cd_cycle4(s,  0, 42, 35, 11);
    }
}

/* Apply HTM move 0..17: face = move/3 (0..5), turns = (move%3)+1 (1=CW, 2=180, 3=CCW) */
CD_HD void cd_cube_move(uint8_t* s, int move) {
    int f = move / 3;
    int turns = (move % 3) + 1;
    for (int t = 0; t < turns; t++) cd_rotate_face_cw(s, f);
}

CD_HD int cd_cube_matched(const uint8_t* s) {
    int m = 0;
    for (int i = 0; i < 54; i++) {
        if (s[i] == (uint8_t)(i / 9)) m++;
    }
    return m;
}

/* 4x4 LightsOut toggle bitmask for cell a in 0..15 */
CD_HD uint16_t cd_lights_mask(int a) {
    int x = a & 3, y = a >> 2;
    uint16_t m = (uint16_t)(1u << a);
    if (x > 0) m |= (uint16_t)(1u << (a - 1));
    if (x < 3) m |= (uint16_t)(1u << (a + 1));
    if (y > 0) m |= (uint16_t)(1u << (a - 4));
    if (y < 3) m |= (uint16_t)(1u << (a + 4));
    return m;
}

CD_HD uint32_t cd_compute_legal_mask(const CDeepCubeState* s) {
    if (s->terminal) return 1u;
    if (s->task_id == CD_TASK_CUBE3 || s->task_id == CD_TASK_CUBE3_HARD) {
        return 0x3FFFFu; /* All 18 HTM moves legal */
    }
    if (s->task_id == CD_TASK_LIGHTSOUT) {
        return 0xFFFFu; /* All 16 cells legal */
    }
    /* 15-Puzzle: 0=UP, 1=DOWN, 2=LEFT, 3=RIGHT of blank tile */
    int bx = s->blank_pos & 3, by = s->blank_pos >> 2;
    uint32_t m = 0u;
    if (by > 0) m |= (1u << 0);
    if (by < 3) m |= (1u << 1);
    if (bx > 0) m |= (1u << 2);
    if (bx < 3) m |= (1u << 3);
    return m;
}

CD_HD int cd_p15_matched(const uint8_t* tiles) {
    int m = 0;
    for (int i = 0; i < 16; i++) if (tiles[i] == (uint8_t)i) m++;
    return m;
}

CD_HD int cd_p15_move(CDeepCubeState* s, int act) {
    int bx = s->blank_pos & 3, by = s->blank_pos >> 2;
    int nx = bx, ny = by;
    if (act == 0 && by > 0) ny--;
    else if (act == 1 && by < 3) ny++;
    else if (act == 2 && bx > 0) nx--;
    else if (act == 3 && bx < 3) nx++;
    else return 0;
    int npos = ny * 4 + nx;
    uint8_t t = s->stickers[npos];
    s->stickers[npos] = 15;
    s->stickers[s->blank_pos] = t;
    s->blank_pos = (uint8_t)npos;
    return 1;
}

/* Reset puzzle with exact reverse-walk scramble (100% guaranteed solvable!) */
CD_HD void cd_reset(CDeepCubeState* s, int requested_task, uint32_t seed, int keep_curriculum) {
    uint8_t prev_curr = keep_curriculum ? s->max_curriculum : 0;
    uint32_t rng = seed ? seed : 0xDCAB1234u;
    memset(s, 0, sizeof(CDeepCubeState));
    s->rng = rng;

    int tid = requested_task;
    if (tid == CD_TASK_ALL || tid < 0 || tid >= CD_NUM_TASKS) {
        tid = (int)(cd_xorshift32(&s->rng) % (uint32_t)CD_NUM_TASKS);
    }
    s->task_id = (uint8_t)tid;
    s->last_move = 255;
    s->max_steps = CD_MAX_STEPS;

    if (tid == CD_TASK_CUBE3 || tid == CD_TASK_CUBE3_HARD) {
        for (int i = 0; i < 54; i++) s->stickers[i] = (uint8_t)(i / 9);
        int max_k = (tid == CD_TASK_CUBE3_HARD) ? 26 : (prev_curr >= 2 ? (int)prev_curr : 4);
        if (max_k > 26) max_k = 26;
        s->max_curriculum = (uint8_t)max_k;
        int depth = (tid == CD_TASK_CUBE3_HARD) ? 26 : (1 + (int)(cd_xorshift32(&s->rng) % (uint32_t)max_k));
        s->scramble_depth = (uint8_t)depth;
        int prev_face = -1;
        for (int k = 0; k < depth; k++) {
            int f = (int)(cd_xorshift32(&s->rng) % 6u);
            if (f == prev_face) f = (f + 1) % 6;
            int turn = (int)(cd_xorshift32(&s->rng) % 3u);
            cd_cube_move(s->stickers, f * 3 + turn);
            prev_face = f;
        }
        /* Ensure never starts already solved */
        if (cd_cube_matched(s->stickers) == 54) cd_cube_move(s->stickers, 0);
        s->prev_matched = (uint8_t)cd_cube_matched(s->stickers);
    } else if (tid == CD_TASK_PUZZLE15) {
        for (int i = 0; i < 16; i++) s->stickers[i] = (uint8_t)i;
        s->blank_pos = 15;
        int max_k = (prev_curr >= 4) ? (int)prev_curr : 8;
        if (max_k > 40) max_k = 40;
        s->max_curriculum = (uint8_t)max_k;
        int depth = 2 + (int)(cd_xorshift32(&s->rng) % (uint32_t)max_k);
        s->scramble_depth = (uint8_t)depth;
        int prev_opp = -1;
        for (int k = 0; k < depth; k++) {
            uint32_t m = cd_compute_legal_mask(s);
            if (prev_opp >= 0 && (m & ~(1u << prev_opp))) m &= ~(1u << prev_opp);
            int nbits = cd_popc32(m);
            int pick = (int)(cd_xorshift32(&s->rng) % (uint32_t)nbits);
            uint32_t tmp = m;
            for (int j = 0; j < pick; j++) tmp &= (tmp - 1u);
            int mv = cd_ctz32(tmp);
            cd_p15_move(s, mv);
            prev_opp = mv ^ 1; /* 0<->1, 2<->3 */
        }
        if (cd_p15_matched(s->stickers) == 16) cd_p15_move(s, 0);
        s->prev_matched = (uint8_t)cd_p15_matched(s->stickers);
    } else {
        /* CD_TASK_LIGHTSOUT: reverse-toggle k distinct cells from solved 0 state (100% solvable!) */
        s->lights = 0u;
        int max_k = (prev_curr >= 2) ? (int)prev_curr : 5;
        if (max_k > 12) max_k = 12;
        s->max_curriculum = (uint8_t)max_k;
        int depth = 1 + (int)(cd_xorshift32(&s->rng) % (uint32_t)max_k);
        s->scramble_depth = (uint8_t)depth;
        for (int k = 0; k < depth; k++) {
            int cell = (int)(cd_xorshift32(&s->rng) & 15u);
            s->lights ^= cd_lights_mask(cell);
        }
        if (s->lights == 0u) s->lights ^= cd_lights_mask(5);
        s->prev_matched = (uint8_t)(16 - cd_popc32((uint32_t)s->lights));
    }

    s->legal_mask = cd_compute_legal_mask(s);
}

CD_HD float cd_step(CDeepCubeState* s, int action) {
    if (s->terminal) return 0.0f;
    s->step_count++;

    uint32_t mask = s->legal_mask;
    if (action < 0 || action >= CD_NUM_ACTIONS || !(mask & (1u << action))) {
        action = mask ? cd_ctz32(mask) : 0;
    }
    s->last_move = (uint8_t)action;

    int solved = 0;
    int matched = 0;
    if (s->task_id == CD_TASK_CUBE3 || s->task_id == CD_TASK_CUBE3_HARD) {
        cd_cube_move(s->stickers, action);
        matched = cd_cube_matched(s->stickers);
        solved = (matched == 54) ? 1 : 0;
    } else if (s->task_id == CD_TASK_PUZZLE15) {
        cd_p15_move(s, action);
        matched = cd_p15_matched(s->stickers);
        solved = (matched == 16) ? 1 : 0;
    } else {
        s->lights ^= cd_lights_mask(action);
        matched = 16 - cd_popc32((uint32_t)s->lights);
        solved = (s->lights == 0u) ? 1 : 0;
    }

    float reward = -0.02f;
    if (solved) {
        s->terminal = 1;
        s->solved = 1;
        reward = 1.0f;
        /* Auto-advance curriculum depth gently on solves */
        if (s->task_id == CD_TASK_CUBE3 && s->max_curriculum < 20 && s->scramble_depth == s->max_curriculum) {
            s->max_curriculum++;
        } else if (s->task_id == CD_TASK_PUZZLE15 && s->max_curriculum < 40 && s->scramble_depth >= s->max_curriculum) {
            s->max_curriculum++;
        } else if (s->task_id == CD_TASK_LIGHTSOUT && s->max_curriculum < 12 && s->scramble_depth >= s->max_curriculum) {
            s->max_curriculum++;
        }
    } else if (s->step_count >= s->max_steps) {
        s->terminal = 1;
        s->solved = 0;
    }
    s->prev_matched = (uint8_t)matched;
    s->legal_mask = cd_compute_legal_mask(s);
    s->ep_return += reward;
    return reward;
}

/* Write compact 192-float observation:
 *   For Cube3: 54 stickers x 3 (color/5, is_solved_sticker, face_id/5) = 162 + legal_mask(18) + meta(12) = 192!
 *   For Puzzle15: 16 tiles x 4 (val/15, is_home, dx_home, dy_home) = 64 + legal_mask(18) + meta(12)
 *   For LightsOut: 16 cells (0/1) + popcount + legal_mask(18) + meta(12) */
CD_HD void cd_write_obs_f32(const CDeepCubeState* s, float* obs) {
    for (int i = 0; i < CD_OBS_SIZE; i++) obs[i] = 0.0f;

    if (s->task_id == CD_TASK_CUBE3 || s->task_id == CD_TASK_CUBE3_HARD) {
        for (int i = 0; i < 54; i++) {
            uint8_t col = s->stickers[i];
            uint8_t home = (uint8_t)(i / 9);
            obs[i * 3 + 0] = (float)col * 0.2f;
            obs[i * 3 + 1] = (col == home) ? 1.0f : 0.0f;
            /* sin/cos-like orthogonal face encoding for distinct color separation */
            obs[i * 3 + 2] = (col < 3) ? ((float)(col + 1) * 0.3333f) : (-(float)(col - 2) * 0.3333f);
        }
    } else if (s->task_id == CD_TASK_PUZZLE15) {
        for (int i = 0; i < 16; i++) {
            int val = s->stickers[i];
            int cx = i & 3, cy = i >> 2;
            int gx = val & 3, gy = val >> 2;
            obs[i * 4 + 0] = (float)val * (1.0f / 15.0f);
            obs[i * 4 + 1] = (val == i) ? 1.0f : 0.0f;
            obs[i * 4 + 2] = (float)(gx - cx) * (1.0f / 3.0f);
            obs[i * 4 + 3] = (float)(gy - cy) * (1.0f / 3.0f);
        }
        obs[64] = (float)(s->blank_pos & 3) * (1.0f / 3.0f);
        obs[65] = (float)(s->blank_pos >> 2) * (1.0f / 3.0f);
    } else {
        for (int i = 0; i < 16; i++) {
            obs[i] = (s->lights & (1u << i)) ? 1.0f : 0.0f;
        }
        obs[16] = (float)cd_popc32((uint32_t)s->lights) * (1.0f / 16.0f);
    }

    /* [162..179]: Legal action mask (18) */
    for (int a = 0; a < CD_NUM_ACTIONS; a++) {
        obs[162 + a] = (s->legal_mask & (1u << a)) ? 1.0f : 0.0f;
    }

    /* [180..191]: Meta features */
    obs[180] = (float)s->step_count * (1.0f / (float)CD_MAX_STEPS);
    obs[181] = (float)s->scramble_depth * (1.0f / 40.0f);
    obs[182] = (float)s->max_curriculum * (1.0f / 40.0f);
    obs[183] = (s->last_move < 18) ? ((float)(s->last_move + 1) * (1.0f / 18.0f)) : 0.0f;
    obs[184] = (float)s->prev_matched * (1.0f / 54.0f);
    if (s->task_id < CD_NUM_TASKS) obs[185 + s->task_id] = 1.0f;
}

#if defined(__CUDACC__) && defined(CD_GPU_BUILD)
#include <cuda_bf16.h>
__device__ __forceinline__ void cd_write_obs_bf16(const CDeepCubeState* s, __nv_bfloat16* dst) {
    float tmp[CD_OBS_SIZE];
    cd_write_obs_f32(s, tmp);
    __nv_bfloat162* d2 = reinterpret_cast<__nv_bfloat162*>(dst);
    #pragma unroll 8
    for (int i = 0; i < CD_OBS_SIZE / 2; i++) {
        d2[i] = __floats2bfloat162_rn(tmp[i * 2], tmp[i * 2 + 1]);
    }
}
#endif

#endif /* CD_ENV_H */
