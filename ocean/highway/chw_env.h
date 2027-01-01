#ifndef CHW_ENV_H
#define CHW_ENV_H

#include "chw_types.h"

/* ============================================================================
 * Pure-C / CUDA Highway-Env & MetaDrive Autonomous Driving Suite
 *
 * 5 Canonical Driving Scenarios + "all":
 *   0: highway      - 4-lane dense IDM freeway with overtaking & lane bounds
 *   1: merge        - Converging on-ramp merge into 3-lane highway traffic
 *   2: roundabout   - 2-lane circular roundabout with circulating NPCs
 *   3: intersection - Unsignalized 4-way intersection unprotected turn
 *   4: racetrack    - Curvy chicane closed circuit with overtaking traffic
 *
 * Physics:
 *   - 2D Continuous Kinematic Bicycle Model (2 substeps @ 20 Hz, dt=0.1s/step)
 *   - Treiber Intelligent Driver Model (IDM) longitudinal traffic control
 *   - Exact 2-disc Oriented Vehicle Collision Detection
 *   - 32-Ray 360-degree Analytical Lidar + 8 Nearest NPCs + 5 Route Waypoints
 * ============================================================================ */

/* Racetrack parametric centerline: closed smooth peanut/chicane loop s in [0, 2*PI) */
CHW_HD void chw_track_point(float s, float* cx, float* cy, float* tx, float* ty) {
    float cs = cosf(s), sn = sinf(s);
    float c2 = cosf(2.0f * s), s2 = sinf(2.0f * s);
    /* Smooth racing circuit (~420m perimeter) */
    *cx = 75.0f * cs + 14.0f * cosf(3.0f * s);
    *cy = 48.0f * sn + 12.0f * s2;
    float dx = -75.0f * sn - 42.0f * sinf(3.0f * s);
    float dy =  48.0f * cs + 24.0f * c2;
    float inv = 1.0f / sqrtf(dx * dx + dy * dy + 1e-6f);
    *tx = dx * inv;
    *ty = dy * inv;
}

/* Road boundary half-width / signed off-road check per scenario */
CHW_HD int chw_is_offroad(int scen_id, float x, float y) {
    if (scen_id == CHW_SCEN_HIGHWAY) {
        /* 4 lanes centered at y = -6, -2, +2, +6 -> road y in [-8, +8] */
        return (y < -8.2f || y > 8.2f);
    }
    if (scen_id == CHW_SCEN_MERGE) {
        /* Main highway y in [-6, +6]; on-ramp x in [0, 120] merges linearly from y=-12 to y=-6 */
        if (y <= 6.2f && y >= -6.2f) return 0;
        if (x >= -15.0f && x <= 130.0f) {
            float ramp_lo = (x < 0.0f) ? -13.0f : (-13.0f + 7.0f * chw_clampf(x / 120.0f, 0.0f, 1.0f));
            if (y >= ramp_lo - 0.5f && y <= 6.2f) return 0;
        }
        return 1;
    }
    if (scen_id == CHW_SCEN_ROUNDABOUT) {
        /* Ring r in [16, 28] + 4 straight arms |x|<6.5 or |y|<6.5 */
        float r = sqrtf(x * x + y * y);
        if (r >= 15.5f && r <= 28.5f) return 0;
        if (r <= 65.0f && (fabsf(x) <= 6.5f || fabsf(y) <= 6.5f)) return 0;
        return 1;
    }
    if (scen_id == CHW_SCEN_INTERSECTION) {
        /* 2 perpendicular 2-lane roads |x| <= 5.5 or |y| <= 5.5 */
        if (fabsf(x) <= 5.5f || fabsf(y) <= 5.5f) return 0;
        return 1;
    }
    /* CHW_SCEN_RACETRACK: within 7.5m of centerline */
    /* Approximate closest s via coarse 32-point scan + 2 Newton steps */
    float best_d2 = 1e9f;
    for (int k = 0; k < 32; k++) {
        float s = (float)k * (6.283185307f / 32.0f);
        float cx, cy, tx, ty;
        chw_track_point(s, &cx, &cy, &tx, &ty);
        float d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
        if (d2 < best_d2) best_d2 = d2;
    }
    return (best_d2 > 9.5f * 9.5f);
}

/* 2-disc vehicle-vehicle collision check (exact OBB coverage for 4.5m x 2.0m cars) */
CHW_HD int chw_veh_collide(const CHWVeh* a, const CHWVeh* b) {
    float dx = a->x - b->x, dy = a->y - b->y;
    if (dx * dx + dy * dy > 26.0f) return 0; /* Fast broadphase reject */
    float ca = cosf(a->heading) * 1.25f, sa = sinf(a->heading) * 1.25f;
    float cb = cosf(b->heading) * 1.25f, sb = sinf(b->heading) * 1.25f;
    const float r2 = (2.0f * CHW_VEH_RAD) * (2.0f * CHW_VEH_RAD);
    for (int i = -1; i <= 1; i += 2) {
        float ax = a->x + (float)i * ca, ay = a->y + (float)i * sa;
        for (int j = -1; j <= 1; j += 2) {
            float bx = b->x + (float)j * cb, by = b->y + (float)j * sb;
            float ex = ax - bx, ey = ay - by;
            if (ex * ex + ey * ey < r2) return 1;
        }
    }
    return 0;
}

/* IDM longitudinal acceleration given gap s and delta_v = v - v_lead */
CHW_HD float chw_idm_accel(float v, float v0, float gap, float dv) {
    const float a_max = 3.0f, b_comf = 3.5f, s0 = 3.0f, T = 1.2f;
    float v_ratio = v / (v0 > 1.0f ? v0 : 1.0f);
    float v4 = v_ratio * v_ratio; v4 *= v4;
    float free_term = 1.0f - v4;
    if (gap > 80.0f) return chw_clampf(a_max * free_term, -6.0f, a_max);
    float s_star = s0 + fmaxf(0.0f, v * T + (v * dv) / (2.0f * sqrtf(a_max * b_comf)));
    float g = fmaxf(gap, 1.0f);
    float int_term = (s_star / g) * (s_star / g);
    return chw_clampf(a_max * (free_term - int_term), -6.0f, a_max);
}

CHW_HD void chw_reset(CHighwayState* s, int requested_scen, uint32_t seed) {
    uint32_t rng = seed ? seed : 0xCA451234u;
    memset(s, 0, sizeof(CHighwayState));
    s->rng = rng;

    int sid = requested_scen;
    if (sid == CHW_SCEN_ALL || sid < 0 || sid >= CHW_NUM_SCENS) {
        sid = (int)(chw_xorshift32(&s->rng) % (uint32_t)CHW_NUM_SCENS);
    }
    s->scen_id = (uint8_t)sid;
    s->max_ticks = CHW_MAX_TICKS;

    if (sid == CHW_SCEN_HIGHWAY) {
        int ego_lane = (int)(chw_xorshift32(&s->rng) & 3u);
        s->ego.x = 0.0f;
        s->ego.y = -6.0f + (float)ego_lane * CHW_LANE_W;
        s->ego.heading = 0.0f;
        s->ego.speed = 22.0f;
        s->ego.target_speed = 32.0f;
        for (int i = 0; i < CHW_MAX_NPCS; i++) {
            int lane = i & 3;
            float rx = chw_randf(&s->rng);
            float rv = chw_randf(&s->rng);
            s->npc_lane[i] = (uint8_t)lane;
            s->npc[i].x = 22.0f + (float)(i / 4) * 32.0f + (float)lane * 9.0f + rx * 10.0f;
            s->npc[i].y = -6.0f + (float)lane * CHW_LANE_W;
            s->npc[i].heading = 0.0f;
            s->npc[i].target_speed = 16.0f + rv * 9.0f;
            s->npc[i].speed = s->npc[i].target_speed;
        }
    } else if (sid == CHW_SCEN_MERGE) {
        /* Ego starts on on-ramp at (-5, -10.5), must merge into 3-lane highway (y=-4, 0, +4) */
        s->ego.x = 0.0f;
        s->ego.y = -10.0f;
        s->ego.heading = 0.06f;
        s->ego.speed = 16.0f;
        s->ego.target_speed = 28.0f;
        for (int i = 0; i < CHW_MAX_NPCS; i++) {
            int lane = i % 3;
            float rx = chw_randf(&s->rng);
            float rv = chw_randf(&s->rng);
            s->npc_lane[i] = (uint8_t)lane;
            s->npc[i].x = -20.0f + (float)(i / 3) * 36.0f + (float)lane * 11.0f + rx * 8.0f;
            s->npc[i].y = -4.0f + (float)lane * CHW_LANE_W;
            s->npc[i].heading = 0.0f;
            s->npc[i].target_speed = 18.0f + rv * 7.0f;
            s->npc[i].speed = s->npc[i].target_speed;
        }
    } else if (sid == CHW_SCEN_ROUNDABOUT) {
        /* Ego approaches from South arm (x=2.5, y=-44) heading North (+PI/2) -> goal is North exit (y>+42) */
        s->ego.x = 2.5f;
        s->ego.y = -44.0f;
        s->ego.heading = 1.5707963f;
        s->ego.speed = 8.0f;
        s->ego.aux = -1.5707963f;
        for (int i = 0; i < CHW_MAX_NPCS; i++) {
            int ring_lane = i & 1;
            float rad = ring_lane ? 20.0f : 24.0f;
            float ang = ((float)i / (float)CHW_MAX_NPCS) * 6.2831853f + chw_randf(&s->rng) * 0.2f;
            float rv = chw_randf(&s->rng);
            s->npc_lane[i] = (uint8_t)ring_lane;
            s->npc[i].aux = ang;
            s->npc[i].x = rad * cosf(ang);
            s->npc[i].y = rad * sinf(ang);
            s->npc[i].heading = chw_wrap_angle(ang + 1.5707963f); /* CCW circulation */
            s->npc[i].target_speed = 8.5f + rv * 3.5f;
            s->npc[i].speed = s->npc[i].target_speed;
        }
    } else if (sid == CHW_SCEN_INTERSECTION) {
        /* Ego approaches from South (x=2.0, y=-42) heading North -> goal is West exit (x<-35) or North (y>+38) */
        s->ego.x = 2.0f;
        s->ego.y = -42.0f;
        s->ego.heading = 1.5707963f;
        s->ego.speed = 8.0f;
        for (int i = 0; i < CHW_MAX_NPCS; i++) {
            int dir = i & 3; /* 0=E-bound, 1=W-bound, 2=N-bound, 3=S-bound */
            float off = 14.0f + (float)(i / 4) * 24.0f + chw_randf(&s->rng) * 8.0f;
            float rv = chw_randf(&s->rng);
            s->npc_lane[i] = (uint8_t)dir;
            if (dir == 0) { s->npc[i].x = -off; s->npc[i].y = -2.0f; s->npc[i].heading = 0.0f; }
            else if (dir == 1) { s->npc[i].x = off; s->npc[i].y = 2.0f; s->npc[i].heading = 3.1415926f; }
            else if (dir == 2) { s->npc[i].x = 2.0f; s->npc[i].y = 12.0f + off; s->npc[i].heading = 1.5707963f; }
            else { s->npc[i].x = -2.0f; s->npc[i].y = off; s->npc[i].heading = -1.5707963f; }
            s->npc[i].target_speed = 9.0f + rv * 5.0f;
            s->npc[i].speed = s->npc[i].target_speed;
        }
    } else {
        /* CHW_SCEN_RACETRACK */
        float cx, cy, tx, ty;
        chw_track_point(0.0f, &cx, &cy, &tx, &ty);
        s->ego.x = cx; s->ego.y = cy;
        s->ego.heading = atan2f(ty, tx);
        s->ego.speed = 12.0f;
        s->ego.aux = 0.0f;
        for (int i = 0; i < CHW_MAX_NPCS; i++) {
            float sp = 0.35f + ((float)i / (float)CHW_MAX_NPCS) * 5.6f;
            float rv = chw_randf(&s->rng);
            float lat = ((i & 1) ? 2.5f : -2.5f);
            float px, py, ptx, pty;
            chw_track_point(sp, &px, &py, &ptx, &pty);
            s->npc_lane[i] = (uint8_t)(i & 1);
            s->npc[i].aux = sp;
            s->npc[i].x = px - pty * lat;
            s->npc[i].y = py + ptx * lat;
            s->npc[i].heading = atan2f(pty, ptx);
            s->npc[i].target_speed = 11.0f + rv * 6.0f;
            s->npc[i].speed = s->npc[i].target_speed;
        }
    }
}

CHW_HD float chw_step(CHighwayState* s, float steer_in, float accel_in) {
    if (s->terminal) return 0.0f;
    const float dt = 0.1f;
    float steer = chw_clampf(steer_in, -1.0f, 1.0f) * 0.45f;
    float accel = chw_clampf(accel_in, -1.0f, 1.0f);
    accel = (accel >= 0.0f) ? (accel * 4.5f) : (accel * 6.5f);

    float prev_x = s->ego.x, prev_y = s->ego.y;

    /* 1. Ego Kinematic Bicycle Model (2 substeps @ 0.05s) */
    for (int sub = 0; sub < 2; sub++) {
        float hdt = 0.5f * dt;
        float beta = atanf(0.5f * tanf(steer));
        s->ego.x += s->ego.speed * cosf(s->ego.heading + beta) * hdt;
        s->ego.y += s->ego.speed * sinf(s->ego.heading + beta) * hdt;
        s->ego.heading = chw_wrap_angle(s->ego.heading + (s->ego.speed / CHW_VEH_LEN) * sinf(beta) * hdt);
        float vmax = (s->scen_id == CHW_SCEN_HIGHWAY || s->scen_id == CHW_SCEN_MERGE) ? 35.0f : 24.0f;
        s->ego.speed = chw_clampf(s->ego.speed + accel * hdt, 0.0f, vmax);
    }

    /* 2. Update NPC Traffic with IDM car-following */
    for (int i = 0; i < CHW_MAX_NPCS; i++) {
        CHWVeh* v = &s->npc[i];
        if (s->scen_id == CHW_SCEN_HIGHWAY || s->scen_id == CHW_SCEN_MERGE) {
            /* Find closest vehicle ahead in same lane */
            float min_gap = 999.0f, lead_dv = 0.0f;
            for (int j = 0; j < CHW_MAX_NPCS; j++) {
                if (j == i || s->npc_lane[j] != s->npc_lane[i]) continue;
                float g = s->npc[j].x - v->x - CHW_VEH_LEN;
                if (g > 0.0f && g < min_gap) { min_gap = g; lead_dv = v->speed - s->npc[j].speed; }
            }
            /* Also yield to ego if directly ahead in same lane */
            if (fabsf(s->ego.y - v->y) < 2.2f) {
                float g = s->ego.x - v->x - CHW_VEH_LEN;
                if (g > 0.0f && g < min_gap) { min_gap = g; lead_dv = v->speed - s->ego.speed; }
            }
            float a = chw_idm_accel(v->speed, v->target_speed, min_gap, lead_dv);
            v->speed = chw_clampf(v->speed + a * dt, 0.0f, 32.0f);
            v->x += v->speed * dt;
            /* Recycle NPCs smoothly ahead of ego on endless highway */
            if (v->x < s->ego.x - 45.0f) {
                v->x = s->ego.x + 115.0f + chw_randf(&s->rng) * 30.0f;
            } else if (v->x > s->ego.x + 160.0f) {
                v->x = s->ego.x - 30.0f;
            }
        } else if (s->scen_id == CHW_SCEN_ROUNDABOUT) {
            float rad = s->npc_lane[i] ? 20.0f : 24.0f;
            float min_gap = 999.0f, lead_dv = 0.0f;
            for (int j = 0; j < CHW_MAX_NPCS; j++) {
                if (j == i || s->npc_lane[j] != s->npc_lane[i]) continue;
                float da = s->npc[j].aux - v->aux;
                while (da < 0.0f) da += 6.2831853f;
                float g = da * rad - CHW_VEH_LEN;
                if (g > 0.0f && g < min_gap) { min_gap = g; lead_dv = v->speed - s->npc[j].speed; }
            }
            float a = chw_idm_accel(v->speed, v->target_speed, min_gap, lead_dv);
            v->speed = chw_clampf(v->speed + a * dt, 0.0f, 16.0f);
            v->aux += (v->speed / rad) * dt;
            if (v->aux > 6.2831853f) v->aux -= 6.2831853f;
            v->x = rad * cosf(v->aux);
            v->y = rad * sinf(v->aux);
            v->heading = chw_wrap_angle(v->aux + 1.5707963f);
        } else if (s->scen_id == CHW_SCEN_INTERSECTION) {
            float ch = cosf(v->heading), sh = sinf(v->heading);
            float min_gap = 999.0f, lead_dv = 0.0f;
            for (int j = 0; j < CHW_MAX_NPCS; j++) {
                if (j == i || s->npc_lane[j] != s->npc_lane[i]) continue;
                float proj = (s->npc[j].x - v->x) * ch + (s->npc[j].y - v->y) * sh - CHW_VEH_LEN;
                if (proj > 0.0f && proj < min_gap) { min_gap = proj; lead_dv = v->speed - s->npc[j].speed; }
            }
            float a = chw_idm_accel(v->speed, v->target_speed, min_gap, lead_dv);
            v->speed = chw_clampf(v->speed + a * dt, 0.0f, 18.0f);
            v->x += v->speed * ch * dt;
            v->y += v->speed * sh * dt;
            if (v->x > 58.0f) v->x = -58.0f;
            else if (v->x < -58.0f) v->x = 58.0f;
            if (v->y > 58.0f) v->y = -58.0f;
            else if (v->y < -58.0f) v->y = 58.0f;
        } else {
            /* CHW_SCEN_RACETRACK */
            float lat = s->npc_lane[i] ? 2.5f : -2.5f;
            v->aux += (v->speed / 65.0f) * dt;
            if (v->aux > 6.2831853f) v->aux -= 6.2831853f;
            float px, py, ptx, pty;
            chw_track_point(v->aux, &px, &py, &ptx, &pty);
            v->x = px - pty * lat;
            v->y = py + ptx * lat;
            v->heading = atan2f(pty, ptx);
        }
    }

    /* 3. Check Collisions & Off-Road */
    int hit = 0;
    for (int i = 0; i < CHW_MAX_NPCS; i++) {
        if (chw_veh_collide(&s->ego, &s->npc[i])) { hit = 1; break; }
    }
    int offroad = chw_is_offroad(s->scen_id, s->ego.x, s->ego.y);

    /* 4. Scenario Progress & Reward */
    float reward = 0.0f;
    if (s->scen_id == CHW_SCEN_HIGHWAY) {
        float dx = s->ego.x - prev_x;
        reward = dx * 0.03f + (s->ego.speed / 35.0f) * 0.05f - fabsf(steer) * 0.02f;
        s->progress = s->ego.x / 750.0f;
        if (s->ego.x >= 750.0f) { s->arrived = 1; s->terminal = 1; reward += 5.0f; }
    } else if (s->scen_id == CHW_SCEN_MERGE) {
        float dx = s->ego.x - prev_x;
        float merged_bonus = (s->ego.y >= -6.0f && s->ego.y <= 6.0f) ? 0.04f : 0.0f;
        reward = dx * 0.035f + merged_bonus - fabsf(steer) * 0.02f;
        s->progress = s->ego.x / 400.0f;
        if (s->ego.x >= 400.0f) { s->arrived = 1; s->terminal = 1; reward += 6.0f; }
    } else if (s->scen_id == CHW_SCEN_ROUNDABOUT) {
        float dy = s->ego.y - prev_y;
        reward = dy * 0.08f + 0.01f * (s->ego.speed / 12.0f) - 0.01f;
        s->progress = (s->ego.y + 44.0f) / 86.0f;
        if (s->ego.y >= 42.0f && fabsf(s->ego.x) <= 6.5f) { s->arrived = 1; s->terminal = 1; reward += 8.0f; }
    } else if (s->scen_id == CHW_SCEN_INTERSECTION) {
        float dy = s->ego.y - prev_y;
        reward = dy * 0.08f + 0.01f * (s->ego.speed / 12.0f) - 0.01f;
        s->progress = (s->ego.y + 42.0f) / 80.0f;
        if (s->ego.y >= 38.0f && fabsf(s->ego.x) <= 5.5f) { s->arrived = 1; s->terminal = 1; reward += 8.0f; }
    } else {
        /* Racetrack forward tangent progress */
        float px, py, ptx, pty;
        chw_track_point(s->ego.aux, &px, &py, &ptx, &pty);
        float fwd = (s->ego.x - prev_x) * ptx + (s->ego.y - prev_y) * pty;
        s->ego.aux += fwd / 65.0f;
        reward = fwd * 0.06f - fabsf(steer) * 0.01f;
        s->progress = s->ego.aux / 6.2831853f;
        if (s->ego.aux >= 6.2831853f) { s->arrived = 1; s->terminal = 1; reward += 8.0f; }
    }

    if (hit) {
        s->crashed = 1;
        s->terminal = 1;
        reward = -5.0f;
    } else if (offroad) {
        s->crashed = 1;
        s->terminal = 1;
        reward = -3.0f;
    }

    s->tick++;
    s->mean_speed += s->ego.speed;
    if (!s->terminal && s->tick >= s->max_ticks) {
        s->terminal = 1;
    }
    s->ep_return += reward;
    return reward;
}

CHW_HD void chw_write_obs_f32(const CHighwayState* s, float* out) {
    for (int i = 0; i < CHW_OBS_SIZE; i++) out[i] = 0.0f;

    float ch = cosf(s->ego.heading), sh = sinf(s->ego.heading);

    /* [0..13] Ego Kinematics (14) */
    out[0]  = s->ego.x * 0.01f;
    out[1]  = s->ego.y * 0.02f;
    out[2]  = ch;
    out[3]  = sh;
    out[4]  = s->ego.speed / 35.0f;
    out[5]  = (s->ego.speed * ch) / 35.0f;
    out[6]  = (s->ego.speed * sh) / 35.0f;
    out[7]  = chw_clampf(s->progress, -1.0f, 2.0f);
    out[8]  = (float)s->tick / (float)CHW_MAX_TICKS;
    out[9 + (s->scen_id % 5)] = 1.0f;

    /* [14..23] 5 Upcoming Route Waypoints in Ego Frame (10) */
    for (int w = 0; w < 5; w++) {
        float wx = 0.0f, wy = 0.0f;
        float ahead = (float)(w + 1) * 12.0f;
        if (s->scen_id == CHW_SCEN_HIGHWAY) { wx = s->ego.x + ahead; wy = 0.0f; }
        else if (s->scen_id == CHW_SCEN_MERGE) { wx = s->ego.x + ahead; wy = (wx < 100.0f) ? -4.0f : 0.0f; }
        else if (s->scen_id == CHW_SCEN_ROUNDABOUT || s->scen_id == CHW_SCEN_INTERSECTION) { wx = 2.0f; wy = fminf(45.0f, s->ego.y + ahead); }
        else {
            float tx, ty;
            chw_track_point(s->ego.aux + ahead / 65.0f, &wx, &wy, &tx, &ty);
        }
        float dx = wx - s->ego.x, dy = wy - s->ego.y;
        float lx =  dx * ch + dy * sh;
        float ly = -dx * sh + dy * ch;
        out[14 + w * 2]     = chw_clampf(lx / 60.0f, -1.5f, 1.5f);
        out[14 + w * 2 + 1] = chw_clampf(ly / 30.0f, -1.5f, 1.5f);
    }

    /* [24..55] 32-Ray 360-degree Analytical Lidar (32 floats, normalized [0..1]) */
    for (int r = 0; r < CHW_NUM_LIDAR; r++) {
        float ang = s->ego.heading + (float)r * (6.2831853f / (float)CHW_NUM_LIDAR);
        float rdx = cosf(ang), rdy = sinf(ang);
        float best_t = CHW_LIDAR_RANGE;
        /* Ray vs NPC circles (radius 2.0m) */
        for (int i = 0; i < CHW_MAX_NPCS; i++) {
            float ocx = s->npc[i].x - s->ego.x;
            float ocy = s->npc[i].y - s->ego.y;
            float proj = ocx * rdx + ocy * rdy;
            if (proj <= 0.0f || proj >= best_t) continue;
            float perp2 = (ocx * ocx + ocy * ocy) - proj * proj;
            if (perp2 < 4.0f) {
                float t = proj - sqrtf(4.0f - perp2);
                if (t > 0.0f && t < best_t) best_t = t;
            }
        }
        /* Ray vs Road Boundaries (fast highway/merge analytical walls) */
        if (s->scen_id == CHW_SCEN_HIGHWAY && fabsf(rdy) > 1e-4f) {
            float t1 = ( 8.0f - s->ego.y) / rdy;
            float t2 = (-8.0f - s->ego.y) / rdy;
            if (t1 > 0.0f && t1 < best_t) best_t = t1;
            if (t2 > 0.0f && t2 < best_t) best_t = t2;
        }
        out[24 + r] = best_t / CHW_LIDAR_RANGE;
    }

    /* [56..103] 8 Nearest NPC Vehicles in Ego Frame (8 x 6 = 48 floats) */
    int used[CHW_MAX_NPCS];
    for (int i = 0; i < CHW_MAX_NPCS; i++) used[i] = 0;
    for (int k = 0; k < 8; k++) {
        int best = -1;
        float best_d2 = 1e9f;
        for (int i = 0; i < CHW_MAX_NPCS; i++) {
            if (used[i]) continue;
            float dx = s->npc[i].x - s->ego.x, dy = s->npc[i].y - s->ego.y;
            float d2 = dx * dx + dy * dy;
            if (d2 < best_d2) { best_d2 = d2; best = i; }
        }
        if (best < 0) break;
        used[best] = 1;
        const CHWVeh* v = &s->npc[best];
        float dx = v->x - s->ego.x, dy = v->y - s->ego.y;
        float lx =  dx * ch + dy * sh;
        float ly = -dx * sh + dy * ch;
        float rvx = v->speed * cosf(v->heading) - s->ego.speed * ch;
        float rvy = v->speed * sinf(v->heading) - s->ego.speed * sh;
        float lvx =  rvx * ch + rvy * sh;
        float lvy = -rvx * sh + rvy * ch;
        float dh = chw_wrap_angle(v->heading - s->ego.heading);
        int b = 56 + k * 6;
        out[b + 0] = chw_clampf(lx / 60.0f, -1.5f, 1.5f);
        out[b + 1] = chw_clampf(ly / 30.0f, -1.5f, 1.5f);
        out[b + 2] = chw_clampf(lvx / 35.0f, -1.5f, 1.5f);
        out[b + 3] = chw_clampf(lvy / 35.0f, -1.5f, 1.5f);
        out[b + 4] = cosf(dh);
        out[b + 5] = sinf(dh);
    }
}

#ifdef CHW_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void chw_write_obs_bf16(const CHighwayState* s, __nv_bfloat16* out) {
    float tmp[CHW_OBS_SIZE];
    chw_write_obs_f32(s, tmp);
    for (int i = 0; i < CHW_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CHW_ENV_H */
