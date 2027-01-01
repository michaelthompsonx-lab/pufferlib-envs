#ifndef CCOMP_ENV_H
#define CCOMP_ENV_H

#include "ccomp_types.h"

#ifdef CCOMP_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA CompilerGym LLVM Phase-Ordering & Loop Auto-Tuning Engine
//   20 Actions (LLVM / MLIR Passes):
//     0: -mem2reg        1: -sroa          2: -instcombine   3: -gvn
//     4: -sccp           5: -simplifycfg   6: -inline        7: -dce
//     8: -adce           9: -dse          10: -reassociate  11: -lcssa
//    12: -indvars       13: -licm         14: -tailcallelim 15: -loop-unroll
//    16: -tile-l1       17: -fuse-loops   18: -loop-vectorize 19: Finish/Emit
// ============================================================================

CCOMP_HD int32_t ccomp_eval_cost(const CCompState* s) {
    if (s->active_scen == CCOMP_SCEN_CODE_SIZE) {
        // -Oz Code Size objective (bytes of machine code)
        int32_t sz = (s->ir_alu + s->ir_loads + s->ir_stores + s->ir_allocas * 2 +
                      s->ir_branches * 2 + s->ir_calls * 3 + s->ir_dead + s->ir_invariant) * 4;
        sz = sz * (1 + (s->unroll_factor - 1)); // Unrolling bloats code size!
        if (s->reg_pressure > 16) sz += (s->reg_pressure - 16) * 16; // Spill prologue/epilogue!
        return sz > 16 ? sz : 16;
    }
    // Execution latency cycle cost model (hot loop x16 weight)
    int32_t spill_ops = (s->reg_pressure > 16) ? (s->reg_pressure - 16) * 3 : 0;
    int32_t mem_lat = (s->ir_loads + s->ir_stores + spill_ops) * (4 + s->l1_miss_pct / 40);
    int32_t alu_lat = (s->ir_alu + s->ir_invariant * 3) / (s->simd_width > 0 ? s->simd_width : 1);
    int32_t ctrl_lat = s->ir_branches * 10 + s->ir_calls * 18 + s->ir_allocas * 8 + s->ir_dead * 2;
    int32_t tot = mem_lat + alu_lat + ctrl_lat;
    return tot > 10 ? tot : 10;
}

CCOMP_HD_NOINLINE void ccomp_reset(CCompState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CCompState));
    s->rng = seed ? seed : 0xC09911E2u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CCOMP_SCEN_ALL) ? scenario : CCOMP_SCEN_MATMUL_KERNEL);
    s->active_scen = (s->scenario == CCOMP_SCEN_ALL) ? (uint8_t)(ccomp_xorshift32(&s->rng) & 3u) : s->scenario;
    s->max_steps = CCOMP_MAX_PASSES;
    s->simd_width = 1;
    s->unroll_factor = 1;

    uint32_t r = ccomp_xorshift32(&s->rng);
    int jit = (int)(r & 15u);
    if (s->active_scen == CCOMP_SCEN_MATMUL_KERNEL) {
        s->ir_alu = 180 + jit * 4; s->ir_loads = 95 + jit * 2; s->ir_stores = 45 + jit;
        s->ir_allocas = 12 + (jit & 7); s->ir_branches = 16; s->ir_calls = 4;
        s->ir_dead = 24; s->ir_invariant = 40 + jit; s->reg_pressure = 14; s->l1_miss_pct = 550;
    } else if (s->active_scen == CCOMP_SCEN_BRANCH_HEAVY) {
        s->ir_alu = 140 + jit * 3; s->ir_loads = 55; s->ir_stores = 30;
        s->ir_allocas = 18; s->ir_branches = 65 + jit * 2; s->ir_calls = 16 + (jit & 7);
        s->ir_dead = 48; s->ir_invariant = 18; s->reg_pressure = 15; s->l1_miss_pct = 240;
    } else if (s->active_scen == CCOMP_SCEN_MEM_BOUND) {
        s->ir_alu = 120; s->ir_loads = 140 + jit * 3; s->ir_stores = 90 + jit * 2;
        s->ir_allocas = 32 + jit; s->ir_branches = 22; s->ir_calls = 8;
        s->ir_dead = 36; s->ir_invariant = 35; s->reg_pressure = 12; s->l1_miss_pct = 620;
    } else {
        s->ir_alu = 200 + jit * 4; s->ir_loads = 80; s->ir_stores = 50;
        s->ir_allocas = 24; s->ir_branches = 45; s->ir_calls = 12;
        s->ir_dead = 65 + jit * 2; s->ir_invariant = 20; s->reg_pressure = 14; s->l1_miss_pct = 300;
    }
    s->init_cost = ccomp_eval_cost(s);
    s->cur_cost = s->init_cost;
    s->best_cost = s->init_cost;
    s->legal_mask = (1u << CCOMP_NUM_ACTIONS) - 1u;
}

CCOMP_HD_NOINLINE float ccomp_step(CCompState* s, int action) {
    if (s->terminal) return 0.0f;
    if (action < 0 || action >= CCOMP_NUM_ACTIONS) action = 19;

    int32_t prev_cost = s->cur_cost;
    int32_t rm = -10; // Small pass compilation-time cost

    switch (action) {
        case 0: // -mem2reg: promotes allocas -> SSA registers, unlocks GVN/LICM/SCCP!
            if (s->ir_allocas > 0) {
                int prom = (s->ir_allocas * 3 + 3) / 4;
                s->ir_allocas -= prom;
                s->ir_loads = (s->ir_loads > prom * 2) ? s->ir_loads - prom * 2 : 4;
                s->ir_stores = (s->ir_stores > prom) ? s->ir_stores - prom : 2;
                s->ir_dead += prom;
                s->reg_pressure += prom / 3;
                s->is_ssa = 1;
            }
            break;
        case 1: // -sroa: scalar replacement of aggregates (cleans remaining allocas & post-inline structs)
            if (s->ir_allocas > 0) {
                int prom = (s->ir_allocas + 1) / 2;
                s->ir_allocas -= prom;
                s->ir_loads = (s->ir_loads > prom) ? s->ir_loads - prom : 4;
                s->ir_dead += prom / 2;
                s->is_ssa = 1;
            }
            break;
        case 2: // -instcombine: algebraic peepholes (works best in SSA!)
            if (s->ir_alu > 20) {
                int cut = s->is_ssa ? (s->ir_alu / 6) : (s->ir_alu / 14);
                s->ir_alu -= cut;
                s->ir_dead += cut / 3;
            }
            break;
        case 3: // -gvn: Global Value Numbering (needs SSA to shine!)
            if (s->is_ssa) {
                int lcut = s->ir_loads / 4;
                int acut = s->ir_alu / 7;
                s->ir_loads -= lcut; s->ir_alu -= acut; s->ir_dead += lcut / 2;
                if (s->reg_pressure > 10) s->reg_pressure -= 1;
            }
            break;
        case 4: // -sccp: Sparse Conditional Constant Propagation (needs SSA!)
            if (s->is_ssa && s->ir_branches > 4) {
                int bcut = s->ir_branches / 3;
                s->ir_branches -= bcut;
                s->ir_dead += bcut * 2;
            }
            break;
        case 5: // -simplifycfg: merges basic blocks & eliminates dead branches
            if (s->ir_branches > 2) {
                int bcut = (s->ir_branches + 2) / 3;
                s->ir_branches -= bcut;
                s->ir_alu = (s->ir_alu > bcut) ? s->ir_alu - bcut : 10;
            }
            break;
        case 6: // -inline: eliminates call overhead, exposes allocas/dead code & increases reg pressure!
            if (s->ir_calls > 0) {
                int inl = (s->ir_calls + 1) / 2;
                s->ir_calls -= inl;
                s->ir_allocas += inl / 2;
                s->ir_dead += inl * 3;
                s->reg_pressure += (inl > 2) ? 3 : 1;
                if (s->active_scen == CCOMP_SCEN_CODE_SIZE) s->ir_alu += inl * 12; // Code bloat!
            }
            break;
        case 7: // -dce: Dead Code Elimination
            if (s->ir_dead > 0) {
                int cut = (s->ir_dead * 3 + 3) / 4;
                s->ir_dead -= cut;
                if (s->reg_pressure > 12) s->reg_pressure -= 2;
            }
            break;
        case 8: // -adce: Aggressive DCE
            if (s->ir_dead > 0) {
                s->ir_dead = 0;
                if (s->ir_branches > 6) s->ir_branches -= 2;
                if (s->reg_pressure > 10) s->reg_pressure -= 2;
            }
            break;
        case 9: // -dse: Dead Store Elimination
            if (s->ir_stores > 6) {
                int cut = s->is_ssa ? (s->ir_stores / 3) : (s->ir_stores / 8);
                s->ir_stores -= cut;
            }
            break;
        case 10: // -reassociate: exposes loop-invariant subexpressions for LICM!
            if (s->is_ssa && s->ir_alu > 30) {
                int inv = s->ir_alu / 10;
                s->ir_alu -= inv;
                s->ir_invariant += inv;
            }
            break;
        case 11: // -lcssa: Loop-Closed SSA (prerequisite for LICM & vectorization)
            s->is_lcssa = 1;
            break;
        case 12: // -indvars: Induction Variable Simplification
            s->is_lcssa = 1;
            if (s->ir_branches > 4) s->ir_branches -= 2;
            if (s->ir_alu > 20) s->ir_alu -= 8;
            break;
        case 13: // -licm: Loop-Invariant Code Motion (needs SSA + LCSSA for full effect!)
            if (s->ir_invariant > 0) {
                int hoist = (s->is_ssa && s->is_lcssa) ? s->ir_invariant : (s->ir_invariant / 3);
                s->ir_invariant -= hoist;
                s->ir_loads = (s->ir_loads > hoist / 2) ? s->ir_loads - hoist / 2 : 4;
                s->reg_pressure += hoist / 12;
            }
            break;
        case 14: // -tailcallelim
            if (s->ir_calls > 1) { s->ir_calls -= 2; s->ir_branches += 1; }
            break;
        case 15: // -loop-unroll (doubles throughput/reduces branches, but raises reg pressure & code size!)
            if (s->unroll_factor < 4) {
                s->unroll_factor *= 2;
                s->ir_branches = (s->ir_branches > 4) ? s->ir_branches - 4 : 2;
                s->reg_pressure += 4;
            }
            break;
        case 16: // -tile-l1: Cache Tiling (slashes L1 cache misses dramatically!)
            if (!s->is_tiled) {
                s->is_tiled = 1;
                s->l1_miss_pct = s->l1_miss_pct / 4;
                s->reg_pressure += 1;
            }
            break;
        case 17: // -fuse-loops: Kernel/Loop Fusion (eliminates intermediate memory traffic!)
            if (!s->is_fused) {
                s->is_fused = 1;
                s->ir_loads = (s->ir_loads * 2) / 3;
                s->ir_stores = (s->ir_stores * 2) / 3;
                s->l1_miss_pct = (s->l1_miss_pct * 3) / 4;
                s->reg_pressure += 2;
            }
            break;
        case 18: // -loop-vectorize (requires SSA + LCSSA; best after tile_l1 & low reg pressure!)
            if (s->is_ssa && s->is_lcssa && s->simd_width < 8) {
                s->simd_width = (s->is_tiled && s->reg_pressure <= 18) ? 8 : (s->simd_width < 4 ? 4 : 8);
                s->reg_pressure += 2;
            }
            break;
        default: // 19: Emit / Finish
            s->terminal = 1;
            break;
    }

    s->pass_applied |= (1u << action);
    s->cur_cost = ccomp_eval_cost(s);
    if (s->cur_cost < s->best_cost) s->best_cost = s->cur_cost;

    // Dense speedup reward: proportional to % cost reduction vs baseline!
    int32_t dcost = prev_cost - s->cur_cost;
    rm += (dcost * 2000) / (s->init_cost > 0 ? s->init_cost : 1);

    s->step++;
    if (s->step >= s->max_steps) s->terminal = 1;

    if (s->terminal) {
        // Score = Speedup x 100 (e.g. 3.5x speedup -> score 350!)
        uint32_t sp_x100 = (s->cur_cost > 0) ? ((uint32_t)s->init_cost * 100u / (uint32_t)s->cur_cost) : 100u;
        s->score = sp_x100;
        uint32_t goal = (s->active_scen == CCOMP_SCEN_CODE_SIZE) ? 180u : 280u;
        if (sp_x100 >= goal) { s->won = 1; rm += 2000; }
    }

    s->ep_return_milli += rm;
    return (float)rm * 0.001f;
}

CCOMP_HD_NOINLINE void ccomp_write_obs_f32(const CCompState* s, float* out) {
    int k = 0;
    out[k++] = (float)s->ir_alu / 250.0f;
    out[k++] = (float)s->ir_loads / 200.0f;
    out[k++] = (float)s->ir_stores / 120.0f;
    out[k++] = (float)s->ir_allocas / 50.0f;
    out[k++] = (float)s->ir_branches / 80.0f;
    out[k++] = (float)s->ir_calls / 24.0f;
    out[k++] = (float)s->ir_dead / 80.0f;
    out[k++] = (float)s->ir_invariant / 60.0f;
    out[k++] = (float)s->reg_pressure / 32.0f;
    out[k++] = (float)s->l1_miss_pct / 1000.0f;
    out[k++] = (float)s->simd_width / 8.0f;
    out[k++] = (float)s->unroll_factor / 4.0f;
    out[k++] = (float)s->cur_cost / (float)(s->init_cost ? s->init_cost : 1);
    out[k++] = (float)s->best_cost / (float)(s->init_cost ? s->init_cost : 1);
    out[k++] = (float)s->is_ssa;
    out[k++] = (float)s->is_tiled;
    out[k++] = (float)s->is_fused;
    out[k++] = (float)s->is_lcssa;
    out[k++] = (float)s->step / (float)CCOMP_MAX_PASSES;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    // 20 applied-pass bitflags + 20 legal mask bits
    for (int a = 0; a < CCOMP_NUM_ACTIONS; ++a) out[k++] = ((s->pass_applied >> a) & 1u) ? 1.0f : 0.0f;
    for (int a = 0; a < CCOMP_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
    while (k < CCOMP_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CCOMP_GPU_BUILD
CCOMP_HD void ccomp_write_obs_bf16(const CCompState* s, __nv_bfloat16* out) {
    float tmp[CCOMP_OBS_SIZE];
    ccomp_write_obs_f32(s, tmp);
    for (int i = 0; i < CCOMP_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CCOMP_ENV_H
