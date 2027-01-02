#ifndef PUF_K8S_RENDER_H
#define PUF_K8S_RENDER_H

#include <stdio.h>
#include <stdlib.h>

#ifndef PUF_CUSTOM_WINDOW
#include "raylib.h"

static inline Color ck8s_rgba(int r, int g, int b, int a) {
    Color c; c.r = (unsigned char)r; c.g = (unsigned char)g; c.b = (unsigned char)b; c.a = (unsigned char)a;
    return c;
}

static inline void ck8s_draw_bar(int x, int y, int w, int h, float frac, Color col, const char* lbl) {
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    DrawRectangle(x, y, w, h, ck8s_rgba(24, 30, 42, 255));
    DrawRectangle(x, y, (int)((float)w * frac), h, col);
    DrawText(lbl, x + 6, y + 2, 12, ck8s_rgba(245, 248, 255, 255));
}

static inline void ck8s_render_state(const CK8sState* st) {
    const int WIN_W = 940;
    const int WIN_H = 580;
    const int HUD_H = 58;

    static int win_open = 0;
    if (!win_open) {
        InitWindow(WIN_W, WIN_H, "PufferLib - Kubernetes GPU Cluster & Datacenter Thermal (C/CUDA)");
        SetTargetFPS(20);
        win_open = 1;
    }
    if (IsKeyDown(KEY_ESCAPE)) exit(0);

    static const char* CRAC[3] = {"ECO", "NORMAL", "TURBO"};
    static const char* JSTATE[4] = {"EMPTY", "QUEUED", "RUNNING", "DONE"};

    BeginDrawing();
    ClearBackground(ck8s_rgba(12, 16, 24, 255));

    /* 4 GPU Server Nodes */
    DrawText("4-NODE GPU DATACENTER RACKS", 24, HUD_H + 12, 16, ck8s_rgba(128, 218, 255, 255));
    for (int n = 0; n < CK8S_NODES; n++) {
        int nx = 24 + n * 226;
        int ny = HUD_H + 38;
        float temp_c = (float)st->node_temp[n] * 0.1f;
        Color tcol = (temp_c >= 75.0f) ? ck8s_rgba(246, 62, 68, 255) :
                     ((temp_c >= 60.0f) ? ck8s_rgba(248, 182, 52, 255) : ck8s_rgba(72, 218, 138, 255));

        DrawRectangleRounded((Rectangle){(float)nx, (float)ny, 212.0f, 196.0f}, 0.10f, 4, ck8s_rgba(20, 26, 38, 255));
        DrawRectangleRoundedLines((Rectangle){(float)nx, (float)ny, 212.0f, 196.0f}, 0.10f, 4, tcol);

        char hdr[64];
        snprintf(hdr, sizeof(hdr), "NODE %d   %.1fC", n, temp_c);
        DrawText(hdr, nx + 12, ny + 12, 17, tcol);
        char pw[48];
        snprintf(pw, sizeof(pw), "Power: %u W", (unsigned)st->node_power[n]);
        DrawText(pw, nx + 12, ny + 38, 14, ck8s_rgba(218, 232, 248, 255));

        char cb[32], gb[32], mb[32];
        snprintf(cb, sizeof(cb), "CPU %u/%u", (unsigned)st->node_cpu_used[n], (unsigned)st->node_cpu_cap[n]);
        snprintf(gb, sizeof(gb), "GPU %u/%u", (unsigned)st->node_gpu_used[n], (unsigned)st->node_gpu_cap[n]);
        snprintf(mb, sizeof(mb), "MEM %u/%u", (unsigned)st->node_mem_used[n], (unsigned)st->node_mem_cap[n]);
        ck8s_draw_bar(nx + 12, ny + 68, 188, 24, st->node_cpu_cap[n] ? (float)st->node_cpu_used[n] / (float)st->node_cpu_cap[n] : 0.0f, ck8s_rgba(68, 156, 246, 255), cb);
        ck8s_draw_bar(nx + 12, ny + 104, 188, 24, st->node_gpu_cap[n] ? (float)st->node_gpu_used[n] / (float)st->node_gpu_cap[n] : 0.0f, ck8s_rgba(176, 98, 248, 255), gb);
        ck8s_draw_bar(nx + 12, ny + 140, 188, 24, st->node_mem_cap[n] ? (float)st->node_mem_used[n] / (float)st->node_mem_cap[n] : 0.0f, ck8s_rgba(72, 198, 168, 255), mb);
    }

    /* 8-Slot DAG Job Queue */
    int qy = HUD_H + 256;
    DrawText("DAG WORKLOAD QUEUE (8 SLOTS)", 24, qy, 16, ck8s_rgba(255, 218, 92, 255));
    for (int j = 0; j < CK8S_QUEUE; j++) {
        int col = j % 4;
        int row = j / 4;
        int jx = 24 + col * 226;
        int jy = qy + 28 + row * 108;
        uint8_t js = st->job_state[j];
        Color jc = ck8s_rgba(38, 44, 58, 255);
        if (js == CK8S_JOB_QUEUED) jc = ck8s_rgba(196, 152, 48, 255);
        else if (js == CK8S_JOB_RUNNING) jc = ck8s_rgba(62, 168, 246, 255);
        else if (js == CK8S_JOB_DONE) jc = ck8s_rgba(62, 198, 112, 255);

        DrawRectangleRounded((Rectangle){(float)jx, (float)jy, 212.0f, 94.0f}, 0.10f, 4, ck8s_rgba(18, 24, 34, 255));
        DrawRectangleRoundedLines((Rectangle){(float)jx, (float)jy, 212.0f, 94.0f}, 0.10f, 4, jc);
        char l1[48], l2[64], l3[64];
        snprintf(l1, sizeof(l1), "Job %d [%s]", j, JSTATE[js & 3]);
        snprintf(l2, sizeof(l2), "C:%u G:%u M:%u  N:%u", (unsigned)st->job_cpu[j], (unsigned)st->job_gpu[j], (unsigned)st->job_mem[j], (unsigned)st->job_node[j]);
        snprintf(l3, sizeof(l3), "Rem:%u/%u  Deps:0x%02x", (unsigned)st->job_rem[j], (unsigned)st->job_dur[j], (unsigned)st->job_deps[j]);
        DrawText(l1, jx + 10, jy + 10, 15, jc);
        DrawText(l2, jx + 10, jy + 36, 13, ck8s_rgba(220, 232, 246, 255));
        DrawText(l3, jx + 10, jy + 60, 12, ck8s_rgba(176, 196, 222, 255));
    }

    char ft[200];
    snprintf(ft, sizeof(ft), "CRAC:%s  Ambient:%.1fC  Peak:%.1fC  SLO Miss:%u  Throttle:%u  IT:%uWh  Cool:%uWh",
             CRAC[st->crac_mode % 3], (float)st->ambient_temp * 0.1f, (float)st->peak_temp * 0.1f,
             (unsigned)st->slo_misses, (unsigned)st->throttle_ticks, (unsigned)st->total_it_wh, (unsigned)st->total_cool_wh);
    DrawText(ft, 24, WIN_H - 30, 14, ck8s_rgba(195, 218, 242, 255));

    DrawRectangle(0, 0, WIN_W, HUD_H, ck8s_rgba(10, 12, 18, 255));
    char hud[224];
    snprintf(hud, sizeof(hud), "K8S GPU CLUSTER [Scen %u]  Tick:%u/%u  Done:%u/%u  Ret:%.2f%s",
             (unsigned)st->scen_id, (unsigned)st->tick, (unsigned)st->max_ticks,
             (unsigned)st->jobs_done, (unsigned)st->jobs_target,
             st->ep_return, st->won ? "  [SLO MET!]" : "");
    DrawText(hud, 16, 18, 17, st->won ? ck8s_rgba(95, 250, 145, 255) : ck8s_rgba(232, 242, 252, 255));

    EndDrawing();
    puf_web_vsync();
}

#else
static inline void ck8s_render_state(const CK8sState* st) { (void)st; }
#endif

#endif /* PUF_K8S_RENDER_H */
