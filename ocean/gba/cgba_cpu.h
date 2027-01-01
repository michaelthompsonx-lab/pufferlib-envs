#ifndef CGBA_CPU_H
#define CGBA_CPU_H

#include "cgba_bus.h"

// ============================================================================
// Complete ARM7TDMI CPU Core: Full 32-bit ARMv4T + Full 16-bit Thumb ISA
// ============================================================================

CGBA_HD void cgba_switch_mode(CGbaCpu* c, uint32_t new_mode) {
    uint32_t old_mode = c->cpsr & CGBA_MODE_MASK;
    if (old_mode == new_mode) return;
    // Save current SP/LR/SPSR
    switch (old_mode) {
        case CGBA_MODE_IRQ: c->r13_irq = c->r[13]; c->r14_irq = c->r[14]; c->spsr_irq = c->spsr; break;
        case CGBA_MODE_SVC: c->r13_svc = c->r[13]; c->r14_svc = c->r[14]; c->spsr_svc = c->spsr; break;
        case CGBA_MODE_ABT: c->r13_abt = c->r[13]; c->r14_abt = c->r[14]; c->spsr_abt = c->spsr; break;
        case CGBA_MODE_UND: c->r13_und = c->r[13]; c->r14_und = c->r[14]; c->spsr_und = c->spsr; break;
        default:            c->r13_usr = c->r[13]; c->r14_usr = c->r[14]; break;
    }
    // Load new SP/LR/SPSR
    switch (new_mode) {
        case CGBA_MODE_IRQ: c->r[13] = c->r13_irq; c->r[14] = c->r14_irq; c->spsr = c->spsr_irq; break;
        case CGBA_MODE_SVC: c->r[13] = c->r13_svc; c->r[14] = c->r14_svc; c->spsr = c->spsr_svc; break;
        case CGBA_MODE_ABT: c->r[13] = c->r13_abt; c->r[14] = c->r14_abt; c->spsr = c->spsr_abt; break;
        case CGBA_MODE_UND: c->r[13] = c->r13_und; c->r[14] = c->r14_und; c->spsr = c->spsr_und; break;
        default:            c->r[13] = c->r13_usr; c->r[14] = c->r14_usr; break;
    }
    c->cpsr = (c->cpsr & ~CGBA_MODE_MASK) | (new_mode & CGBA_MODE_MASK);
}

CGBA_HD int cgba_cond_pass(uint32_t cpsr, uint32_t cond) {
    uint32_t n = (cpsr >> 31) & 1u;
    uint32_t z = (cpsr >> 30) & 1u;
    uint32_t c = (cpsr >> 29) & 1u;
    uint32_t v = (cpsr >> 28) & 1u;
    switch (cond & 0xFu) {
        case 0x0: return z == 1;
        case 0x1: return z == 0;
        case 0x2: return c == 1;
        case 0x3: return c == 0;
        case 0x4: return n == 1;
        case 0x5: return n == 0;
        case 0x6: return v == 1;
        case 0x7: return v == 0;
        case 0x8: return c == 1 && z == 0;
        case 0x9: return c == 0 || z == 1;
        case 0xA: return n == v;
        case 0xB: return n != v;
        case 0xC: return z == 0 && n == v;
        case 0xD: return z == 1 || n != v;
        case 0xE: return 1;
        default:  return 0;
    }
}

CGBA_HD void cgba_set_nz(CGbaCpu* c, uint32_t r) {
    c->cpsr = (c->cpsr & ~(CGBA_CPSR_N | CGBA_CPSR_Z)) |
              ((r & 0x80000000u) ? CGBA_CPSR_N : 0u) |
              (r == 0u ? CGBA_CPSR_Z : 0u);
}

CGBA_HD uint32_t cgba_add_flags(CGbaCpu* c, uint32_t a, uint32_t b, uint32_t cin, int setf) {
    uint64_t r64 = (uint64_t)a + (uint64_t)b + (uint64_t)cin;
    uint32_t r = (uint32_t)r64;
    if (setf) {
        uint32_t f = (r & 0x80000000u) ? CGBA_CPSR_N : 0u;
        if (r == 0u) f |= CGBA_CPSR_Z;
        if (r64 >> 32) f |= CGBA_CPSR_C;
        if (((~(a ^ b)) & (a ^ r)) & 0x80000000u) f |= CGBA_CPSR_V;
        c->cpsr = (c->cpsr & 0x0FFFFFFFu) | f;
    }
    return r;
}

CGBA_HD uint32_t cgba_sub_flags(CGbaCpu* c, uint32_t a, uint32_t b, uint32_t cin, int setf) {
    // a - b - (1 - cin) == a + ~b + cin
    return cgba_add_flags(c, a, ~b, cin, setf);
}

CGBA_HD uint32_t cgba_barrel_shift(uint32_t val, uint32_t type, uint32_t amt, int reg_shift, uint32_t c_in, uint32_t* c_out) {
    *c_out = c_in;
    if (reg_shift && amt == 0) return val;
    switch (type & 3u) {
        case 0: // LSL
            if (amt == 0) return val;
            if (amt < 32) { *c_out = (val >> (32 - amt)) & 1u; return val << amt; }
            if (amt == 32) { *c_out = val & 1u; return 0u; }
            *c_out = 0; return 0u;
        case 1: // LSR
            if (!reg_shift && amt == 0) amt = 32;
            if (amt < 32) { *c_out = (val >> (amt - 1)) & 1u; return val >> amt; }
            if (amt == 32) { *c_out = (val >> 31) & 1u; return 0u; }
            *c_out = 0; return 0u;
        case 2: // ASR
            if (!reg_shift && amt == 0) amt = 32;
            if (amt < 32) { *c_out = (val >> (amt - 1)) & 1u; return (uint32_t)((int32_t)val >> amt); }
            *c_out = (val >> 31) & 1u;
            return (*c_out) ? 0xFFFFFFFFu : 0u;
        default: // ROR / RRX
            if (!reg_shift && amt == 0) { // RRX
                *c_out = val & 1u;
                return (c_in << 31) | (val >> 1);
            }
            amt &= 31u;
            if (amt == 0) { *c_out = (val >> 31) & 1u; return val; }
            uint32_t r = (val >> amt) | (val << (32 - amt));
            *c_out = (r >> 31) & 1u;
            return r;
    }
}

CGBA_HD uint32_t cgba_get_reg(const CGbaCpu* c, uint32_t reg, uint32_t pc_val) {
    return (reg == 15) ? pc_val : c->r[reg];
}

// ============================================================================
// Execute 1 32-bit ARM Instruction
// ============================================================================
CGBA_HD_NOINLINE uint32_t cgba_exec_arm(CGbaState* s, const CGbaRom* rom) {
    CGbaCpu* c = &s->cpu;
    uint32_t pc = c->r[15] & ~3u;
    uint32_t op = cgba_read32(s, rom, pc);
    c->r[15] = pc + 4;
    uint32_t pc_plus8 = pc + 8;

    if (!cgba_cond_pass(c->cpsr, op >> 28)) return 1;

    // 1. Branch and Exchange (BX Rm)
    if ((op & 0x0FFFFFF0u) == 0x012FFF10u) {
        uint32_t target = cgba_get_reg(c, op & 0xFu, pc_plus8);
        if (target & 1u) {
            c->cpsr |= CGBA_CPSR_T;
            c->r[15] = target & ~1u;
        } else {
            c->cpsr &= ~CGBA_CPSR_T;
            c->r[15] = target & ~3u;
        }
        return 3;
    }

    // 2. Branch / Branch with Link (B / BL)
    if ((op & 0x0E000000u) == 0x0A000000u) {
        if (op & 0x01000000u) c->r[14] = pc + 4;
        int32_t off = (int32_t)(op << 8) >> 6; // sign-extended 24-bit << 2
        c->r[15] = (uint32_t)((int32_t)pc_plus8 + off);
        return 3;
    }

    // 3. Software Interrupt (SWI)
    if ((op & 0x0F000000u) == 0x0F000000u) {
        cgba_swi(s, rom, (uint8_t)((op >> 16) & 0xFFu));
        return 3;
    }

    // 4. Multiply / Multiply Long
    if ((op & 0x0FC000F0u) == 0x00000090u) {
        // MUL / MLA
        uint32_t rd = (op >> 16) & 0xFu, rn = (op >> 12) & 0xFu, rs = (op >> 8) & 0xFu, rm = op & 0xFu;
        uint32_t res = c->r[rm] * c->r[rs];
        if (op & 0x00200000u) res += c->r[rn];
        c->r[rd] = res;
        if (op & 0x00100000u) cgba_set_nz(c, res);
        return 3;
    }
    if ((op & 0x0F8000F0u) == 0x00800090u) {
        // UMULL / UMLAL / SMULL / SMLAL
        uint32_t rdhi = (op >> 16) & 0xFu, rdlo = (op >> 12) & 0xFu, rs = (op >> 8) & 0xFu, rm = op & 0xFu;
        int is_signed = (op & 0x00400000u) ? 1 : 0;
        int is_acc = (op & 0x00200000u) ? 1 : 0;
        uint64_t res = is_signed
            ? (uint64_t)((int64_t)(int32_t)c->r[rm] * (int64_t)(int32_t)c->r[rs])
            : ((uint64_t)c->r[rm] * (uint64_t)c->r[rs]);
        if (is_acc) res += ((uint64_t)c->r[rdhi] << 32) | c->r[rdlo];
        c->r[rdlo] = (uint32_t)res;
        c->r[rdhi] = (uint32_t)(res >> 32);
        if (op & 0x00100000u) {
            c->cpsr = (c->cpsr & ~(CGBA_CPSR_N | CGBA_CPSR_Z)) |
                      ((res >> 63) ? CGBA_CPSR_N : 0u) | (res == 0u ? CGBA_CPSR_Z : 0u);
        }
        return 4;
    }

    // 5. Single Data Swap (SWP / SWPB)
    if ((op & 0x0FB00FF0u) == 0x01000090u) {
        uint32_t rn = (op >> 16) & 0xFu, rd = (op >> 12) & 0xFu, rm = op & 0xFu;
        uint32_t addr = c->r[rn];
        if (op & 0x00400000u) {
            uint8_t old = cgba_read8(s, rom, addr);
            cgba_write8(s, rom, addr, (uint8_t)c->r[rm]);
            c->r[rd] = old;
        } else {
            uint32_t old = cgba_read32(s, rom, addr);
            cgba_write32(s, rom, addr, c->r[rm]);
            c->r[rd] = old;
        }
        return 4;
    }

    // 6. Halfword / Signed Byte Data Transfer (LDRH/STRH/LDRSB/LDRSH)
    if ((op & 0x0E000090u) == 0x00000090u && ((op >> 4) & 0xFu) != 0x9u) {
        int P = (op >> 24) & 1, U = (op >> 23) & 1, I = (op >> 22) & 1, W = (op >> 21) & 1, L = (op >> 20) & 1;
        uint32_t rn = (op >> 16) & 0xFu, rd = (op >> 12) & 0xFu;
        uint32_t off = I ? (((op >> 4) & 0xF0u) | (op & 0x0Fu)) : c->r[op & 0xFu];
        uint32_t base = cgba_get_reg(c, rn, pc_plus8);
        uint32_t wb = U ? (base + off) : (base - off);
        uint32_t addr = P ? wb : base;
        if (!P || W) c->r[rn] = wb;
        uint32_t sh = (op >> 5) & 3u;
        if (L) {
            uint32_t v = 0;
            if (sh == 1) v = cgba_read16(s, rom, addr);
            else if (sh == 2) v = (uint32_t)(int32_t)(int8_t)cgba_read8(s, rom, addr);
            else if (sh == 3) v = (uint32_t)(int32_t)(int16_t)cgba_read16(s, rom, addr);
            c->r[rd] = v;
        } else if (sh == 1) {
            cgba_write16(s, rom, addr, (uint16_t)cgba_get_reg(c, rd, pc + 12));
        }
        return 3;
    }

    // 7. PSR Transfer (MRS / MSR)
    if ((op & 0x0FBF0FFFu) == 0x010F0000u) {
        uint32_t rd = (op >> 12) & 0xFu;
        c->r[rd] = (op & 0x00400000u) ? c->spsr : c->cpsr;
        return 1;
    }
    if ((op & 0x0DB0F000u) == 0x0120F000u) {
        uint32_t val;
        if (op & 0x02000000u) {
            uint32_t imm = op & 0xFFu, rot = ((op >> 8) & 0xFu) * 2;
            val = rot ? ((imm >> rot) | (imm << (32 - rot))) : imm;
        } else {
            val = c->r[op & 0xFu];
        }
        uint32_t mask = 0;
        if (op & (1u << 16)) mask |= 0x000000FFu;
        if (op & (1u << 19)) mask |= 0xFF000000u;
        if (op & 0x00400000u) {
            c->spsr = (c->spsr & ~mask) | (val & mask);
        } else {
            if ((c->cpsr & CGBA_MODE_MASK) == CGBA_MODE_USR) mask &= 0xFF000000u;
            uint32_t next = (c->cpsr & ~mask) | (val & mask);
            if (mask & 0x1Fu) cgba_switch_mode(c, next & CGBA_MODE_MASK);
            c->cpsr = next;
        }
        return 1;
    }

    // 8. Data Processing (ALU)
    if ((op & 0x0C000000u) == 0x00000000u) {
        uint32_t opcode = (op >> 21) & 0xFu;
        int S = (op >> 20) & 1;
        uint32_t rn = (op >> 16) & 0xFu, rd = (op >> 12) & 0xFu;
        uint32_t c_in = (c->cpsr & CGBA_CPSR_C) ? 1u : 0u;
        uint32_t c_out = c_in;
        uint32_t op2;
        uint32_t rn_val = cgba_get_reg(c, rn, pc_plus8);

        if (op & 0x02000000u) {
            uint32_t imm = op & 0xFFu, rot = ((op >> 8) & 0xFu) * 2;
            op2 = rot ? ((imm >> rot) | (imm << (32 - rot))) : imm;
            if (rot) c_out = (op2 >> 31) & 1u;
        } else {
            uint32_t rm = op & 0xFu;
            uint32_t stype = (op >> 5) & 3u;
            int reg_shift = (op >> 4) & 1;
            uint32_t rm_val = cgba_get_reg(c, rm, reg_shift ? (pc + 12) : pc_plus8);
            if (reg_shift && rn == 15) rn_val = pc + 12;
            uint32_t amt = reg_shift ? (c->r[(op >> 8) & 0xFu] & 0xFFu) : ((op >> 7) & 0x1Fu);
            op2 = cgba_barrel_shift(rm_val, stype, amt, reg_shift, c_in, &c_out);
        }

        uint32_t res = 0;
        int write_rd = 1;
        int logical = 0;
        switch (opcode) {
            case 0x0: res = rn_val & op2; logical = 1; break; // AND
            case 0x1: res = rn_val ^ op2; logical = 1; break; // EOR
            case 0x2: res = cgba_sub_flags(c, rn_val, op2, 1u, S && rd != 15); break; // SUB
            case 0x3: res = cgba_sub_flags(c, op2, rn_val, 1u, S && rd != 15); break; // RSB
            case 0x4: res = cgba_add_flags(c, rn_val, op2, 0u, S && rd != 15); break; // ADD
            case 0x5: res = cgba_add_flags(c, rn_val, op2, c_in, S && rd != 15); break; // ADC
            case 0x6: res = cgba_sub_flags(c, rn_val, op2, c_in, S && rd != 15); break; // SBC
            case 0x7: res = cgba_sub_flags(c, op2, rn_val, c_in, S && rd != 15); break; // RSC
            case 0x8: res = rn_val & op2; logical = 1; write_rd = 0; break; // TST
            case 0x9: res = rn_val ^ op2; logical = 1; write_rd = 0; break; // TEQ
            case 0xA: cgba_sub_flags(c, rn_val, op2, 1u, 1); write_rd = 0; break; // CMP
            case 0xB: cgba_add_flags(c, rn_val, op2, 0u, 1); write_rd = 0; break; // CMN
            case 0xC: res = rn_val | op2; logical = 1; break; // ORR
            case 0xD: res = op2; logical = 1; break; // MOV
            case 0xE: res = rn_val & ~op2; logical = 1; break; // BIC
            default:  res = ~op2; logical = 1; break; // MVN
        }
        if (logical && S && rd != 15) {
            c->cpsr = (c->cpsr & ~(CGBA_CPSR_N | CGBA_CPSR_Z | CGBA_CPSR_C)) |
                      ((res & 0x80000000u) ? CGBA_CPSR_N : 0u) |
                      (res == 0u ? CGBA_CPSR_Z : 0u) |
                      (c_out ? CGBA_CPSR_C : 0u);
        }
        if (write_rd) {
            if (rd == 15) {
                if (S) {
                    uint32_t ns = c->spsr;
                    cgba_switch_mode(c, ns & CGBA_MODE_MASK);
                    c->cpsr = ns;
                }
                c->r[15] = (c->cpsr & CGBA_CPSR_T) ? (res & ~1u) : (res & ~3u);
                return 3;
            }
            c->r[rd] = res;
        }
        return 1;
    }

    // 9. Single Data Transfer (LDR / STR / LDRB / STRB)
    if ((op & 0x0C000000u) == 0x04000000u) {
        int I = (op >> 25) & 1, P = (op >> 24) & 1, U = (op >> 23) & 1, B = (op >> 22) & 1, W = (op >> 21) & 1, L = (op >> 20) & 1;
        uint32_t rn = (op >> 16) & 0xFu, rd = (op >> 12) & 0xFu;
        uint32_t off;
        if (!I) {
            off = op & 0xFFFu;
        } else {
            uint32_t dummy_c;
            off = cgba_barrel_shift(c->r[op & 0xFu], (op >> 5) & 3u, (op >> 7) & 0x1Fu, 0, (c->cpsr & CGBA_CPSR_C) ? 1u : 0u, &dummy_c);
        }
        uint32_t base = cgba_get_reg(c, rn, pc_plus8);
        uint32_t wb = U ? (base + off) : (base - off);
        uint32_t addr = P ? wb : base;
        if ((!P || W) && rn != 15) c->r[rn] = wb;
        if (L) {
            uint32_t v = B ? (uint32_t)cgba_read8(s, rom, addr) : cgba_read32(s, rom, addr);
            if (rd == 15) c->r[15] = v & ~3u; else c->r[rd] = v;
        } else {
            uint32_t v = cgba_get_reg(c, rd, pc + 12);
            if (B) cgba_write8(s, rom, addr, (uint8_t)v); else cgba_write32(s, rom, addr, v);
        }
        return 3;
    }

    // 10. Block Data Transfer (LDM / STM)
    if ((op & 0x0E000000u) == 0x08000000u) {
        int P = (op >> 24) & 1, U = (op >> 23) & 1, S_bit = (op >> 22) & 1, W = (op >> 21) & 1, L = (op >> 20) & 1;
        uint32_t rn = (op >> 16) & 0xFu;
        uint32_t rlist = op & 0xFFFFu;
        uint32_t cnt = 0;
        for (int i = 0; i < 16; ++i) if (rlist & (1u << i)) cnt++;
        uint32_t base = c->r[rn];
        uint32_t start, wb;
        if (U) { start = P ? (base + 4) : base; wb = base + cnt * 4; }
        else   { wb = base - cnt * 4; start = P ? wb : (wb + 4); }
        uint32_t addr = start;
        if (W && !L) c->r[rn] = wb;
        for (int i = 0; i < 16; ++i) {
            if (!(rlist & (1u << i))) continue;
            if (L) {
                uint32_t v = cgba_read32(s, rom, addr);
                if (i == 15) {
                    if (S_bit) { uint32_t ns = c->spsr; cgba_switch_mode(c, ns & CGBA_MODE_MASK); c->cpsr = ns; }
                    c->r[15] = (c->cpsr & CGBA_CPSR_T) ? (v & ~1u) : (v & ~3u);
                } else {
                    c->r[i] = v;
                }
            } else {
                uint32_t v = (i == 15) ? (pc + 12) : c->r[i];
                cgba_write32(s, rom, addr, v);
            }
            addr += 4;
        }
        if (W && L && !(rlist & (1u << rn))) c->r[rn] = wb;
        return 2 + cnt;
    }

    return 1;
}

// ============================================================================
// Execute 1 16-bit Thumb Instruction (All 19 ARMv4T Thumb Formats)
// ============================================================================
CGBA_HD_NOINLINE uint32_t cgba_exec_thumb(CGbaState* s, const CGbaRom* rom) {
    CGbaCpu* c = &s->cpu;
    uint32_t pc = c->r[15] & ~1u;
    uint16_t op = cgba_read16(s, rom, pc);
    c->r[15] = pc + 2;
    uint32_t pc_plus4 = pc + 4;

    uint32_t top3 = op >> 13;
    if (top3 == 0) {
        if ((op & 0x1800u) == 0x1800u) {
            // Format 2: Add/Subtract (3-bit reg or imm)
            uint32_t rd = op & 7u, rs = (op >> 3) & 7u, rn = (op >> 6) & 7u;
            uint32_t rhs = (op & 0x0400u) ? rn : c->r[rn];
            c->r[rd] = (op & 0x0200u) ? cgba_sub_flags(c, c->r[rs], rhs, 1u, 1)
                                      : cgba_add_flags(c, c->r[rs], rhs, 0u, 1);
        } else {
            // Format 1: Move Shifted Register (LSL/LSR/ASR)
            uint32_t rd = op & 7u, rs = (op >> 3) & 7u, amt = (op >> 6) & 0x1Fu, st = (op >> 11) & 3u;
            uint32_t cout = (c->cpsr & CGBA_CPSR_C) ? 1u : 0u;
            uint32_t res = cgba_barrel_shift(c->r[rs], st, amt, 0, cout, &cout);
            c->r[rd] = res;
            c->cpsr = (c->cpsr & ~(CGBA_CPSR_N | CGBA_CPSR_Z | CGBA_CPSR_C)) |
                      ((res & 0x80000000u) ? CGBA_CPSR_N : 0u) | (res == 0u ? CGBA_CPSR_Z : 0u) |
                      (cout ? CGBA_CPSR_C : 0u);
        }
        return 1;
    }
    if (top3 == 1) {
        // Format 3: MOV/CMP/ADD/SUB immediate 8-bit
        uint32_t rd = (op >> 8) & 7u, imm = op & 0xFFu;
        switch ((op >> 11) & 3u) {
            case 0: c->r[rd] = imm; cgba_set_nz(c, imm); break;
            case 1: cgba_sub_flags(c, c->r[rd], imm, 1u, 1); break;
            case 2: c->r[rd] = cgba_add_flags(c, c->r[rd], imm, 0u, 1); break;
            default: c->r[rd] = cgba_sub_flags(c, c->r[rd], imm, 1u, 1); break;
        }
        return 1;
    }
    if (top3 == 2) {
        if ((op & 0x1C00u) == 0x0000u) {
            // Format 4: ALU operations
            uint32_t rd = op & 7u, rs = (op >> 3) & 7u, aop = (op >> 6) & 0xFu;
            uint32_t a = c->r[rd], b = c->r[rs], cin = (c->cpsr & CGBA_CPSR_C) ? 1u : 0u, cout = cin;
            switch (aop) {
                case 0x0: c->r[rd] = a & b; cgba_set_nz(c, c->r[rd]); break;
                case 0x1: c->r[rd] = a ^ b; cgba_set_nz(c, c->r[rd]); break;
                case 0x2: c->r[rd] = cgba_barrel_shift(a, 0, b & 0xFFu, 1, cin, &cout); goto set_nzc;
                case 0x3: c->r[rd] = cgba_barrel_shift(a, 1, b & 0xFFu, 1, cin, &cout); goto set_nzc;
                case 0x4: c->r[rd] = cgba_barrel_shift(a, 2, b & 0xFFu, 1, cin, &cout); goto set_nzc;
                case 0x5: c->r[rd] = cgba_add_flags(c, a, b, cin, 1); break;
                case 0x6: c->r[rd] = cgba_sub_flags(c, a, b, cin, 1); break;
                case 0x7: c->r[rd] = cgba_barrel_shift(a, 3, b & 0xFFu, 1, cin, &cout); goto set_nzc;
                case 0x8: cgba_set_nz(c, a & b); break;
                case 0x9: c->r[rd] = cgba_sub_flags(c, 0u, b, 1u, 1); break;
                case 0xA: cgba_sub_flags(c, a, b, 1u, 1); break;
                case 0xB: cgba_add_flags(c, a, b, 0u, 1); break;
                case 0xC: c->r[rd] = a | b; cgba_set_nz(c, c->r[rd]); break;
                case 0xD: c->r[rd] = a * b; cgba_set_nz(c, c->r[rd]); break;
                case 0xE: c->r[rd] = a & ~b; cgba_set_nz(c, c->r[rd]); break;
                default:  c->r[rd] = ~b; cgba_set_nz(c, c->r[rd]); break;
            }
            return 1;
        set_nzc:
            c->cpsr = (c->cpsr & ~(CGBA_CPSR_N | CGBA_CPSR_Z | CGBA_CPSR_C)) |
                      ((c->r[rd] & 0x80000000u) ? CGBA_CPSR_N : 0u) |
                      (c->r[rd] == 0u ? CGBA_CPSR_Z : 0u) | (cout ? CGBA_CPSR_C : 0u);
            return 1;
        }
        if ((op & 0x1C00u) == 0x0400u) {
            // Format 5: Hi-register operations / BX
            uint32_t hop = (op >> 8) & 3u;
            uint32_t rd = (op & 7u) | ((op & 0x80u) ? 8u : 0u);
            uint32_t rs = ((op >> 3) & 7u) | ((op & 0x40u) ? 8u : 0u);
            uint32_t sv = cgba_get_reg(c, rs, pc_plus4);
            if (hop == 0) { // ADD
                uint32_t r = cgba_get_reg(c, rd, pc_plus4) + sv;
                c->r[rd] = (rd == 15) ? (r & ~1u) : r;
            } else if (hop == 1) { // CMP
                cgba_sub_flags(c, cgba_get_reg(c, rd, pc_plus4), sv, 1u, 1);
            } else if (hop == 2) { // MOV
                c->r[rd] = (rd == 15) ? (sv & ~1u) : sv;
            } else { // BX
                if (sv & 1u) { c->cpsr |= CGBA_CPSR_T; c->r[15] = sv & ~1u; }
                else         { c->cpsr &= ~CGBA_CPSR_T; c->r[15] = sv & ~3u; }
            }
            return 2;
        }
        if ((op & 0x1800u) == 0x0800u) {
            // Format 6: PC-relative LDR
            uint32_t rd = (op >> 8) & 7u;
            uint32_t addr = (pc_plus4 & ~2u) + ((uint32_t)(op & 0xFFu) << 2);
            c->r[rd] = cgba_read32(s, rom, addr);
            return 3;
        }
        // Formats 7 & 8: Load/store register offset
        uint32_t rd = op & 7u, rb = (op >> 3) & 7u, ro = (op >> 6) & 7u;
        uint32_t addr = c->r[rb] + c->r[ro];
        if (!(op & 0x0200u)) {
            switch ((op >> 10) & 3u) {
                case 0: cgba_write32(s, rom, addr, c->r[rd]); break;
                case 1: cgba_write8(s, rom, addr, (uint8_t)c->r[rd]); break;
                case 2: c->r[rd] = cgba_read32(s, rom, addr); break;
                default: c->r[rd] = cgba_read8(s, rom, addr); break;
            }
        } else {
            switch ((op >> 10) & 3u) {
                case 0: cgba_write16(s, rom, addr, (uint16_t)c->r[rd]); break;
                case 1: c->r[rd] = (uint32_t)(int32_t)(int8_t)cgba_read8(s, rom, addr); break;
                case 2: c->r[rd] = cgba_read16(s, rom, addr); break;
                default: c->r[rd] = (uint32_t)(int32_t)(int16_t)cgba_read16(s, rom, addr); break;
            }
        }
        return 3;
    }
    if (top3 == 3) {
        // Format 9: Load/store immediate offset (word/byte)
        uint32_t rd = op & 7u, rb = (op >> 3) & 7u, off = (op >> 6) & 0x1Fu;
        if (op & 0x1000u) {
            uint32_t addr = c->r[rb] + off;
            if (op & 0x0800u) c->r[rd] = cgba_read8(s, rom, addr);
            else              cgba_write8(s, rom, addr, (uint8_t)c->r[rd]);
        } else {
            uint32_t addr = c->r[rb] + (off << 2);
            if (op & 0x0800u) c->r[rd] = cgba_read32(s, rom, addr);
            else              cgba_write32(s, rom, addr, c->r[rd]);
        }
        return 3;
    }
    if (top3 == 4) {
        if (!(op & 0x1000u)) {
            // Format 10: Load/store halfword immediate
            uint32_t rd = op & 7u, rb = (op >> 3) & 7u, off = ((op >> 6) & 0x1Fu) << 1;
            if (op & 0x0800u) c->r[rd] = cgba_read16(s, rom, c->r[rb] + off);
            else              cgba_write16(s, rom, c->r[rb] + off, (uint16_t)c->r[rd]);
        } else {
            // Format 11: SP-relative LDR/STR
            uint32_t rd = (op >> 8) & 7u, off = (op & 0xFFu) << 2;
            if (op & 0x0800u) c->r[rd] = cgba_read32(s, rom, c->r[13] + off);
            else              cgba_write32(s, rom, c->r[13] + off, c->r[rd]);
        }
        return 3;
    }
    if (top3 == 5) {
        if (!(op & 0x1000u)) {
            // Format 12: Load address (PC / SP)
            uint32_t rd = (op >> 8) & 7u, off = (op & 0xFFu) << 2;
            c->r[rd] = (op & 0x0800u) ? (c->r[13] + off) : ((pc_plus4 & ~2u) + off);
            return 1;
        }
        if ((op & 0x0F00u) == 0x0000u) {
            // Format 13: Add offset to SP
            uint32_t off = (op & 0x7Fu) << 2;
            c->r[13] = (op & 0x80u) ? (c->r[13] - off) : (c->r[13] + off);
            return 1;
        }
        // Format 14: PUSH / POP
        uint32_t rlist = op & 0xFFu;
        int pc_lr = (op & 0x0100u) ? 1 : 0;
        if (!(op & 0x0800u)) { // PUSH
            uint32_t cnt = pc_lr ? 1u : 0u;
            for (int i = 0; i < 8; ++i) if (rlist & (1u << i)) cnt++;
            c->r[13] -= cnt * 4;
            uint32_t addr = c->r[13];
            for (int i = 0; i < 8; ++i) if (rlist & (1u << i)) { cgba_write32(s, rom, addr, c->r[i]); addr += 4; }
            if (pc_lr) cgba_write32(s, rom, addr, c->r[14]);
            return 2 + cnt;
        } else { // POP
            uint32_t addr = c->r[13], cnt = 0;
            for (int i = 0; i < 8; ++i) if (rlist & (1u << i)) { c->r[i] = cgba_read32(s, rom, addr); addr += 4; cnt++; }
            if (pc_lr) { c->r[15] = cgba_read32(s, rom, addr) & ~1u; addr += 4; cnt++; }
            c->r[13] = addr;
            return 2 + cnt;
        }
    }
    if (top3 == 6) {
        if (!(op & 0x1000u)) {
            // Format 15: LDMIA / STMIA
            uint32_t rb = (op >> 8) & 7u, rlist = op & 0xFFu;
            uint32_t addr = c->r[rb], cnt = 0;
            for (int i = 0; i < 8; ++i) {
                if (!(rlist & (1u << i))) continue;
                if (op & 0x0800u) c->r[i] = cgba_read32(s, rom, addr);
                else              cgba_write32(s, rom, addr, c->r[i]);
                addr += 4; cnt++;
            }
            if (!(op & 0x0800u) || !(rlist & (1u << rb))) c->r[rb] = addr;
            return 2 + cnt;
        }
        uint32_t cond = (op >> 8) & 0xFu;
        if (cond == 0xFu) {
            // Format 17: SWI
            cgba_swi(s, rom, (uint8_t)(op & 0xFFu));
            return 3;
        }
        // Format 16: Conditional branch
        if (cgba_cond_pass(c->cpsr, cond)) {
            int32_t off = (int32_t)(int8_t)(op & 0xFFu) << 1;
            c->r[15] = (uint32_t)((int32_t)pc_plus4 + off);
            return 3;
        }
        return 1;
    }
    // top3 == 7: Format 18 (Unconditional branch) & Format 19 (Long BL)
    if ((op & 0x1800u) == 0x0000u) {
        int32_t off = ((int32_t)(op << 21) >> 20); // sign-extended 11-bit << 1
        c->r[15] = (uint32_t)((int32_t)pc_plus4 + off);
        return 3;
    }
    if ((op & 0x1800u) == 0x1000u) {
        int32_t off = ((int32_t)(op << 21) >> 9); // high 11 bits << 12
        c->r[14] = (uint32_t)((int32_t)pc_plus4 + off);
        return 1;
    }
    if ((op & 0x1800u) == 0x1800u) {
        uint32_t next_pc = pc + 2;
        c->r[15] = (c->r[14] + ((uint32_t)(op & 0x7FFu) << 1)) & ~1u;
        c->r[14] = next_pc | 1u;
        return 3;
    }
    return 1;
}

// Dispatch GBA IRQ through BIOS-style wrapper to user IRQ handler at 0x03007FFC!
CGBA_HD void cgba_check_irq(CGbaState* s, const CGbaRom* rom) {
    uint16_t pending = s->ie & s->if_reg;
    if (!pending) return;
    if (s->halted == 1) s->halted = 0;
    if (s->halted == 2 && (pending & CGBA_IRQ_VBLANK)) s->halted = 0;
    if (!s->ime || (s->cpu.cpsr & CGBA_CPSR_I)) return;

    uint32_t user_vec = cgba_read32(s, rom, 0x03007FFCu);
    if (user_vec == 0u) {
        // Default HLE IRQ acknowledge if ROM hasn't installed a vector yet
        uint16_t prev = cgba_read16(s, rom, 0x03007FF8u);
        cgba_write16(s, rom, 0x03007FF8u, (uint16_t)(prev | pending));
        s->if_reg &= (uint16_t)~pending;
        return;
    }
    // Enter ARM IRQ mode, save R0-R3,R12,LR on IRQ stack, call user_vec with LR = BIOS return stub!
    CGbaCpu* c = &s->cpu;
    uint32_t old_cpsr = c->cpsr;
    uint32_t ret_pc = c->r[15];
    cgba_switch_mode(c, CGBA_MODE_IRQ);
    c->spsr = old_cpsr;
    c->cpsr = (c->cpsr & ~CGBA_CPSR_T) | CGBA_CPSR_I;
    // Push {r0-r3, r12, ret_pc} onto IRQ stack and set LR = 0x00000138 (magic HLE IRQ return address!)
    c->r[13] -= 24;
    cgba_write32(s, rom, c->r[13] + 0,  c->r[0]);
    cgba_write32(s, rom, c->r[13] + 4,  c->r[1]);
    cgba_write32(s, rom, c->r[13] + 8,  c->r[2]);
    cgba_write32(s, rom, c->r[13] + 12, c->r[3]);
    cgba_write32(s, rom, c->r[13] + 16, c->r[12]);
    cgba_write32(s, rom, c->r[13] + 20, ret_pc);
    c->r[14] = 0x00000138u;
    if (user_vec & 1u) { c->cpsr |= CGBA_CPSR_T; c->r[15] = user_vec & ~1u; }
    else               { c->r[15] = user_vec & ~3u; }
}

// Run exactly 1 GBA frame (280,896 cycles) with Halt / VBlankIntrWait fast-forward!
CGBA_HD_NOINLINE void cgba_run_frame(CGbaState* s, const CGbaRom* rom) {
    uint32_t elapsed = 0;
    uint32_t step_guard = 0;

    #pragma unroll 1
    while (elapsed < CGBA_FRAME_CYCLES && step_guard < 120000u) {
        step_guard++;

        // Handle HLE BIOS IRQ return trampoline at PC == 0x00000138
        if (s->cpu.r[15] == 0x00000138u) {
            CGbaCpu* c = &s->cpu;
            c->r[0]  = cgba_read32(s, rom, c->r[13] + 0);
            c->r[1]  = cgba_read32(s, rom, c->r[13] + 4);
            c->r[2]  = cgba_read32(s, rom, c->r[13] + 8);
            c->r[3]  = cgba_read32(s, rom, c->r[13] + 12);
            c->r[12] = cgba_read32(s, rom, c->r[13] + 16);
            uint32_t ret_pc = cgba_read32(s, rom, c->r[13] + 20);
            c->r[13] += 24;
            uint32_t ns = c->spsr;
            cgba_switch_mode(c, ns & CGBA_MODE_MASK);
            c->cpsr = ns;
            c->r[15] = ret_pc;
        }

        cgba_check_irq(s, rom);

        // Fast-forward Halt / VBlankIntrWait directly to VBlank or frame end!
        if (s->halted) {
            uint32_t rem = CGBA_FRAME_CYCLES - elapsed;
            uint32_t jump = rem;
            if (s->ppu_vcount < CGBA_LINES_VISIBLE) {
                uint32_t to_vb = (uint32_t)(CGBA_LINES_VISIBLE - s->ppu_vcount) * CGBA_CYCLES_PER_LINE - s->ppu_dot;
                if (to_vb > 0 && to_vb < jump) jump = to_vb;
            } else {
                uint32_t to_top = (uint32_t)(CGBA_LINES_TOTAL - s->ppu_vcount) * CGBA_CYCLES_PER_LINE - s->ppu_dot;
                if (to_top > 0 && to_top < jump) jump = to_top;
            }
            if (jump < 4) jump = 4;
            cgba_tick_hw(s, rom, jump);
            s->total_cycles += jump;
            elapsed += jump;
            continue;
        }

        uint32_t cyc = (s->cpu.cpsr & CGBA_CPSR_T) ? cgba_exec_thumb(s, rom) : cgba_exec_arm(s, rom);
        cgba_tick_hw(s, rom, cyc);
        s->total_cycles += cyc;
        elapsed += cyc;
    }

    s->frame++;
}

#endif // CGBA_CPU_H
