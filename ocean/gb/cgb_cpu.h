#ifndef CGB_CPU_H
#define CGB_CPU_H

#include "cgb_hw.h"

// ============================================================================
// Complete Sharp SM83 (LR35902) CPU Core — All 256 Base + All 256 0xCB Opcodes
// ============================================================================

CGB_HD uint16_t cgb_get_bc(const CGbCpu* c) { return ((uint16_t)c->b << 8) | c->c; }
CGB_HD uint16_t cgb_get_de(const CGbCpu* c) { return ((uint16_t)c->d << 8) | c->e; }
CGB_HD uint16_t cgb_get_hl(const CGbCpu* c) { return ((uint16_t)c->h << 8) | c->l; }
CGB_HD uint16_t cgb_get_af(const CGbCpu* c) { return ((uint16_t)c->a << 8) | (c->f & 0xF0); }

CGB_HD void cgb_set_bc(CGbCpu* c, uint16_t v) { c->b = (uint8_t)(v >> 8); c->c = (uint8_t)v; }
CGB_HD void cgb_set_de(CGbCpu* c, uint16_t v) { c->d = (uint8_t)(v >> 8); c->e = (uint8_t)v; }
CGB_HD void cgb_set_hl(CGbCpu* c, uint16_t v) { c->h = (uint8_t)(v >> 8); c->l = (uint8_t)v; }
CGB_HD void cgb_set_af(CGbCpu* c, uint16_t v) { c->a = (uint8_t)(v >> 8); c->f = (uint8_t)(v & 0xF0); }

CGB_HD uint8_t cgb_fetch8(CGbState* s, const CGbRom* rom) {
    uint8_t v = cgb_read8(s, rom, s->cpu.pc);
    if (s->cpu.halt_bug) {
        s->cpu.halt_bug = 0;
    } else {
        s->cpu.pc++;
    }
    return v;
}

CGB_HD uint16_t cgb_fetch16(CGbState* s, const CGbRom* rom) {
    uint8_t lo = cgb_fetch8(s, rom);
    uint8_t hi = cgb_fetch8(s, rom);
    return (uint16_t)lo | ((uint16_t)hi << 8);
}

CGB_HD void cgb_push16(CGbState* s, const CGbRom* rom, uint16_t v) {
    s->cpu.sp -= 2;
    cgb_write16(s, rom, s->cpu.sp, v);
}

CGB_HD uint16_t cgb_pop16(CGbState* s, const CGbRom* rom) {
    uint16_t v = cgb_read16(s, rom, s->cpu.sp);
    s->cpu.sp += 2;
    return v;
}

CGB_HD uint8_t cgb_get_r8(const CGbState* s, const CGbRom* rom, uint8_t idx) {
    switch (idx & 7) {
        case 0: return s->cpu.b;
        case 1: return s->cpu.c;
        case 2: return s->cpu.d;
        case 3: return s->cpu.e;
        case 4: return s->cpu.h;
        case 5: return s->cpu.l;
        case 6: return cgb_read8(s, rom, cgb_get_hl(&s->cpu));
        default: return s->cpu.a;
    }
}

CGB_HD void cgb_set_r8(CGbState* s, const CGbRom* rom, uint8_t idx, uint8_t v) {
    switch (idx & 7) {
        case 0: s->cpu.b = v; break;
        case 1: s->cpu.c = v; break;
        case 2: s->cpu.d = v; break;
        case 3: s->cpu.e = v; break;
        case 4: s->cpu.h = v; break;
        case 5: s->cpu.l = v; break;
        case 6: cgb_write8(s, rom, cgb_get_hl(&s->cpu), v); break;
        default: s->cpu.a = v; break;
    }
}

CGB_HD void cgb_alu_add(CGbCpu* c, uint8_t v, uint8_t carry) {
    uint32_t res = (uint32_t)c->a + v + carry;
    uint8_t f = 0;
    if ((res & 0xFF) == 0) f |= CGB_FLAG_Z;
    if (((c->a & 0x0F) + (v & 0x0F) + carry) > 0x0F) f |= CGB_FLAG_H;
    if (res > 0xFF) f |= CGB_FLAG_C;
    c->a = (uint8_t)res;
    c->f = f;
}

CGB_HD void cgb_alu_sub(CGbCpu* c, uint8_t v, uint8_t carry, int store) {
    int res = (int)c->a - (int)v - (int)carry;
    uint8_t f = CGB_FLAG_N;
    if ((res & 0xFF) == 0) f |= CGB_FLAG_Z;
    if (((int)(c->a & 0x0F) - (int)(v & 0x0F) - (int)carry) < 0) f |= CGB_FLAG_H;
    if (res < 0) f |= CGB_FLAG_C;
    if (store) c->a = (uint8_t)res;
    c->f = f;
}

CGB_HD void cgb_alu_op(CGbCpu* c, uint8_t op, uint8_t v) {
    switch (op & 7) {
        case 0: cgb_alu_add(c, v, 0); break;
        case 1: cgb_alu_add(c, v, (c->f & CGB_FLAG_C) ? 1 : 0); break;
        case 2: cgb_alu_sub(c, v, 0, 1); break;
        case 3: cgb_alu_sub(c, v, (c->f & CGB_FLAG_C) ? 1 : 0, 1); break;
        case 4: c->a &= v; c->f = (c->a == 0 ? CGB_FLAG_Z : 0) | CGB_FLAG_H; break;
        case 5: c->a ^= v; c->f = (c->a == 0 ? CGB_FLAG_Z : 0); break;
        case 6: c->a |= v; c->f = (c->a == 0 ? CGB_FLAG_Z : 0); break;
        case 7: cgb_alu_sub(c, v, 0, 0); break;
    }
}

CGB_HD uint8_t cgb_inc8(CGbCpu* c, uint8_t v) {
    uint8_t r = (uint8_t)(v + 1);
    uint8_t f = c->f & CGB_FLAG_C;
    if (r == 0) f |= CGB_FLAG_Z;
    if ((v & 0x0F) == 0x0F) f |= CGB_FLAG_H;
    c->f = f;
    return r;
}

CGB_HD uint8_t cgb_dec8(CGbCpu* c, uint8_t v) {
    uint8_t r = (uint8_t)(v - 1);
    uint8_t f = (c->f & CGB_FLAG_C) | CGB_FLAG_N;
    if (r == 0) f |= CGB_FLAG_Z;
    if ((v & 0x0F) == 0x00) f |= CGB_FLAG_H;
    c->f = f;
    return r;
}

CGB_HD void cgb_add_hl(CGbCpu* c, uint16_t v) {
    uint32_t hl = cgb_get_hl(c);
    uint32_t res = hl + v;
    uint8_t f = c->f & CGB_FLAG_Z;
    if (((hl & 0x0FFF) + (v & 0x0FFF)) > 0x0FFF) f |= CGB_FLAG_H;
    if (res > 0xFFFF) f |= CGB_FLAG_C;
    c->f = f;
    cgb_set_hl(c, (uint16_t)res);
}

CGB_HD uint16_t cgb_add_sp_r8(CGbCpu* c, int8_t e) {
    uint16_t sp = c->sp;
    uint32_t u = (uint8_t)e;
    uint8_t f = 0;
    if (((sp & 0x0F) + (u & 0x0F)) > 0x0F) f |= CGB_FLAG_H;
    if (((sp & 0xFF) + u) > 0xFF) f |= CGB_FLAG_C;
    c->f = f;
    return (uint16_t)(sp + (int16_t)e);
}

// Exact Sharp SM83 DAA instruction
CGB_HD void cgb_daa(CGbCpu* c) {
    uint8_t a = c->a;
    uint8_t adjust = 0;
    uint8_t carry = 0;
    if (!(c->f & CGB_FLAG_N)) {
        if ((c->f & CGB_FLAG_C) || a > 0x99) { adjust |= 0x60; carry = CGB_FLAG_C; }
        if ((c->f & CGB_FLAG_H) || (a & 0x0F) > 0x09) { adjust |= 0x06; }
        a = (uint8_t)(a + adjust);
    } else {
        if (c->f & CGB_FLAG_C) { adjust |= 0x60; carry = CGB_FLAG_C; }
        if (c->f & CGB_FLAG_H) { adjust |= 0x06; }
        a = (uint8_t)(a - adjust);
    }
    c->a = a;
    c->f = (c->f & CGB_FLAG_N) | carry | (a == 0 ? CGB_FLAG_Z : 0);
}

// All 256 0xCB prefixed bit/shift/rotate opcodes
CGB_HD uint32_t cgb_exec_cb(CGbState* s, const CGbRom* rom) {
    uint8_t op = cgb_fetch8(s, rom);
    uint8_t reg = op & 0x07;
    uint8_t bit = (op >> 3) & 0x07;
    uint8_t grp = op >> 6;
    uint8_t v = cgb_get_r8(s, rom, reg);
    CGbCpu* c = &s->cpu;

    if (grp == 0) {
        uint8_t carry_in = (c->f & CGB_FLAG_C) ? 1 : 0;
        uint8_t carry_out = 0;
        uint8_t r = v;
        switch (bit) {
            case 0: // RLC
                carry_out = (v >> 7) & 1;
                r = (uint8_t)((v << 1) | carry_out);
                break;
            case 1: // RRC
                carry_out = v & 1;
                r = (uint8_t)((v >> 1) | (carry_out << 7));
                break;
            case 2: // RL
                carry_out = (v >> 7) & 1;
                r = (uint8_t)((v << 1) | carry_in);
                break;
            case 3: // RR
                carry_out = v & 1;
                r = (uint8_t)((v >> 1) | (carry_in << 7));
                break;
            case 4: // SLA
                carry_out = (v >> 7) & 1;
                r = (uint8_t)(v << 1);
                break;
            case 5: // SRA
                carry_out = v & 1;
                r = (uint8_t)((v >> 1) | (v & 0x80));
                break;
            case 6: // SWAP
                carry_out = 0;
                r = (uint8_t)((v >> 4) | (v << 4));
                break;
            case 7: // SRL
                carry_out = v & 1;
                r = (uint8_t)(v >> 1);
                break;
        }
        c->f = (r == 0 ? CGB_FLAG_Z : 0) | (carry_out ? CGB_FLAG_C : 0);
        cgb_set_r8(s, rom, reg, r);
        return (reg == 6) ? 16 : 8;
    } else if (grp == 1) {
        // BIT b, r
        uint8_t z = ((v & (1u << bit)) == 0) ? CGB_FLAG_Z : 0;
        c->f = (c->f & CGB_FLAG_C) | CGB_FLAG_H | z;
        return (reg == 6) ? 12 : 8;
    } else if (grp == 2) {
        // RES b, r
        cgb_set_r8(s, rom, reg, (uint8_t)(v & ~(1u << bit)));
        return (reg == 6) ? 16 : 8;
    } else {
        // SET b, r
        cgb_set_r8(s, rom, reg, (uint8_t)(v | (1u << bit)));
        return (reg == 6) ? 16 : 8;
    }
}

CGB_HD int cgb_cond(const CGbCpu* c, uint8_t cc) {
    switch (cc & 3) {
        case 0: return !(c->f & CGB_FLAG_Z); // NZ
        case 1: return  (c->f & CGB_FLAG_Z); // Z
        case 2: return !(c->f & CGB_FLAG_C); // NC
        default: return (c->f & CGB_FLAG_C); // C
    }
}

// Execute one SM83 instruction (or handle pending interrupt) and return T-cycles elapsed
CGB_HD_NOINLINE uint32_t cgb_cpu_step(CGbState* s, const CGbRom* rom) {
    CGbCpu* c = &s->cpu;

    // Pending interrupts wake HALT even when IME == 0
    uint8_t pending = s->ie & s->io[0x0F] & 0x1F;
    if (pending) {
        c->halted = 0;
        if (c->ime) {
            c->ime = 0;
            c->ime_delay = 0;
            uint16_t vec = 0x0040;
            uint8_t bit = CGB_INT_VBLANK;
            if      (pending & CGB_INT_VBLANK) { bit = CGB_INT_VBLANK; vec = 0x0040; }
            else if (pending & CGB_INT_STAT)   { bit = CGB_INT_STAT;   vec = 0x0048; }
            else if (pending & CGB_INT_TIMER)  { bit = CGB_INT_TIMER;  vec = 0x0050; }
            else if (pending & CGB_INT_SERIAL) { bit = CGB_INT_SERIAL; vec = 0x0058; }
            else                               { bit = CGB_INT_JOYPAD; vec = 0x0060; }
            s->io[0x0F] &= (uint8_t)~bit;
            cgb_push16(s, rom, c->pc);
            c->pc = vec;
            return 20;
        }
    }

    if (c->halted) {
        return 4;
    }

    // Apply delayed EI after previous instruction
    uint8_t enable_ime_after = 0;
    if (c->ime_delay) {
        c->ime_delay = 0;
        enable_ime_after = 1;
    }

    uint8_t op = cgb_fetch8(s, rom);
    uint32_t cyc = 4;

    // Fast path for regular 8-bit register loads (0x40..0x7F except 0x76 HALT)
    if (op >= 0x40 && op <= 0x7F) {
        if (op == 0x76) {
            // HALT (+ HALT bug when IME==0 and interrupt pending)
            if (!c->ime && (s->ie & s->io[0x0F] & 0x1F)) {
                c->halt_bug = 1;
            } else {
                c->halted = 1;
            }
            cyc = 4;
        } else {
            uint8_t dst = (op >> 3) & 7;
            uint8_t src = op & 7;
            cgb_set_r8(s, rom, dst, cgb_get_r8(s, rom, src));
            cyc = (dst == 6 || src == 6) ? 8 : 4;
        }
    } else if (op >= 0x80 && op <= 0xBF) {
        // Regular 8-bit ALU register ops (0x80..0xBF)
        uint8_t src = op & 7;
        cgb_alu_op(c, (op >> 3) & 7, cgb_get_r8(s, rom, src));
        cyc = (src == 6) ? 8 : 4;
    } else {
        switch (op) {
            case 0x00: cyc = 4; break; // NOP
            case 0x01: cgb_set_bc(c, cgb_fetch16(s, rom)); cyc = 12; break;
            case 0x02: cgb_write8(s, rom, cgb_get_bc(c), c->a); cyc = 8; break;
            case 0x03: cgb_set_bc(c, (uint16_t)(cgb_get_bc(c) + 1)); cyc = 8; break;
            case 0x04: c->b = cgb_inc8(c, c->b); cyc = 4; break;
            case 0x05: c->b = cgb_dec8(c, c->b); cyc = 4; break;
            case 0x06: c->b = cgb_fetch8(s, rom); cyc = 8; break;
            case 0x07: { // RLCA
                uint8_t co = (c->a >> 7) & 1;
                c->a = (uint8_t)((c->a << 1) | co);
                c->f = co ? CGB_FLAG_C : 0;
                cyc = 4;
                break;
            }
            case 0x08: cgb_write16(s, rom, cgb_fetch16(s, rom), c->sp); cyc = 20; break;
            case 0x09: cgb_add_hl(c, cgb_get_bc(c)); cyc = 8; break;
            case 0x0A: c->a = cgb_read8(s, rom, cgb_get_bc(c)); cyc = 8; break;
            case 0x0B: cgb_set_bc(c, (uint16_t)(cgb_get_bc(c) - 1)); cyc = 8; break;
            case 0x0C: c->c = cgb_inc8(c, c->c); cyc = 4; break;
            case 0x0D: c->c = cgb_dec8(c, c->c); cyc = 4; break;
            case 0x0E: c->c = cgb_fetch8(s, rom); cyc = 8; break;
            case 0x0F: { // RRCA
                uint8_t co = c->a & 1;
                c->a = (uint8_t)((c->a >> 1) | (co << 7));
                c->f = co ? CGB_FLAG_C : 0;
                cyc = 4;
                break;
            }
            case 0x10: // STOP (also triggers CGB double-speed switch if KEY1 bit 0 armed!)
                (void)cgb_fetch8(s, rom);
                if (s->cgb_mode && (s->io[0x4D] & 0x01)) {
                    s->cgb_double_speed ^= 1;
                    s->io[0x4D] &= (uint8_t)~0x01;
                }
                cyc = 4;
                break;
            case 0x11: cgb_set_de(c, cgb_fetch16(s, rom)); cyc = 12; break;
            case 0x12: cgb_write8(s, rom, cgb_get_de(c), c->a); cyc = 8; break;
            case 0x13: cgb_set_de(c, (uint16_t)(cgb_get_de(c) + 1)); cyc = 8; break;
            case 0x14: c->d = cgb_inc8(c, c->d); cyc = 4; break;
            case 0x15: c->d = cgb_dec8(c, c->d); cyc = 4; break;
            case 0x16: c->d = cgb_fetch8(s, rom); cyc = 8; break;
            case 0x17: { // RLA
                uint8_t ci = (c->f & CGB_FLAG_C) ? 1 : 0;
                uint8_t co = (c->a >> 7) & 1;
                c->a = (uint8_t)((c->a << 1) | ci);
                c->f = co ? CGB_FLAG_C : 0;
                cyc = 4;
                break;
            }
            case 0x18: { int8_t e = (int8_t)cgb_fetch8(s, rom); c->pc = (uint16_t)(c->pc + e); cyc = 12; break; }
            case 0x19: cgb_add_hl(c, cgb_get_de(c)); cyc = 8; break;
            case 0x1A: c->a = cgb_read8(s, rom, cgb_get_de(c)); cyc = 8; break;
            case 0x1B: cgb_set_de(c, (uint16_t)(cgb_get_de(c) - 1)); cyc = 8; break;
            case 0x1C: c->e = cgb_inc8(c, c->e); cyc = 4; break;
            case 0x1D: c->e = cgb_dec8(c, c->e); cyc = 4; break;
            case 0x1E: c->e = cgb_fetch8(s, rom); cyc = 8; break;
            case 0x1F: { // RRA
                uint8_t ci = (c->f & CGB_FLAG_C) ? 1 : 0;
                uint8_t co = c->a & 1;
                c->a = (uint8_t)((c->a >> 1) | (ci << 7));
                c->f = co ? CGB_FLAG_C : 0;
                cyc = 4;
                break;
            }
            case 0x20: case 0x28: case 0x30: case 0x38: { // JR cc, r8
                int8_t e = (int8_t)cgb_fetch8(s, rom);
                if (cgb_cond(c, (op >> 3) & 3)) {
                    c->pc = (uint16_t)(c->pc + e);
                    cyc = 12;
                } else {
                    cyc = 8;
                }
                break;
            }
            case 0x21: cgb_set_hl(c, cgb_fetch16(s, rom)); cyc = 12; break;
            case 0x22: { uint16_t hl = cgb_get_hl(c); cgb_write8(s, rom, hl, c->a); cgb_set_hl(c, (uint16_t)(hl + 1)); cyc = 8; break; }
            case 0x23: cgb_set_hl(c, (uint16_t)(cgb_get_hl(c) + 1)); cyc = 8; break;
            case 0x24: c->h = cgb_inc8(c, c->h); cyc = 4; break;
            case 0x25: c->h = cgb_dec8(c, c->h); cyc = 4; break;
            case 0x26: c->h = cgb_fetch8(s, rom); cyc = 8; break;
            case 0x27: cgb_daa(c); cyc = 4; break;
            case 0x29: cgb_add_hl(c, cgb_get_hl(c)); cyc = 8; break;
            case 0x2A: { uint16_t hl = cgb_get_hl(c); c->a = cgb_read8(s, rom, hl); cgb_set_hl(c, (uint16_t)(hl + 1)); cyc = 8; break; }
            case 0x2B: cgb_set_hl(c, (uint16_t)(cgb_get_hl(c) - 1)); cyc = 8; break;
            case 0x2C: c->l = cgb_inc8(c, c->l); cyc = 4; break;
            case 0x2D: c->l = cgb_dec8(c, c->l); cyc = 4; break;
            case 0x2E: c->l = cgb_fetch8(s, rom); cyc = 8; break;
            case 0x2F: c->a = (uint8_t)~c->a; c->f |= (CGB_FLAG_N | CGB_FLAG_H); cyc = 4; break; // CPL

            case 0x31: c->sp = cgb_fetch16(s, rom); cyc = 12; break;
            case 0x32: { uint16_t hl = cgb_get_hl(c); cgb_write8(s, rom, hl, c->a); cgb_set_hl(c, (uint16_t)(hl - 1)); cyc = 8; break; }
            case 0x33: c->sp++; cyc = 8; break;
            case 0x34: { uint16_t hl = cgb_get_hl(c); cgb_write8(s, rom, hl, cgb_inc8(c, cgb_read8(s, rom, hl))); cyc = 12; break; }
            case 0x35: { uint16_t hl = cgb_get_hl(c); cgb_write8(s, rom, hl, cgb_dec8(c, cgb_read8(s, rom, hl))); cyc = 12; break; }
            case 0x36: cgb_write8(s, rom, cgb_get_hl(c), cgb_fetch8(s, rom)); cyc = 12; break;
            case 0x37: c->f = (c->f & CGB_FLAG_Z) | CGB_FLAG_C; cyc = 4; break; // SCF
            case 0x39: cgb_add_hl(c, c->sp); cyc = 8; break;
            case 0x3A: { uint16_t hl = cgb_get_hl(c); c->a = cgb_read8(s, rom, hl); cgb_set_hl(c, (uint16_t)(hl - 1)); cyc = 8; break; }
            case 0x3B: c->sp--; cyc = 8; break;
            case 0x3C: c->a = cgb_inc8(c, c->a); cyc = 4; break;
            case 0x3D: c->a = cgb_dec8(c, c->a); cyc = 4; break;
            case 0x3E: c->a = cgb_fetch8(s, rom); cyc = 8; break;
            case 0x3F: c->f = (c->f & CGB_FLAG_Z) | ((c->f & CGB_FLAG_C) ? 0 : CGB_FLAG_C); cyc = 4; break; // CCF

            // 0xC0..0xFF control, stack, immediate ALU, I/O
            case 0xC0: case 0xC8: case 0xD0: case 0xD8: // RET cc
                if (cgb_cond(c, (op >> 3) & 3)) { c->pc = cgb_pop16(s, rom); cyc = 20; }
                else { cyc = 8; }
                break;
            case 0xC1: cgb_set_bc(c, cgb_pop16(s, rom)); cyc = 12; break;
            case 0xD1: cgb_set_de(c, cgb_pop16(s, rom)); cyc = 12; break;
            case 0xE1: cgb_set_hl(c, cgb_pop16(s, rom)); cyc = 12; break;
            case 0xF1: cgb_set_af(c, cgb_pop16(s, rom)); cyc = 12; break;

            case 0xC2: case 0xCA: case 0xD2: case 0xDA: { // JP cc, a16
                uint16_t a = cgb_fetch16(s, rom);
                if (cgb_cond(c, (op >> 3) & 3)) { c->pc = a; cyc = 16; }
                else { cyc = 12; }
                break;
            }
            case 0xC3: c->pc = cgb_fetch16(s, rom); cyc = 16; break; // JP a16
            case 0xC4: case 0xCC: case 0xD4: case 0xDC: { // CALL cc, a16
                uint16_t a = cgb_fetch16(s, rom);
                if (cgb_cond(c, (op >> 3) & 3)) { cgb_push16(s, rom, c->pc); c->pc = a; cyc = 24; }
                else { cyc = 12; }
                break;
            }
            case 0xC5: cgb_push16(s, rom, cgb_get_bc(c)); cyc = 16; break;
            case 0xD5: cgb_push16(s, rom, cgb_get_de(c)); cyc = 16; break;
            case 0xE5: cgb_push16(s, rom, cgb_get_hl(c)); cyc = 16; break;
            case 0xF5: cgb_push16(s, rom, cgb_get_af(c)); cyc = 16; break;

            case 0xC6: case 0xCE: case 0xD6: case 0xDE:
            case 0xE6: case 0xEE: case 0xF6: case 0xFE: // ALU A, d8
                cgb_alu_op(c, (op >> 3) & 7, cgb_fetch8(s, rom));
                cyc = 8;
                break;

            case 0xC7: case 0xCF: case 0xD7: case 0xDF:
            case 0xE7: case 0xEF: case 0xF7: case 0xFF: // RST n
                cgb_push16(s, rom, c->pc);
                c->pc = (uint16_t)(op & 0x38);
                cyc = 16;
                break;

            case 0xC9: c->pc = cgb_pop16(s, rom); cyc = 16; break; // RET
            case 0xCB: cyc = cgb_exec_cb(s, rom); break;
            case 0xCD: { uint16_t a = cgb_fetch16(s, rom); cgb_push16(s, rom, c->pc); c->pc = a; cyc = 24; break; }
            case 0xD9: c->pc = cgb_pop16(s, rom); c->ime = 1; cyc = 16; break; // RETI

            case 0xE0: cgb_write8(s, rom, (uint16_t)(0xFF00 | cgb_fetch8(s, rom)), c->a); cyc = 12; break;
            case 0xE2: cgb_write8(s, rom, (uint16_t)(0xFF00 | c->c), c->a); cyc = 8; break;
            case 0xE8: c->sp = cgb_add_sp_r8(c, (int8_t)cgb_fetch8(s, rom)); cyc = 16; break;
            case 0xE9: c->pc = cgb_get_hl(c); cyc = 4; break; // JP (HL)
            case 0xEA: cgb_write8(s, rom, cgb_fetch16(s, rom), c->a); cyc = 16; break;

            case 0xF0: c->a = cgb_read8(s, rom, (uint16_t)(0xFF00 | cgb_fetch8(s, rom))); cyc = 12; break;
            case 0xF2: c->a = cgb_read8(s, rom, (uint16_t)(0xFF00 | c->c)); cyc = 8; break;
            case 0xF3: c->ime = 0; c->ime_delay = 0; cyc = 4; break; // DI
            case 0xF8: cgb_set_hl(c, cgb_add_sp_r8(c, (int8_t)cgb_fetch8(s, rom))); cyc = 12; break;
            case 0xF9: c->sp = cgb_get_hl(c); cyc = 8; break; // LD SP, HL
            case 0xFA: c->a = cgb_read8(s, rom, cgb_fetch16(s, rom)); cyc = 16; break;
            case 0xFB: c->ime_delay = 1; cyc = 4; break; // EI

            default:
                // Undefined SM83 opcodes (0xD3, 0xDB, 0xDD, 0xE3, 0xE4, 0xEB, 0xEC, 0xED, 0xF4, 0xFC, 0xFD)
                cyc = 4;
                break;
        }
    }

    if (enable_ime_after) {
        c->ime = 1;
    }
    return cyc;
}

// Run exactly 1 DMG/CGB frame (70224 PPU dots; 140448 CPU T-cycles in CGB double-speed) with HALT fast-forward!
CGB_HD_NOINLINE void cgb_run_frame(CGbState* s, const CGbRom* rom) {
    uint32_t target = s->cgb_double_speed ? (CGB_FRAME_CYCLES * 2u) : CGB_FRAME_CYCLES;
    uint32_t elapsed = 0;

    #pragma unroll 1
    while (elapsed < target) {
        // Cycle-exact HALT fast-forward: jump directly to next VBlank/STAT/Timer event or frame end
        if (s->cpu.halted && !s->hdma_active && ((s->ie & s->io[0x0F] & 0x1F) == 0)) {
            uint32_t rem = target - elapsed;
            uint32_t jump = rem;
            uint32_t mul = s->cgb_double_speed ? 2u : 1u;
            if (s->io[0x40] & 0x80) {
                if (s->ie & CGB_INT_STAT) {
                    uint32_t to_line = (uint32_t)(CGB_DOTS_PER_LINE - s->ppu_dot) * mul;
                    if (to_line < jump) jump = to_line;
                } else if ((s->ie & CGB_INT_VBLANK) && s->ppu_ly < CGB_LINES_VISIBLE) {
                    uint32_t to_vb = ((uint32_t)(CGB_LINES_VISIBLE - s->ppu_ly) * CGB_DOTS_PER_LINE - s->ppu_dot) * mul;
                    if (to_vb < jump) jump = to_vb;
                }
            }
            // If timer interrupt enabled, bound jump to next timer overflow
            uint8_t tac = s->io[0x07];
            if ((tac & 0x04) && (s->ie & CGB_INT_TIMER)) {
                uint32_t step = (tac & 0x03) == 0 ? 1024u :
                                (tac & 0x03) == 1 ? 16u   :
                                (tac & 0x03) == 2 ? 64u   : 256u;
                uint32_t to_tick = step - (s->div_counter & (step - 1u));
                uint32_t ticks_to_ovf = (uint32_t)(256u - s->io[0x05]);
                uint32_t to_ovf = to_tick + (ticks_to_ovf > 1 ? (ticks_to_ovf - 1) * step : 0);
                if (to_ovf < jump) jump = to_ovf;
            }
            if (jump < 4) jump = 4;
            cgb_tick_hw(s, rom, jump);
            s->cpu.total_cycles += jump;
            elapsed += jump;
            continue;
        }

        uint32_t cyc = cgb_cpu_step(s, rom);
        cgb_tick_hw(s, rom, cyc);
        s->cpu.total_cycles += cyc;
        elapsed += cyc;
    }

    s->frame++;
}

#endif // CGB_CPU_H
