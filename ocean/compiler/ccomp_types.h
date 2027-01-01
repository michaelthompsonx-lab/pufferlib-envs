#ifndef CCOMP_TYPES_H
#define CCOMP_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CCOMP_HD __host__ __device__ static inline
#define CCOMP_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CCOMP_HD static inline
#define CCOMP_HD_NOINLINE static inline
#endif

// CompilerGym / LLVM Phase-Ordering & Tensor Loop-Schedule Auto-Tuning (c_compiler)
//   - Models SSA IR instruction counts (ALU, Loads, Stores, Branches, AllocAs, Calls, DeadOps),
//     Loop Nest depth, Register Pressure (vs 16 GPRs -> spills!), L1 Cache Reuse, SIMD Width, & Code Size
//   - 20 real LLVM/MLIR passes with authentic non-commutative phase-ordering dependencies!
//     (e.g., mem2reg unlocks GVN/LICM/SCCP; inline exposes dead code & reg pressure until SROA+DCE;
//      loop_tile reduces L1 cache misses so loop_vectorize yields full 4x speedup without register spill!)
#define CCOMP_OBS_SIZE    144
#define CCOMP_NUM_ACTIONS 20
#define CCOMP_MAX_PASSES  32

enum CCompScenario {
    CCOMP_SCEN_MATMUL_KERNEL = 0, // Dense tensor loop nest: tile + fuse + unroll + vectorize + LICM
    CCOMP_SCEN_BRANCH_HEAVY  = 1, // Control-flow heavy parser/FSM: simplifycfg + sccp + inline + dce
    CCOMP_SCEN_MEM_BOUND     = 2, // Memory/alloca heavy IR: mem2reg + sroa + gvn + dse + licm
    CCOMP_SCEN_CODE_SIZE     = 3, // -Oz binary size minimization (avoid unroll/inline bloat!)
    CCOMP_SCEN_ALL           = 4
};

// Full Per-Environment CompilerGym IR State (192 bytes exact, 16-byte aligned!)
typedef struct CCompState {
    int32_t  ir_alu;          // 4B  Arithmetic/logic SSA instructions
    int32_t  ir_loads;        // 4B  Memory load instructions
    int32_t  ir_stores;       // 4B  Memory store instructions
    int32_t  ir_allocas;      // 4B  Stack alloca slots (promoted by mem2reg / SROA!)
    int32_t  ir_branches;     // 4B  Conditional branches / basic-block edges
    int32_t  ir_calls;        // 4B  Function call sites (inlined by inline pass!)
    int32_t  ir_dead;         // 4B  Dead/redundant instructions (cleaned by dce/adce/gvn!)
    int32_t  ir_invariant;    // 4B  Loop-invariant ops inside hot loops (hoisted by LICM!)
    int32_t  reg_pressure;    // 4B  Live SSA values (spills when > 16!)
    int32_t  l1_miss_pct;     // 4B  L1 cache miss rate in permille (0..1000)
    int32_t  simd_width;      // 4B  1 (scalar), 2, 4, or 8 (AVX/NEON vectorization)
    int32_t  unroll_factor;   // 4B  1, 2, 4
    int32_t  init_cost;       // 4B  Baseline unoptimized cycle/size cost
    int32_t  cur_cost;        // 4B  Current cycle/size cost
    int32_t  best_cost;       // 4B
    uint32_t pass_applied;    // 4B  20-bit bitmask of passes applied so far
    uint32_t pass_hist[4];    // 16B Last 16 passes (packed 8-bit)
    uint32_t legal_mask;      // 4B  20-bit legal action mask
    uint32_t rng;             // 4B
    uint32_t score;           // 4B
    int32_t  ep_return_milli; // 4B
    uint16_t step;            // 2B
    uint16_t max_steps;       // 2B
    uint8_t  is_ssa;          // 1B  1 after mem2reg/sroa
    uint8_t  is_tiled;        // 1B  1 after tile_l1
    uint8_t  is_fused;        // 1B  1 after fuse_loops
    uint8_t  is_lcssa;        // 1B  1 after lcssa/indvars
    uint8_t  scenario;        // 1B
    uint8_t  active_scen;     // 1B
    uint8_t  terminal;        // 1B
    uint8_t  won;             // 1B
    uint8_t  pad[84];         // 108 + 84 = 192 bytes exact (12 * 16)!
} CCompState;

CCOMP_HD uint32_t ccomp_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0xC09911E2u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int ccomp_scen_from_name(const char* name) {
    if (!name || !name[0]) return CCOMP_SCEN_MATMUL_KERNEL;
    if (strcmp(name, "matmul_kernel") == 0 || strcmp(name, "matmul") == 0) return CCOMP_SCEN_MATMUL_KERNEL;
    if (strcmp(name, "branch_heavy") == 0 || strcmp(name, "branch") == 0) return CCOMP_SCEN_BRANCH_HEAVY;
    if (strcmp(name, "mem_bound") == 0 || strcmp(name, "mem") == 0) return CCOMP_SCEN_MEM_BOUND;
    if (strcmp(name, "code_size") == 0 || strcmp(name, "oz") == 0) return CCOMP_SCEN_CODE_SIZE;
    if (strcmp(name, "all") == 0) return CCOMP_SCEN_ALL;
    return CCOMP_SCEN_MATMUL_KERNEL;
}

#endif // CCOMP_TYPES_H
