#ifndef CHW_TYPES_H
#define CHW_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#ifdef __CUDACC__
#define CHW_HD __host__ __device__ __forceinline__
#else
#define CHW_HD static inline
#endif

#define CHW_NUM_ACTIONS  2    /* Continuous 2D: [0]=steering [-1,1], [1]=throttle/brake [-1,1] */
#define CHW_OBS_SIZE     128  /* Ego(14) + 5 waypoints(10) + 32 lidar(32) + 8 nearest NPCs x 6(48) + scen(5) + route(19) */
#define CHW_MAX_NPCS     12
#define CHW_NUM_SCENS    5
#define CHW_SCEN_ALL     -1
#define CHW_MAX_TICKS    300  /* 30s @ 10 Hz (dt = 0.1s) */
#define CHW_NUM_LIDAR    32
#define CHW_LIDAR_RANGE  60.0f
#define CHW_LANE_W       4.0f
#define CHW_VEH_LEN      4.5f
#define CHW_VEH_RAD      1.05f /* 2-disc vehicle collision footprint */

enum CHWScenId {
    CHW_SCEN_HIGHWAY      = 0, /* 4-lane dense IDM freeway overtaking */
    CHW_SCEN_MERGE        = 1, /* On-ramp merge into 3-lane highway traffic */
    CHW_SCEN_ROUNDABOUT   = 2, /* 2-lane circular roundabout entry/navigation/exit */
    CHW_SCEN_INTERSECTION = 3, /* Unsignalized 4-way cross-traffic unprotected turn */
    CHW_SCEN_RACETRACK    = 4  /* Curvy chicane circuit with traffic & track limits */
};

/* Compact Vehicle Struct (24 bytes) */
typedef struct {
    float x;
    float y;
    float heading;       /* radians */
    float speed;         /* m/s */
    float target_speed;  /* desired IDM speed / lane offset */
    float aux;           /* angle/progress parameter for roundabout/racetrack/approach */
} CHWVeh;

/* Compact POD State (352 bytes, 16-byte aligned!) */
typedef struct {
    CHWVeh   ego;                   /* 24 B */
    CHWVeh   npc[CHW_MAX_NPCS];     /* 288 B */
    uint8_t  npc_lane[CHW_MAX_NPCS];/* 12 B */
    uint8_t  scen_id;
    uint8_t  terminal;
    uint8_t  crashed;
    uint8_t  arrived;
    uint16_t tick;
    uint16_t max_ticks;
    uint32_t rng;
    float    progress;              /* Normalized route progress [0..1+] */
    float    ep_return;
    float    mean_speed;
    uint32_t pad[1];                /* 24+288+12+4+4+4+12+4 = 352 bytes exact! */
} CHighwayState;

CHW_HD uint32_t chw_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return x;
}

CHW_HD float chw_randf(uint32_t* s) {
    return (float)(chw_xorshift32(s) & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

CHW_HD float chw_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

CHW_HD float chw_wrap_angle(float a) {
    const float CHW_PI = 3.14159265358979323846f;
    while (a > CHW_PI) a -= 2.0f * CHW_PI;
    while (a < -CHW_PI) a += 2.0f * CHW_PI;
    return a;
}

static inline const char* chw_scen_name(int id) {
    static const char* names[CHW_NUM_SCENS] = {
        "highway", "merge", "roundabout", "intersection", "racetrack"
    };
    if (id == CHW_SCEN_ALL) return "all";
    if (id < 0 || id >= CHW_NUM_SCENS) return "highway";
    return names[id];
}

static inline int chw_scen_from_name(const char* name) {
    if (!name || !name[0]) return CHW_SCEN_HIGHWAY;
    char buf[64];
    int n = 0;
    for (int i = 0; name[i] && n < 62; i++) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c == '-') c = '_';
        buf[n++] = c;
    }
    buf[n] = '\0';
    const char* s = buf;
    if (strncmp(s, "highway_", 8) == 0) s += 8;
    if (strncmp(s, "metadrive_", 10) == 0) s += 10;
    if (strcmp(s, "all") == 0) return CHW_SCEN_ALL;
    if (strcmp(s, "track") == 0 || strcmp(s, "circuit") == 0) return CHW_SCEN_RACETRACK;
    if (strcmp(s, "cross") == 0) return CHW_SCEN_INTERSECTION;
    for (int i = 0; i < CHW_NUM_SCENS; i++) {
        if (strcmp(s, chw_scen_name(i)) == 0) return i;
    }
    return CHW_SCEN_HIGHWAY;
}

#endif /* CHW_TYPES_H */
