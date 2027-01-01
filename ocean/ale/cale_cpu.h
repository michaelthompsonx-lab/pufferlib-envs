#ifndef CALE_CPU_H
#define CALE_CPU_H

#include "cale_types.h"
#include "cale_pia.h"
#include "cale_cart.h"
#include "cale_tia.h"

enum CAleOpFn {
    FN_ILL = 0,
    FN_ADC, FN_ANC, FN_AND, FN_ANE, FN_ARR, FN_ASL, FN_ASLA, FN_ASR,
    FN_BCC, FN_BCS, FN_BEQ, FN_BIT, FN_BMI, FN_BNE, FN_BPL, FN_BRK,
    FN_BVC, FN_BVS, FN_CLC, FN_CLD, FN_CLI, FN_CLV, FN_CMP, FN_CPX,
    FN_CPY, FN_DCP, FN_DEC, FN_DEX, FN_DEY, FN_EOR, FN_INC, FN_INX,
    FN_INY, FN_ISB, FN_JMP, FN_JSR, FN_LAS, FN_LAX, FN_LDA, FN_LDX,
    FN_LDY, FN_LSR, FN_LSRA, FN_LXA, FN_NOP, FN_ORA, FN_PHA, FN_PHP,
    FN_PLA, FN_PLP, FN_RLA, FN_ROL, FN_ROLA, FN_ROR, FN_RORA, FN_RRA,
    FN_RTI, FN_RTS, FN_SAX, FN_SBC, FN_SBX, FN_SEC, FN_SED, FN_SEI,
    FN_SHA, FN_SHS, FN_SHX, FN_SHY, FN_SLO, FN_SRE, FN_STA, FN_STX,
    FN_STY, FN_TAX, FN_TAY, FN_TSX, FN_TXA, FN_TXS, FN_TYA
};

#define CALE_OP_CYCLES_INIT { \
    7, 6, 2, 8, 3, 3, 5, 5, 3, 2, 2, 2, 4, 4, 6, 6, \
    2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, \
    6, 6, 2, 8, 3, 3, 5, 5, 4, 2, 2, 2, 4, 4, 6, 6, \
    2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, \
    6, 6, 2, 8, 3, 3, 5, 5, 3, 2, 2, 2, 3, 4, 6, 6, \
    2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, \
    6, 6, 2, 8, 3, 3, 5, 5, 4, 2, 2, 2, 5, 4, 6, 6, \
    2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, \
    2, 6, 2, 6, 3, 3, 3, 3, 2, 2, 2, 2, 4, 4, 4, 4, \
    2, 6, 2, 6, 4, 4, 4, 4, 2, 5, 2, 5, 5, 5, 5, 5, \
    2, 6, 2, 6, 3, 3, 3, 4, 2, 2, 2, 2, 4, 4, 4, 4, \
    2, 5, 2, 5, 4, 4, 4, 4, 2, 4, 2, 4, 4, 4, 4, 4, \
    2, 6, 2, 8, 3, 3, 5, 5, 2, 2, 2, 2, 4, 4, 6, 6, \
    2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7, \
    2, 6, 2, 8, 3, 3, 5, 5, 2, 2, 2, 2, 4, 4, 6, 6, \
    2, 5, 2, 8, 4, 4, 6, 6, 2, 4, 2, 7, 4, 4, 7, 7  \
}

/* Bit 7 (0x80): read operand byte from op_addr; Bit 6 (0x40): page-cross +1 cycle;
 * Low 4 bits: 0=IMP, 1=IMM, 2=ZP, 3=ZPX, 4=ZPY, 5=ABS, 6=ABSX, 7=ABSY, 8=IND, 9=INDX, 10=INDY */
#define CALE_OP_AM_INIT { \
    0x00, 0x89, 0x00, 0x89, 0x82, 0x82, 0x82, 0x82, 0x00, 0x81, 0x00, 0x81, 0x85, 0x85, 0x85, 0x85, \
    0x81, 0xCA, 0x00, 0x8A, 0x83, 0x83, 0x83, 0x83, 0x00, 0xC7, 0x00, 0x87, 0xC6, 0xC6, 0x86, 0x86, \
    0x00, 0x89, 0x00, 0x89, 0x82, 0x82, 0x82, 0x82, 0x00, 0x81, 0x00, 0x81, 0x85, 0x85, 0x85, 0x85, \
    0x81, 0xCA, 0x00, 0x8A, 0x83, 0x83, 0x83, 0x83, 0x00, 0xC7, 0x00, 0x87, 0xC6, 0xC6, 0x86, 0x86, \
    0x00, 0x89, 0x00, 0x89, 0x82, 0x82, 0x82, 0x82, 0x00, 0x81, 0x00, 0x81, 0x05, 0x85, 0x85, 0x85, \
    0x81, 0xCA, 0x00, 0x8A, 0x83, 0x83, 0x83, 0x83, 0x00, 0xC7, 0x00, 0x87, 0xC6, 0xC6, 0x86, 0x86, \
    0x00, 0x89, 0x00, 0x89, 0x82, 0x82, 0x82, 0x82, 0x00, 0x81, 0x00, 0x81, 0x08, 0x85, 0x85, 0x85, \
    0x81, 0xCA, 0x00, 0x8A, 0x83, 0x83, 0x83, 0x83, 0x00, 0xC7, 0x00, 0x87, 0xC6, 0xC6, 0x86, 0x86, \
    0x81, 0x09, 0x81, 0x09, 0x02, 0x02, 0x02, 0x02, 0x00, 0x81, 0x00, 0x81, 0x05, 0x05, 0x05, 0x05, \
    0x81, 0x0A, 0x00, 0x0A, 0x03, 0x03, 0x04, 0x04, 0x00, 0x07, 0x00, 0x07, 0x06, 0x06, 0x07, 0x07, \
    0x81, 0x89, 0x81, 0x89, 0x82, 0x82, 0x82, 0x82, 0x00, 0x81, 0x00, 0x81, 0x85, 0x85, 0x85, 0x85, \
    0x81, 0xCA, 0x00, 0xCA, 0x83, 0x83, 0x84, 0x84, 0x00, 0xC7, 0x00, 0xC7, 0xC6, 0xC6, 0xC7, 0xC7, \
    0x81, 0x89, 0x81, 0x89, 0x82, 0x82, 0x82, 0x82, 0x00, 0x81, 0x00, 0x81, 0x85, 0x85, 0x85, 0x85, \
    0x81, 0xCA, 0x00, 0x8A, 0x83, 0x83, 0x83, 0x83, 0x00, 0xC7, 0x00, 0x87, 0xC6, 0xC6, 0x86, 0x86, \
    0x81, 0x89, 0x81, 0x89, 0x82, 0x82, 0x82, 0x82, 0x00, 0x81, 0x00, 0x81, 0x85, 0x85, 0x85, 0x85, \
    0x81, 0xCA, 0x00, 0x8A, 0x83, 0x83, 0x83, 0x83, 0x00, 0xC7, 0x00, 0x87, 0xC6, 0xC6, 0x86, 0x86  \
}

#define CALE_OP_FN_INIT { \
    FN_BRK , FN_ORA , FN_ILL , FN_SLO , FN_NOP , FN_ORA , FN_ASL , FN_SLO , FN_PHP , FN_ORA , FN_ASLA, FN_ANC , FN_NOP , FN_ORA , FN_ASL , FN_SLO , \
    FN_BPL , FN_ORA , FN_ILL , FN_SLO , FN_NOP , FN_ORA , FN_ASL , FN_SLO , FN_CLC , FN_ORA , FN_NOP , FN_SLO , FN_NOP , FN_ORA , FN_ASL , FN_SLO , \
    FN_JSR , FN_AND , FN_ILL , FN_RLA , FN_BIT , FN_AND , FN_ROL , FN_RLA , FN_PLP , FN_AND , FN_ROLA, FN_ANC , FN_BIT , FN_AND , FN_ROL , FN_RLA , \
    FN_BMI , FN_AND , FN_ILL , FN_RLA , FN_NOP , FN_AND , FN_ROL , FN_RLA , FN_SEC , FN_AND , FN_NOP , FN_RLA , FN_NOP , FN_AND , FN_ROL , FN_RLA , \
    FN_RTI , FN_EOR , FN_ILL , FN_SRE , FN_NOP , FN_EOR , FN_LSR , FN_SRE , FN_PHA , FN_EOR , FN_LSRA, FN_ASR , FN_JMP , FN_EOR , FN_LSR , FN_SRE , \
    FN_BVC , FN_EOR , FN_ILL , FN_SRE , FN_NOP , FN_EOR , FN_LSR , FN_SRE , FN_CLI , FN_EOR , FN_NOP , FN_SRE , FN_NOP , FN_EOR , FN_LSR , FN_SRE , \
    FN_RTS , FN_ADC , FN_ILL , FN_RRA , FN_NOP , FN_ADC , FN_ROR , FN_RRA , FN_PLA , FN_ADC , FN_RORA, FN_ARR , FN_JMP , FN_ADC , FN_ROR , FN_RRA , \
    FN_BVS , FN_ADC , FN_ILL , FN_RRA , FN_NOP , FN_ADC , FN_ROR , FN_RRA , FN_SEI , FN_ADC , FN_NOP , FN_RRA , FN_NOP , FN_ADC , FN_ROR , FN_RRA , \
    FN_NOP , FN_STA , FN_NOP , FN_SAX , FN_STY , FN_STA , FN_STX , FN_SAX , FN_DEY , FN_NOP , FN_TXA , FN_ANE , FN_STY , FN_STA , FN_STX , FN_SAX , \
    FN_BCC , FN_STA , FN_ILL , FN_SHA , FN_STY , FN_STA , FN_STX , FN_SAX , FN_TYA , FN_STA , FN_TXS , FN_SHS , FN_SHY , FN_STA , FN_SHX , FN_SHA , \
    FN_LDY , FN_LDA , FN_LDX , FN_LAX , FN_LDY , FN_LDA , FN_LDX , FN_LAX , FN_TAY , FN_LDA , FN_TAX , FN_LXA , FN_LDY , FN_LDA , FN_LDX , FN_LAX , \
    FN_BCS , FN_LDA , FN_ILL , FN_LAX , FN_LDY , FN_LDA , FN_LDX , FN_LAX , FN_CLV , FN_LDA , FN_TSX , FN_LAS , FN_LDY , FN_LDA , FN_LDX , FN_LAX , \
    FN_CPY , FN_CMP , FN_NOP , FN_DCP , FN_CPY , FN_CMP , FN_DEC , FN_DCP , FN_INY , FN_CMP , FN_DEX , FN_SBX , FN_CPY , FN_CMP , FN_DEC , FN_DCP , \
    FN_BNE , FN_CMP , FN_ILL , FN_DCP , FN_NOP , FN_CMP , FN_DEC , FN_DCP , FN_CLD , FN_CMP , FN_NOP , FN_DCP , FN_NOP , FN_CMP , FN_DEC , FN_DCP , \
    FN_CPX , FN_SBC , FN_NOP , FN_ISB , FN_CPX , FN_SBC , FN_INC , FN_ISB , FN_INX , FN_SBC , FN_NOP , FN_SBC , FN_CPX , FN_SBC , FN_INC , FN_ISB , \
    FN_BEQ , FN_SBC , FN_ILL , FN_ISB , FN_NOP , FN_SBC , FN_INC , FN_ISB , FN_SED , FN_SBC , FN_NOP , FN_ISB , FN_NOP , FN_SBC , FN_INC , FN_ISB  \
}

static const uint8_t H_CALE_OP_CYCLES[256] = CALE_OP_CYCLES_INIT;
static const uint8_t H_CALE_OP_AM[256]     = CALE_OP_AM_INIT;
static const uint8_t H_CALE_OP_FN[256]     = CALE_OP_FN_INIT;
#if defined(__CUDACC__) && defined(CALE_GPU_BUILD)
__device__ __constant__ static const uint8_t D_CALE_OP_CYCLES[256] = CALE_OP_CYCLES_INIT;
__device__ __constant__ static const uint8_t D_CALE_OP_AM[256]     = CALE_OP_AM_INIT;
__device__ __constant__ static const uint8_t D_CALE_OP_FN[256]     = CALE_OP_FN_INIT;
#endif

static inline CALE_HD uint8_t cale_get_op_cycles(uint8_t ir) {
#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
    return D_CALE_OP_CYCLES[ir];
#else
    return H_CALE_OP_CYCLES[ir];
#endif
}
static inline CALE_HD uint8_t cale_get_op_am(uint8_t ir) {
#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
    return D_CALE_OP_AM[ir];
#else
    return H_CALE_OP_AM[ir];
#endif
}
static inline CALE_HD uint8_t cale_get_op_fn(uint8_t ir) {
#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
    return D_CALE_OP_FN[ir];
#else
    return H_CALE_OP_FN[ir];
#endif
}

static inline CALE_HD uint8_t cale_bcd_to_bin(uint8_t t) {
    return (uint8_t)(((t >> 4) * 10u) + (t & 0x0Fu));
}

static inline CALE_HD uint8_t cale_bin_to_bcd(uint8_t t) {
    return (uint8_t)((((t % 100u) / 10u) << 4) | (t % 10u));
}

static CALE_NOINLINE CALE_HD uint8_t cale_sys_peek_slow(CAleState *s, const CAleRom *rom, uint16_t raw_addr, uint8_t *fb) {
    uint16_t addr = raw_addr & 0x1FFFu;
    uint8_t result;
    if (addr & 0x1000u) {
        result = cale_cart_peek_slow(s, rom, raw_addr);
    } else if (addr & 0x0080u) {
        result = cale_pia_peek(s, rom, addr);
    } else {
        if (rom->cart_type == CALE_CART_UA && (addr == 0x0220u || addr == 0x0240u)) {
            s->cart.current_bank = (addr == 0x0220u) ? 0 : 1;
        }
        result = cale_tia_peek(s, rom, addr, fb);
    }
    s->data_bus_state = result;
    return result;
}

static inline CALE_HD uint8_t cale_sys_peek(CAleState *s, const CAleRom *rom, uint16_t raw_addr, uint8_t *fb) {
    uint16_t addr = raw_addr & 0x1FFFu;
    if (addr & 0x1000u) {
        uint16_t a = addr & 0x0FFFu;
        uint8_t ct = rom->cart_type;
        if (ct == CALE_CART_4K) {
            uint8_t r = rom->data[a];
            s->data_bus_state = r;
            return r;
        }
        if (ct == CALE_CART_2K) {
            uint8_t r = rom->data[a & 0x07FFu];
            s->data_bus_state = r;
            return r;
        }
        if ((ct == CALE_CART_F8 || ct == CALE_CART_F8_SWAP) && a < 0x0FF8u) {
            uint8_t r = rom->data[((uint32_t)s->cart.current_bank << 12) + a];
            s->data_bus_state = r;
            return r;
        }
        if (ct == CALE_CART_F6 && a < 0x0FF6u) {
            uint8_t r = rom->data[((uint32_t)s->cart.current_bank << 12) + a];
            s->data_bus_state = r;
            return r;
        }
        return cale_sys_peek_slow(s, rom, raw_addr, fb);
    }
    if ((addr & 0x0280u) == 0x0080u) {
        uint8_t r = s->pia.ram[addr & 0x007Fu];
        s->data_bus_state = r;
        return r;
    }
    return cale_sys_peek_slow(s, rom, raw_addr, fb);
}

static CALE_NOINLINE CALE_HD void cale_sys_poke_slow(CAleState *s, const CAleRom *rom, uint16_t raw_addr, uint8_t value, uint8_t *fb) {
    uint16_t addr = raw_addr & 0x1FFFu;
    if (addr & 0x1000u) {
        cale_cart_poke(s, rom, raw_addr, value);
    } else if (addr & 0x0080u) {
        cale_pia_poke(s, addr, value);
    } else {
        if (rom->cart_type == CALE_CART_3F && addr <= 0x003Fu) {
            uint32_t nb = rom->size >> 11;
            if (nb > 0) s->cart.current_bank = (uint8_t)(value % nb);
        }
        cale_tia_poke(s, addr, value, fb);
    }
    s->data_bus_state = value;
}

static inline CALE_HD void cale_sys_poke(CAleState *s, const CAleRom *rom, uint16_t raw_addr, uint8_t value, uint8_t *fb) {
    uint16_t addr = raw_addr & 0x1FFFu;
    if ((addr & 0x1280u) == 0x0080u) {
        s->pia.ram[addr & 0x007Fu] = value;
        s->data_bus_state = value;
        return;
    }
    cale_sys_poke_slow(s, rom, raw_addr, value, fb);
}

static inline CALE_HD uint8_t cale_cpu_ps_get(const CAleCpu *c) {
    uint8_t ps = 0x20u;
    if (c->N)     ps |= 0x80u;
    if (c->V)     ps |= 0x40u;
    if (c->B)     ps |= 0x10u;
    if (c->D)     ps |= 0x08u;
    if (c->I)     ps |= 0x04u;
    if (!c->notZ) ps |= 0x02u;
    if (c->C)     ps |= 0x01u;
    return ps;
}

static inline CALE_HD void cale_cpu_ps_set(CAleCpu *c, uint8_t ps) {
    c->N    = (ps & 0x80u) != 0;
    c->V    = (ps & 0x40u) != 0;
    c->B    = 1;
    c->D    = (ps & 0x08u) != 0;
    c->I    = (ps & 0x04u) != 0;
    c->notZ = (ps & 0x02u) == 0;
    c->C    = (ps & 0x01u) != 0;
}

static inline CALE_HD void cale_cpu_reset(CAleState *s, const CAleRom *rom) {
    CAleCpu *c = &s->cpu;
    c->exec_status = 0;
    c->A = c->X = c->Y = 0;
    c->SP = 0xFFu;
    cale_cpu_ps_set(c, 0x20u);
    c->last_access_was_read = 1;
    uint8_t lo = cale_sys_peek(s, rom, 0xFFFCu, NULL);
    uint8_t hi = cale_sys_peek(s, rom, 0xFFFDu, NULL);
    c->PC = (uint16_t)lo | ((uint16_t)hi << 8);
}

#define CALE_PEEK(addr)      (c->last_access_was_read = 1, cale_sys_peek(s, rom, (addr), fb))
#define CALE_POKE(addr, val) do { cale_sys_poke(s, rom, (addr), (val), fb); c->last_access_was_read = 0; } while (0)
#define CALE_NSP(a1, a2)     ((((a1) ^ (a2)) & 0xFF00u) != 0)
#define CALE_BRANCH(cond)    do { if (cond) { uint16_t a = (uint16_t)(PC + (int8_t)op); s->sys_cycles += CALE_NSP(PC, a) ? 2u : 1u; PC = a; } } while (0)

#define CALE_DO_ADC do { \
    uint8_t oldA = A; \
    if (!D) { \
        int16_t sv = (int16_t)((int8_t)A) + (int16_t)((int8_t)op) + (C ? 1 : 0); \
        V = (sv > 127 || sv < -128); \
        int16_t sum = (int16_t)A + (int16_t)op + (C ? 1 : 0); \
        A = (uint8_t)sum; C = (sum > 0xFF); notZ = A; N = (A & 0x80u) != 0; \
    } else { \
        int16_t sum = (int16_t)cale_bcd_to_bin(A) + (int16_t)cale_bcd_to_bin(op) + (C ? 1 : 0); \
        C = (sum > 99); A = cale_bin_to_bcd((uint8_t)(sum & 0xFF)); \
        notZ = A; N = (A & 0x80u) != 0; \
        V = (((oldA ^ A) & 0x80u) && ((A ^ op) & 0x80u)); \
    } \
} while (0)

#define CALE_DO_SBC do { \
    uint8_t oldA = A; \
    if (!D) { \
        uint8_t inv = (uint8_t)~op; \
        int16_t sv = (int16_t)((int8_t)A) + (int16_t)((int8_t)inv) + (C ? 1 : 0); \
        V = (sv > 127 || sv < -128); \
        int16_t diff = (int16_t)A + (int16_t)inv + (C ? 1 : 0); \
        A = (uint8_t)diff; C = (diff > 0xFF); notZ = A; N = (A & 0x80u) != 0; \
    } else { \
        int16_t diff = (int16_t)cale_bcd_to_bin(A) - (int16_t)cale_bcd_to_bin(op) - (C ? 0 : 1); \
        if (diff < 0) diff += 100; \
        A = cale_bin_to_bcd((uint8_t)diff); notZ = A; N = (A & 0x80u) != 0; \
        C = ((int16_t)oldA >= ((int16_t)op + (C ? 0 : 1))); \
        V = (((oldA ^ A) & 0x80u) && ((A ^ op) & 0x80u)); \
    } \
} while (0)

static CALE_NOINLINE CALE_HD int cale_cpu_execute(CAleState *s, const CAleRom *rom, uint32_t max_insts, uint8_t *fb) {
    CAleCpu *c = &s->cpu;
    c->exec_status &= CALE_EXEC_FATAL;

    uint8_t A = c->A, X = c->X, Y = c->Y, SP = c->SP;
    uint8_t N = c->N, V = c->V, B = c->B, D = c->D, I = c->I, notZ = c->notZ, C = c->C;
    uint16_t PC = c->PC;

#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
    /* Warp-cooperative scanline lockstep: align all active lanes in the warp at every
     * 76-cycle Atari scanline boundary so STA WSYNC snaps all 32 lanes to the exact same PC. */
    int32_t frame_base = s->tia.clock_when_frame_started / 3;
    int32_t next_line_cyc = frame_base + ((((int32_t)s->sys_cycles - frame_base) / 76) + 1) * 76;
    uint32_t wmask = __activemask();
    while (__any_sync(wmask, !c->exec_status && max_insts != 0)) {
        for (; !c->exec_status && max_insts != 0 && (int32_t)s->sys_cycles < next_line_cyc; --max_insts) {
#else
    for (; !c->exec_status && max_insts != 0; --max_insts) {
#endif
        uint8_t ir = CALE_PEEK(PC++);
        c->IR = ir;
        s->sys_cycles += cale_get_op_cycles(ir);

        uint8_t am = cale_get_op_am(ir);
        uint16_t op_addr = 0;
        uint8_t op = 0;

        /* Step 1: Compact 11-mode address decode */
        switch (am & 0x0Fu) {
            case 0: break;
            case 1: op_addr = PC++; break;
            case 2: op_addr = CALE_PEEK(PC++); break;
            case 3: op_addr = (uint8_t)(CALE_PEEK(PC++) + X); break;
            case 4: op_addr = (uint8_t)(CALE_PEEK(PC++) + Y); break;
            case 5:
                op_addr = (uint16_t)CALE_PEEK(PC) | ((uint16_t)CALE_PEEK((uint16_t)(PC + 1u)) << 8);
                PC = (uint16_t)(PC + 2u);
                break;
            case 6:
                op_addr = (uint16_t)CALE_PEEK(PC) | ((uint16_t)CALE_PEEK((uint16_t)(PC + 1u)) << 8);
                PC = (uint16_t)(PC + 2u);
                if ((am & 0x40u) && CALE_NSP(op_addr, (uint16_t)(op_addr + X))) s->sys_cycles++;
                op_addr = (uint16_t)(op_addr + X);
                break;
            case 7:
                op_addr = (uint16_t)CALE_PEEK(PC) | ((uint16_t)CALE_PEEK((uint16_t)(PC + 1u)) << 8);
                PC = (uint16_t)(PC + 2u);
                if ((am & 0x40u) && CALE_NSP(op_addr, (uint16_t)(op_addr + Y))) s->sys_cycles++;
                op_addr = (uint16_t)(op_addr + Y);
                break;
            case 8: {
                uint16_t a = (uint16_t)CALE_PEEK(PC) | ((uint16_t)CALE_PEEK((uint16_t)(PC + 1u)) << 8);
                PC = (uint16_t)(PC + 2u);
                uint16_t hi = CALE_NSP(a, (uint16_t)(a + 1u)) ? (uint16_t)(a & 0xFF00u) : (uint16_t)(a + 1u);
                op_addr = (uint16_t)CALE_PEEK(a) | ((uint16_t)CALE_PEEK(hi) << 8);
                break;
            }
            case 9: {
                uint8_t p = (uint8_t)(CALE_PEEK(PC++) + X);
                op_addr = (uint16_t)CALE_PEEK(p) | ((uint16_t)CALE_PEEK((uint16_t)(p + 1u)) << 8);
                break;
            }
            case 10: {
                uint8_t p = CALE_PEEK(PC++);
                op_addr = (uint16_t)CALE_PEEK(p) | ((uint16_t)CALE_PEEK((uint16_t)(p + 1u)) << 8);
                if ((am & 0x40u) && CALE_NSP(op_addr, (uint16_t)(op_addr + Y))) s->sys_cycles++;
                op_addr = (uint16_t)(op_addr + Y);
                break;
            }
            default: break;
        }
        if (am & 0x80u) op = CALE_PEEK(op_addr);

        /* Step 2: Compact operation execution */
        switch (cale_get_op_fn(ir)) {
            case FN_ADC: CALE_DO_ADC; break;
            case FN_ANC: A &= op; notZ = A; N = (A & 0x80u) != 0; C = N; break;
            case FN_AND: A &= op; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_ANE: A = (uint8_t)((A | 0xEEu) & X & op); notZ = A; N = (A & 0x80u) != 0; break;
            case FN_ARR:
                if (!D) {
                    A &= op;
                    A = (uint8_t)(((A >> 1) & 0x7Fu) | (C ? 0x80u : 0u));
                    C = (A & 0x40u) != 0;
                    V = (((A & 0x40u) ^ ((A & 0x20u) << 1)) != 0);
                    notZ = A; N = (A & 0x80u) != 0;
                } else {
                    uint8_t v = A & op;
                    A = (uint8_t)(((v >> 1) & 0x7Fu) | (C ? 0x80u : 0u));
                    N = C; notZ = A; V = ((v ^ A) & 0x40u) != 0;
                    if (((v & 0x0Fu) + (v & 0x01u)) > 0x05u) A = (uint8_t)((A & 0xF0u) | ((A + 0x06u) & 0x0Fu));
                    if (((v & 0xF0u) + (v & 0x10u)) > 0x50u) { A = (uint8_t)(A + 0x60u); C = 1; } else { C = 0; }
                }
                break;
            case FN_ASL:  C = (op & 0x80u) != 0; op = (uint8_t)(op << 1); CALE_POKE(op_addr, op); notZ = op; N = (op & 0x80u) != 0; break;
            case FN_ASLA: C = (A & 0x80u) != 0; A = (uint8_t)(A << 1); notZ = A; N = (A & 0x80u) != 0; break;
            case FN_ASR:  A &= op; C = (A & 0x01u) != 0; A = (uint8_t)((A >> 1) & 0x7Fu); notZ = A; N = (A & 0x80u) != 0; break;
            case FN_BCC:  CALE_BRANCH(!C); break;
            case FN_BCS:  CALE_BRANCH(C); break;
            case FN_BEQ:  CALE_BRANCH(!notZ); break;
            case FN_BIT:  notZ = A & op; N = (op & 0x80u) != 0; V = (op & 0x40u) != 0; break;
            case FN_BMI:  CALE_BRANCH(N); break;
            case FN_BNE:  CALE_BRANCH(notZ); break;
            case FN_BPL:  CALE_BRANCH(!N); break;
            case FN_BRK:
                CALE_PEEK(PC++); B = 1;
                CALE_POKE((uint16_t)(0x0100u + SP--), (uint8_t)(PC >> 8));
                CALE_POKE((uint16_t)(0x0100u + SP--), (uint8_t)(PC & 0xFFu));
                c->N=N; c->V=V; c->B=B; c->D=D; c->I=I; c->notZ=notZ; c->C=C;
                CALE_POKE((uint16_t)(0x0100u + SP--), cale_cpu_ps_get(c));
                I = 1;
                PC = (uint16_t)CALE_PEEK(0xFFFEu) | ((uint16_t)CALE_PEEK(0xFFFFu) << 8);
                break;
            case FN_BVC: CALE_BRANCH(!V); break;
            case FN_BVS: CALE_BRANCH(V); break;
            case FN_CLC: C = 0; break;
            case FN_CLD: D = 0; break;
            case FN_CLI: I = 0; break;
            case FN_CLV: V = 0; break;
            case FN_CMP: { uint16_t v = (uint16_t)A - (uint16_t)op; notZ = (uint8_t)v; N = (v & 0x80u) != 0; C = (v & 0x100u) == 0; break; }
            case FN_CPX: { uint16_t v = (uint16_t)X - (uint16_t)op; notZ = (uint8_t)v; N = (v & 0x80u) != 0; C = (v & 0x100u) == 0; break; }
            case FN_CPY: { uint16_t v = (uint16_t)Y - (uint16_t)op; notZ = (uint8_t)v; N = (v & 0x80u) != 0; C = (v & 0x100u) == 0; break; }
            case FN_DCP: {
                uint8_t v = (uint8_t)(op - 1u); CALE_POKE(op_addr, v);
                uint16_t v2 = (uint16_t)A - (uint16_t)v; notZ = (uint8_t)v2; N = (v2 & 0x80u) != 0; C = (v2 & 0x100u) == 0;
                break;
            }
            case FN_DEC: { uint8_t v = (uint8_t)(op - 1u); CALE_POKE(op_addr, v); notZ = v; N = (v & 0x80u) != 0; break; }
            case FN_DEX: X--; notZ = X; N = (X & 0x80u) != 0; break;
            case FN_DEY: Y--; notZ = Y; N = (Y & 0x80u) != 0; break;
            case FN_EOR: A ^= op; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_INC: { uint8_t v = (uint8_t)(op + 1u); CALE_POKE(op_addr, v); notZ = v; N = (v & 0x80u) != 0; break; }
            case FN_INX: X++; notZ = X; N = (X & 0x80u) != 0; break;
            case FN_INY: Y++; notZ = Y; N = (Y & 0x80u) != 0; break;
            case FN_ISB: op = (uint8_t)(op + 1u); CALE_POKE(op_addr, op); CALE_DO_SBC; break;
            case FN_JMP: PC = op_addr; break;
            case FN_JSR: {
                uint8_t lo = CALE_PEEK(PC++);
                CALE_PEEK((uint16_t)(0x0100u + SP));
                CALE_POKE((uint16_t)(0x0100u + SP--), (uint8_t)(PC >> 8));
                CALE_POKE((uint16_t)(0x0100u + SP--), (uint8_t)(PC & 0xFFu));
                uint8_t hi = CALE_PEEK(PC);
                PC = (uint16_t)lo | ((uint16_t)hi << 8);
                break;
            }
            case FN_LAS:  A = X = SP = (uint8_t)(SP & op); notZ = A; N = (A & 0x80u) != 0; break;
            case FN_LAX:  A = X = op; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_LDA:  A = op; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_LDX:  X = op; notZ = X; N = (X & 0x80u) != 0; break;
            case FN_LDY:  Y = op; notZ = Y; N = (Y & 0x80u) != 0; break;
            case FN_LSR:  C = (op & 0x01u) != 0; op = (uint8_t)((op >> 1) & 0x7Fu); CALE_POKE(op_addr, op); notZ = op; N = (op & 0x80u) != 0; break;
            case FN_LSRA: C = (A & 0x01u) != 0; A = (uint8_t)((A >> 1) & 0x7Fu); notZ = A; N = (A & 0x80u) != 0; break;
            case FN_LXA:  A = X = (uint8_t)((A | 0xEEu) & op); notZ = A; N = (A & 0x80u) != 0; break;
            case FN_NOP:  break;
            case FN_ORA:  A |= op; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_PHA:  CALE_POKE((uint16_t)(0x0100u + SP--), A); break;
            case FN_PHP:
                c->N=N; c->V=V; c->B=B; c->D=D; c->I=I; c->notZ=notZ; c->C=C;
                CALE_POKE((uint16_t)(0x0100u + SP--), cale_cpu_ps_get(c));
                break;
            case FN_PLA:
                CALE_PEEK((uint16_t)(0x0100u + SP++));
                A = CALE_PEEK((uint16_t)(0x0100u + SP));
                notZ = A; N = (A & 0x80u) != 0;
                break;
            case FN_PLP:
                CALE_PEEK((uint16_t)(0x0100u + SP++));
                cale_cpu_ps_set(c, CALE_PEEK((uint16_t)(0x0100u + SP)));
                N=c->N; V=c->V; B=c->B; D=c->D; I=c->I; notZ=c->notZ; C=c->C;
                break;
            case FN_RLA: {
                uint8_t v = (uint8_t)((op << 1) | (C ? 1u : 0u));
                CALE_POKE(op_addr, v); A &= v; C = (op & 0x80u) != 0; notZ = A; N = (A & 0x80u) != 0;
                break;
            }
            case FN_ROL: {
                uint8_t oc = C; C = (op & 0x80u) != 0; op = (uint8_t)((op << 1) | (oc ? 1u : 0u));
                CALE_POKE(op_addr, op); notZ = op; N = (op & 0x80u) != 0;
                break;
            }
            case FN_ROLA: {
                uint8_t oc = C; C = (A & 0x80u) != 0; A = (uint8_t)((A << 1) | (oc ? 1u : 0u));
                notZ = A; N = (A & 0x80u) != 0;
                break;
            }
            case FN_ROR: {
                uint8_t oc = C; C = (op & 0x01u) != 0; op = (uint8_t)(((op >> 1) & 0x7Fu) | (oc ? 0x80u : 0u));
                CALE_POKE(op_addr, op); notZ = op; N = (op & 0x80u) != 0;
                break;
            }
            case FN_RORA: {
                uint8_t oc = C; C = (A & 0x01u) != 0; A = (uint8_t)(((A >> 1) & 0x7Fu) | (oc ? 0x80u : 0u));
                notZ = A; N = (A & 0x80u) != 0;
                break;
            }
            case FN_RRA: {
                uint8_t oc = C; C = (op & 0x01u) != 0; op = (uint8_t)(((op >> 1) & 0x7Fu) | (oc ? 0x80u : 0u));
                CALE_POKE(op_addr, op); CALE_DO_ADC;
                break;
            }
            case FN_RTI:
                CALE_PEEK((uint16_t)(0x0100u + SP++));
                cale_cpu_ps_set(c, CALE_PEEK((uint16_t)(0x0100u + SP++)));
                N=c->N; V=c->V; B=c->B; D=c->D; I=c->I; notZ=c->notZ; C=c->C;
                PC = CALE_PEEK((uint16_t)(0x0100u + SP++));
                PC |= (uint16_t)CALE_PEEK((uint16_t)(0x0100u + SP)) << 8;
                break;
            case FN_RTS:
                CALE_PEEK((uint16_t)(0x0100u + SP++));
                PC = CALE_PEEK((uint16_t)(0x0100u + SP++));
                PC |= (uint16_t)CALE_PEEK((uint16_t)(0x0100u + SP)) << 8;
                CALE_PEEK(PC++);
                break;
            case FN_SAX: CALE_POKE(op_addr, (uint8_t)(A & X)); break;
            case FN_SBC: CALE_DO_SBC; break;
            case FN_SBX: { uint16_t v = (uint16_t)(X & A) - (uint16_t)op; X = (uint8_t)v; notZ = X; N = (X & 0x80u) != 0; C = (v & 0x100u) == 0; break; }
            case FN_SEC: C = 1; break;
            case FN_SED: D = 1; break;
            case FN_SEI: I = 1; break;
            case FN_SHA: CALE_POKE(op_addr, (uint8_t)(A & X & (((op_addr >> 8) & 0xFFu) + 1u))); break;
            case FN_SHS: SP = (uint8_t)(A & X); CALE_POKE(op_addr, (uint8_t)(A & X & (((op_addr >> 8) & 0xFFu) + 1u))); break;
            case FN_SHX: CALE_POKE(op_addr, (uint8_t)(X & (((op_addr >> 8) & 0xFFu) + 1u))); break;
            case FN_SHY: CALE_POKE(op_addr, (uint8_t)(Y & (((op_addr >> 8) & 0xFFu) + 1u))); break;
            case FN_SLO: C = (op & 0x80u) != 0; op = (uint8_t)(op << 1); CALE_POKE(op_addr, op); A |= op; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_SRE: C = (op & 0x01u) != 0; op = (uint8_t)((op >> 1) & 0x7Fu); CALE_POKE(op_addr, op); A ^= op; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_STA: CALE_POKE(op_addr, A); break;
            case FN_STX: CALE_POKE(op_addr, X); break;
            case FN_STY: CALE_POKE(op_addr, Y); break;
            case FN_TAX: X = A; notZ = X; N = (X & 0x80u) != 0; break;
            case FN_TAY: Y = A; notZ = Y; N = (Y & 0x80u) != 0; break;
            case FN_TSX: X = SP; notZ = X; N = (X & 0x80u) != 0; break;
            case FN_TXA: A = X; notZ = A; N = (A & 0x80u) != 0; break;
            case FN_TXS: SP = X; break;
            case FN_TYA: A = Y; notZ = A; N = (A & 0x80u) != 0; break;
            default:
                c->exec_status |= CALE_EXEC_FATAL;
                break;
        }
    }
#if defined(__CUDA_ARCH__) && defined(CALE_GPU_BUILD)
        next_line_cyc += 76;
    }
#endif

    c->A = A; c->X = X; c->Y = Y; c->SP = SP;
    c->N = N; c->V = V; c->B = B; c->D = D; c->I = I; c->notZ = notZ; c->C = C;
    c->PC = PC;
    return (c->exec_status & CALE_EXEC_FATAL) == 0;
}

/* Execute one full Atari frame (until VSYNC or max scanlines, up to 25000 instructions). */
static inline CALE_HD void cale_tia_update(CAleState *s, const CAleRom *rom, uint8_t *fb) {
    if (!s->tia.partial_frame_flag) {
        cale_tia_start_frame(s, rom);
    }
    s->tia.partial_frame_flag = 1;

    cale_cpu_execute(s, rom, 25000u, fb);

    uint32_t total_clocks = (uint32_t)((int32_t)(s->sys_cycles * 3u) - s->tia.clock_when_frame_started);
    s->tia.current_scanline = (int32_t)(total_clocks / 228u);

    if (!s->tia.partial_frame_flag) {
        s->tia.scanline_count_last_frame = s->tia.current_scanline;
        s->tia.frame_counter++;
    }
}

#endif /* CALE_CPU_H */
