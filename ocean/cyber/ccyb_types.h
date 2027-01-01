#ifndef CCYB_TYPES_H
#define CCYB_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CCYB_HD __host__ __device__ static inline
#define CCYB_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CCYB_HD static inline
#define CCYB_HD_NOINLINE static inline
#endif

// TTCP CAGE Challenge 2 / CybORG Autonomous Cyber Defense (13 hosts across 3 subnets!)
//   Subnet 0 (User):        hosts 0..4  (User0..User4; User0 is initial Red foothold)
//   Subnet 1 (Enterprise):  hosts 5..8  (Ent0, Ent1, Ent2, Defender)
//   Subnet 2 (Operational): hosts 9..12 (Op_Host0, Op_Host1, Op_Host2, Op_Server0 [Crown Jewel!])
#define CCYB_HOSTS       13
#define CCYB_OBS_SIZE    144
#define CCYB_NUM_ACTIONS 28  // 0=Monitor, 1..13=Analyse+Decoy(h), 14..26=Remove/Restore(h), 27=PatchSubnet
#define CCYB_MAX_TICKS   100

enum CCybScenario {
    CCYB_SCEN_BLINE           = 0, // Classic CAGE-2 B-line attacker (direct path to Op_Server0)
    CCYB_SCEN_MEANDER         = 1, // CAGE-2 Meander attacker (broad lateral sweep)
    CCYB_SCEN_ENTERPRISE_HARD = 2, // Dual-vector fast attacker + noisy Green users
    CCYB_SCEN_ZERO_DAY        = 3, // Stealthy zero-day exploit bypassing first decoy
    CCYB_SCEN_ALL             = 4
};

// Host compromise levels
enum CCybComp {
    CCYB_CLEAN   = 0,
    CCYB_SCANNED = 1,
    CCYB_USER    = 2,
    CCYB_ROOT    = 3,
    CCYB_IMPACT  = 4
};

// Full Per-Environment CybORG / CAGE-2 POD State (144 bytes exact, 16-byte aligned!)
typedef struct CCybState {
    uint8_t  comp[CCYB_HOSTS];        // 13B True Red compromise level per host (0..4)
    uint8_t  obs_alert[CCYB_HOSTS];   // 13B Blue IDS observed alert level (0..3, noisy!)
    uint8_t  decoy[CCYB_HOSTS];       // 13B Active honeypot/decoy count (0..2)
    uint8_t  hardened[CCYB_HOSTS];    // 13B Patched/hardened level (0..1)
    uint8_t  discovered[CCYB_HOSTS];  // 13B Red discovery flag per host
    uint8_t  restore_cd[CCYB_HOSTS];  // 13B Service availability downtime after restore
    uint32_t legal_mask;              // 4B  28-bit legal action mask
    uint32_t rng;                     // 4B
    uint32_t score;                   // 4B
    int32_t  ep_return_milli;         // 4B
    uint16_t tick;                    // 2B
    uint16_t max_ticks;               // 2B
    uint8_t  red_host;                // 1B  Current Red focus host
    uint8_t  red_stage;               // 1B  B-line FSM stage (0..14)
    uint8_t  scenario;                // 1B
    uint8_t  active_scen;             // 1B
    uint8_t  terminal;                // 1B
    uint8_t  won;                     // 1B
    uint8_t  impacts;                 // 1B  Count of Op_Server0 impact ticks
    uint8_t  restores;                // 1B  Count of Blue host restores
    uint8_t  pad[34];                 // Exact 144 bytes (9 * 16)!
} CCybState;

CCYB_HD uint32_t ccyb_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int ccyb_scen_from_name(const char* name) {
    if (!name || !name[0]) return CCYB_SCEN_BLINE;
    if (strcmp(name, "bline") == 0) return CCYB_SCEN_BLINE;
    if (strcmp(name, "meander") == 0) return CCYB_SCEN_MEANDER;
    if (strcmp(name, "enterprise_hard") == 0 || strcmp(name, "hard") == 0) return CCYB_SCEN_ENTERPRISE_HARD;
    if (strcmp(name, "zero_day") == 0 || strcmp(name, "zeroday") == 0) return CCYB_SCEN_ZERO_DAY;
    if (strcmp(name, "all") == 0) return CCYB_SCEN_ALL;
    return CCYB_SCEN_BLINE;
}

#endif // CCYB_TYPES_H
