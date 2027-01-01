#ifndef CPG_ENV_H
#define CPG_ENV_H

#include "cpg_types.h"

/* ============================================================================
 * Pure-C / CUDA Procgen-16 Procedural Generalization Benchmark Suite
 *
 * All 16 OpenAI Procgen games + "all" generalist mode in 100% fixed-point
 * integer physics & procedural level generation -> BIT-EXACT CPU == GPU!
 * ============================================================================ */

CPG_HD int cpg_idx(int gx, int gy) { return gy * CPG_W + gx; }

CPG_HD int cpg_solid(const CProcgenState* s, int gx, int gy) {
    if (gx < 0 || gx >= CPG_W || gy < 0 || gy >= CPG_H) return 1;
    uint8_t t = s->grid[cpg_idx(gx, gy)];
    if (t == CPG_T_WALL) return 1;
    if (t == CPG_T_DOOR_R && !(s->keys_mask & 1u)) return 1;
    if (t == CPG_T_DOOR_G && !(s->keys_mask & 2u)) return 1;
    return 0;
}

CPG_HD int cpg_spawn_ent(CProcgenState* s, uint8_t type, int x, int y, int vx, int vy, uint8_t hp, uint8_t aux) {
    for (int i = 0; i < CPG_MAX_ENTS; i++) {
        if (!s->ents[i].alive) {
            s->ents[i].x = (int16_t)x;
            s->ents[i].y = (int16_t)y;
            s->ents[i].vx = (int16_t)vx;
            s->ents[i].vy = (int16_t)vy;
            s->ents[i].type = type;
            s->ents[i].hp = hp;
            s->ents[i].aux = aux;
            s->ents[i].alive = 1;
            return i;
        }
    }
    return -1;
}

/* Procedural iterative DFS maze generator on odd coordinates of 13x13 grid */
CPG_HD void cpg_gen_maze(CProcgenState* s, int extra_loops) {
    for (int i = 0; i < CPG_CELLS; i++) s->grid[i] = CPG_T_WALL;
    uint8_t stx[64], sty[64];
    int sp = 0;
    s->grid[cpg_idx(1, 1)] = CPG_T_EMPTY;
    stx[sp] = 1; sty[sp] = 1; sp++;
    const int ddx[4] = {0, 0, 2, -2};
    const int ddy[4] = {-2, 2, 0, 0};
    while (sp > 0) {
        int cx = stx[sp - 1], cy = sty[sp - 1];
        int dirs[4], nd = 0;
        for (int d = 0; d < 4; d++) {
            int nx = cx + ddx[d], ny = cy + ddy[d];
            if (nx > 0 && nx < CPG_W - 1 && ny > 0 && ny < CPG_H - 1 && s->grid[cpg_idx(nx, ny)] == CPG_T_WALL) {
                dirs[nd++] = d;
            }
        }
        if (nd == 0) { sp--; continue; }
        int d = dirs[cpg_xorshift32(&s->rng) % (uint32_t)nd];
        int nx = cx + ddx[d], ny = cy + ddy[d];
        s->grid[cpg_idx(cx + ddx[d] / 2, cy + ddy[d] / 2)] = CPG_T_EMPTY;
        s->grid[cpg_idx(nx, ny)] = CPG_T_EMPTY;
        if (sp < 64) { stx[sp] = (uint8_t)nx; sty[sp] = (uint8_t)ny; sp++; }
    }
    for (int k = 0; k < extra_loops; k++) {
        int rx = 2 + (int)(cpg_xorshift32(&s->rng) % (uint32_t)(CPG_W - 4));
        int ry = 2 + (int)(cpg_xorshift32(&s->rng) % (uint32_t)(CPG_H - 4));
        s->grid[cpg_idx(rx, ry)] = CPG_T_EMPTY;
    }
}

#ifdef __CUDACC__
__host__ __device__ __noinline__ static
#else
static inline
#endif
void cpg_reset(CProcgenState* s, int requested_game, uint32_t seed) {
    uint32_t rng = seed ? seed : 0x980C6E16u;
    memset(s, 0, sizeof(CProcgenState));
    s->rng = rng;

    int gid = requested_game;
    if (gid == CPG_GAME_ALL || gid < 0 || gid >= CPG_NUM_GAMES) {
        gid = (int)(cpg_xorshift32(&s->rng) % (uint32_t)CPG_NUM_GAMES);
    }
    s->game_id = (uint8_t)gid;
    s->max_ticks = CPG_MAX_TICKS;
    s->player_hp = 3;
    s->player_size = 3;
    s->face_x = 1;
    s->face_y = 0;

    /* Default border walls */
    for (int y = 0; y < CPG_H; y++)
        for (int x = 0; x < CPG_W; x++)
            s->grid[cpg_idx(x, y)] = (x == 0 || x == CPG_W - 1 || y == 0 || y == CPG_H - 1) ? CPG_T_WALL : CPG_T_EMPTY;

    if (gid == CPG_COINRUN || gid == CPG_NINJA) {
        /* Side-scrolling platformer with procedural lava pits, ledges, enemies & coin/mushroom */
        for (int x = 1; x < CPG_W - 1; x++) s->grid[cpg_idx(x, 11)] = CPG_T_WALL;
        for (int k = 0; k < 2; k++) {
            int px = 3 + k * 4 + (int)(cpg_xorshift32(&s->rng) & 1u);
            s->grid[cpg_idx(px, 11)] = CPG_T_HAZARD;
            s->grid[cpg_idx(px, 8)] = CPG_T_PLAT;
            if (px + 1 < CPG_W - 2) s->grid[cpg_idx(px + 1, 8)] = CPG_T_PLAT;
        }
        s->px = 2 * CPG_FP; s->py = 10 * CPG_FP;
        s->grid[cpg_idx(11, 10)] = CPG_T_GOAL;
        cpg_spawn_ent(s, CPG_E_ENEMY, 6 * CPG_FP, 10 * CPG_FP, -2, 0, 1, 0);
        if (gid == CPG_NINJA) cpg_spawn_ent(s, CPG_E_BAD, 9 * CPG_FP, 10 * CPG_FP, 0, 0, 1, 1); /* Bomb */
    } else if (gid == CPG_STARPILOT || gid == CPG_BOSSFIGHT) {
        s->px = 2 * CPG_FP; s->py = 6 * CPG_FP;
        if (gid == CPG_STARPILOT) {
            s->goal_needed = 6;
            for (int k = 0; k < 4; k++) {
                int ey = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
                int ex = 7 + (int)(cpg_xorshift32(&s->rng) % 4u);
                cpg_spawn_ent(s, CPG_E_ENEMY, ex * CPG_FP, ey * CPG_FP, -1, (k & 1) ? 1 : -1, 2, 0);
            }
        } else {
            /* Bossfight: boss on right with cycling invulnerability shield */
            s->goal_needed = 1;
            cpg_spawn_ent(s, CPG_E_BOSS, 10 * CPG_FP, 6 * CPG_FP, 0, 2, 12, 1);
        }
    } else if (gid == CPG_CAVEFLYER) {
        cpg_gen_maze(s, 22);
        s->px = 1 * CPG_FP + 8; s->py = 1 * CPG_FP + 8;
        s->grid[cpg_idx(11, 11)] = CPG_T_GOAL;
        for (int k = 0; k < 3; k++) {
            int ex = 4 + k * 2, ey = 3 + (int)(cpg_xorshift32(&s->rng) % 7u);
            s->grid[cpg_idx(ex, ey)] = CPG_T_EMPTY;
            cpg_spawn_ent(s, CPG_E_ENEMY, ex * CPG_FP + 8, ey * CPG_FP + 8, (k & 1) ? 2 : -2, 0, 2, 0);
        }
    } else if (gid == CPG_DODGEBALL) {
        s->px = 2 * CPG_FP + 8; s->py = 6 * CPG_FP + 8;
        /* Obstacles */
        for (int k = 0; k < 4; k++) {
            int ox = 4 + (int)(cpg_xorshift32(&s->rng) % 5u);
            int oy = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
            s->grid[cpg_idx(ox, oy)] = CPG_T_WALL;
        }
        s->goal_needed = 3;
        for (int k = 0; k < 3; k++) {
            cpg_spawn_ent(s, CPG_E_ENEMY, (8 + k) * CPG_FP, (3 + k * 3) * CPG_FP, 0, (k & 1) ? 2 : -2, 2, 0);
        }
    } else if (gid == CPG_FRUITBOT) {
        /* Bottom player dodging junk & collecting fruit scrolling downward through gated walls */
        s->px = 6 * CPG_FP; s->py = 10 * CPG_FP;
        s->goal_needed = 8;
        for (int k = 0; k < 6; k++) {
            int rx = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
            int ry = 1 + k * 2;
            cpg_spawn_ent(s, (k & 1) ? CPG_E_GOOD : CPG_E_BAD, rx * CPG_FP, ry * CPG_FP, 0, 2, 1, 0);
        }
    } else if (gid == CPG_CHASER) {
        cpg_gen_maze(s, 18);
        s->px = 1 * CPG_FP + 8; s->py = 1 * CPG_FP + 8;
        int orbs = 0;
        for (int y = 1; y < CPG_H - 1; y++)
            for (int x = 1; x < CPG_W - 1; x++)
                if (s->grid[cpg_idx(x, y)] == CPG_T_EMPTY && !(x == 1 && y == 1)) {
                    if ((cpg_xorshift32(&s->rng) % 100u) < 30u && orbs < 16) {
                        s->grid[cpg_idx(x, y)] = CPG_T_DIRT; /* Collectible Orb! */
                        orbs++;
                    }
                }
        s->goal_needed = (uint16_t)(orbs ? orbs : 1);
        cpg_spawn_ent(s, CPG_E_ENEMY, 11 * CPG_FP + 8, 11 * CPG_FP + 8, 0, 0, 1, 0);
        cpg_spawn_ent(s, CPG_E_ENEMY, 11 * CPG_FP + 8, 1 * CPG_FP + 8, 0, 0, 1, 0);
    } else if (gid == CPG_MINER) {
        /* Diggable dirt + diamonds + falling boulders */
        for (int y = 1; y < CPG_H - 1; y++)
            for (int x = 1; x < CPG_W - 1; x++)
                s->grid[cpg_idx(x, y)] = CPG_T_DIRT;
        s->px = 1 * CPG_FP + 8; s->py = 1 * CPG_FP + 8;
        s->grid[cpg_idx(1, 1)] = CPG_T_EMPTY;
        s->grid[cpg_idx(11, 11)] = CPG_T_GOAL;
        s->goal_needed = 4;
        for (int k = 0; k < 4; k++) {
            int dx = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
            int dy = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
            cpg_spawn_ent(s, CPG_E_GOOD, dx * CPG_FP + 8, dy * CPG_FP + 8, 0, 0, 1, 0); /* Diamond */
        }
        for (int k = 0; k < 3; k++) {
            int bx = 3 + k * 3;
            int by = 2 + (int)(cpg_xorshift32(&s->rng) % 4u);
            cpg_spawn_ent(s, CPG_E_BAD, bx * CPG_FP + 8, by * CPG_FP + 8, 0, 0, 1, 0); /* Boulder */
        }
    } else if (gid == CPG_JUMPER || gid == CPG_CLIMBER) {
        /* Platform ascent with double-jump (Jumper) or stars + summit (Climber) */
        for (int x = 1; x < CPG_W - 1; x++) s->grid[cpg_idx(x, 11)] = CPG_T_WALL;
        for (int row = 9; row >= 3; row -= 2) {
            int sx = 2 + (int)(cpg_xorshift32(&s->rng) % 6u);
            for (int x = sx; x < sx + 4 && x < CPG_W - 1; x++) s->grid[cpg_idx(x, row)] = CPG_T_PLAT;
            if (gid == CPG_CLIMBER) cpg_spawn_ent(s, CPG_E_GOOD, (sx + 1) * CPG_FP + 8, (row - 1) * CPG_FP + 8, 0, 0, 1, 0);
        }
        s->px = 6 * CPG_FP; s->py = 10 * CPG_FP;
        s->grid[cpg_idx(6, 2)] = CPG_T_GOAL;
        cpg_spawn_ent(s, CPG_E_ENEMY, 5 * CPG_FP, 6 * CPG_FP, 2, 0, 1, 0);
    } else if (gid == CPG_LEAPER) {
        /* Frogger: road lanes y=7..9 with cars, river lanes y=3..5 with logs, goal row y=1 */
        for (int x = 1; x < CPG_W - 1; x++) {
            s->grid[cpg_idx(x, 1)] = CPG_T_GOAL;
            for (int y = 3; y <= 5; y++) s->grid[cpg_idx(x, y)] = CPG_T_HAZARD; /* River */
        }
        s->px = 6 * CPG_FP + 8; s->py = 11 * CPG_FP + 8;
        for (int lane = 0; lane < 3; lane++) {
            int dir = (lane & 1) ? 2 : -2;
            cpg_spawn_ent(s, CPG_E_BAD,  (3 + lane * 3) * CPG_FP, (7 + lane) * CPG_FP + 8, dir, 0, 1, 0); /* Car */
            cpg_spawn_ent(s, CPG_E_GOOD, (2 + lane * 3) * CPG_FP, (3 + lane) * CPG_FP + 8, dir, 0, 1, 0); /* Log */
            cpg_spawn_ent(s, CPG_E_GOOD, (7 + lane * 2) * CPG_FP, (3 + lane) * CPG_FP + 8, dir, 0, 1, 0); /* Log 2 */
        }
    } else if (gid == CPG_MAZE) {
        cpg_gen_maze(s, 4);
        s->px = 1 * CPG_FP + 8; s->py = 1 * CPG_FP + 8;
        s->grid[cpg_idx(11, 11)] = CPG_T_GOAL;
    } else if (gid == CPG_BIGFISH) {
        s->px = 6 * CPG_FP; s->py = 6 * CPG_FP;
        s->player_size = 3;
        s->goal_needed = 10;
        for (int k = 0; k < 8; k++) {
            int fx = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
            int fy = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
            if (cpg_abs(fx - 6) < 2 && cpg_abs(fy - 6) < 2) fx = 2;
            uint8_t sz = (uint8_t)(1 + (k % 6));
            int dir = (k & 1) ? 2 : -2;
            cpg_spawn_ent(s, (sz <= s->player_size) ? CPG_E_GOOD : CPG_E_BAD, fx * CPG_FP, fy * CPG_FP, dir, 0, 1, sz);
        }
    } else if (gid == CPG_HEIST) {
        cpg_gen_maze(s, 10);
        s->px = 1 * CPG_FP + 8; s->py = 1 * CPG_FP + 8;
        /* Red key -> Red door -> Green key -> Green door -> Gem! */
        s->grid[cpg_idx(1, 11)] = CPG_T_KEY_R;
        s->grid[cpg_idx(7, 1)]  = CPG_T_KEY_G;
        s->grid[cpg_idx(9, 11)] = CPG_T_DOOR_R;
        s->grid[cpg_idx(10, 11)] = CPG_T_DOOR_G;
        s->grid[cpg_idx(11, 11)] = CPG_T_GOAL;
    } else {
        /* CPG_PLUNDER: Naval turret at bottom shooting pirate ships (ENEMY), sparing friendly ships (BAD) */
        s->px = 6 * CPG_FP; s->py = 11 * CPG_FP;
        s->face_x = 0; s->face_y = -1;
        s->goal_needed = 6;
        for (int k = 0; k < 5; k++) {
            int sy = 2 + k;
            int sx = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
            int dir = (k & 1) ? 2 : -2;
            cpg_spawn_ent(s, (k < 3) ? CPG_E_ENEMY : CPG_E_BAD, sx * CPG_FP, sy * CPG_FP, dir, 0, 1, 0);
        }
    }
}

#ifdef __CUDACC__
__host__ __device__ __noinline__ static
#else
static inline
#endif
float cpg_step(CProcgenState* s, int act) {
    if (s->terminal) return 0.0f;
    if (act < 0 || act >= CPG_NUM_ACTIONS) act = 4;

    /* Decode Procgen 15 actions: 0..8 = 3x3 (dx,dy), 9..14 = special/jump/fire combos */
    const int adx[15] = {-1,-1,-1,  0, 0, 0,  1, 1, 1,  0, 0,-1, 1, 0, 0};
    const int ady[15] = { 1, 0,-1,  1, 0,-1,  1, 0,-1, -1, 0, 0, 0, 0, 0};
    int mx = adx[act];
    int my = ady[act];
    int do_fire = (act >= 9) ? 1 : 0;
    int do_jump = (my < 0 || act == 9 || act == 10) ? 1 : 0;
    if (mx != 0 || my != 0) {
        if (s->game_id != CPG_PLUNDER) { s->face_x = (int8_t)mx; s->face_y = (int8_t)my; }
    }

    int32_t r_milli = -2;
    int is_plat = (s->game_id == CPG_COINRUN || s->game_id == CPG_JUMPER || s->game_id == CPG_CLIMBER || s->game_id == CPG_NINJA);

    /* 1. Player Physics */
    if (is_plat) {
        s->pvx = (int16_t)(mx * 4);
        if (do_jump && (s->grounded || (s->game_id == CPG_JUMPER && s->jump_left > 0))) {
            s->pvy = -12;
            s->grounded = 0;
            if (s->jump_left > 0) s->jump_left--;
        }
        s->pvy = (int16_t)cpg_clamp(s->pvy + 2, -14, 12); /* Gravity */
        int nx = s->px + s->pvx;
        if (!cpg_solid(s, nx / CPG_FP, s->py / CPG_FP)) s->px = (int16_t)nx;
        int ny = s->py + s->pvy;
        int gy = ny / CPG_FP, gx = s->px / CPG_FP;
        uint8_t below = (gy >= 0 && gy < CPG_H && gx >= 0 && gx < CPG_W) ? s->grid[cpg_idx(gx, gy)] : CPG_T_WALL;
        if (cpg_solid(s, gx, gy) || (s->pvy > 0 && below == CPG_T_PLAT && (s->py / CPG_FP) < gy)) {
            if (s->pvy > 0) {
                s->py = (int16_t)(gy * CPG_FP - 1);
                s->grounded = 1;
                s->jump_left = 2;
            }
            s->pvy = 0;
        } else {
            s->py = (int16_t)ny;
            s->grounded = 0;
        }
    } else if (s->game_id == CPG_FRUITBOT || s->game_id == CPG_PLUNDER) {
        int nx = s->px + mx * 6;
        if (!cpg_solid(s, nx / CPG_FP, s->py / CPG_FP)) s->px = (int16_t)nx;
    } else {
        /* 8-way top-down movement */
        int spd = (s->game_id == CPG_LEAPER) ? 8 : 5;
        int nx = s->px + mx * spd;
        int ny = s->py + my * spd;
        if (!cpg_solid(s, nx / CPG_FP, s->py / CPG_FP)) s->px = (int16_t)nx;
        if (!cpg_solid(s, s->px / CPG_FP, ny / CPG_FP)) s->py = (int16_t)ny;
    }
    s->px = (int16_t)cpg_clamp(s->px, CPG_FP, (CPG_W - 1) * CPG_FP - 1);
    s->py = (int16_t)cpg_clamp(s->py, CPG_FP, (CPG_H - 1) * CPG_FP - 1);

    /* 2. Firing (Starpilot, Caveflyer, Dodgeball, Plunder, Ninja, Bossfight) */
    if (s->fire_cd > 0) s->fire_cd--;
    int can_shoot = (s->game_id == CPG_STARPILOT || s->game_id == CPG_CAVEFLYER || s->game_id == CPG_DODGEBALL ||
                     s->game_id == CPG_PLUNDER || s->game_id == CPG_NINJA || s->game_id == CPG_BOSSFIGHT);
    if (can_shoot && do_fire && s->fire_cd == 0) {
        int bvx = (s->game_id == CPG_STARPILOT || s->game_id == CPG_BOSSFIGHT) ? 10 :
                  ((s->game_id == CPG_PLUNDER) ? 0 : (int)s->face_x * 9);
        int bvy = (s->game_id == CPG_PLUNDER) ? -10 :
                  ((s->game_id == CPG_STARPILOT || s->game_id == CPG_BOSSFIGHT) ? 0 : (int)s->face_y * 9);
        if (bvx == 0 && bvy == 0) bvx = 10;
        cpg_spawn_ent(s, CPG_E_BULLET_P, s->px + bvx, s->py + bvy, bvx, bvy, 1, 0);
        s->fire_cd = 5;
    }

    /* 3. Tile Interactions */
    int pgx = s->px / CPG_FP, pgy = s->py / CPG_FP;
    uint8_t pt = s->grid[cpg_idx(pgx, pgy)];
    if (pt == CPG_T_KEY_R) { s->keys_mask |= 1u; s->grid[cpg_idx(pgx, pgy)] = CPG_T_EMPTY; r_milli += 1000; }
    else if (pt == CPG_T_KEY_G) { s->keys_mask |= 2u; s->grid[cpg_idx(pgx, pgy)] = CPG_T_EMPTY; r_milli += 1000; }
    else if (pt == CPG_T_DIRT) {
        s->grid[cpg_idx(pgx, pgy)] = CPG_T_EMPTY;
        if (s->game_id == CPG_CHASER) {
            s->score_pts++;
            r_milli += 300;
            if (s->score_pts >= s->goal_needed) { s->terminal = 1; s->won = 1; r_milli += 5000; }
        }
    } else if (pt == CPG_T_GOAL) {
        if (s->game_id != CPG_MINER || s->score_pts >= s->goal_needed) {
            s->terminal = 1; s->won = 1; s->score_pts += 10; r_milli += 5000;
        }
    } else if (pt == CPG_T_HAZARD) {
        int on_log = 0;
        if (s->game_id == CPG_LEAPER) {
            for (int i = 0; i < CPG_MAX_ENTS; i++) {
                if (s->ents[i].alive && s->ents[i].type == CPG_E_GOOD &&
                    cpg_abs(s->ents[i].x - s->px) <= 18 && cpg_abs(s->ents[i].y - s->py) <= 12) {
                    on_log = 1;
                    s->px = (int16_t)cpg_clamp(s->px + s->ents[i].vx, CPG_FP, (CPG_W - 1) * CPG_FP - 1);
                    break;
                }
            }
        }
        if (!on_log) { s->terminal = 1; s->won = 0; r_milli -= 2000; }
    }

    /* 4. Entity Simulation & Collisions */
    if (!s->terminal) {
        for (int i = 0; i < CPG_MAX_ENTS; i++) {
            CPGEnt* e = &s->ents[i];
            if (!e->alive) continue;

            if (e->type == CPG_E_BULLET_P || e->type == CPG_E_BULLET_E) {
                e->x = (int16_t)(e->x + e->vx);
                e->y = (int16_t)(e->y + e->vy);
                if (cpg_solid(s, e->x / CPG_FP, e->y / CPG_FP)) { e->alive = 0; continue; }
                if (e->type == CPG_E_BULLET_P) {
                    for (int j = 0; j < CPG_MAX_ENTS; j++) {
                        CPGEnt* t = &s->ents[j];
                        if (!t->alive || (t->type != CPG_E_ENEMY && t->type != CPG_E_BOSS && t->type != CPG_E_BAD)) continue;
                        if (cpg_abs(e->x - t->x) <= 14 && cpg_abs(e->y - t->y) <= 14) {
                            e->alive = 0;
                            if (t->type == CPG_E_BAD && s->game_id == CPG_PLUNDER) {
                                /* Hit friendly ship penalty! */
                                t->alive = 0; r_milli -= 1500;
                            } else if (t->type == CPG_E_BOSS && t->aux > 0) {
                                /* Boss shield active! */
                            } else {
                                if (t->hp <= 1) {
                                    t->alive = 0;
                                    s->score_pts++;
                                    r_milli += (t->type == CPG_E_BOSS) ? 6000 : 800;
                                    if (t->type == CPG_E_BOSS || (s->goal_needed > 0 && s->score_pts >= s->goal_needed &&
                                        (s->game_id == CPG_STARPILOT || s->game_id == CPG_DODGEBALL || s->game_id == CPG_PLUNDER))) {
                                        s->terminal = 1; s->won = 1; r_milli += 4000;
                                    }
                                } else { t->hp--; r_milli += 200; }
                            }
                            break;
                        }
                    }
                } else if (cpg_abs(e->x - s->px) <= 12 && cpg_abs(e->y - s->py) <= 12) {
                    e->alive = 0;
                    if (s->player_hp <= 1) { s->terminal = 1; s->won = 0; r_milli -= 2000; }
                    else { s->player_hp--; r_milli -= 500; }
                }
            } else {
                /* Moving NPC / Boss / Fruit / Car / Log / Boulder / Fish */
                if (s->game_id == CPG_CHASER && e->type == CPG_E_ENEMY && (s->tick & 1u) == 0u) {
                    int dx = s->px - e->x, dy = s->py - e->y;
                    int stepx = (dx > 0 ? 3 : (dx < 0 ? -3 : 0));
                    int stepy = (dy > 0 ? 3 : (dy < 0 ? -3 : 0));
                    if (!cpg_solid(s, (e->x + stepx) / CPG_FP, e->y / CPG_FP)) e->x = (int16_t)(e->x + stepx);
                    if (!cpg_solid(s, e->x / CPG_FP, (e->y + stepy) / CPG_FP)) e->y = (int16_t)(e->y + stepy);
                } else if (s->game_id == CPG_MINER && e->type == CPG_E_BAD) {
                    /* Falling boulder when tile below is dug empty! */
                    int bx = e->x / CPG_FP, by = e->y / CPG_FP;
                    if (by + 1 < CPG_H - 1 && s->grid[cpg_idx(bx, by + 1)] == CPG_T_EMPTY) {
                        e->y = (int16_t)(e->y + 4);
                    }
                } else {
                    int nx = e->x + e->vx, ny = e->y + e->vy;
                    if (s->game_id == CPG_FRUITBOT) {
                        e->y = (int16_t)ny;
                        if (e->y > (CPG_H - 1) * CPG_FP) {
                            e->y = CPG_FP;
                            e->x = (int16_t)((2 + (cpg_xorshift32(&s->rng) % 9u)) * CPG_FP);
                        }
                    } else if (s->game_id == CPG_LEAPER || s->game_id == CPG_PLUNDER || s->game_id == CPG_BIGFISH) {
                        e->x = (int16_t)nx;
                        if (e->x < CPG_FP) e->x = (CPG_W - 2) * CPG_FP;
                        else if (e->x > (CPG_W - 1) * CPG_FP) e->x = CPG_FP;
                    } else {
                        if (cpg_solid(s, nx / CPG_FP, e->y / CPG_FP)) e->vx = (int16_t)(-e->vx);
                        else e->x = (int16_t)nx;
                        if (cpg_solid(s, e->x / CPG_FP, ny / CPG_FP)) e->vy = (int16_t)(-e->vy);
                        else e->y = (int16_t)ny;
                    }
                }

                /* Boss shield toggle & enemy shooting */
                if (e->type == CPG_E_BOSS) {
                    e->aux = ((s->tick / 25u) & 1u) ? 1 : 0; /* Shield cycles every 25 ticks */
                    if ((s->tick % 12u) == 0u) cpg_spawn_ent(s, CPG_E_BULLET_E, e->x - 10, e->y, -7, ((s->tick / 12u) % 3) - 1, 1, 0);
                } else if (e->type == CPG_E_ENEMY && (s->game_id == CPG_STARPILOT || s->game_id == CPG_DODGEBALL)) {
                    if ((s->tick % 24u) == (uint16_t)(i * 5 % 24)) {
                        int bvx = (s->px < e->x) ? -6 : 6;
                        int bvy = (s->py < e->y) ? -2 : 2;
                        cpg_spawn_ent(s, CPG_E_BULLET_E, e->x + bvx, e->y, bvx, bvy, 1, 0);
                    }
                }

                /* Player contact with entity */
                if (cpg_abs(e->x - s->px) <= 13 && cpg_abs(e->y - s->py) <= 13) {
                    if (e->type == CPG_E_GOOD) {
                        if (s->game_id == CPG_LEAPER) continue; /* Riding log */
                        e->alive = 0;
                        s->score_pts++;
                        r_milli += 600;
                        if (s->game_id == CPG_BIGFISH) {
                            s->player_size++;
                            /* Update smaller/larger fish tags! */
                            for (int j = 0; j < CPG_MAX_ENTS; j++) {
                                if (s->ents[j].alive && (s->ents[j].type == CPG_E_GOOD || s->ents[j].type == CPG_E_BAD)) {
                                    s->ents[j].type = (s->ents[j].aux <= s->player_size) ? CPG_E_GOOD : CPG_E_BAD;
                                }
                            }
                            /* Respawn a new fish */
                            int fy = 2 + (int)(cpg_xorshift32(&s->rng) % 9u);
                            uint8_t sz = (uint8_t)(1 + (cpg_xorshift32(&s->rng) % (uint32_t)(s->player_size + 3)));
                            cpg_spawn_ent(s, (sz <= s->player_size) ? CPG_E_GOOD : CPG_E_BAD,
                                          CPG_FP, fy * CPG_FP, 2, 0, 1, sz);
                            if (s->score_pts >= s->goal_needed) { s->terminal = 1; s->won = 1; r_milli += 5000; }
                        } else if (s->game_id == CPG_FRUITBOT) {
                            if (s->score_pts >= s->goal_needed) { s->terminal = 1; s->won = 1; r_milli += 4000; }
                        }
                    } else if (e->type == CPG_E_ENEMY || e->type == CPG_E_BAD || e->type == CPG_E_BOSS) {
                        if (s->game_id == CPG_FRUITBOT && e->type == CPG_E_BAD) {
                            e->alive = 0; r_milli -= 1000;
                        } else if (is_plat && s->pvy > 0 && s->py < e->y && e->type == CPG_E_ENEMY) {
                            /* Mario stomp! */
                            e->alive = 0; s->pvy = -10; s->score_pts++; r_milli += 800;
                        } else {
                            s->terminal = 1; s->won = 0; r_milli -= 2000;
                        }
                    }
                }
            }
        }
    }

    s->tick++;
    if (!s->terminal && s->tick >= s->max_ticks) s->terminal = 1;
    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

CPG_HD void cpg_write_obs_f32(const CProcgenState* s, float* out) {
    for (int i = 0; i < CPG_OBS_SIZE; i++) out[i] = 0.0f;

    /* [0..15] Game ID One-Hot */
    out[s->game_id & 15] = 1.0f;

    /* [16..31] Player Kinematics & Status (16) */
    const float inv_w = 1.0f / (float)(CPG_W * CPG_FP);
    out[16] = (float)s->px * inv_w;
    out[17] = (float)s->py * inv_w;
    out[18] = (float)s->pvx * 0.1f;
    out[19] = (float)s->pvy * 0.1f;
    out[20] = (float)s->face_x;
    out[21] = (float)s->face_y;
    out[22] = (float)s->player_hp / 3.0f;
    out[23] = (float)s->player_size / 12.0f;
    out[24] = (float)s->grounded;
    out[25] = (float)s->fire_cd / 5.0f;
    out[26] = (float)(s->keys_mask & 1u);
    out[27] = (float)((s->keys_mask >> 1) & 1u);
    out[28] = (float)s->score_pts / 16.0f;
    out[29] = (float)s->goal_needed / 16.0f;
    out[30] = (float)s->tick / (float)CPG_MAX_TICKS;
    out[31] = (float)s->jump_left * 0.5f;

    /* [32..103] 12 Entities x 6 features = 72 floats */
    for (int i = 0; i < CPG_MAX_ENTS; i++) {
        const CPGEnt* e = &s->ents[i];
        if (!e->alive) continue;
        int b = 32 + i * 6;
        out[b + 0] = (float)e->type / 6.0f;
        out[b + 1] = (float)(e->x - s->px) * inv_w;
        out[b + 2] = (float)(e->y - s->py) * inv_w;
        out[b + 3] = (float)e->vx * 0.1f;
        out[b + 4] = (float)e->vy * 0.1f;
        out[b + 5] = (float)e->aux / 10.0f;
    }

    /* [104..178] Egocentric 5x5 Tile Patch x 3 channels (wall, hazard, goal/interactable) = 75 floats */
    int pgx = s->px / CPG_FP, pgy = s->py / CPG_FP;
    int p = 104;
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            int gx = pgx + dx, gy = pgy + dy;
            if (gx < 0 || gx >= CPG_W || gy < 0 || gy >= CPG_H) {
                out[p + 0] = 1.0f;
            } else {
                uint8_t t = s->grid[cpg_idx(gx, gy)];
                out[p + 0] = (t == CPG_T_WALL || t == CPG_T_PLAT) ? (t == CPG_T_WALL ? 1.0f : 0.5f) : 0.0f;
                out[p + 1] = (t == CPG_T_HAZARD || t == CPG_T_DOOR_R || t == CPG_T_DOOR_G) ? 1.0f : 0.0f;
                out[p + 2] = (t == CPG_T_GOAL) ? 1.0f : ((t == CPG_T_KEY_R || t == CPG_T_KEY_G || t == CPG_T_DIRT) ? 0.5f : 0.0f);
            }
            p += 3;
        }
    }

    /* [179..182] Relative vector to nearest Goal / Key tile */
    int gx_t = -1, gy_t = -1, best_d = 999;
    for (int y = 0; y < CPG_H; y++)
        for (int x = 0; x < CPG_W; x++) {
            uint8_t t = s->grid[cpg_idx(x, y)];
            if (t == CPG_T_GOAL || t == CPG_T_KEY_R || t == CPG_T_KEY_G) {
                int d = cpg_abs(x - pgx) + cpg_abs(y - pgy);
                if (d < best_d) { best_d = d; gx_t = x; gy_t = y; }
            }
        }
    if (gx_t >= 0) {
        out[179] = 1.0f;
        out[180] = (float)(gx_t - pgx) / (float)CPG_W;
        out[181] = (float)(gy_t - pgy) / (float)CPG_H;
    }
}

#ifdef CPG_GPU_BUILD
#include <cuda_bf16.h>
__device__ __forceinline__ void cpg_write_obs_bf16(const CProcgenState* s, __nv_bfloat16* out) {
    float tmp[CPG_OBS_SIZE];
    cpg_write_obs_f32(s, tmp);
    for (int i = 0; i < CPG_OBS_SIZE; i++) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif /* CPG_ENV_H */
