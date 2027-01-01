#ifndef CQEC_TYPES_H
#define CQEC_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CQEC_HD __host__ __device__ static inline
#define CQEC_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CQEC_HD static inline
#define CQEC_HD_NOINLINE static inline
#endif

// Quantum Error Correction: Rotated Planar Surface Code (d=5: 25 data qubits, d=7: 49 data qubits)
// Uses 64-bit bitboards for X/Z Pauli errors, X/Z stabilizers, and O(1) PTX syndrome extraction!
#define CQEC_MAX_D       6
#define CQEC_MAX_QUBITS  36   // 6 x 6 data qubits (fits uint64_t & Max [1,43] action cap!)
#define CQEC_OBS_SIZE    144
#define CQEC_NUM_ACTIONS 37   // 0..35: Flip data qubit q (Pauli correction), 36: Commit / Declare Decoded
#define CQEC_MAX_STEPS   32

enum CQecScenario {
    CQEC_SCEN_SURFACE_D5  = 0, // d=5 rotated surface code (25 qubits, p=0.06)
    CQEC_SCEN_SURFACE_D6  = 1, // d=6 planar surface code (36 qubits, p=0.05)
    CQEC_SCEN_BIASED      = 2, // d=5 Z-biased / burst correlated noise (p=0.09)
    CQEC_SCEN_MULTI_ROUND = 3, // d=5 multi-round fault-tolerant syndrome stream
    CQEC_SCEN_ALL         = 4
};

// Full Per-Environment Surface-Code QEC POD State (96 bytes exact, 16-byte aligned!)
typedef struct CQecState {
    uint64_t err_x;           // 8B  True hidden Pauli-X error bitboard on data qubits (0..d*d-1)
    uint64_t corr_x;          // 8B  Decoder applied Pauli-X correction bitboard
    uint64_t synd_z;          // 8B  Visible Z-stabilizer syndrome bitboard (parity of adjacent err_x ^ corr_x!)
    uint64_t legal_mask;      // 8B  50-bit legal action mask
    uint32_t rng;             // 4B
    uint32_t score;           // 4B
    int32_t  ep_return_milli; // 4B
    uint16_t step;            // 2B
    uint16_t max_steps;       // 2B
    uint8_t  d;               // 1B  Code distance (5 or 7)
    uint8_t  num_stab;        // 1B  Number of Z-stabilizers
    uint8_t  round;           // 1B  Fault-tolerant QEC round
    uint8_t  scenario;        // 1B
    uint8_t  active_scen;     // 1B
    uint8_t  terminal;        // 1B
    uint8_t  won;             // 1B
    uint8_t  init_defects;    // 1B
    uint8_t  pad[40];         // 32+12+4+8+40 = 96 bytes exact (6 * 16)!
} CQecState;

CQEC_HD uint32_t cqec_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int cqec_scen_from_name(const char* name) {
    if (!name || !name[0]) return CQEC_SCEN_SURFACE_D5;
    if (strcmp(name, "surface_d5") == 0 || strcmp(name, "d5") == 0) return CQEC_SCEN_SURFACE_D5;
    if (strcmp(name, "surface_d6") == 0 || strcmp(name, "d6") == 0 || strcmp(name, "surface_d7") == 0) return CQEC_SCEN_SURFACE_D6;
    if (strcmp(name, "biased_noise") == 0 || strcmp(name, "biased") == 0) return CQEC_SCEN_BIASED;
    if (strcmp(name, "multi_round") == 0 || strcmp(name, "multi") == 0) return CQEC_SCEN_MULTI_ROUND;
    if (strcmp(name, "all") == 0) return CQEC_SCEN_ALL;
    return CQEC_SCEN_SURFACE_D5;
}

#endif // CQEC_TYPES_H
