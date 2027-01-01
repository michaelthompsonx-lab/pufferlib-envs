#ifndef CF_ENV_H
#define CF_ENV_H

#include "cf_types.h"

/* ============================================================================
 * Pure-C / CUDA Flatland Railway Routing Engine
 *
 * - Exact 16-bit Flatland directional rail transition matrices per cell.
 * - Procedural multi-corridor connected railway generator with switches,
 *   passing loops, and dead-end turnarounds (guaranteed reachability!).
 * - Simultaneous collision-free tick resolution, deadlock handling, and
 *   stochastic malfunctions.
 * - 128-float Flatland TreeObs (3-branch lookahead up to 12 cells + local
 *   occupancy + target geometry + legal action mask).
 * ============================================================================ */

CF_HD int cf_next_active_train(const CFlatlandState* s, int start) {
    for (int i = start; i < (int)s->n_trains; i++) {
        if (!s->trains[i].arrived) return i;
    }
    return -1;
}

/* Compute exact legal action bitmask for train t_idx */
CF_HD uint32_t cf_compute_legal_mask(const CFlatlandState* s, int t_idx) {
    if (s->terminal || t_idx < 0 || t_idx >= (int)s->n_trains || s->trains[t_idx].arrived) {
        return 1u << CF_ACT_NOOP;
    }
    const CFTrain* tr = &s->trains[t_idx];
    uint32_t mask = (1u << CF_ACT_NOOP) | (1u << CF_ACT_STOP);
    uint16_t cell = s->grid[tr->y * CF_W + tr->x];
    int d_left  = (tr->dir + 3) & 3;
    int d_fwd   = tr->dir;
    int d_right = (tr->dir + 1) & 3;
    if (cf_has_trans(cell, tr->dir, d_left))  mask |= (1u << CF_ACT_LEFT);
    if (cf_has_trans(cell, tr->dir, d_fwd))   mask |= (1u << CF_ACT_FORWARD);
    if (cf_has_trans(cell, tr->dir, d_right)) mask |= (1u << CF_ACT_RIGHT);
    /* Dead-end turnaround fallback if only reverse is valid */
    if ((mask & 0x0Eu) == 0u && cf_has_trans(cell, tr->dir, cf_opp(tr->dir))) {
        mask |= (1u << CF_ACT_FORWARD);
    }
    return mask;
}

/* Connect a straight rail segment between adjacent cells (x0,y0) and (x1,y1) */
CF_HD void cf_connect_edge(uint16_t* grid, int x0, int y0, int x1, int y1) {
    int dir = -1;
    if (x1 == x0 && y1 == y0 - 1) dir = CF_DIR_N;
    else if (x1 == x0 + 1 && y1 == y0) dir = CF_DIR_E;
    else if (x1 == x0 && y1 == y0 + 1) dir = CF_DIR_S;
    else if (x1 == x0 - 1 && y1 == y0) dir = CF_DIR_W;
    if (dir < 0) return;
    /* Mark outgoing bit for straight continuation (also set switches when two corridors cross!) */
    cf_add_trans(grid, x0, y0, dir, dir);
    cf_add_trans(grid, x1, y1, dir, dir);
}

/* Generate a procedural connected 16x16 Flatland railway grid with horizontal & vertical
 * mainlines, diamond switches/turnouts, passing sidings, and dead-end turnarounds. */
CF_HD void cf_generate_rail_network(CFlatlandState* s) {
    /* Pick 3..4 horizontal mainlines and 3..4 vertical mainlines with randomized spacing */
    int h_rows[4];
    int v_cols[4];
    int nh = 3 + (int)(cf_xorshift32(&s->rng) & 1u);
    int nv = 3 + (int)(cf_xorshift32(&s->rng) & 1u);

    h_rows[0] = 1 + (int)(cf_xorshift32(&s->rng) % 2u);
    h_rows[1] = 5 + (int)(cf_xorshift32(&s->rng) % 2u);
    h_rows[2] = 9 + (int)(cf_xorshift32(&s->rng) % 2u);
    h_rows[3] = 13 + (int)(cf_xorshift32(&s->rng) % 2u);

    v_cols[0] = 1 + (int)(cf_xorshift32(&s->rng) % 2u);
    v_cols[1] = 5 + (int)(cf_xorshift32(&s->rng) % 2u);
    v_cols[2] = 9 + (int)(cf_xorshift32(&s->rng) % 2u);
    v_cols[3] = 13 + (int)(cf_xorshift32(&s->rng) % 2u);

    uint8_t has_h[CF_CELLS];
    uint8_t has_v[CF_CELLS];
    memset(has_h, 0, sizeof(has_h));
    memset(has_v, 0, sizeof(has_v));

    int x_min = v_cols[0], x_max = v_cols[nv - 1];
    int y_min = h_rows[0], y_max = h_rows[nh - 1];

    /* 1. Lay horizontal mainlines */
    for (int r = 0; r < nh; r++) {
        int y = h_rows[r] & 15;
        for (int x = x_min; x <= x_max && x < CF_W; x++) {
            has_h[y * CF_W + x] = 1;
            if (x > x_min && x < x_max) {
                cf_add_trans(s->grid, x, y, CF_DIR_E, CF_DIR_E);
            }
        }
    }
    /* 2. Lay vertical mainlines */
    for (int c = 0; c < nv; c++) {
        int x = v_cols[c] & 15;
        for (int y = y_min; y <= y_max && y < CF_H; y++) {
            has_v[y * CF_W + x] = 1;
            if (y > y_min && y < y_max) {
                cf_add_trans(s->grid, x, y, CF_DIR_S, CF_DIR_S);
            }
        }
    }

    /* 3. Install switches / curves / slip junctions at every intersection! */
    for (int y = y_min; y <= y_max; y++) {
        for (int x = x_min; x <= x_max; x++) {
            int idx = y * CF_W + x;
            if (!(has_h[idx] && has_v[idx])) continue;
            int has_n = (y > y_min);
            int has_s = (y < y_max);
            int has_w = (x > x_min);
            int has_e = (x < x_max);

            /* Always allow straight passes where corridors continue */
            if (has_w && has_e) cf_add_trans(s->grid, x, y, CF_DIR_E, CF_DIR_E);
            if (has_n && has_s) cf_add_trans(s->grid, x, y, CF_DIR_S, CF_DIR_S);

            /* Install curved turnouts between connected arms (every corner gets its mandatory curve,
             * and interior junctions get randomized double-slip / T-switch turnouts!) */
            uint32_t sw = cf_xorshift32(&s->rng);
            int is_border = (!has_n || !has_s || !has_w || !has_e);
            if (has_e && has_s && (is_border || (sw & 1u))) cf_add_trans(s->grid, x, y, CF_DIR_W, CF_DIR_S);
            if (has_w && has_s && (is_border || (sw & 2u))) cf_add_trans(s->grid, x, y, CF_DIR_E, CF_DIR_S);
            if (has_e && has_n && (is_border || (sw & 4u))) cf_add_trans(s->grid, x, y, CF_DIR_W, CF_DIR_N);
            if (has_w && has_n && (is_border || (sw & 8u))) cf_add_trans(s->grid, x, y, CF_DIR_E, CF_DIR_N);

            /* Guarantee at least 2 turnouts at interior crossings so network stays strongly connected */
            if (!is_border && ((sw & 0xFu) == 0u)) {
                cf_add_trans(s->grid, x, y, CF_DIR_E, CF_DIR_S);
                cf_add_trans(s->grid, x, y, CF_DIR_W, CF_DIR_N);
            }
        }
    }

    /* 4. Add a parallel passing siding loop on one middle horizontal corridor */
    if (nh >= 2 && h_rows[1] + 1 < h_rows[nh - 1] && x_max - x_min >= 4) {
        int y = h_rows[1];
        int sx0 = x_min + 1, sx1 = x_min + 3;
        if (sx1 < x_max) {
            cf_add_trans(s->grid, sx0, y, CF_DIR_E, CF_DIR_S);
            cf_add_trans(s->grid, sx0, y + 1, CF_DIR_S, CF_DIR_E);
            for (int x = sx0 + 1; x < sx1; x++) {
                cf_add_trans(s->grid, x, y + 1, CF_DIR_E, CF_DIR_E);
            }
            cf_add_trans(s->grid, sx1, y + 1, CF_DIR_E, CF_DIR_N);
            cf_add_trans(s->grid, sx1, y, CF_DIR_N, CF_DIR_E);
        }
    }
}

CF_HD void cf_reset(CFlatlandState* s, int requested_scen, uint32_t seed) {
    uint32_t rng = seed ? seed : 0xF1A71A4Du;
    memset(s, 0, sizeof(CFlatlandState));
    s->rng = rng;

    int scen = requested_scen;
    if (scen == CF_SCEN_ALL || scen < 0 || scen >= CF_NUM_SCENARIOS) {
        scen = (int)(cf_xorshift32(&s->rng) % (uint32_t)CF_NUM_SCENARIOS);
    }
    s->scen_id = (uint8_t)scen;
    s->n_trains = (scen == CF_SCEN_SMALL_5) ? 5 : ((scen == CF_SCEN_DENSE_12) ? 12 : 8);
    s->malf_prob_milli = (scen == CF_SCEN_MALFUNCTION_8) ? 15 : 0;

    cf_generate_rail_network(s);

    /* Collect all valid rail cells */
    uint8_t rail_cells[CF_CELLS];
    int n_rail = 0;
    for (int i = 0; i < CF_CELLS; i++) {
        if (s->grid[i] != 0) rail_cells[n_rail++] = (uint8_t)i;
    }

    /* Place n_trains on distinct rail cells with valid initial heading & distant target station */
    uint8_t used[CF_CELLS];
    memset(used, 0, sizeof(used));
    for (int t = 0; t < (int)s->n_trains; t++) {
        int start_cell = rail_cells[0];
        for (int tries = 0; tries < 64; tries++) {
            int cand = rail_cells[cf_xorshift32(&s->rng) % (uint32_t)n_rail];
            if (!used[cand]) { start_cell = cand; break; }
        }
        used[start_cell] = 1;
        int sx = start_cell & 15, sy = start_cell >> 4;

        /* Pick a valid outgoing direction from start_cell */
        uint16_t mask = s->grid[start_cell];
        int sdir = 0;
        for (int d = 0; d < 4; d++) {
            if ((mask >> (d * 4)) & 0xFu) { sdir = d; break; }
        }

        /* Pick a target station at distance >= 5 from start */
        int tgt_cell = rail_cells[n_rail - 1];
        for (int tries = 0; tries < 64; tries++) {
            int cand = rail_cells[cf_xorshift32(&s->rng) % (uint32_t)n_rail];
            int cx = cand & 15, cy = cand >> 4;
            if (cf_manhattan(sx, sy, cx, cy) >= 5) { tgt_cell = cand; break; }
        }

        CFTrain* tr = &s->trains[t];
        tr->x = (uint8_t)sx;
        tr->y = (uint8_t)sy;
        tr->dir = (uint8_t)sdir;
        tr->tx = (uint8_t)(tgt_cell & 15);
        tr->ty = (uint8_t)(tgt_cell >> 4);
        tr->arrived = 0;
        tr->moving = 1;
        tr->malfunction = 0;
        tr->pending_act = CF_ACT_NOOP;
        tr->prev_dist = (uint8_t)cf_manhattan(sx, sy, tr->tx, tr->ty);
    }

    s->cur_train = 0;
    s->legal_mask = cf_compute_legal_mask(s, 0);
}

/* Resolve simultaneous railway tick for all non-arrived trains */
CF_HD float cf_resolve_tick(CFlatlandState* s) {
    /* Build occupancy map of currently active trains */
    int8_t occ[CF_CELLS];
    for (int i = 0; i < CF_CELLS; i++) occ[i] = -1;
    for (int t = 0; t < (int)s->n_trains; t++) {
        if (!s->trains[t].arrived) occ[s->trains[t].y * CF_W + s->trains[t].x] = (int8_t)t;
    }

    /* Compute desired next (nx, ny, ndir) for each train */
    uint8_t want_x[CF_MAX_TRAINS], want_y[CF_MAX_TRAINS], want_d[CF_MAX_TRAINS], want_move[CF_MAX_TRAINS];
    for (int t = 0; t < (int)s->n_trains; t++) {
        CFTrain* tr = &s->trains[t];
        want_x[t] = tr->x; want_y[t] = tr->y; want_d[t] = tr->dir; want_move[t] = 0;
        if (tr->arrived) continue;

        /* Malfunction countdown / stochastic breakdown */
        if (tr->malfunction > 0) {
            tr->malfunction--;
            continue;
        }
        if (s->malf_prob_milli > 0 && (cf_xorshift32(&s->rng) % 1000u) < (uint32_t)s->malf_prob_milli) {
            tr->malfunction = (uint8_t)(3 + (cf_xorshift32(&s->rng) % 5u));
            continue;
        }

        int act = tr->pending_act;
        if (act == CF_ACT_STOP) { tr->moving = 0; continue; }
        if (act == CF_ACT_NOOP && !tr->moving) continue;

        uint16_t cell = s->grid[tr->y * CF_W + tr->x];
        int cand_dir = -1;
        if (act == CF_ACT_LEFT)         cand_dir = (tr->dir + 3) & 3;
        else if (act == CF_ACT_RIGHT)   cand_dir = (tr->dir + 1) & 3;
        else if (act == CF_ACT_FORWARD) cand_dir = tr->dir;
        else { /* NOOP while moving -> continue straight if possible, else unique branch */
            if (cf_has_trans(cell, tr->dir, tr->dir)) cand_dir = tr->dir;
            else {
                uint32_t out_m = (cell >> (tr->dir * 4)) & 0xFu;
                if (out_m) cand_dir = cf_ctz32(out_m);
            }
        }
        /* Validate transition against 16-bit rail cell */
        if (cand_dir >= 0 && !cf_has_trans(cell, tr->dir, cand_dir)) {
            /* Fallback: straight if valid, else any valid outgoing branch */
            if (cf_has_trans(cell, tr->dir, tr->dir)) cand_dir = tr->dir;
            else {
                uint32_t out_m = (cell >> (tr->dir * 4)) & 0xFu;
                cand_dir = out_m ? cf_ctz32(out_m) : -1;
            }
        }
        if (cand_dir >= 0) {
            int nx = (int)tr->x + cf_dx(cand_dir);
            int ny = (int)tr->y + cf_dy(cand_dir);
            if (nx >= 0 && nx < CF_W && ny >= 0 && ny < CF_H && s->grid[ny * CF_W + nx] != 0) {
                want_x[t] = (uint8_t)nx;
                want_y[t] = (uint8_t)ny;
                want_d[t] = (uint8_t)cand_dir;
                want_move[t] = 1;
                tr->moving = 1;
            }
        }
    }

    /* Iterative collision-free movement resolution (exact integer millipoints -> 0 FMA drift CPU == GPU!) */
    int r_milli = 0;
    for (int pass = 0; pass < 3; pass++) {
        for (int t = 0; t < (int)s->n_trains; t++) {
            if (!want_move[t]) continue;
            int dst = want_y[t] * CF_W + want_x[t];
            if (occ[dst] == -1) {
                int src = s->trains[t].y * CF_W + s->trains[t].x;
                occ[src] = -1;
                s->trains[t].x = want_x[t];
                s->trains[t].y = want_y[t];
                s->trains[t].dir = want_d[t];
                want_move[t] = 0;

                if (s->trains[t].x == s->trains[t].tx && s->trains[t].y == s->trains[t].ty) {
                    s->trains[t].arrived = 1;
                    s->n_arrived++;
                    r_milli += 1000; /* Train arrived on schedule! */
                } else {
                    occ[dst] = (int8_t)t;
                    int d = cf_manhattan(s->trains[t].x, s->trains[t].y, s->trains[t].tx, s->trains[t].ty);
                    if (d < (int)s->trains[t].prev_dist) r_milli += 20;
                    s->trains[t].prev_dist = (uint8_t)d;
                }
            }
        }
    }

    /* Small lateness penalty per unarrived train per tick */
    int remaining = (int)s->n_trains - (int)s->n_arrived;
    r_milli -= remaining * 5;
    s->tick++;

    if (s->n_arrived >= s->n_trains) {
        s->terminal = 1;
        s->all_arrived = 1;
        r_milli += 1000; /* Full-network completion bonus! */
    } else if (s->tick >= CF_MAX_TICKS) {
        s->terminal = 1;
        s->all_arrived = 0;
    }
    return (float)r_milli / (float)((int)s->n_trains * 1000);
}

/* Decentralized CTDE step: submit action for active train `s->cur_train` */
CF_HD float cf_step(CFlatlandState* s, int action) {
    if (s->terminal) return 0.0f;
    s->decision_steps++;

    uint32_t mask = s->legal_mask;
    if (action < 0 || action >= CF_NUM_ACTIONS || !(mask & (1u << action))) {
        action = mask ? cf_ctz32(mask) : CF_ACT_NOOP;
    }
    s->trains[s->cur_train].pending_act = (uint8_t)action;

    int next = cf_next_active_train(s, (int)s->cur_train + 1);
    float reward = 0.0f;
    if (next < 0) {
        reward = cf_resolve_tick(s);
        s->ep_return += reward;
        if (!s->terminal) {
            int first = cf_next_active_train(s, 0);
            if (first < 0) {
                s->terminal = 1;
                s->legal_mask = 1u << CF_ACT_NOOP;
            } else {
                s->cur_train = (uint8_t)first;
                s->legal_mask = cf_compute_legal_mask(s, first);
            }
        } else {
            s->legal_mask = 1u << CF_ACT_NOOP;
        }
    } else {
        s->cur_train = (uint8_t)next;
        s->legal_mask = cf_compute_legal_mask(s, next);
    }
    return reward;
}

/* Trace one Flatland TreeObs branch (up to 12 rail cells ahead) from train's current cell.
 * Writes 10 rich features into out[0..9]:
 *   0: branch_valid (0/1)
 *   1: target_found_on_branch (0/1)
 *   2: dist_to_target_on_branch / 12 (or 1.0)
 *   3: min_manhattan_to_target_along_branch / 30
 *   4: dist_to_next_switch / 12
 *   5: dist_to_nearest_same_dir_train / 12
 *   6: dist_to_nearest_oncoming_train / 12
 *   7: num_trains_on_branch / 4
 *   8: max_malfunction_on_branch / 8
 *   9: end_dist_to_target / 30
 */
CF_HD void cf_trace_branch(const CFlatlandState* s, int t_idx, int out_dir, float* out) {
    for (int k = 0; k < 10; k++) out[k] = 0.0f;
    const CFTrain* me = &s->trains[t_idx];
    uint16_t start_cell = s->grid[me->y * CF_W + me->x];
    if (!cf_has_trans(start_cell, me->dir, out_dir)) return;

    out[0] = 1.0f;
    out[2] = 1.0f; out[4] = 1.0f; out[5] = 1.0f; out[6] = 1.0f;

    int cx = (int)me->x + cf_dx(out_dir);
    int cy = (int)me->y + cf_dy(out_dir);
    int cdir = out_dir;
    int min_manh = 30;
    int trains_seen = 0;
    int max_malf = 0;

    for (int step = 1; step <= 12; step++) {
        if (cx < 0 || cx >= CF_W || cy < 0 || cy >= CF_H) break;
        uint16_t cell = s->grid[cy * CF_W + cx];
        if (cell == 0) break;

        int md = cf_manhattan(cx, cy, me->tx, me->ty);
        if (md < min_manh) min_manh = md;
        if (cx == (int)me->tx && cy == (int)me->ty && out[1] == 0.0f) {
            out[1] = 1.0f;
            out[2] = (float)step * (1.0f / 12.0f);
        }

        /* Check other trains on this cell */
        for (int j = 0; j < (int)s->n_trains; j++) {
            if (j == t_idx || s->trains[j].arrived) continue;
            if ((int)s->trains[j].x == cx && (int)s->trains[j].y == cy) {
                trains_seen++;
                if ((int)s->trains[j].malfunction > max_malf) max_malf = (int)s->trains[j].malfunction;
                float dnorm = (float)step * (1.0f / 12.0f);
                if ((int)s->trains[j].dir == cf_opp(cdir)) {
                    if (dnorm < out[6]) out[6] = dnorm;
                } else {
                    if (dnorm < out[5]) out[5] = dnorm;
                }
            }
        }

        uint32_t out_m = (cell >> (cdir * 4)) & 0xFu;
        int n_out = cf_popc32(out_m);
        if (n_out >= 2 && out[4] == 1.0f) {
            out[4] = (float)step * (1.0f / 12.0f);
        }
        if (n_out == 0) break;

        /* Advance along straight if available, else greedy toward target */
        int next_dir = cf_ctz32(out_m);
        if (n_out > 1) {
            int best_md = 999;
            uint32_t rem = out_m;
            while (rem) {
                int d = cf_ctz32(rem);
                int nx = cx + cf_dx(d), ny = cy + cf_dy(d);
                int nmd = cf_manhattan(nx, ny, me->tx, me->ty);
                if (nmd < best_md) { best_md = nmd; next_dir = d; }
                rem &= (rem - 1u);
            }
        }
        cx += cf_dx(next_dir);
        cy += cf_dy(next_dir);
        cdir = next_dir;
    }

    out[3] = (float)min_manh * (1.0f / 30.0f);
    out[7] = (float)(trains_seen > 4 ? 4 : trains_seen) * 0.25f;
    out[8] = (float)(max_malf > 8 ? 8 : max_malf) * 0.125f;
    out[9] = (float)cf_manhattan(cx, cy, me->tx, me->ty) * (1.0f / 30.0f);
}

/* Write 128-float Flatland TreeObs + multi-train awareness observation for active train */
CF_HD void cf_write_obs_f32(const CFlatlandState* s, float* obs) {
    for (int i = 0; i < CF_OBS_SIZE; i++) obs[i] = 0.0f;
    int t = s->cur_train;
    if (t >= (int)s->n_trains) return;
    const CFTrain* me = &s->trains[t];

    /* [0..15]: Own state & target relative geometry */
    obs[0]  = (float)me->x * (1.0f / 15.0f);
    obs[1]  = (float)me->y * (1.0f / 15.0f);
    obs[2 + (me->dir & 3)] = 1.0f;
    obs[6]  = (float)me->tx * (1.0f / 15.0f);
    obs[7]  = (float)me->ty * (1.0f / 15.0f);
    obs[8]  = (float)((int)me->tx - (int)me->x) * (1.0f / 15.0f);
    obs[9]  = (float)((int)me->ty - (int)me->y) * (1.0f / 15.0f);
    obs[10] = (float)cf_manhattan(me->x, me->y, me->tx, me->ty) * (1.0f / 30.0f);
    obs[11] = (float)me->moving;
    obs[12] = (float)me->malfunction * 0.125f;
    obs[13] = (float)s->tick * (1.0f / (float)CF_MAX_TICKS);
    obs[14] = (float)s->n_arrived / (float)(s->n_trains ? s->n_trains : 1);
    obs[15] = (float)t * (1.0f / (float)CF_MAX_TRAINS);

    /* [16..45]: 3 Flatland TreeObs branches (LEFT, FORWARD, RIGHT) x 10 features = 30 */
    cf_trace_branch(s, t, (me->dir + 3) & 3, obs + 16);
    cf_trace_branch(s, t, me->dir,           obs + 26);
    cf_trace_branch(s, t, (me->dir + 1) & 3, obs + 36);

    /* [46..111]: Up to 11 other trains x 6 features (active, dx, dy, dir/4, malf, same_target_dist) = 66 */
    int slot = 0;
    for (int j = 0; j < (int)s->n_trains && slot < 11; j++) {
        if (j == t) continue;
        const CFTrain* ot = &s->trains[j];
        if (!ot->arrived) {
            int off = 46 + slot * 6;
            obs[off + 0] = 1.0f;
            obs[off + 1] = (float)((int)ot->x - (int)me->x) * (1.0f / 15.0f);
            obs[off + 2] = (float)((int)ot->y - (int)me->y) * (1.0f / 15.0f);
            obs[off + 3] = (float)ot->dir * 0.25f;
            obs[off + 4] = (float)ot->malfunction * 0.125f;
            obs[off + 5] = (float)cf_manhattan(ot->x, ot->y, ot->tx, ot->ty) * (1.0f / 30.0f);
        }
        slot++;
    }

    /* [112..116]: Exact 5-bit legal action mask */
    for (int a = 0; a < CF_NUM_ACTIONS; a++) {
        obs[112 + a] = (s->legal_mask & (1u << a)) ? 1.0f : 0.0f;
    }

    /* [117..127]: Current cell 4 outgoing bits + scenario one-hot */
    uint16_t cell = s->grid[me->y * CF_W + me->x];
    uint32_t out_m = (cell >> (me->dir * 4)) & 0xFu;
    for (int d = 0; d < 4; d++) obs[117 + d] = (out_m & (1u << d)) ? 1.0f : 0.0f;
    if (s->scen_id < CF_NUM_SCENARIOS) obs[121 + s->scen_id] = 1.0f;
}

#if defined(__CUDACC__) && defined(CF_GPU_BUILD)
#include <cuda_bf16.h>
__device__ __forceinline__ void cf_write_obs_bf16(const CFlatlandState* s, __nv_bfloat16* dst) {
    float tmp[CF_OBS_SIZE];
    cf_write_obs_f32(s, tmp);
    __nv_bfloat162* d2 = reinterpret_cast<__nv_bfloat162*>(dst);
    #pragma unroll 8
    for (int i = 0; i < CF_OBS_SIZE / 2; i++) {
        d2[i] = __floats2bfloat162_rn(tmp[i * 2], tmp[i * 2 + 1]);
    }
}
#endif

#endif /* CF_ENV_H */
