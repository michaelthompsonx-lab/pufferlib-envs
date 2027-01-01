#ifndef CDIP_TYPES_H
#define CDIP_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CDIP_HD __host__ __device__ static inline
#define CDIP_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CDIP_HD static inline
#define CDIP_HD_NOINLINE static inline
#endif

// No-Press Diplomacy (Meta CICERO / DipNet-inspired 7-Power European Strategy Engine)
//   - 22-province European theatre (14 Supply Centers + 8 Strategic Land/Sea Zones)
//   - 7 Great Powers: 0=France(Agent), 1=England, 2=Germany, 3=Italy, 4=Austria, 5=Russia, 6=Turkey
//   - Simultaneous Spring/Fall Move, Hold, Support-Hold, Support-Move, Convoy & Cut-Support adjudication
//   - Exact bounce/standoff resolution, Fall SC capture, Winter Build/Disband, Solo Victory (>=8 SCs!)
#define CDIP_PROVS       22
#define CDIP_POWERS      7
#define CDIP_OBS_SIZE    192
#define CDIP_NUM_ACTIONS 32  // 0..21: Move/Attack target prov p, 22..27: Support-Attack neighbor, 28..30: Support-Hold key SC, 31: Hold/Consolidate
#define CDIP_MAX_TURNS   60  // 30 game years (Spring + Fall)

enum CDipScenario {
    CDIP_SCEN_EUROPE_7P   = 0, // Full 7-Power classic Europe starting position (agent=France)
    CDIP_SCEN_FRANCE_DUEL = 1, // Western Triangle blitz (France vs England & Germany)
    CDIP_SCEN_ITALY_MED   = 2, // Mediterranean naval/convoy control (agent=Italy)
    CDIP_SCEN_RUSSIA_EAST = 3, // Eastern front multi-border defense (agent=Russia)
    CDIP_SCEN_ALL         = 4
};

// Full Per-Environment Diplomacy POD State (256 bytes exact, 16-byte aligned!)
typedef struct CDipState {
    uint8_t  unit_owner[CDIP_PROVS]; // 22B 0=empty, 1..7=Power (owner = p+1)
    uint8_t  unit_type[CDIP_PROVS];  // 22B 0=none, 1=Army, 2=Fleet
    uint8_t  sc_owner[CDIP_PROVS];   // 22B 0=neutral/non-SC, 1..7=Power controlling SC
    uint8_t  sc_count[CDIP_POWERS];  // 7B  Supply centers per power
    uint8_t  unit_count[CDIP_POWERS];// 7B  Active units per power
    uint8_t  agent_power;            // 1B  0..6 (which power the RL agent controls)
    uint8_t  active_unit_prov;       // 1B  Selected unit province being ordered (round-robin or primary)
    uint8_t  season;                 // 1B  0=Spring, 1=Fall
    uint8_t  year;                   // 1B  0..29 (1901 + year)
    uint32_t legal_mask;             // 4B  32-bit exact legal action mask
    uint32_t rng;                    // 4B
    uint32_t score;                  // 4B
    int32_t  ep_return_milli;        // 4B
    uint16_t turn;                   // 2B
    uint16_t max_turns;              // 2B
    uint8_t  prev_sc;                // 1B
    uint8_t  scenario;               // 1B
    uint8_t  active_scen;            // 1B
    uint8_t  terminal;               // 1B
    uint8_t  won;                    // 1B
    uint8_t  pad[147];               // 109 + 147 = 256 bytes exact (16 * 16)!
} CDipState;

CDIP_HD uint32_t cdip_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0xD1901901u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int cdip_scen_from_name(const char* name) {
    if (!name || !name[0]) return CDIP_SCEN_EUROPE_7P;
    if (strcmp(name, "europe_7p") == 0 || strcmp(name, "europe") == 0) return CDIP_SCEN_EUROPE_7P;
    if (strcmp(name, "france_duel") == 0 || strcmp(name, "france") == 0) return CDIP_SCEN_FRANCE_DUEL;
    if (strcmp(name, "italy_med") == 0 || strcmp(name, "italy") == 0) return CDIP_SCEN_ITALY_MED;
    if (strcmp(name, "russia_east") == 0 || strcmp(name, "russia") == 0) return CDIP_SCEN_RUSSIA_EAST;
    if (strcmp(name, "all") == 0) return CDIP_SCEN_ALL;
    return CDIP_SCEN_EUROPE_7P;
}

#endif // CDIP_TYPES_H
