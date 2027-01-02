#ifndef PUF_ROUTING_RENDER_H
#define PUF_ROUTING_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color crout_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void crout_render_state(const CRoutState* st) {
    const int MAP = 560;
    const int HUD_H = 58;
    const int WIN_W = MAP + 260;
    const int WIN_H = MAP + HUD_H + 28;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Vehicle Routing Problem Suite (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    BeginDrawing();
    ClearBackground(crout_rgba(14, 18, 26, 255));
    int ox = 16, oy = HUD_H + 12;
    DrawRectangle(ox, oy, MAP, MAP, crout_rgba(20, 26, 38, 255));
    DrawRectangleLines(ox, oy, MAP, MAP, crout_rgba(68, 92, 128, 255));

    /* Grid lines */
    for (int i = 1; i < 5; i++) {
        int p = i * (MAP / 5);
        DrawLine(ox + p, oy, ox + p, oy + MAP, crout_rgba(32, 40, 56, 255));
        DrawLine(ox, oy + p, ox + MAP, oy + p, crout_rgba(32, 40, 56, 255));
    }

    int cur_x = ox + (int)((float)st->node_x[st->cur_node % CROUT_NODES] * 0.001f * (float)(MAP - 40)) + 20;
    int cur_y = oy + (int)((float)st->node_y[st->cur_node % CROUT_NODES] * 0.001f * (float)(MAP - 40)) + 20;

    /* Depot + 32 Customers */
    for (int i = 0; i < CROUT_NODES; i++) {
        int nx = ox + (int)((float)st->node_x[i] * 0.001f * (float)(MAP - 40)) + 20;
        int ny = oy + (int)((float)st->node_y[i] * 0.001f * (float)(MAP - 40)) + 20;
        if (i == 0) {
            DrawPoly((Vector2){(float)nx, (float)ny}, 5, 16.0f, 0.0f, crout_rgba(255, 214, 52, 255));
            DrawText("DEPOT", nx - 18, ny + 18, 11, crout_rgba(255, 224, 110, 255));
        } else {
            int vis = (int)((st->visited_mask >> i) & 1u);
            int rev = (int)((st->revealed_mask >> i) & 1u);
            Color nc = vis ? crout_rgba(68, 216, 128, 255) : (rev ? crout_rgba(72, 168, 248, 255) : crout_rgba(72, 82, 98, 140));
            float r = 6.0f + (float)st->demand[i] * 0.65f;
            DrawCircle(nx, ny, r, nc);
            DrawCircleLines(nx, ny, r, crout_rgba(225, 238, 252, 180));
            if (rev && !vis) {
                char db[8];
                snprintf(db, sizeof(db), "%u", (unsigned)st->demand[i]);
                DrawText(db, nx - 4, ny - 5, 10, crout_rgba(12, 18, 24, 255));
            }
        }
    }

    /* Current Vehicle Location */
    DrawCircleLines(cur_x, cur_y, 20.0f, crout_rgba(255, 235, 80, 255));
    DrawCircleLines(cur_x, cur_y, 23.0f, crout_rgba(255, 152, 56, 200));

    /* Sidebar Telemetry */
    int sx = ox + MAP + 14;
    DrawRectangle(sx, oy, 216, MAP, crout_rgba(18, 24, 34, 255));
    DrawRectangleLines(sx, oy, 216, MAP, crout_rgba(68, 92, 128, 255));
    DrawText("FLEET STATUS", sx + 14, oy + 16, 17, crout_rgba(255, 218, 92, 255));
    float capf = (st->max_cap > 0) ? ((float)st->rem_cap / (float)st->max_cap) : 0.0f;
    DrawText("Vehicle Capacity:", sx + 14, oy + 52, 14, crout_rgba(205, 222, 240, 255));
    DrawRectangle(sx + 14, oy + 74, 184, 20, crout_rgba(28, 36, 50, 255));
    DrawRectangle(sx + 14, oy + 74, (int)(184.0f * capf), 20, crout_rgba(72, 204, 248, 255));

    char stxt[192];
    snprintf(stxt, sizeof(stxt), "Cap: %u / %u\nServed: %u / %u\nTrips: %u\nDistance: %.1f\nTime: %.1f\nLate Pen: %u",
             (unsigned)st->rem_cap, (unsigned)st->max_cap,
             (unsigned)st->served, (unsigned)st->total_cust,
             (unsigned)st->trips, (float)st->total_dist * 0.1f,
             (float)st->cur_time * 0.1f, (unsigned)st->late_pen);
    DrawText(stxt, sx + 14, oy + 112, 16, crout_rgba(225, 238, 252, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, crout_rgba(10, 14, 20, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "VRP ROUTING [Scen %u]  Served:%u/%u  Dist:%.1f  Ret:%.2f%s",
             (unsigned)st->active_scen, (unsigned)st->served, (unsigned)st->total_cust,
             (float)st->total_dist * 0.1f, (float)st->ep_return_milli * 0.001f, st->won ? "  [ALL SERVED!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? crout_rgba(95, 250, 145, 255) : crout_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void crout_render_state(const CRoutState* st) { (void)st; }
#endif

#endif /* PUF_ROUTING_RENDER_H */
