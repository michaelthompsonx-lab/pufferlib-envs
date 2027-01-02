#ifndef PUF_HIGHWAY_RENDER_H
#define PUF_HIGHWAY_RENDER_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color chw_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void chw_draw_car(float sx, float sy, float heading, float scale, Color body, Color trim) {
    float len = CHW_VEH_LEN * scale;
    float wid = 2.05f * scale;
    Rectangle rec = {sx, sy, len, wid};
    Vector2 orig = {len * 0.5f, wid * 0.5f};
    float deg = heading * 57.2957795f;
    DrawRectanglePro(rec, orig, deg, body);
    float fx = sx + cosf(heading) * (len * 0.36f);
    float fy = sy + sinf(heading) * (len * 0.36f);
    DrawCircle((int)fx, (int)fy, 3.0f, trim);
}

static inline void chw_render_state(const CHighwayState* st) {
    const int WIN_W = 960;
    const int WIN_H = 540;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Highway / MetaDrive Autonomous Driving (C/CUDA)");
        SetTargetFPS(30);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(chw_rgba(26, 38, 28, 255));

    /* Ego-centered camera */
    float scale = (st->scen_id == CHW_SCEN_ROUNDABOUT || st->scen_id == CHW_SCEN_INTERSECTION) ? 7.5f : 9.0f;
    float cam_x = st->ego.x + 18.0f;
    float cam_y = st->ego.y;
    if (st->scen_id == CHW_SCEN_ROUNDABOUT || st->scen_id == CHW_SCEN_INTERSECTION) {
        cam_x = 0.0f;
        cam_y = 0.0f;
    }
    float cx0 = (float)WIN_W * 0.5f;
    float cy0 = (float)HUD_H + (float)(WIN_H - HUD_H) * 0.5f;

    /* Draw scenario road geometry */
    if (st->scen_id == CHW_SCEN_HIGHWAY || st->scen_id == CHW_SCEN_MERGE) {
        int nlanes = (st->scen_id == CHW_SCEN_HIGHWAY) ? 4 : 3;
        float y_top = cy0 + (-0.5f * CHW_LANE_W - cam_y) * scale;
        float road_h = (float)nlanes * CHW_LANE_W * scale;
        DrawRectangle(0, (int)y_top, WIN_W, (int)road_h, chw_rgba(46, 50, 56, 255));
        for (int l = 0; l <= nlanes; l++) {
            int ly = (int)(y_top + l * CHW_LANE_W * scale);
            Color lc = (l == 0 || l == nlanes) ? chw_rgba(235, 212, 84, 255) : chw_rgba(190, 198, 206, 175);
            DrawLine(0, ly, WIN_W, ly, lc);
        }
        if (st->scen_id == CHW_SCEN_MERGE) {
            int ry = (int)(y_top + road_h);
            DrawRectangle(0, ry, WIN_W / 2 + 80, (int)(CHW_LANE_W * scale), chw_rgba(52, 56, 62, 255));
        }
    } else if (st->scen_id == CHW_SCEN_ROUNDABOUT) {
        DrawCircle((int)cx0, (int)cy0, 22.0f * scale, chw_rgba(46, 50, 56, 255));
        DrawCircleLines((int)cx0, (int)cy0, 18.0f * scale, chw_rgba(195, 205, 214, 180));
        DrawCircle((int)cx0, (int)cy0, 14.0f * scale, chw_rgba(32, 64, 38, 255));
        DrawRectangle(0, (int)(cy0 - 4.0f * scale), WIN_W, (int)(8.0f * scale), chw_rgba(46, 50, 56, 200));
        DrawRectangle((int)(cx0 - 4.0f * scale), HUD_H, (int)(8.0f * scale), WIN_H - HUD_H, chw_rgba(46, 50, 56, 200));
    } else if (st->scen_id == CHW_SCEN_INTERSECTION) {
        DrawRectangle(0, (int)(cy0 - 4.5f * scale), WIN_W, (int)(9.0f * scale), chw_rgba(46, 50, 56, 255));
        DrawRectangle((int)(cx0 - 4.5f * scale), HUD_H, (int)(9.0f * scale), WIN_H - HUD_H, chw_rgba(46, 50, 56, 255));
        DrawLine(0, (int)cy0, WIN_W, (int)cy0, chw_rgba(240, 210, 76, 220));
        DrawLine((int)cx0, HUD_H, (int)cx0, WIN_H, chw_rgba(240, 210, 76, 220));
    } else {
        /* Racetrack asphalt band */
        DrawRectangle(0, HUD_H + 60, WIN_W, WIN_H - HUD_H - 120, chw_rgba(44, 48, 54, 255));
    }

    /* NPCs */
    for (int i = 0; i < CHW_MAX_NPCS; i++) {
        float sx = cx0 + (st->npc[i].x - cam_x) * scale;
        float sy = cy0 + (st->npc[i].y - cam_y) * scale;
        if (sx < -40.0f || sx > (float)WIN_W + 40.0f || sy < (float)HUD_H - 40.0f || sy > (float)WIN_H + 40.0f) continue;
        chw_draw_car(sx, sy, st->npc[i].heading, scale, chw_rgba(218, 96, 84, 255), chw_rgba(255, 220, 140, 255));
    }

    /* Ego Vehicle */
    float ex = cx0 + (st->ego.x - cam_x) * scale;
    float ey = cy0 + (st->ego.y - cam_y) * scale;
    Color ego_col = st->crashed ? chw_rgba(255, 48, 48, 255) : chw_rgba(52, 225, 255, 255);
    chw_draw_car(ex, ey, st->ego.heading, scale, ego_col, chw_rgba(255, 255, 255, 255));

    /* HUD */
    DrawRectangle(0, 0, WIN_W, HUD_H, chw_rgba(14, 18, 22, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "HIGHWAY [%s]  Tick:%u/%u  Speed:%.1f m/s  Progress:%.0f%%  Ret:%.2f%s%s",
             chw_scen_name(st->scen_id), (unsigned)st->tick, (unsigned)st->max_ticks,
             st->ego.speed, st->progress * 100.0f, st->ep_return,
             st->crashed ? "  [CRASH]" : "", st->arrived ? "  [ARRIVED]" : "");
    DrawText(hud, 16, 18, 17, st->crashed ? chw_rgba(255, 92, 92, 255) : chw_rgba(220, 245, 255, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void chw_render_state(const CHighwayState* st) { (void)st; }
#endif

#endif /* PUF_HIGHWAY_RENDER_H */
