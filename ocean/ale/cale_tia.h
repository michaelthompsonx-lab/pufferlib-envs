#ifndef CALE_TIA_H
#define CALE_TIA_H

#include "cale_types.h"
#include "cale_pia.h"

#define CALE_HBLANK 68

typedef struct CAleBits160 {
    uint64_t w0; /* pixels 0..63 */
    uint64_t w1; /* pixels 64..127 */
    uint64_t w2; /* pixels 128..159 (low 32 bits only) */
} CAleBits160;

/* Optional host-only tables for pixel framebuffer rendering (puf_render).
 * The headless collision engine uses ZERO lookup tables (pure register bitmath)
 * so it runs cleanly in GPU registers with zero L1/L2 cache pressure!
 */
typedef struct CAleTiaTables {
    int        initialized;
    uint16_t   collision_table[64];
    uint8_t    priority_encoder[2][256];
    uint8_t    ball_mask[4][160];
    uint8_t    missile_mask[8][4][160];
    uint8_t    player_mask[2][8][160];
    uint32_t   playfield_mask[2][160];
} CAleTiaTables;

static CAleTiaTables g_cale_tia;

/* Tiny read-only TIA timing tables (host + GPU __constant__ with zero warnings) */
#define CALE_POKE_DELAY_INIT { \
    0,  1,  0,  0,  8,  8,  0,  0,  0,  0,  0,  1,  1, -1, -1, -1, \
    0,  0,  8,  8,  0,  0,  0,  0,  0,  0,  0,  1,  1,  0,  0,  0, \
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, \
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0  \
}
static const int16_t H_CALE_POKE_DELAY[64] = CALE_POKE_DELAY_INIT;
#if defined(__CUDACC__) && defined(CALE_GPU_BUILD)
__device__ __constant__ static const int16_t D_CALE_POKE_DELAY[64] = CALE_POKE_DELAY_INIT;
#endif

#define CALE_HMOVE_BLANK_INIT { \
    1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1, \
    1,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0, \
    0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0, \
    0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,1 \
}
static const uint8_t H_CALE_HMOVE_BLANK[76] = CALE_HMOVE_BLANK_INIT;
#if defined(__CUDACC__) && defined(CALE_GPU_BUILD)
__device__ __constant__ static const uint8_t D_CALE_HMOVE_BLANK[76] = CALE_HMOVE_BLANK_INIT;
#endif

#define CALE_MOTION_TABLE_INIT { \
    { 0,-1,-2,-3,-4,-5,-6,-7, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-4,-5,-6,-7, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-4,-5,-6,-7, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-4,-5,-6,-7, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-4,-5,-6,-6, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-4,-5,-5,-5, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-4,-5,-5,-5, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-4,-4,-4,-4, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-3,-3,-3,-3,-3, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-2,-2,-2,-2,-2, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-2,-2,-2,-2,-2,-2, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0,-1,-1,-1,-1,-1,-1,-1, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 0, 0, 0, 0, 0, 0, 0, 0, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 1, 1, 1, 1, 1, 1, 1, 1, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 1, 1, 1, 1, 1, 1, 1, 1, 8, 7, 6, 5, 4, 3, 2, 1}, \
    { 2, 2, 2, 2, 2, 2, 2, 2, 8, 7, 6, 5, 4, 3, 2, 2}, \
    { 3, 3, 3, 3, 3, 3, 3, 3, 8, 7, 6, 5, 4, 3, 3, 3}, \
    { 4, 4, 4, 4, 4, 4, 4, 4, 8, 7, 6, 5, 4, 4, 4, 4}, \
    { 4, 4, 4, 4, 4, 4, 4, 4, 8, 7, 6, 5, 4, 4, 4, 4}, \
    { 5, 5, 5, 5, 5, 5, 5, 5, 8, 7, 6, 5, 5, 5, 5, 5}, \
    { 6, 6, 6, 6, 6, 6, 6, 6, 8, 7, 6, 6, 6, 6, 6, 6}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}, \
    { 0, 0, 0, 0, 0, 0, 0,-1, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0, 0, 0, 0, 0, 0,-1,-2, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0, 0, 0, 0, 0,-1,-2,-3, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0, 0, 0, 0, 0,-1,-2,-3, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0, 0, 0, 0,-1,-2,-3,-4, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0, 0, 0,-1,-2,-3,-4,-5, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0, 0,-1,-2,-3,-4,-5,-6, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0, 0,-1,-2,-3,-4,-5,-6, 0, 0, 0, 0, 0, 0, 0, 0}, \
    { 0,-1,-2,-3,-4,-5,-6,-7, 0, 0, 0, 0, 0, 0, 0, 0}, \
    {-1,-2,-3,-4,-5,-6,-7,-8, 0, 0, 0, 0, 0, 0, 0, 0}, \
    {-2,-3,-4,-5,-6,-7,-8,-9, 0, 0, 0, 0, 0, 0, 0,-1}, \
    {-2,-3,-4,-5,-6,-7,-8,-9, 0, 0, 0, 0, 0, 0, 0,-1}, \
    {-3,-4,-5,-6,-7,-8,-9,-10,0, 0, 0, 0, 0, 0,-1,-2}, \
    {-4,-5,-6,-7,-8,-9,-10,-11,0,0, 0, 0, 0,-1,-2,-3}, \
    {-5,-6,-7,-8,-9,-10,-11,-12,0,0,0, 0,-1,-2,-3,-4}, \
    {-5,-6,-7,-8,-9,-10,-11,-12,0,0,0, 0,-1,-2,-3,-4}, \
    {-6,-7,-8,-9,-10,-11,-12,-13,0,0,0,-1,-2,-3,-4,-5}, \
    {-7,-8,-9,-10,-11,-12,-13,-14,0,0,-1,-2,-3,-4,-5,-6}, \
    {-8,-9,-10,-11,-12,-13,-14,-15,0,-1,-2,-3,-4,-5,-6,-7}, \
    {-8,-9,-10,-11,-12,-13,-14,-15,0,-1,-2,-3,-4,-5,-6,-7}, \
    { 0,-1,-2,-3,-4,-5,-6,-7, 8, 7, 6, 5, 4, 3, 2, 1}  \
}
static const int8_t H_CALE_MOTION_TABLE[76][16] = CALE_MOTION_TABLE_INIT;
#if defined(__CUDACC__) && defined(CALE_GPU_BUILD)
__device__ __constant__ static const int8_t D_CALE_MOTION_TABLE[76][16] = CALE_MOTION_TABLE_INIT;
#endif

static inline CALE_HD int16_t cale_get_poke_delay(uint16_t a) {
#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
    return D_CALE_POKE_DELAY[a];
#else
    return H_CALE_POKE_DELAY[a];
#endif
}
static inline CALE_HD uint8_t cale_get_hmove_blank(int32_t x) {
#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
    return D_CALE_HMOVE_BLANK[x];
#else
    return H_CALE_HMOVE_BLANK[x];
#endif
}
static inline CALE_HD int8_t cale_get_motion(int32_t x, uint8_t hm) {
#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
    return D_CALE_MOTION_TABLE[x][hm];
#else
    return H_CALE_MOTION_TABLE[x][hm];
#endif
}

/* ---------- Zero-table register bitmath helpers (CPU + CUDA __device__) ---------- */
static inline CALE_HD uint8_t cale_reflect8(uint8_t b) {
#ifdef __CUDA_ARCH__
    return (uint8_t)(__brev((uint32_t)b) >> 24);
#else
    uint32_t x = b;
    x = ((x & 0x55u) << 1) | ((x & 0xAAu) >> 1);
    x = ((x & 0x33u) << 2) | ((x & 0xCCu) >> 2);
    return (uint8_t)((x << 4) | (x >> 4));
#endif
}

static inline CALE_HD uint32_t cale_expand4(uint8_t b) {
    uint32_t x = b;
    x = (x | (x << 12)) & 0x000F000Fu;
    x = (x | (x <<  6)) & 0x03030303u;
    x = (x | (x <<  3)) & 0x11111111u;
    return x * 0x0Fu;
}

static inline CALE_HD uint32_t cale_expand2(uint8_t b) {
    uint32_t x = b;
    x = (x | (x << 4)) & 0x0F0Fu;
    x = (x | (x << 2)) & 0x3333u;
    x = (x | (x << 1)) & 0x5555u;
    return x | (x << 1);
}

/* Rotate a 160-bit mask whose bits are only in [0..71] (lo, hi) left by pos in [0..159] mod 160. */
static inline CALE_HD CAleBits160 cale_bits160_rot_p(uint64_t lo, uint64_t hi, int pos) {
    CAleBits160 r;
    if (pos == 0) {
        r.w0 = lo;
        r.w1 = hi;
        r.w2 = 0;
        return r;
    }
    if (pos < 64) {
        r.w0 = lo << pos;
        r.w1 = (lo >> (64 - pos)) | (hi << pos);
        r.w2 = (hi >> (64 - pos)) & UINT64_C(0xFFFFFFFF);
    } else if (pos < 128) {
        int s = pos - 64;
        uint64_t w1 = lo << s;
        uint64_t w2_full = (s == 0 ? 0 : (lo >> (64 - s))) | (hi << s);
        r.w1 = w1;
        r.w2 = w2_full & UINT64_C(0xFFFFFFFF);
        uint64_t wrap = (w2_full >> 32) | (s == 0 ? 0 : ((hi >> (64 - s)) << 32));
        r.w0 = wrap;
    } else {
        int s = pos - 128;
        uint64_t w2_full = lo << s;
        r.w2 = w2_full & UINT64_C(0xFFFFFFFF);
        int sh = 32 - s;
        r.w0 = (lo >> sh) | (hi << (64 - sh));
        r.w1 = (hi >> sh);
    }
    return r;
}

static inline CALE_HD CAleBits160 cale_bits160_range(int hpos, int count) {
    CAleBits160 m = {0, 0, 0};
    int end = hpos + count;
    if (hpos < 64) {
        int e0 = end < 64 ? end : 64;
        int n = e0 - hpos;
        uint64_t ones = (n >= 64) ? ~UINT64_C(0) : ((UINT64_C(1) << n) - 1u);
        m.w0 = ones << hpos;
    }
    if (end > 64 && hpos < 128) {
        int s1 = hpos > 64 ? hpos - 64 : 0;
        int e1 = end < 128 ? end - 64 : 64;
        int n = e1 - s1;
        uint64_t ones = (n >= 64) ? ~UINT64_C(0) : ((UINT64_C(1) << n) - 1u);
        m.w1 = ones << s1;
    }
    if (end > 128) {
        int s2 = hpos > 128 ? hpos - 128 : 0;
        int e2 = end < 160 ? end - 128 : 32;
        int n = e2 - s2;
        uint64_t ones = (n >= 32) ? UINT64_C(0xFFFFFFFF) : ((UINT64_C(1) << n) - 1u);
        m.w2 = ones << s2;
    }
    return m;
}

static inline CALE_HD CAleBits160 cale_bits160_and(CAleBits160 a, CAleBits160 b) {
    CAleBits160 r = {a.w0 & b.w0, a.w1 & b.w1, a.w2 & b.w2};
    return r;
}

static inline CALE_HD int cale_bits160_overlaps(CAleBits160 a, CAleBits160 b) {
    return ((a.w0 & b.w0) | (a.w1 & b.w1) | (a.w2 & b.w2)) != 0;
}

/* Zero-table 160-bit playfield bitmap */
static inline CALE_HD CAleBits160 cale_pf_bits(uint32_t pf, int reflect) {
    uint8_t b0 = (uint8_t)(pf & 0x0Fu);
    uint8_t b1 = cale_reflect8((uint8_t)((pf >> 4) & 0xFFu));
    uint8_t b2 = (uint8_t)((pf >> 12) & 0xFFu);

    uint64_t e0 = (uint64_t)cale_expand4(b0);
    uint64_t e1 = (uint64_t)cale_expand4(b1);
    uint64_t e2 = (uint64_t)cale_expand4(b2);

    uint64_t left_lo = e0 | (e1 << 16) | (e2 << 48);
    uint64_t left_hi = e2 >> 16;

    uint64_t right_lo, right_hi;
    if (!reflect) {
        right_lo = left_lo;
        right_hi = left_hi;
    } else {
        uint64_t r0 = (uint64_t)cale_expand4(cale_reflect8(b2));
        uint64_t r1 = (uint64_t)cale_expand4((uint8_t)((pf >> 4) & 0xFFu));
        uint64_t r2 = (uint64_t)cale_expand4((uint8_t)(cale_reflect8(b0) >> 4));
        right_lo = r0 | (r1 << 32);
        right_hi = r2;
    }

    CAleBits160 r;
    r.w0 = left_lo;
    r.w1 = left_hi | (right_lo << 16);
    r.w2 = ((right_lo >> 48) | (right_hi << 16)) & UINT64_C(0xFFFFFFFF);
    return r;
}

/* Zero-table 160-bit ball bitmap */
static inline CALE_HD CAleBits160 cale_bl_bits(int size, int pos) {
    uint64_t lo = (UINT64_C(1) << (1u << size)) - 1u;
    return cale_bits160_rot_p(lo, 0, pos);
}

/* Zero-table 160-bit missile bitmap */
static inline CALE_HD CAleBits160 cale_m_bits(int num, int size, int pos) {
    uint64_t w = (UINT64_C(1) << (1u << size)) - 1u;
    uint64_t lo = w, hi = 0;
    if (num == 1 || num == 3) lo |= (w << 16);
    if (num == 2 || num == 3 || num == 6) lo |= (w << 32);
    if (num == 4 || num == 6) hi = w;
    return cale_bits160_rot_p(lo, hi, pos);
}

/* Zero-table 160-bit player bitmap (exact match to Stella ourPlayerMaskTable) */
static inline CALE_HD CAleBits160 cale_p_bits(int skip, int mode, uint8_t grp, int pos) {
    uint64_t rev = (uint64_t)cale_reflect8(grp);
    uint64_t lo = 0, hi = 0;
    if (mode == 5) {
        if (!skip) lo = ((uint64_t)cale_expand2((uint8_t)rev)) << 1;
    } else if (mode == 7) {
        if (!skip) lo = ((uint64_t)cale_expand4((uint8_t)rev)) << 1;
    } else {
        if (!skip) lo = rev;
        if (mode == 1 || mode == 3) lo |= (rev << 16);
        if (mode == 2 || mode == 3 || mode == 6) lo |= (rev << 32);
        if (mode == 4 || mode == 6) hi = rev;
    }
    return cale_bits160_rot_p(lo, hi, pos);
}

/* Zero-table exact match to Stella ourPlayerPositionResetWhenTable[mode][oldx][newx] */
static inline CALE_HD int8_t cale_player_reset_when(int mode, int oldx, int newx) {
    int dx = newx - oldx;
    if (dx < 0) dx += 160;
    if (dx < 4) return -1;
    if (mode == 5) return (dx < 20) ? 1 : 0;
    if (mode == 7) return (dx < 36) ? 1 : 0;
    if (dx < 12) return 1;
    if (mode == 1 || mode == 3) {
        if (dx >= 16 && dx < 20) return -1;
        if (dx >= 20 && dx < 28) return 1;
    }
    if (mode == 2 || mode == 3 || mode == 6) {
        if (dx >= 32 && dx < 36) return -1;
        if (dx >= 36 && dx < 44) return 1;
    }
    if (mode == 4 || mode == 6) {
        if (dx >= 64 && dx < 68) return -1;
        if (dx >= 68 && dx < 76) return 1;
    }
    return 0;
}

static inline void cale_tia_init_tables(void) {
    if (g_cale_tia.initialized) return;

    for (int i = 0; i < 64; i++) {
        uint16_t c = 0;
        if ((i & CALE_BIT_M0) && (i & CALE_BIT_P1)) c |= 0x0001;
        if ((i & CALE_BIT_M0) && (i & CALE_BIT_P0)) c |= 0x0002;
        if ((i & CALE_BIT_M1) && (i & CALE_BIT_P0)) c |= 0x0004;
        if ((i & CALE_BIT_M1) && (i & CALE_BIT_P1)) c |= 0x0008;
        if ((i & CALE_BIT_P0) && (i & CALE_BIT_PF)) c |= 0x0010;
        if ((i & CALE_BIT_P0) && (i & CALE_BIT_BL)) c |= 0x0020;
        if ((i & CALE_BIT_P1) && (i & CALE_BIT_PF)) c |= 0x0040;
        if ((i & CALE_BIT_P1) && (i & CALE_BIT_BL)) c |= 0x0080;
        if ((i & CALE_BIT_M0) && (i & CALE_BIT_PF)) c |= 0x0100;
        if ((i & CALE_BIT_M0) && (i & CALE_BIT_BL)) c |= 0x0200;
        if ((i & CALE_BIT_M1) && (i & CALE_BIT_PF)) c |= 0x0400;
        if ((i & CALE_BIT_M1) && (i & CALE_BIT_BL)) c |= 0x0800;
        if ((i & CALE_BIT_BL) && (i & CALE_BIT_PF)) c |= 0x1000;
        if ((i & CALE_BIT_P0) && (i & CALE_BIT_P1)) c |= 0x2000;
        if ((i & CALE_BIT_M0) && (i & CALE_BIT_M1)) c |= 0x4000;
        g_cale_tia.collision_table[i] = c;
    }

    for (int x = 0; x < 2; x++) {
        for (int en = 0; en < 256; en++) {
            uint8_t col = 0;
            if (en & CALE_BIT_PRIORITY) {
                if (en & (CALE_BIT_P1 | CALE_BIT_M1)) col = 3;
                if (en & (CALE_BIT_P0 | CALE_BIT_M0)) col = 2;
                if (en & CALE_BIT_BL) col = 1;
                if (en & CALE_BIT_PF) col = 1;
            } else {
                if (en & CALE_BIT_BL) col = 1;
                if (en & CALE_BIT_PF) col = (en & CALE_BIT_SCORE) ? (x == 0 ? 2 : 3) : 1;
                if (en & (CALE_BIT_P1 | CALE_BIT_M1)) col = (col != 2) ? 3 : 2;
                if (en & (CALE_BIT_P0 | CALE_BIT_M0)) col = 2;
            }
            g_cale_tia.priority_encoder[x][en] = col;
        }
    }

    for (int x = 0; x < 160; x++) {
        if (x < 16)       g_cale_tia.playfield_mask[0][x] = 0x00001u << (x / 4);
        else if (x < 48)  g_cale_tia.playfield_mask[0][x] = 0x00800u >> ((x - 16) / 4);
        else if (x < 80)  g_cale_tia.playfield_mask[0][x] = 0x01000u << ((x - 48) / 4);
        else if (x < 96)  g_cale_tia.playfield_mask[0][x] = 0x00001u << ((x - 80) / 4);
        else if (x < 128) g_cale_tia.playfield_mask[0][x] = 0x00800u >> ((x - 96) / 4);
        else              g_cale_tia.playfield_mask[0][x] = 0x01000u << ((x - 128) / 4);

        if (x < 16)       g_cale_tia.playfield_mask[1][x] = 0x00001u << (x / 4);
        else if (x < 48)  g_cale_tia.playfield_mask[1][x] = 0x00800u >> ((x - 16) / 4);
        else if (x < 80)  g_cale_tia.playfield_mask[1][x] = 0x01000u << ((x - 48) / 4);
        else if (x < 112) g_cale_tia.playfield_mask[1][x] = 0x80000u >> ((x - 80) / 4);
        else if (x < 144) g_cale_tia.playfield_mask[1][x] = 0x00010u << ((x - 112) / 4);
        else              g_cale_tia.playfield_mask[1][x] = 0x00008u >> ((x - 144) / 4);
    }

    memset(g_cale_tia.ball_mask, 0, sizeof(g_cale_tia.ball_mask));
    for (int sz = 0; sz < 4; sz++) {
        for (int x = 0; x < (1 << sz); x++) g_cale_tia.ball_mask[sz][x] = 1;
    }

    memset(g_cale_tia.missile_mask, 0, sizeof(g_cale_tia.missile_mask));
    for (int num = 0; num < 8; num++) {
        for (int sz = 0; sz < 4; sz++) {
            int w = 1 << sz;
            for (int x = 0; x < 160 + 72; x++) {
                int on = 0;
                if (num == 0 || num == 5 || num == 7) on = (x < w);
                else if (num == 1) on = (x < w) || (x >= 16 && x < 16 + w);
                else if (num == 2) on = (x < w) || (x >= 32 && x < 32 + w);
                else if (num == 3) on = (x < w) || (x >= 16 && x < 16 + w) || (x >= 32 && x < 32 + w);
                else if (num == 4) on = (x < w) || (x >= 64 && x < 64 + w);
                else if (num == 6) on = (x < w) || (x >= 32 && x < 32 + w) || (x >= 64 && x < 64 + w);
                if (on) g_cale_tia.missile_mask[num][sz][x % 160] = 1;
            }
        }
    }

    memset(g_cale_tia.player_mask, 0, sizeof(g_cale_tia.player_mask));
    for (int en = 0; en < 2; en++) {
        for (int mode = 0; mode < 8; mode++) {
            for (int x = 0; x < 160 + 72; x++) {
                uint8_t m = 0;
                if (mode == 0) { if (en == 0 && x < 8) m = (uint8_t)(0x80 >> x); }
                else if (mode == 1) { if (en == 0 && x < 8) m = (uint8_t)(0x80 >> x); else if (x >= 16 && x < 24) m = (uint8_t)(0x80 >> (x - 16)); }
                else if (mode == 2) { if (en == 0 && x < 8) m = (uint8_t)(0x80 >> x); else if (x >= 32 && x < 40) m = (uint8_t)(0x80 >> (x - 32)); }
                else if (mode == 3) { if (en == 0 && x < 8) m = (uint8_t)(0x80 >> x); else if (x >= 16 && x < 24) m = (uint8_t)(0x80 >> (x - 16)); else if (x >= 32 && x < 40) m = (uint8_t)(0x80 >> (x - 32)); }
                else if (mode == 4) { if (en == 0 && x < 8) m = (uint8_t)(0x80 >> x); else if (x >= 64 && x < 72) m = (uint8_t)(0x80 >> (x - 64)); }
                else if (mode == 5) { if (en == 0 && x > 0 && x <= 16) m = (uint8_t)(0x80 >> ((x - 1) / 2)); }
                else if (mode == 6) { if (en == 0 && x < 8) m = (uint8_t)(0x80 >> x); else if (x >= 32 && x < 40) m = (uint8_t)(0x80 >> (x - 32)); else if (x >= 64 && x < 72) m = (uint8_t)(0x80 >> (x - 64)); }
                else if (mode == 7) { if (en == 0 && x > 0 && x <= 32) m = (uint8_t)(0x80 >> ((x - 1) / 4)); }
                if (m) g_cale_tia.player_mask[en][mode][x % 160] = m;
            }
        }
    }
    g_cale_tia.initialized = 1;
}

static inline CALE_HD void cale_tia_reset(CAleState *s, const CAleRom *rom) {
    CAleTia *t = &s->tia;
    memset(t, 0, sizeof(*t));
    t->allow_hmove_blanks = rom->allow_hmove_blanks;
    if (rom->is_pal) {
        t->color_loss_enabled = 1;
        t->max_scanlines = 342;
    } else {
        t->color_loss_enabled = 0;
        t->max_scanlines = 290;
    }
    t->start_display_offset = 228 * (int32_t)rom->ystart;
    t->stop_display_offset = t->start_display_offset + 228 * (int32_t)rom->height;
    t->clock_when_frame_started = (int32_t)(s->sys_cycles * 3u);
    t->clock_start_display = t->clock_when_frame_started + t->start_display_offset;
    t->clock_stop_display = t->clock_when_frame_started + t->stop_display_offset;
    t->clock_at_last_update = t->clock_when_frame_started;
    t->clocks_to_end_of_scanline = 228;
    t->vsync_finish_clock = 0x7FFFFFFF;
}

static inline CALE_HD void cale_tia_cycles_reset(CAleState *s) {
    CAleTia *t = &s->tia;
    int32_t cycles = (int32_t)s->sys_cycles;
    int32_t clocks = cycles * 3;
    t->dump_disabled_cycle -= cycles;
    t->clock_when_frame_started -= clocks;
    t->clock_start_display -= clocks;
    t->clock_stop_display -= clocks;
    t->clock_at_last_update -= clocks;
    t->vsync_finish_clock -= clocks;
    t->last_hmove_clock -= clocks;
}

static inline CALE_HD void cale_tia_start_frame(CAleState *s, const CAleRom *rom) {
    CAleTia *t = &s->tia;
    uint32_t clocks = (uint32_t)(((int32_t)(s->sys_cycles * 3u) - t->clock_when_frame_started) % 228);

    cale_pia_cycles_reset(s);
    cale_tia_cycles_reset(s);
    cale_cart_cycles_reset(s, rom);
    s->sys_cycles = 0;

    t->clock_when_frame_started = -(int32_t)clocks;
    t->clock_start_display = t->clock_when_frame_started + t->start_display_offset;
    t->clock_stop_display = t->clock_when_frame_started + t->stop_display_offset;
    t->clock_at_last_update = t->clock_start_display;
    t->clocks_to_end_of_scanline = 228;
    t->frame_pixel_offset = 0;

    if (t->color_loss_enabled) {
        if (t->scanline_count_last_frame & 1) {
            for (int i = 0; i < 4; i++) t->color[i] |= 0x01;
        } else {
            for (int i = 0; i < 4; i++) t->color[i] &= 0xFE;
        }
    }
}

/* Zero-table SWAR collision update (runs identically on CPU & CUDA GPU!) */
static CALE_NOINLINE CALE_HD void cale_tia_scanline_collisions(CAleTia *t, int clocks, int hpos) {
    if (t->vblank & 0x02) return;
    uint8_t en = t->enabled_objects;
    if ((en & (uint8_t)(en - 1u)) == 0) return;

    CAleBits160 rmask = cale_bits160_range(hpos, clocks);
    CAleBits160 pf = {0,0,0}, bl = {0,0,0}, p0 = {0,0,0}, p1 = {0,0,0}, m0 = {0,0,0}, m1 = {0,0,0};

    if (en & CALE_BIT_PF) pf = cale_bits160_and(cale_pf_bits(t->pf, t->pf_reflect_cur), rmask);
    if (en & CALE_BIT_BL) bl = cale_bits160_and(cale_bl_bits((t->ctrlpf >> 4) & 3, t->pos_bl), rmask);
    if (en & CALE_BIT_P0) p0 = cale_bits160_and(cale_p_bits(t->p0_skip_first, t->nusiz0 & 7, t->cur_grp0, t->pos_p0), rmask);
    if (en & CALE_BIT_P1) p1 = cale_bits160_and(cale_p_bits(t->p1_skip_first, t->nusiz1 & 7, t->cur_grp1, t->pos_p1), rmask);
    if (en & CALE_BIT_M0) {
        if (t->m0_mode == 2) {
            en &= (uint8_t)~CALE_BIT_M0;
        } else {
            int msz = ((t->nusiz0 >> 4) & 3) | (t->m0_mode == 1 ? 1 : 0);
            m0 = cale_bits160_and(cale_m_bits(t->nusiz0 & 7, msz, t->pos_m0), rmask);
        }
    }
    if (en & CALE_BIT_M1) {
        m1 = cale_bits160_and(cale_m_bits(t->nusiz1 & 7, (t->nusiz1 >> 4) & 3, t->pos_m1), rmask);
    }

    uint16_t col = t->collision;
    if (en & CALE_BIT_M0) {
        if ((en & CALE_BIT_P1) && cale_bits160_overlaps(m0, p1)) col |= 0x0001;
        if ((en & CALE_BIT_P0) && cale_bits160_overlaps(m0, p0)) col |= 0x0002;
        if ((en & CALE_BIT_PF) && cale_bits160_overlaps(m0, pf)) col |= 0x0100;
        if ((en & CALE_BIT_BL) && cale_bits160_overlaps(m0, bl)) col |= 0x0200;
        if ((en & CALE_BIT_M1) && cale_bits160_overlaps(m0, m1)) col |= 0x4000;
    }
    if (en & CALE_BIT_M1) {
        if ((en & CALE_BIT_P0) && cale_bits160_overlaps(m1, p0)) col |= 0x0004;
        if ((en & CALE_BIT_P1) && cale_bits160_overlaps(m1, p1)) col |= 0x0008;
        if ((en & CALE_BIT_PF) && cale_bits160_overlaps(m1, pf)) col |= 0x0400;
        if ((en & CALE_BIT_BL) && cale_bits160_overlaps(m1, bl)) col |= 0x0800;
    }
    if (en & CALE_BIT_P0) {
        if ((en & CALE_BIT_PF) && cale_bits160_overlaps(p0, pf)) col |= 0x0010;
        if ((en & CALE_BIT_BL) && cale_bits160_overlaps(p0, bl)) col |= 0x0020;
        if ((en & CALE_BIT_P1) && cale_bits160_overlaps(p0, p1)) col |= 0x2000;
    }
    if (en & CALE_BIT_P1) {
        if ((en & CALE_BIT_PF) && cale_bits160_overlaps(p1, pf)) col |= 0x0040;
        if ((en & CALE_BIT_BL) && cale_bits160_overlaps(p1, bl)) col |= 0x0080;
    }
    if ((en & (CALE_BIT_BL | CALE_BIT_PF)) == (CALE_BIT_BL | CALE_BIT_PF)) {
        if (cale_bits160_overlaps(bl, pf)) col |= 0x1000;
    }
    t->collision = col;
}

#ifndef __CUDA_ARCH__
static inline void cale_tia_scanline_render(CAleTia *t, uint8_t *fb, int clocks, int hpos) {
    uint8_t *dst = fb + t->frame_pixel_offset;
    if (t->vblank & 0x02) {
        memset(dst, 0, (size_t)clocks);
        t->frame_pixel_offset += clocks;
        return;
    }
    const uint32_t *pfm = g_cale_tia.playfield_mask[t->pf_reflect_cur];
    const uint8_t  *blm = g_cale_tia.ball_mask[(t->ctrlpf >> 4) & 3];
    const uint8_t  *p0m = g_cale_tia.player_mask[t->p0_skip_first][t->nusiz0 & 7];
    const uint8_t  *p1m = g_cale_tia.player_mask[t->p1_skip_first][t->nusiz1 & 7];
    int m0sz = ((t->nusiz0 >> 4) & 3) | (t->m0_mode == 1 ? 1 : 0);
    const uint8_t  *m0m = g_cale_tia.missile_mask[t->nusiz0 & 7][m0sz];
    const uint8_t  *m1m = g_cale_tia.missile_mask[t->nusiz1 & 7][(t->nusiz1 >> 4) & 3];

    for (int i = 0; i < clocks; i++, hpos++) {
        uint8_t en = (t->pf & pfm[hpos]) ? CALE_BIT_PF : 0;
        if ((t->enabled_objects & CALE_BIT_BL) && blm[(hpos - t->pos_bl + 160) % 160]) en |= CALE_BIT_BL;
        if (t->cur_grp1 & p1m[(hpos - t->pos_p1 + 160) % 160]) en |= CALE_BIT_P1;
        if ((t->enabled_objects & CALE_BIT_M1) && m1m[(hpos - t->pos_m1 + 160) % 160]) en |= CALE_BIT_M1;
        if (t->cur_grp0 & p0m[(hpos - t->pos_p0 + 160) % 160]) en |= CALE_BIT_P0;
        if ((t->enabled_objects & CALE_BIT_M0) && t->m0_mode != 2 && m0m[(hpos - t->pos_m0 + 160) % 160]) en |= CALE_BIT_M0;

        t->collision |= g_cale_tia.collision_table[en];
        dst[i] = t->color[g_cale_tia.priority_encoder[hpos < 80 ? 0 : 1][en | t->pf_prio_score]];
    }
    t->frame_pixel_offset += clocks;
}
#endif

static CALE_NOINLINE CALE_HD void cale_tia_update_frame(CAleState *s, int32_t clock, uint8_t *fb) {
    CAleTia *t = &s->tia;
    if (clock < t->clock_start_display ||
        t->clock_at_last_update >= t->clock_stop_display ||
        t->clock_at_last_update >= clock) {
        return;
    }
    if (clock > t->clock_stop_display) clock = t->clock_stop_display;

    /* Fast-path O(1) skip when headless, no collision possible (vblank or <2 enabled objects) */
    if (fb == NULL && ((t->vblank & 0x02) || (t->enabled_objects & (uint8_t)(t->enabled_objects - 1u)) == 0) &&
        !t->m0_cosmic_ark_enabled) {
        int32_t diff = clock - t->clock_at_last_update;
        if (diff <= t->clocks_to_end_of_scanline) {
            t->clocks_to_end_of_scanline -= diff;
        } else {
            int32_t over = diff - t->clocks_to_end_of_scanline;
            int32_t rem = (int32_t)((uint32_t)over % 228u);
            t->clocks_to_end_of_scanline = (rem == 0) ? 0 : (228 - rem);
            t->pf_reflect_cur = t->ctrlpf & 0x01;
            t->p0_skip_first = 0;
            t->p1_skip_first = 0;
            t->hmove_blank_enabled = 0;
        }
        t->clock_at_last_update = clock;
        return;
    }

    do {
        int32_t clocks_to_update;
        int32_t clocks_from_start = 228 - t->clocks_to_end_of_scanline;

        if (clock > (t->clock_at_last_update + t->clocks_to_end_of_scanline)) {
            clocks_to_update = t->clocks_to_end_of_scanline;
            t->clocks_to_end_of_scanline = 228;
            t->clock_at_last_update += clocks_to_update;
        } else {
            clocks_to_update = clock - t->clock_at_last_update;
            t->clocks_to_end_of_scanline -= clocks_to_update;
            t->clock_at_last_update = clock;
        }

        if (clocks_from_start < CALE_HBLANK) {
            int32_t skip = CALE_HBLANK - clocks_from_start;
            if (skip > clocks_to_update) skip = clocks_to_update;
            clocks_from_start += skip;
            clocks_to_update -= skip;
        }

#ifndef __CUDA_ARCH__
        int32_t old_off = t->frame_pixel_offset;
#endif
        if (clocks_to_update != 0) {
#ifdef __CUDA_ARCH__
            cale_tia_scanline_collisions(t, clocks_to_update, clocks_from_start - CALE_HBLANK);
#else
            if (fb == NULL) {
                cale_tia_scanline_collisions(t, clocks_to_update, clocks_from_start - CALE_HBLANK);
            } else {
                cale_tia_scanline_render(t, fb, clocks_to_update, clocks_from_start - CALE_HBLANK);
            }
#endif
        }

        if (t->hmove_blank_enabled && clocks_from_start < (CALE_HBLANK + 8)) {
#ifndef __CUDA_ARCH__
            if (fb != NULL) {
                int blanks = (CALE_HBLANK + 8) - clocks_from_start;
                memset(fb + old_off, 0, (size_t)blanks);
            }
#endif
            if ((clocks_to_update + clocks_from_start) >= (CALE_HBLANK + 8)) {
                t->hmove_blank_enabled = 0;
            }
        }

        if (t->clocks_to_end_of_scanline == 228) {
            t->pf_reflect_cur = t->ctrlpf & 0x01;
            t->p0_skip_first = 0;
            t->p1_skip_first = 0;

            if (t->m0_cosmic_ark_enabled) {
                static const int16_t m[4] = {18, 33, 0, 17};
                t->m0_cosmic_ark_counter = (uint8_t)((t->m0_cosmic_ark_counter + 1u) & 3u);
                t->pos_m0 = (int16_t)(t->pos_m0 - m[t->m0_cosmic_ark_counter]);
                if (t->pos_m0 >= 160) t->pos_m0 -= 160;
                else if (t->pos_m0 < 0) t->pos_m0 += 160;

                if (t->m0_cosmic_ark_counter == 1) t->m0_mode = 1;
                else if (t->m0_cosmic_ark_counter == 2) t->m0_mode = 2;
                else t->m0_mode = 0;
            }
        }
    } while (t->clock_at_last_update < clock);
}

static inline CALE_HD uint8_t cale_tia_read_pot(const CAleState *s, const CAleRom *rom, int port, int pin, uint8_t noise) {
    int32_t r = cale_ctrl_read_analog(s, rom, port, pin);
    if (r == CALE_RESISTANCE_MIN) return (uint8_t)(0x80u | noise);
    if (r == CALE_RESISTANCE_MAX || s->tia.dump_enabled) return noise;
    /* Exact integer match to (uint32_t)((1.6 * r * 0.01e-6) * 1.19e6) with zero FP64! */
    uint32_t needed = ((uint32_t)r * 119u) / 6250u;
    if (s->sys_cycles > ((uint32_t)s->tia.dump_disabled_cycle + needed)) {
        return (uint8_t)(0x80u | noise);
    }
    return noise;
}

static CALE_NOINLINE CALE_HD uint8_t cale_tia_peek(CAleState *s, const CAleRom *rom, uint16_t addr, uint8_t *fb) {
    uint8_t reg = (uint8_t)(addr & 0x0Fu);
    if (reg < 0x08u) {
        cale_tia_update_frame(s, (int32_t)(s->sys_cycles * 3u), fb);
    }
    uint8_t noise = s->data_bus_state & 0x3Fu;
    uint16_t c = s->tia.collision;

    switch (reg) {
        case 0x00: return (uint8_t)(((c & 0x0001) ? 0x80 : 0) | ((c & 0x0002) ? 0x40 : 0) | noise);
        case 0x01: return (uint8_t)(((c & 0x0004) ? 0x80 : 0) | ((c & 0x0008) ? 0x40 : 0) | noise);
        case 0x02: return (uint8_t)(((c & 0x0010) ? 0x80 : 0) | ((c & 0x0020) ? 0x40 : 0) | noise);
        case 0x03: return (uint8_t)(((c & 0x0040) ? 0x80 : 0) | ((c & 0x0080) ? 0x40 : 0) | noise);
        case 0x04: return (uint8_t)(((c & 0x0100) ? 0x80 : 0) | ((c & 0x0200) ? 0x40 : 0) | noise);
        case 0x05: return (uint8_t)(((c & 0x0400) ? 0x80 : 0) | ((c & 0x0800) ? 0x40 : 0) | noise);
        case 0x06: return (uint8_t)(((c & 0x1000) ? 0x80 : 0) | noise);
        case 0x07: return (uint8_t)(((c & 0x2000) ? 0x80 : 0) | ((c & 0x4000) ? 0x40 : 0) | noise);
        case 0x08: return cale_tia_read_pot(s, rom, 0, 9, noise);
        case 0x09: return cale_tia_read_pot(s, rom, 0, 5, noise);
        case 0x0A: return cale_tia_read_pot(s, rom, 1, 9, noise);
        case 0x0B: return cale_tia_read_pot(s, rom, 1, 5, noise);
        case 0x0C: return cale_ctrl_read_digital(s, rom, 0, 6) ? (uint8_t)(0x80u | noise) : noise;
        case 0x0D: return cale_ctrl_read_digital(s, rom, 1, 6) ? (uint8_t)(0x80u | noise) : noise;
        default:   return noise;
    }
}

static CALE_NOINLINE CALE_HD void cale_tia_poke(CAleState *s, uint16_t addr, uint8_t value, uint8_t *fb) {
    CAleTia *t = &s->tia;
    addr &= 0x3Fu;
    int32_t clock = (int32_t)(s->sys_cycles * 3u);

    /* Bitmask of TIA write addresses that cannot alter collisions in headless mode:
     * 0x02(WSYNC), 0x03(RSYNC), 0x06..0x09(COLU*), 0x15..0x1A(AUD*), 0x20,0x21,0x23,0x24(HM*), 0x2B(HMCLR), 0x2D..0x3F */
    const uint64_t no_col_upd_mask =
        (UINT64_C(1) << 0x02) | (UINT64_C(1) << 0x03) |
        (UINT64_C(0x0F) << 0x06) | (UINT64_C(0x3F) << 0x15) |
        (UINT64_C(1) << 0x20) | (UINT64_C(1) << 0x21) |
        (UINT64_C(1) << 0x23) | (UINT64_C(1) << 0x24) |
        (UINT64_C(1) << 0x2B) | (~UINT64_C(0) << 0x2D);

    if (fb != NULL || !((no_col_upd_mask >> addr) & 1u)) {
        int16_t delay = cale_get_poke_delay(addr);
        if (delay == -1) {
            static const uint8_t d[4] = {4, 5, 2, 3};
            int32_t x = (clock - t->clock_when_frame_started) % 228;
            delay = d[(x / 3) & 3];
        }
        cale_tia_update_frame(s, clock + delay, fb);
    }

    if ((clock - t->clock_when_frame_started) >= (t->max_scanlines + 1) * 228) {
        s->cpu.exec_status |= CALE_EXEC_STOP;
        t->partial_frame_flag = 0;
    }

    switch (addr) {
        case 0x00:
            t->vsync = value;
            if (value & 0x02) {
                t->vsync_finish_clock = clock + 228;
            } else if (clock >= t->vsync_finish_clock) {
                t->vsync_finish_clock = 0x7FFFFFFF;
                s->cpu.exec_status |= CALE_EXEC_STOP;
                t->partial_frame_flag = 0;
            }
            break;

        case 0x01:
            if (!(t->vblank & 0x80) && (value & 0x80)) t->dump_enabled = 1;
            if ((t->vblank & 0x80) && !(value & 0x80)) {
                t->dump_enabled = 0;
                t->dump_disabled_cycle = (int32_t)s->sys_cycles;
            }
            t->vblank = value;
            break;

        case 0x02:
            if (s->cpu.last_access_was_read) {
                uint32_t to_end = 76u - ((uint32_t)((int32_t)s->sys_cycles - (t->clock_when_frame_started / 3)) % 76u);
                if (to_end < 76u) s->sys_cycles += to_end;
            }
            break;

        case 0x03: break;

        case 0x04:
            t->nusiz0 = value;
            t->p0_skip_first = 0;
            t->m0_mode = 0;
            break;

        case 0x05:
            t->nusiz1 = value;
            t->p1_skip_first = 0;
            break;

        case 0x06: t->color[2] = (uint8_t)((value & 0xFEu) | ((t->color_loss_enabled && (t->scanline_count_last_frame & 1)) ? 1u : 0u)); break;
        case 0x07: t->color[3] = (uint8_t)((value & 0xFEu) | ((t->color_loss_enabled && (t->scanline_count_last_frame & 1)) ? 1u : 0u)); break;
        case 0x08: t->color[1] = (uint8_t)((value & 0xFEu) | ((t->color_loss_enabled && (t->scanline_count_last_frame & 1)) ? 1u : 0u)); break;
        case 0x09: t->color[0] = (uint8_t)((value & 0xFEu) | ((t->color_loss_enabled && (t->scanline_count_last_frame & 1)) ? 1u : 0u)); break;

        case 0x0A:
            t->ctrlpf = value;
            t->pf_prio_score = (uint8_t)((value & 0x06u) << 5);
            if (((clock - t->clock_when_frame_started) % 228) < (68 + 79)) {
                t->pf_reflect_cur = value & 0x01;
            }
            break;

        case 0x0B:
            if (((value & 0x08) != 0) != (t->refp0 != 0)) {
                t->refp0 = (uint8_t)((value & 0x08) != 0);
                t->cur_grp0 = cale_reflect8(t->cur_grp0);
            }
            break;

        case 0x0C:
            if (((value & 0x08) != 0) != (t->refp1 != 0)) {
                t->refp1 = (uint8_t)((value & 0x08) != 0);
                t->cur_grp1 = cale_reflect8(t->cur_grp1);
            }
            break;

        case 0x0D:
            t->pf = (t->pf & 0x000FFFF0u) | ((uint32_t)(value >> 4) & 0x0Fu);
            if (t->pf) t->enabled_objects |= CALE_BIT_PF; else t->enabled_objects &= (uint8_t)~CALE_BIT_PF;
            break;
        case 0x0E:
            t->pf = (t->pf & 0x000FF00Fu) | ((uint32_t)value << 4);
            if (t->pf) t->enabled_objects |= CALE_BIT_PF; else t->enabled_objects &= (uint8_t)~CALE_BIT_PF;
            break;
        case 0x0F:
            t->pf = (t->pf & 0x00000FFFu) | ((uint32_t)value << 12);
            if (t->pf) t->enabled_objects |= CALE_BIT_PF; else t->enabled_objects &= (uint8_t)~CALE_BIT_PF;
            break;

        case 0x10: {
            int32_t hpos = (clock - t->clock_when_frame_started) % 228;
            int16_t newx = (int16_t)(hpos < CALE_HBLANK ? 3 : (((hpos - CALE_HBLANK) + 5) % 160));
            int8_t when = cale_player_reset_when(t->nusiz0 & 7, t->pos_p0, newx);
            if (when == 1) {
                cale_tia_update_frame(s, clock + 11, fb);
                t->pos_p0 = newx;
                t->p0_skip_first = 1;
            } else if (when == 0) {
                t->pos_p0 = newx;
                t->p0_skip_first = 1;
            } else {
                t->pos_p0 = newx;
                t->p0_skip_first = 0;
            }
            break;
        }

        case 0x11: {
            int32_t hpos = (clock - t->clock_when_frame_started) % 228;
            int16_t newx = (int16_t)(hpos < CALE_HBLANK ? 3 : (((hpos - CALE_HBLANK) + 5) % 160));
            int8_t when = cale_player_reset_when(t->nusiz1 & 7, t->pos_p1, newx);
            if (when == 1) {
                cale_tia_update_frame(s, clock + 11, fb);
                t->pos_p1 = newx;
                t->p1_skip_first = 1;
            } else if (when == 0) {
                t->pos_p1 = newx;
                t->p1_skip_first = 1;
            } else {
                t->pos_p1 = newx;
                t->p1_skip_first = 0;
            }
            break;
        }

        case 0x12: {
            int32_t hpos = (clock - t->clock_when_frame_started) % 228;
            t->pos_m0 = (int16_t)(hpos < CALE_HBLANK ? 2 : (((hpos - CALE_HBLANK) + 4) % 160));
            if (((clock - t->last_hmove_clock) == 60) && (hpos == 69)) t->pos_m0 = 8;
            t->m0_mode = 0;
            break;
        }

        case 0x13: {
            int32_t hpos = (clock - t->clock_when_frame_started) % 228;
            t->pos_m1 = (int16_t)(hpos < CALE_HBLANK ? 2 : (((hpos - CALE_HBLANK) + 4) % 160));
            if (((clock - t->last_hmove_clock) == 9) && (hpos == 18)) t->pos_m1 = 3;
            break;
        }

        case 0x14: {
            int32_t hpos = (clock - t->clock_when_frame_started) % 228;
            t->pos_bl = (int16_t)(hpos < CALE_HBLANK ? 2 : (((hpos - CALE_HBLANK) + 4) % 160));
            int32_t dh = clock - t->last_hmove_clock;
            if (dh == 54 && (hpos == 60 || hpos == 69)) t->pos_bl = 10;
            else if (dh == 9 && hpos == 18) t->pos_bl = 3;
            else if (dh == 21 && hpos == 30) t->pos_bl = 6;
            else if (dh == 18 && hpos == 27) t->pos_bl = 5;
            break;
        }

        case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1A: break;

        case 0x1B: {
            t->grp0 = value;
            t->dgrp1 = t->grp1;
            uint8_t g0 = t->vdelp0 ? t->dgrp0 : t->grp0;
            t->cur_grp0 = t->refp0 ? cale_reflect8(g0) : g0;
            uint8_t g1 = t->vdelp1 ? t->dgrp1 : t->grp1;
            t->cur_grp1 = t->refp1 ? cale_reflect8(g1) : g1;
            if (t->cur_grp0) t->enabled_objects |= CALE_BIT_P0; else t->enabled_objects &= (uint8_t)~CALE_BIT_P0;
            if (t->cur_grp1) t->enabled_objects |= CALE_BIT_P1; else t->enabled_objects &= (uint8_t)~CALE_BIT_P1;
            break;
        }

        case 0x1C: {
            t->grp1 = value;
            t->dgrp0 = t->grp0;
            t->denabl = t->enabl;
            uint8_t g0 = t->vdelp0 ? t->dgrp0 : t->grp0;
            t->cur_grp0 = t->refp0 ? cale_reflect8(g0) : g0;
            uint8_t g1 = t->vdelp1 ? t->dgrp1 : t->grp1;
            t->cur_grp1 = t->refp1 ? cale_reflect8(g1) : g1;
            if (t->cur_grp0) t->enabled_objects |= CALE_BIT_P0; else t->enabled_objects &= (uint8_t)~CALE_BIT_P0;
            if (t->cur_grp1) t->enabled_objects |= CALE_BIT_P1; else t->enabled_objects &= (uint8_t)~CALE_BIT_P1;
            if (t->vdelbl ? t->denabl : t->enabl) t->enabled_objects |= CALE_BIT_BL; else t->enabled_objects &= (uint8_t)~CALE_BIT_BL;
            break;
        }

        case 0x1D:
            t->enam0 = (uint8_t)((value & 0x02) != 0);
            if (t->enam0 && !t->resmp0) t->enabled_objects |= CALE_BIT_M0; else t->enabled_objects &= (uint8_t)~CALE_BIT_M0;
            break;

        case 0x1E:
            t->enam1 = (uint8_t)((value & 0x02) != 0);
            if (t->enam1 && !t->resmp1) t->enabled_objects |= CALE_BIT_M1; else t->enabled_objects &= (uint8_t)~CALE_BIT_M1;
            break;

        case 0x1F:
            t->enabl = (uint8_t)((value & 0x02) != 0);
            if (t->vdelbl ? t->denabl : t->enabl) t->enabled_objects |= CALE_BIT_BL; else t->enabled_objects &= (uint8_t)~CALE_BIT_BL;
            break;

        case 0x20: t->hmp0 = value >> 4; break;
        case 0x21: t->hmp1 = value >> 4; break;
        case 0x22: {
            uint8_t tmp = value >> 4;
            if ((clock == (t->last_hmove_clock + 63)) && (t->hmm0 == 7) && (tmp == 6)) {
                t->m0_cosmic_ark_enabled = 1;
                t->m0_cosmic_ark_counter = 0;
            }
            t->hmm0 = tmp;
            break;
        }
        case 0x23: t->hmm1 = value >> 4; break;
        case 0x24: t->hmbl = value >> 4; break;

        case 0x25: {
            t->vdelp0 = value & 0x01;
            uint8_t g0 = t->vdelp0 ? t->dgrp0 : t->grp0;
            t->cur_grp0 = t->refp0 ? cale_reflect8(g0) : g0;
            if (t->cur_grp0) t->enabled_objects |= CALE_BIT_P0; else t->enabled_objects &= (uint8_t)~CALE_BIT_P0;
            break;
        }

        case 0x26: {
            t->vdelp1 = value & 0x01;
            uint8_t g1 = t->vdelp1 ? t->dgrp1 : t->grp1;
            t->cur_grp1 = t->refp1 ? cale_reflect8(g1) : g1;
            if (t->cur_grp1) t->enabled_objects |= CALE_BIT_P1; else t->enabled_objects &= (uint8_t)~CALE_BIT_P1;
            break;
        }

        case 0x27:
            t->vdelbl = value & 0x01;
            if (t->vdelbl ? t->denabl : t->enabl) t->enabled_objects |= CALE_BIT_BL; else t->enabled_objects &= (uint8_t)~CALE_BIT_BL;
            break;

        case 0x28:
            if (t->resmp0 && !(value & 0x02)) {
                int16_t mid = ((t->nusiz0 & 7) == 5) ? 8 : (((t->nusiz0 & 7) == 7) ? 16 : 4);
                t->pos_m0 = (int16_t)((t->pos_p0 + mid) % 160);
                t->m0_mode = 0;
            }
            t->resmp0 = (uint8_t)((value & 0x02) != 0);
            if (t->enam0 && !t->resmp0) t->enabled_objects |= CALE_BIT_M0; else t->enabled_objects &= (uint8_t)~CALE_BIT_M0;
            break;

        case 0x29:
            if (t->resmp1 && !(value & 0x02)) {
                int16_t mid = ((t->nusiz1 & 7) == 5) ? 8 : (((t->nusiz1 & 7) == 7) ? 16 : 4);
                t->pos_m1 = (int16_t)((t->pos_p1 + mid) % 160);
            }
            t->resmp1 = (uint8_t)((value & 0x02) != 0);
            if (t->enam1 && !t->resmp1) t->enabled_objects |= CALE_BIT_M1; else t->enabled_objects &= (uint8_t)~CALE_BIT_M1;
            break;

        case 0x2A: {
            int32_t x = ((clock - t->clock_when_frame_started) % 228) / 3;
            if (t->allow_hmove_blanks && cale_get_hmove_blank(x)) {
                t->hmove_blank_enabled = 1;
            }
            t->pos_p0 = (int16_t)(t->pos_p0 + cale_get_motion(x, t->hmp0));
            t->pos_p1 = (int16_t)(t->pos_p1 + cale_get_motion(x, t->hmp1));
            t->pos_m0 = (int16_t)(t->pos_m0 + cale_get_motion(x, t->hmm0));
            t->pos_m1 = (int16_t)(t->pos_m1 + cale_get_motion(x, t->hmm1));
            t->pos_bl = (int16_t)(t->pos_bl + cale_get_motion(x, t->hmbl));

            if (t->pos_p0 >= 160) t->pos_p0 -= 160; else if (t->pos_p0 < 0) t->pos_p0 += 160;
            if (t->pos_p1 >= 160) t->pos_p1 -= 160; else if (t->pos_p1 < 0) t->pos_p1 += 160;
            if (t->pos_m0 >= 160) t->pos_m0 -= 160; else if (t->pos_m0 < 0) t->pos_m0 += 160;
            if (t->pos_m1 >= 160) t->pos_m1 -= 160; else if (t->pos_m1 < 0) t->pos_m1 += 160;
            if (t->pos_bl >= 160) t->pos_bl -= 160; else if (t->pos_bl < 0) t->pos_bl += 160;

            t->p0_skip_first = 0;
            t->p1_skip_first = 0;
            t->m0_mode = 0;
            t->last_hmove_clock = clock;
            t->m0_cosmic_ark_enabled = 0;
            break;
        }

        case 0x2B:
            t->hmp0 = t->hmp1 = t->hmm0 = t->hmm1 = t->hmbl = 0;
            break;

        case 0x2C:
            t->collision = 0;
            break;

        default:
            break;
    }
}

#endif /* CALE_TIA_H */
