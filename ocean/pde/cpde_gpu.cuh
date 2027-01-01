#ifndef CPDE_GPU_CUH
#define CPDE_GPU_CUH

#include <cuda_runtime.h>
#include <cuda_bf16.h>
#include "cpde_types.h"
#include "cpde_env.h"

/* ============================================================================
 * Fused Warp-Cooperative PTX Tensor Core PDE Kernel (Ampere sm_80+ TF32 MMA)
 *
 * Architecture:
 *   - 4 warps per block = 128 threads -> 64 environments per block (16 envs/warp!)
 *   - Each block loads the 64x64 exact spectral resolvent R[64][64] (16 KB) and
 *     actuator matrix B[64][8] (2 KB) ONCE into __shared__ memory.
 *   - Each warp maintains its 16-environment tile U[16][64] (4 KB) in __shared__
 *     memory across ALL inner IMEX substeps -> ZERO global memory traffic between
 *     substeps!
 *   - Matrix multiply U_out[16][64] = U_in[16][64] * R^T[64][64] executes directly
 *     on Ampere TF32 Tensor Cores via inline PTX:
 *       mma.sync.aligned.m16n8k8.row.col.f32.tf32.tf32.f32
 *     (64 MMA instructions per substep for 16 full 64-point PDEs simultaneously!)
 *   - Automatic clean FP32 fallback on pre-Ampere GPUs (__CUDA_ARCH__ < 800).
 * ============================================================================ */

#define CPDE_BLOCK_WARPS  4
#define CPDE_WARP_ENVS    16
#define CPDE_BLOCK_ENVS   (CPDE_BLOCK_WARPS * CPDE_WARP_ENVS) /* 64 envs/block */
#define CPDE_SMEM_STRIDE  68 /* padded by +4 floats to avoid 32-bank SMEM conflicts */

/* Convert FP32 -> TF32 32-bit register encoding using PTX round-to-nearest-even */
__device__ __forceinline__ uint32_t cpde_f32_to_tf32(float x) {
#if __CUDA_ARCH__ >= 800
    uint32_t out;
    asm("cvt.rna.tf32.f32 %0, %1;" : "=r"(out) : "f"(x));
    return out;
#else
    return __float_as_uint(x);
#endif
}

/* Split FP32 into exact (hi, lo) TF32 pair for 3xTF32 (full 21-bit FP32 precision on Tensor Cores!) */
__device__ __forceinline__ void cpde_split_tf32(float x, uint32_t& hi, uint32_t& lo) {
    hi = cpde_f32_to_tf32(x);
    float x_hi = __uint_as_float(hi & 0xFFFFE000u);
    lo = cpde_f32_to_tf32(x - x_hi);
}

#define CPDE_MMA_TF32(d0, d1, d2, d3, a0, a1, a2, a3, b0, b1) \
    asm volatile( \
        "mma.sync.aligned.m16n8k8.row.col.f32.tf32.tf32.f32 " \
        "{%0, %1, %2, %3}, {%4, %5, %6, %7}, {%8, %9}, {%0, %1, %2, %3};" \
        : "+f"(d0), "+f"(d1), "+f"(d2), "+f"(d3) \
        : "r"(a0), "r"(a1), "r"(a2), "r"(a3), "r"(b0), "r"(b1) \
    )

/* Warp-cooperative [16, 64] x [64, 64]^T -> [16, 64] matmul on Ampere Tensor Cores
 * using 3xTF32 (a_hi*b_hi + a_hi*b_lo + a_lo*b_hi) for full FP32 accuracy (~1e-5)
 * at Tensor Core speed!
 * If ADD_RESIDUAL != 0, computes C = A + A * M^T (M = dR = R - I).
 */
template <int ADD_RESIDUAL>
__device__ __forceinline__ void cpde_warp_gemm_16x64x64(
    float (*C_smem)[CPDE_SMEM_STRIDE],
    const float (*A_smem)[CPDE_SMEM_STRIDE],
    const float (*M_mat)[CPDE_SMEM_STRIDE],
    int lane)
{
#if __CUDA_ARCH__ >= 800
    const int group = lane >> 2;      /* 0..7 */
    const int tid4  = lane & 3;       /* 0..3 */
    const int c0    = tid4 * 2;
    const int c1    = c0 + 1;

    float d0[8], d1[8], d2[8], d3[8];
    #pragma unroll
    for (int nt = 0; nt < 8; nt++) {
        if (ADD_RESIDUAL) {
            const int nbase = nt * 8;
            d0[nt] = A_smem[group][nbase + c0];
            d1[nt] = A_smem[group][nbase + c1];
            d2[nt] = A_smem[group + 8][nbase + c0];
            d3[nt] = A_smem[group + 8][nbase + c1];
        } else {
            d0[nt] = 0.0f; d1[nt] = 0.0f; d2[nt] = 0.0f; d3[nt] = 0.0f;
        }
    }

    #pragma unroll
    for (int kt = 0; kt < 8; kt++) {
        const int k0 = kt * 8 + tid4;
        const int k1 = k0 + 4;
        uint32_t a0h, a0l, a1h, a1l, a2h, a2l, a3h, a3l;
        cpde_split_tf32(A_smem[group][k0],     a0h, a0l);
        cpde_split_tf32(A_smem[group + 8][k0], a1h, a1l);
        cpde_split_tf32(A_smem[group][k1],     a2h, a2l);
        cpde_split_tf32(A_smem[group + 8][k1], a3h, a3l);

        #pragma unroll
        for (int nt = 0; nt < 8; nt++) {
            const int n_row = nt * 8 + group;
            uint32_t b0h, b0l, b1h, b1l;
            cpde_split_tf32(M_mat[n_row][k0], b0h, b0l);
            cpde_split_tf32(M_mat[n_row][k1], b1h, b1l);
            CPDE_MMA_TF32(d0[nt], d1[nt], d2[nt], d3[nt], a0h, a1h, a2h, a3h, b0h, b1h);
            CPDE_MMA_TF32(d0[nt], d1[nt], d2[nt], d3[nt], a0h, a1h, a2h, a3h, b0l, b1l);
            CPDE_MMA_TF32(d0[nt], d1[nt], d2[nt], d3[nt], a0l, a1l, a2l, a3l, b0h, b1h);
        }
    }

    __syncwarp();
    #pragma unroll
    for (int nt = 0; nt < 8; nt++) {
        const int nbase = nt * 8;
        C_smem[group][nbase + c0]     = d0[nt];
        C_smem[group][nbase + c1]     = d1[nt];
        C_smem[group + 8][nbase + c0] = d2[nt];
        C_smem[group + 8][nbase + c1] = d3[nt];
    }
    __syncwarp();
#else
    float tmp[32];
    for (int idx = 0; idx < 32; idx++) {
        int elem = lane + idx * 32;
        int m = elem >> 6;
        int n = elem & 63;
        float acc = ADD_RESIDUAL ? A_smem[m][n] : 0.0f;
        for (int k = 0; k < 64; k++) acc += A_smem[m][k] * M_mat[n][k];
        tmp[idx] = acc;
    }
    __syncwarp();
    for (int idx = 0; idx < 32; idx++) {
        int elem = lane + idx * 32;
        C_smem[elem >> 6][elem & 63] = tmp[idx];
    }
    __syncwarp();
#endif
}

/* Variant reading M directly from global/L2 memory (for secondary P operator in NS2D/Wave) */
__device__ __forceinline__ void cpde_warp_gemm_16x64x64_gmemM(
    float (*C_smem)[CPDE_SMEM_STRIDE],
    const float (*A_smem)[CPDE_SMEM_STRIDE],
    const float (*M_gmem)[CPDE_N],
    int lane)
{
#if __CUDA_ARCH__ >= 800
    const int group = lane >> 2;
    const int tid4  = lane & 3;
    float d0[8], d1[8], d2[8], d3[8];
    #pragma unroll
    for (int nt = 0; nt < 8; nt++) {
        d0[nt] = 0.0f; d1[nt] = 0.0f; d2[nt] = 0.0f; d3[nt] = 0.0f;
    }
    #pragma unroll
    for (int kt = 0; kt < 8; kt++) {
        const int k0 = kt * 8 + tid4;
        const int k1 = k0 + 4;
        uint32_t a0h, a0l, a1h, a1l, a2h, a2l, a3h, a3l;
        cpde_split_tf32(A_smem[group][k0],     a0h, a0l);
        cpde_split_tf32(A_smem[group + 8][k0], a1h, a1l);
        cpde_split_tf32(A_smem[group][k1],     a2h, a2l);
        cpde_split_tf32(A_smem[group + 8][k1], a3h, a3l);
        #pragma unroll
        for (int nt = 0; nt < 8; nt++) {
            const int n_row = nt * 8 + group;
            uint32_t b0h, b0l, b1h, b1l;
            cpde_split_tf32(__ldg(&M_gmem[n_row][k0]), b0h, b0l);
            cpde_split_tf32(__ldg(&M_gmem[n_row][k1]), b1h, b1l);
            CPDE_MMA_TF32(d0[nt], d1[nt], d2[nt], d3[nt], a0h, a1h, a2h, a3h, b0h, b1h);
            CPDE_MMA_TF32(d0[nt], d1[nt], d2[nt], d3[nt], a0h, a1h, a2h, a3h, b0l, b1l);
            CPDE_MMA_TF32(d0[nt], d1[nt], d2[nt], d3[nt], a0l, a1l, a2l, a3l, b0h, b1h);
        }
    }
    __syncwarp();
    const int c0 = tid4 * 2;
    const int c1 = c0 + 1;
    #pragma unroll
    for (int nt = 0; nt < 8; nt++) {
        const int nbase = nt * 8;
        C_smem[group][nbase + c0]     = d0[nt];
        C_smem[group][nbase + c1]     = d1[nt];
        C_smem[group + 8][nbase + c0] = d2[nt];
        C_smem[group + 8][nbase + c1] = d3[nt];
    }
    __syncwarp();
#else
    float tmp[32];
    for (int idx = 0; idx < 32; idx++) {
        int elem = lane + idx * 32;
        int m = elem >> 6;
        int n = elem & 63;
        float acc = 0.0f;
        for (int k = 0; k < 64; k++) acc += A_smem[m][k] * M_gmem[n][k];
        tmp[idx] = acc;
    }
    __syncwarp();
    for (int idx = 0; idx < 32; idx++) {
        int elem = lane + idx * 32;
        C_smem[elem >> 6][elem & 63] = tmp[idx];
    }
    __syncwarp();
#endif
}

/* Reset kernel (1 thread per environment) */
__global__ static void cpde_reset_kernel(
    CPdeState* states, const CPdeOperators* ops, int count, uint32_t seed,
    float* obs_f32, __nv_bfloat16* obs_bf16)
{
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= count) return;
    uint32_t s_seed = seed ^ ((uint32_t)(idx + 1) * 0x9e3779b9u);
    if (s_seed == 0u) s_seed = 1u;
    cpde_reset(&states[idx], ops->task_id, s_seed);
    float ob[CPDE_OBS_SIZE];
    cpde_write_obs(&states[idx], ops->obs_scale, ob);
    if (obs_f32) {
        float* dst = obs_f32 + (size_t)idx * CPDE_OBS_SIZE;
        for (int k = 0; k < CPDE_OBS_SIZE; k++) dst[k] = ob[k];
    }
    if (obs_bf16) {
        __nv_bfloat162* dst2 = reinterpret_cast<__nv_bfloat162*>(obs_bf16 + (size_t)idx * CPDE_OBS_SIZE);
        for (int k = 0; k < CPDE_OBS_SIZE; k += 2) {
            dst2[k >> 1] = __floats2bfloat162_rn(ob[k], ob[k + 1]);
        }
    }
}

/* Fused Tensor Core PDE Step Kernel:
 *   Grid:  (count + 63) / 64 blocks
 *   Block: 128 threads (4 warps, 16 environments per warp)
 *   Shared memory (~38 KB):
 *     sR[64][68]          = 17,408 B  (exact spectral resolvent R)
 *     sB[64][8]           =  2,048 B  (actuator matrix B)
 *     sU[4][16][68]       = 17,408 B  (live PDE field U for 64 envs)
 *     sAux[4][16][68]     = 17,408 B  -> wait: 54 KB exceeds default 48 KB static SMEM!
 *   To stay <= 40 KB static SMEM (zero cudaFuncSetAttribute needed, 2 blocks/SM!):
 *     sR[64][68]          = 17,408 B
 *     sB[64][8]           =  2,048 B
 *     sU[4][16][68]       = 17,408 B  (main field)
 *     sBA[4][16][64] -> compute ba_i on the fly from sAct[4][16][8] (2,048 B) + sB[64][8] (8 FMAs!)
 *     Total static SMEM = 17408 + 2048 + 17408 + 2048 = 38,912 B (~38 KB)!!
 *   And for NS2D / Wave which need an extra [16][68] scratch per warp, use sScratch[4][16][68]
 *   only in a specialized template or keep CPDE_BLOCK_WARPS=2 (32 envs/block, 2x 8.7KB = 36KB)!
 *   Even better: CPDE_BLOCK_WARPS=2 (64 threads, 32 envs/block):
 *     sR[64][68]          = 17,408 B
 *     sB[64][8]           =  2,048 B
 *     sU[2][16][68]       =  8,704 B
 *     sAux[2][16][68]     =  8,704 B
 *     sAct[2][16][8]      =  1,024 B
 *     TOTAL = 37,888 B (< 38 KB!! Works on ALL tasks including 2D Navier-Stokes & Wave with 2 blocks/SM!)
 */
#define CPDE_TC_WARPS     2
#define CPDE_TC_THREADS   (CPDE_TC_WARPS * 32)       /* 64 threads/block */
#define CPDE_TC_ENVS      (CPDE_TC_WARPS * 16)       /* 32 envs/block */

__global__ __launch_bounds__(CPDE_TC_THREADS, 2)
static void cpde_step_tc_kernel(
    CPdeState* states,
    const CPdeOperators* ops,
    int count,
    const float* actions,
    float* rewards,
    float* terminals,
    float* obs_f32,
    __nv_bfloat16* obs_bf16,
    int auto_reset,
    /* Optional per-env PufferLib-style log accumulation (5 floats at offset 0, stride in floats) */
    float* log_buf,
    int log_stride)
{
    __shared__ float sR[CPDE_N][CPDE_SMEM_STRIDE];
    __shared__ float sB[CPDE_N][CPDE_ACT_DIM];
    __shared__ float sU[CPDE_TC_WARPS][16][CPDE_SMEM_STRIDE];
    __shared__ float sAux[CPDE_TC_WARPS][16][CPDE_SMEM_STRIDE];
    __shared__ float sAct[CPDE_TC_WARPS][16][CPDE_ACT_DIM];

    const int tid = threadIdx.x;
    const int warp = tid >> 5;
    const int lane = tid & 31;
    const int block_env_base = blockIdx.x * CPDE_TC_ENVS;
    const int warp_env_base  = block_env_base + warp * 16;

    /* 1. Cooperatively load residual resolvent dR = R - I [64][64] and B[64][8] into shared memory */
    for (int idx = tid; idx < CPDE_N * CPDE_N; idx += CPDE_TC_THREADS) {
        int r = idx >> 6;
        int c = idx & 63;
        sR[r][c] = __ldg(&ops->dR[r][c]);
    }
    for (int idx = tid; idx < CPDE_N * CPDE_ACT_DIM; idx += CPDE_TC_THREADS) {
        int r = idx >> 3;
        int c = idx & 7;
        sB[r][c] = __ldg(&ops->B[r][c]);
    }

    const int task_id   = ops->task_id;
    const int substeps  = ops->substeps;
    const float dt      = ops->dt;
    const float dx      = ops->dx;
    const float p1      = ops->p1;
    const float p2      = ops->p2;
    const float ctrl_c  = ops->ctrl_cost;
    const float obs_sc  = ops->obs_scale;

    /* 2. Load warp's 16 environments: U[16][64], V[16][64] (if Wave), and clamped actions[16][8] */
    for (int m = 0; m < 16; m++) {
        int env_id = warp_env_base + m;
        if (env_id < count) {
            const float* u_src = states[env_id].u;
            sU[warp][m][lane]      = u_src[lane];
            sU[warp][m][lane + 32] = u_src[lane + 32];
            if (task_id == CPDE_WAVE) {
                const float* v_src = states[env_id].v;
                sAux[warp][m][lane]      = v_src[lane];
                sAux[warp][m][lane + 32] = v_src[lane + 32];
            }
            if (lane < CPDE_ACT_DIM) {
                float a = cpde_clampf(actions[(size_t)env_id * CPDE_ACT_DIM + lane], -1.0f, 1.0f);
                sAct[warp][m][lane] = a;
                states[env_id].last_act[lane] = a;
            }
        } else {
            sU[warp][m][lane]      = 0.0f;
            sU[warp][m][lane + 32] = 0.0f;
            if (task_id == CPDE_WAVE) {
                sAux[warp][m][lane]      = 0.0f;
                sAux[warp][m][lane + 32] = 0.0f;
            }
            if (lane < CPDE_ACT_DIM) sAct[warp][m][lane] = 0.0f;
        }
    }
    __syncthreads();

    /* 3. Run all IMEX substeps on-chip using PTX Tensor Core MMA! */
    for (int sub = 0; sub < substeps; sub++) {
        if (task_id == CPDE_NAVIER_STOKES_2D) {
            /* 3a. Exact 2D Poisson solve via Tensor Cores: sAux = sU * P^T (psi = P * omega) */
            cpde_warp_gemm_16x64x64_gmemM(sAux[warp], sU[warp], ops->P, lane);

            /* 3b. Explicit advection + Kolmogorov forcing + control -> write rhs into sU (temp reg!) */
            for (int m = 0; m < 16; m++) {
                float ba0 = 0.0f, ba1 = 0.0f;
                #pragma unroll
                for (int a = 0; a < CPDE_ACT_DIM; a++) {
                    float act_a = sAct[warp][m][a];
                    ba0 += sB[lane][a] * act_a;
                    ba1 += sB[lane + 32][a] * act_a;
                }
                float r0 = cpde_explicit_rhs_point(task_id, lane,      sU[warp][m], sAux[warp][m], ba0, dt, dx, p1, p2);
                float r1 = cpde_explicit_rhs_point(task_id, lane + 32, sU[warp][m], sAux[warp][m], ba1, dt, dx, p1, p2);
                __syncwarp();
                sU[warp][m][lane]      = r0;
                sU[warp][m][lane + 32] = r1;
                __syncwarp();
            }

            /* 3c. Implicit viscous diffusion via Tensor Cores (residual FP32 + TF32 dR): sU = sU + sU * dR^T */
            cpde_warp_gemm_16x64x64<1>(sU[warp], sU[warp], sR, lane);

        } else if (task_id == CPDE_WAVE) {
            /* sU holds u[16][64], sAux holds v[16][64].
             * Wait: compute P*u into temporary registers? No, we need sAux for v!
             * First compute v_new = R * (v + P*u + dt*(-beta*sin(u) + B*a)).
             * Compute P*u using a warp loop? Or save v in registers (only 32 floats/thread? No, 16*2=32 floats/thread!).
             * YES!! Each thread holds its 2 grid points of v for all 16 envs in registers v0[16], v1[16]!
             * Wait: 32 regs is tiny! Then sAux is free to hold P*u from Tensor Core GEMM! */
            float v_lo[16], v_hi[16];
            #pragma unroll
            for (int m = 0; m < 16; m++) {
                v_lo[m] = sAux[warp][m][lane];
                v_hi[m] = sAux[warp][m][lane + 32];
            }
            __syncwarp();
            /* Tensor Core spectral Laplacian: sAux = sU * P^T (= dt * c^2 * D2 * u) */
            cpde_warp_gemm_16x64x64_gmemM(sAux[warp], sU[warp], ops->P, lane);
            /* Form v_rhs in sAux */
            for (int m = 0; m < 16; m++) {
                float ba0 = 0.0f, ba1 = 0.0f;
                #pragma unroll
                for (int a = 0; a < CPDE_ACT_DIM; a++) {
                    float act_a = sAct[warp][m][a];
                    ba0 += sB[lane][a] * act_a;
                    ba1 += sB[lane + 32][a] * act_a;
                }
                float rhs0 = v_lo[m] + cpde_explicit_rhs_point(task_id, lane,      sU[warp][m], sAux[warp][m], ba0, dt, dx, p1, p2);
                float rhs1 = v_hi[m] + cpde_explicit_rhs_point(task_id, lane + 32, sU[warp][m], sAux[warp][m], ba1, dt, dx, p1, p2);
                sAux[warp][m][lane]      = rhs0;
                sAux[warp][m][lane + 32] = rhs1;
            }
            __syncwarp();
            /* Tensor Core implicit velocity damping: sAux (v_new) = sAux + sAux * dR^T */
            cpde_warp_gemm_16x64x64<1>(sAux[warp], sAux[warp], sR, lane);
            /* Position update: u_new = u + dt * v_new */
            for (int m = 0; m < 16; m++) {
                sU[warp][m][lane]      += dt * sAux[warp][m][lane];
                sU[warp][m][lane + 32] += dt * sAux[warp][m][lane + 32];
            }
            __syncwarp();

        } else {
            /* All 1D IMEX PDEs (Burgers, KS, Allen-Cahn, Conv-Diff, Fisher-KPP, Ginzburg-Landau):
             * Compute explicit RHS from sU into sAux, then Tensor Core GEMM sU = sAux * R^T! */
            for (int m = 0; m < 16; m++) {
                float ba0 = 0.0f, ba1 = 0.0f;
                #pragma unroll
                for (int a = 0; a < CPDE_ACT_DIM; a++) {
                    float act_a = sAct[warp][m][a];
                    ba0 += sB[lane][a] * act_a;
                    ba1 += sB[lane + 32][a] * act_a;
                }
                sAux[warp][m][lane]      = cpde_explicit_rhs_point(task_id, lane,      sU[warp][m], NULL, ba0, dt, dx, p1, p2);
                sAux[warp][m][lane + 32] = cpde_explicit_rhs_point(task_id, lane + 32, sU[warp][m], NULL, ba1, dt, dx, p1, p2);
            }
            __syncwarp();
            cpde_warp_gemm_16x64x64<1>(sU[warp], sAux[warp], sR, lane);
        }
    }

    /* 4. Store updated fields back to global state, compute reward/done/reset, write obs.
     *    First, warp-coalesced store of U (and V for Wave) back to states[env_id]. */
    for (int m = 0; m < 16; m++) {
        int env_id = warp_env_base + m;
        if (env_id < count) {
            states[env_id].u[lane]      = sU[warp][m][lane];
            states[env_id].u[lane + 32] = sU[warp][m][lane + 32];
            if (task_id == CPDE_WAVE) {
                states[env_id].v[lane]      = sAux[warp][m][lane];
                states[env_id].v[lane + 32] = sAux[warp][m][lane + 32];
            }
        }
    }
    __syncwarp();

    /* 5. Lanes 0..15 each finalize 1 of the warp's 16 environments (reward, termination, reset, obs) */
    if (lane < 16) {
        int env_id = warp_env_base + lane;
        if (env_id < count) {
            CPdeState* st = &states[env_id];
            float mse = 0.0f;
            int diverged = 0;
            for (int i = 0; i < CPDE_N; i++) {
                float ui = sU[warp][lane][i];
                if (!(ui > -50.0f && ui < 50.0f)) { diverged = 1; break; }
                float d = ui - st->u_ref[i];
                mse += d * d;
            }
            mse *= (1.0f / (float)CPDE_N);
            if (task_id == CPDE_WAVE && !diverged) {
                float ve = 0.0f;
                for (int i = 0; i < CPDE_N; i++) {
                    float vi = sAux[warp][lane][i];
                    ve += vi * vi;
                }
                mse += 0.25f * ve * (1.0f / (float)CPDE_N);
            }
            float act_sq = 0.0f;
            for (int a = 0; a < CPDE_ACT_DIM; a++) {
                float ca = sAct[warp][lane][a];
                act_sq += ca * ca;
            }
            st->step += 1;
            st->last_mse = diverged ? 25.0f : mse;
            float ctrl_pen = ctrl_c * act_sq * (1.0f / (float)CPDE_ACT_DIM);
            float r = diverged ? -5.0f : (expf(-mse) - ctrl_pen);
            st->ep_return += r;

            int done = (diverged || st->step >= CPDE_MAX_STEPS) ? 1 : 0;
            if (rewards) rewards[env_id] = r;
            if (terminals) terminals[env_id] = (float)done;

            if (done) {
                if (log_buf) {
                    float* lg = log_buf + (size_t)env_id * (size_t)log_stride;
                    float perf = diverged ? 0.0f : expf(-mse);
                    lg[0] += perf;
                    lg[1] += st->ep_return;
                    lg[2] += st->ep_return;
                    lg[3] += (float)st->step;
                    lg[4] += 1.0f;
                }
                if (auto_reset) {
                    uint32_t next_seed = cpde_xorshift32(&st->rng);
                    cpde_reset(st, task_id, next_seed);
                }
            }

            /* Write 72-float observation (f32 and/or bf16x2) */
            if (obs_f32 || obs_bf16) {
                float ob[CPDE_OBS_SIZE];
                cpde_write_obs(st, obs_sc, ob);
                if (obs_f32) {
                    float* dst = obs_f32 + (size_t)env_id * CPDE_OBS_SIZE;
                    for (int k = 0; k < CPDE_OBS_SIZE; k++) dst[k] = ob[k];
                }
                if (obs_bf16) {
                    __nv_bfloat162* dst2 = reinterpret_cast<__nv_bfloat162*>(obs_bf16 + (size_t)env_id * CPDE_OBS_SIZE);
                    for (int k = 0; k < CPDE_OBS_SIZE; k += 2) {
                        dst2[k >> 1] = __floats2bfloat162_rn(ob[k], ob[k + 1]);
                    }
                }
            }
        }
    }
}

#endif /* CPDE_GPU_CUH */
