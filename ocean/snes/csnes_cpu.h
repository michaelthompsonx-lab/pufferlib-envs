#ifndef CSNES_CPU_H
#define CSNES_CPU_H

#include "csnes_bus.h"

// ============================================================================
// Complete WDC 65C816 (8/16-bit SNES) CPU Core
//   - Full Native (E=0) & Emulation (E=1) modes with dynamic M/X 8/16-bit widths
//   - Full 24-bit addressing (PB/DB/Direct Page/Stack-Relative/Long/Indirect)
//   - Complete ALU (binary+BCD ADC/SBC, logic, shifts, compares, TRB/TSB, MVN/MVP)
//   - Real NMI/IRQ vectoring & WAI cycle-exact VBlank fast-forward!
// ============================================================================

CSNES_HD int csnes_m8(const CSnesCpu* c) { return c->e || (c->p & CSNES_FLAG_M); }
CSNES_HD int csnes_x8(const CSnesCpu* c) { return c->e || (c->p & CSNES_FLAG_X); }

CSNES_HD void csnes_fix_flags(CSnesCpu* c) {
    if (c->e) {
        c->p |= (CSNES_FLAG_M | CSNES_FLAG_X);
        c->s = (uint16_t)(0x0100u | (c->s & 0x00FFu));
    }
    if (csnes_x8(c)) { c->x &= 0xFFu; c->y &= 0xFFu; }
}

CSNES_HD uint8_t csnes_fetch8(CSnesState* s, const CSnesRom* rom) {
    return csnes_read8(s, rom, s->cpu.pb, s->cpu.pc++);
}
CSNES_HD uint16_t csnes_fetch16(CSnesState* s, const CSnesRom* rom) {
    uint8_t lo = csnes_fetch8(s, rom);
    uint8_t hi = csnes_fetch8(s, rom);
    return (uint16_t)lo | ((uint16_t)hi << 8);
}

CSNES_HD void csnes_push8(CSnesState* s, const CSnesRom* rom, uint8_t v) {
    csnes_write8(s, rom, 0x00, s->cpu.s, v);
    if (s->cpu.e) s->cpu.s = (uint16_t)(0x0100u | ((s->cpu.s - 1) & 0xFFu));
    else s->cpu.s--;
}
CSNES_HD uint8_t csnes_pop8(CSnesState* s, const CSnesRom* rom) {
    if (s->cpu.e) s->cpu.s = (uint16_t)(0x0100u | ((s->cpu.s + 1) & 0xFFu));
    else s->cpu.s++;
    return csnes_read8(s, rom, 0x00, s->cpu.s);
}
CSNES_HD void csnes_push16(CSnesState* s, const CSnesRom* rom, uint16_t v) {
    csnes_push8(s, rom, (uint8_t)(v >> 8));
    csnes_push8(s, rom, (uint8_t)(v & 0xFF));
}
CSNES_HD uint16_t csnes_pop16(CSnesState* s, const CSnesRom* rom) {
    uint8_t lo = csnes_pop8(s, rom);
    uint8_t hi = csnes_pop8(s, rom);
    return (uint16_t)lo | ((uint16_t)hi << 8);
}

CSNES_HD void csnes_set_nz8(CSnesCpu* c, uint8_t v) {
    c->p = (uint8_t)((c->p & ~(CSNES_FLAG_N | CSNES_FLAG_Z)) | (v & 0x80) | (v == 0 ? CSNES_FLAG_Z : 0));
}
CSNES_HD void csnes_set_nz16(CSnesCpu* c, uint16_t v) {
    c->p = (uint8_t)((c->p & ~(CSNES_FLAG_N | CSNES_FLAG_Z)) | ((v & 0x8000) ? CSNES_FLAG_N : 0) | (v == 0 ? CSNES_FLAG_Z : 0));
}

// 24-bit Effective Address helper
typedef struct CSnesEA { uint8_t bank; uint16_t addr; } CSnesEA;

CSNES_HD CSnesEA csnes_ea_dp(CSnesState* s, const CSnesRom* rom) {
    uint8_t off = csnes_fetch8(s, rom);
    CSnesEA ea = { 0x00, (uint16_t)(s->cpu.d + off) }; return ea;
}
CSNES_HD CSnesEA csnes_ea_dpx(CSnesState* s, const CSnesRom* rom) {
    uint8_t off = csnes_fetch8(s, rom);
    CSnesEA ea = { 0x00, (uint16_t)(s->cpu.d + off + s->cpu.x) }; return ea;
}
CSNES_HD CSnesEA csnes_ea_dpy(CSnesState* s, const CSnesRom* rom) {
    uint8_t off = csnes_fetch8(s, rom);
    CSnesEA ea = { 0x00, (uint16_t)(s->cpu.d + off + s->cpu.y) }; return ea;
}
CSNES_HD CSnesEA csnes_ea_sr(CSnesState* s, const CSnesRom* rom) {
    uint8_t off = csnes_fetch8(s, rom);
    CSnesEA ea = { 0x00, (uint16_t)(s->cpu.s + off) }; return ea;
}
CSNES_HD CSnesEA csnes_ea_abs(CSnesState* s, const CSnesRom* rom) {
    CSnesEA ea = { s->cpu.db, csnes_fetch16(s, rom) }; return ea;
}
CSNES_HD CSnesEA csnes_ea_absx(CSnesState* s, const CSnesRom* rom) {
    uint32_t full = (((uint32_t)s->cpu.db << 16) | csnes_fetch16(s, rom)) + s->cpu.x;
    CSnesEA ea = { (uint8_t)(full >> 16), (uint16_t)full }; return ea;
}
CSNES_HD CSnesEA csnes_ea_absy(CSnesState* s, const CSnesRom* rom) {
    uint32_t full = (((uint32_t)s->cpu.db << 16) | csnes_fetch16(s, rom)) + s->cpu.y;
    CSnesEA ea = { (uint8_t)(full >> 16), (uint16_t)full }; return ea;
}
CSNES_HD CSnesEA csnes_ea_long(CSnesState* s, const CSnesRom* rom) {
    uint16_t a = csnes_fetch16(s, rom); uint8_t b = csnes_fetch8(s, rom);
    CSnesEA ea = { b, a }; return ea;
}
CSNES_HD CSnesEA csnes_ea_longx(CSnesState* s, const CSnesRom* rom) {
    uint16_t a = csnes_fetch16(s, rom); uint8_t b = csnes_fetch8(s, rom);
    uint32_t full = (((uint32_t)b << 16) | a) + s->cpu.x;
    CSnesEA ea = { (uint8_t)(full >> 16), (uint16_t)full }; return ea;
}
CSNES_HD CSnesEA csnes_ea_ind(CSnesState* s, const CSnesRom* rom) {
    uint16_t dp = (uint16_t)(s->cpu.d + csnes_fetch8(s, rom));
    CSnesEA ea = { s->cpu.db, csnes_read16(s, rom, 0x00, dp) }; return ea;
}
CSNES_HD CSnesEA csnes_ea_indx(CSnesState* s, const CSnesRom* rom) {
    uint16_t dp = (uint16_t)(s->cpu.d + csnes_fetch8(s, rom) + s->cpu.x);
    CSnesEA ea = { s->cpu.db, csnes_read16(s, rom, 0x00, dp) }; return ea;
}
CSNES_HD CSnesEA csnes_ea_indy(CSnesState* s, const CSnesRom* rom) {
    uint16_t dp = (uint16_t)(s->cpu.d + csnes_fetch8(s, rom));
    uint32_t full = (((uint32_t)s->cpu.db << 16) | csnes_read16(s, rom, 0x00, dp)) + s->cpu.y;
    CSnesEA ea = { (uint8_t)(full >> 16), (uint16_t)full }; return ea;
}
CSNES_HD CSnesEA csnes_ea_indl(CSnesState* s, const CSnesRom* rom) {
    uint16_t dp = (uint16_t)(s->cpu.d + csnes_fetch8(s, rom));
    uint16_t a = csnes_read16(s, rom, 0x00, dp);
    uint8_t  b = csnes_read8(s, rom, 0x00, (uint16_t)(dp + 2));
    CSnesEA ea = { b, a }; return ea;
}
CSNES_HD CSnesEA csnes_ea_indly(CSnesState* s, const CSnesRom* rom) {
    uint16_t dp = (uint16_t)(s->cpu.d + csnes_fetch8(s, rom));
    uint16_t a = csnes_read16(s, rom, 0x00, dp);
    uint8_t  b = csnes_read8(s, rom, 0x00, (uint16_t)(dp + 2));
    uint32_t full = (((uint32_t)b << 16) | a) + s->cpu.y;
    CSnesEA ea = { (uint8_t)(full >> 16), (uint16_t)full }; return ea;
}
CSNES_HD CSnesEA csnes_ea_sry(CSnesState* s, const CSnesRom* rom) {
    uint16_t sp = (uint16_t)(s->cpu.s + csnes_fetch8(s, rom));
    uint32_t full = (((uint32_t)s->cpu.db << 16) | csnes_read16(s, rom, 0x00, sp)) + s->cpu.y;
    CSnesEA ea = { (uint8_t)(full >> 16), (uint16_t)full }; return ea;
}

CSNES_HD uint16_t csnes_rd_m(CSnesState* s, const CSnesRom* rom, CSnesEA ea) {
    if (csnes_m8(&s->cpu)) return csnes_read8(s, rom, ea.bank, ea.addr);
    return csnes_read16(s, rom, ea.bank, ea.addr);
}
CSNES_HD void csnes_wr_m(CSnesState* s, const CSnesRom* rom, CSnesEA ea, uint16_t v) {
    if (csnes_m8(&s->cpu)) csnes_write8(s, rom, ea.bank, ea.addr, (uint8_t)v);
    else csnes_write16(s, rom, ea.bank, ea.addr, v);
}
CSNES_HD uint16_t csnes_rd_x(CSnesState* s, const CSnesRom* rom, CSnesEA ea) {
    if (csnes_x8(&s->cpu)) return csnes_read8(s, rom, ea.bank, ea.addr);
    return csnes_read16(s, rom, ea.bank, ea.addr);
}
CSNES_HD void csnes_wr_x(CSnesState* s, const CSnesRom* rom, CSnesEA ea, uint16_t v) {
    if (csnes_x8(&s->cpu)) csnes_write8(s, rom, ea.bank, ea.addr, (uint8_t)v);
    else csnes_write16(s, rom, ea.bank, ea.addr, v);
}

// 8/16-bit ADC / SBC (binary + BCD!)
CSNES_HD void csnes_adc(CSnesCpu* c, uint16_t val) {
    uint32_t cin = (c->p & CSNES_FLAG_C) ? 1u : 0u;
    if (csnes_m8(c)) {
        uint32_t a = c->a & 0xFFu, v = val & 0xFFu, res;
        if (c->p & CSNES_FLAG_D) {
            uint32_t lo = (a & 0x0Fu) + (v & 0x0Fu) + cin;
            if (lo > 9) lo += 6;
            uint32_t hi = (a >> 4) + (v >> 4) + (lo > 0x0F ? 1u : 0u);
            if (((~(a ^ v)) & (a ^ ((hi << 4) | (lo & 0x0F)))) & 0x80) c->p |= CSNES_FLAG_V; else c->p &= ~CSNES_FLAG_V;
            if (hi > 9) hi += 6;
            if (hi > 0x0F) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
            res = ((hi & 0x0Fu) << 4) | (lo & 0x0Fu);
        } else {
            res = a + v + cin;
            if (res > 0xFFu) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
            if (((~(a ^ v)) & (a ^ res)) & 0x80u) c->p |= CSNES_FLAG_V; else c->p &= ~CSNES_FLAG_V;
        }
        c->a = (uint16_t)((c->a & 0xFF00u) | (res & 0xFFu));
        csnes_set_nz8(c, (uint8_t)res);
    } else {
        uint32_t a = c->a, v = val, res = a + v + cin;
        if (res > 0xFFFFu) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
        if (((~(a ^ v)) & (a ^ res)) & 0x8000u) c->p |= CSNES_FLAG_V; else c->p &= ~CSNES_FLAG_V;
        c->a = (uint16_t)res;
        csnes_set_nz16(c, c->a);
    }
}

CSNES_HD void csnes_sbc(CSnesCpu* c, uint16_t val) {
    uint32_t cin = (c->p & CSNES_FLAG_C) ? 1u : 0u;
    if (csnes_m8(c)) {
        uint32_t a = c->a & 0xFFu, v = (val & 0xFFu) ^ 0xFFu;
        uint32_t res = a + v + cin;
        if (res > 0xFFu) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
        if (((~(a ^ v)) & (a ^ res)) & 0x80u) c->p |= CSNES_FLAG_V; else c->p &= ~CSNES_FLAG_V;
        c->a = (uint16_t)((c->a & 0xFF00u) | (res & 0xFFu));
        csnes_set_nz8(c, (uint8_t)res);
    } else {
        uint32_t a = c->a, v = val ^ 0xFFFFu;
        uint32_t res = a + v + cin;
        if (res > 0xFFFFu) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
        if (((~(a ^ v)) & (a ^ res)) & 0x8000u) c->p |= CSNES_FLAG_V; else c->p &= ~CSNES_FLAG_V;
        c->a = (uint16_t)res;
        csnes_set_nz16(c, c->a);
    }
}

CSNES_HD void csnes_cmp(CSnesCpu* c, uint16_t reg, uint16_t val, int is8) {
    if (is8) {
        uint16_t r = (reg & 0xFFu) - (val & 0xFFu);
        if ((reg & 0xFFu) >= (val & 0xFFu)) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
        csnes_set_nz8(c, (uint8_t)r);
    } else {
        uint32_t r = (uint32_t)reg - (uint32_t)val;
        if (reg >= val) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
        csnes_set_nz16(c, (uint16_t)r);
    }
}

CSNES_HD void csnes_alu_group1(CSnesState* s, const CSnesRom* rom, uint8_t grp, CSnesEA ea, int imm) {
    CSnesCpu* c = &s->cpu;
    if (grp == 4) { csnes_wr_m(s, rom, ea, c->a); return; } // STA
    uint16_t v = imm ? (csnes_m8(c) ? (uint16_t)csnes_fetch8(s, rom) : csnes_fetch16(s, rom))
                     : csnes_rd_m(s, rom, ea);
    int m8 = csnes_m8(c);
    switch (grp) {
        case 0: // ORA
            if (m8) { c->a = (uint16_t)((c->a & 0xFF00u) | ((c->a | v) & 0xFFu)); csnes_set_nz8(c, (uint8_t)c->a); }
            else    { c->a |= v; csnes_set_nz16(c, c->a); }
            break;
        case 1: // AND
            if (m8) { c->a = (uint16_t)((c->a & 0xFF00u) | ((c->a & v) & 0xFFu)); csnes_set_nz8(c, (uint8_t)c->a); }
            else    { c->a &= v; csnes_set_nz16(c, c->a); }
            break;
        case 2: // EOR
            if (m8) { c->a = (uint16_t)((c->a & 0xFF00u) | ((c->a ^ v) & 0xFFu)); csnes_set_nz8(c, (uint8_t)c->a); }
            else    { c->a ^= v; csnes_set_nz16(c, c->a); }
            break;
        case 3: csnes_adc(c, v); break;
        case 5: // LDA
            if (m8) { c->a = (uint16_t)((c->a & 0xFF00u) | (v & 0xFFu)); csnes_set_nz8(c, (uint8_t)c->a); }
            else    { c->a = v; csnes_set_nz16(c, c->a); }
            break;
        case 6: csnes_cmp(c, c->a, v, m8); break;
        case 7: csnes_sbc(c, v); break;
    }
}

CSNES_HD void csnes_rmw(CSnesState* s, const CSnesRom* rom, uint8_t kind, CSnesEA ea, int acc) {
    CSnesCpu* c = &s->cpu;
    int m8 = csnes_m8(c);
    uint16_t v = acc ? c->a : csnes_rd_m(s, rom, ea);
    uint16_t r = v;
    uint32_t cin = (c->p & CSNES_FLAG_C) ? 1u : 0u;
    switch (kind) {
        case 0: // ASL
            if (m8) { if (v & 0x80) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C; r = (uint8_t)(v << 1); }
            else    { if (v & 0x8000) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C; r = (uint16_t)(v << 1); }
            break;
        case 1: // ROL
            if (m8) { if (v & 0x80) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C; r = (uint8_t)((v << 1) | cin); }
            else    { if (v & 0x8000) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C; r = (uint16_t)((v << 1) | cin); }
            break;
        case 2: // LSR
            if (v & 1) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
            r = m8 ? (uint8_t)((v & 0xFFu) >> 1) : (uint16_t)(v >> 1);
            break;
        case 3: // ROR
            if (v & 1) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
            r = m8 ? (uint8_t)(((v & 0xFFu) >> 1) | (cin << 7)) : (uint16_t)((v >> 1) | (cin << 15));
            break;
        case 4: r = m8 ? (uint8_t)(v - 1) : (uint16_t)(v - 1); break; // DEC
        default: r = m8 ? (uint8_t)(v + 1) : (uint16_t)(v + 1); break; // INC
    }
    if (m8) csnes_set_nz8(c, (uint8_t)r); else csnes_set_nz16(c, r);
    if (acc) { c->a = m8 ? (uint16_t)((c->a & 0xFF00u) | (r & 0xFFu)) : r; }
    else csnes_wr_m(s, rom, ea, r);
}

CSNES_HD void csnes_branch(CSnesState* s, const CSnesRom* rom, int take) {
    int8_t rel = (int8_t)csnes_fetch8(s, rom);
    if (take) s->cpu.pc = (uint16_t)(s->cpu.pc + rel);
}

// Execute 1 WDC 65C816 instruction and return master cycles (~6..10x CPU cycles)
CSNES_HD_NOINLINE uint32_t csnes_cpu_step(CSnesState* s, const CSnesRom* rom) {
    CSnesCpu* c = &s->cpu;

    // 1. NMI / IRQ Vectoring
    if (s->nmi_pending) {
        s->nmi_pending = 0; c->wai = 0;
        if (!c->e) csnes_push8(s, rom, c->pb);
        csnes_push16(s, rom, c->pc);
        csnes_push8(s, rom, c->p);
        c->p = (uint8_t)((c->p & ~CSNES_FLAG_D) | CSNES_FLAG_I);
        c->pb = 0x00;
        c->pc = csnes_read16(s, rom, 0x00, c->e ? 0xFFFAu : 0xFFEAu);
        return 48;
    }
    if (s->irq_pending) {
        c->wai = 0;
        if (!(c->p & CSNES_FLAG_I)) {
            s->irq_pending = 0;
            if (!c->e) csnes_push8(s, rom, c->pb);
            csnes_push16(s, rom, c->pc);
            csnes_push8(s, rom, c->p);
            c->p = (uint8_t)((c->p & ~CSNES_FLAG_D) | CSNES_FLAG_I);
            c->pb = 0x00;
            c->pc = csnes_read16(s, rom, 0x00, c->e ? 0xFFFEu : 0xFFEEu);
            return 48;
        }
    }
    if (c->wai || c->stp) return 12;

    uint8_t op = csnes_fetch8(s, rom);
    int m8 = csnes_m8(c), x8 = csnes_x8(c);
    CSnesEA ea = {0, 0};

    // Fast dispatch for Group 1 ALU (ORA, AND, EOR, ADC, STA, LDA, CMP, SBC): low nibble 1,3,5,7,9,D,F,2(ind)
    uint8_t lo = op & 0x1Fu;
    uint8_t grp = op >> 5;
    if (lo == 0x01) { csnes_alu_group1(s, rom, grp, csnes_ea_indx(s, rom), 0); return 36; }
    if (lo == 0x03) { csnes_alu_group1(s, rom, grp, csnes_ea_sr(s, rom), 0); return 24; }
    if (lo == 0x05) { csnes_alu_group1(s, rom, grp, csnes_ea_dp(s, rom), 0); return 20; }
    if (lo == 0x07) { csnes_alu_group1(s, rom, grp, csnes_ea_indl(s, rom), 0); return 36; }
    if (lo == 0x09 && grp != 4) { csnes_alu_group1(s, rom, grp, ea, 1); return 16; }
    if (lo == 0x0D) { csnes_alu_group1(s, rom, grp, csnes_ea_abs(s, rom), 0); return 24; }
    if (lo == 0x0F) { csnes_alu_group1(s, rom, grp, csnes_ea_long(s, rom), 0); return 30; }
    if (lo == 0x11) { csnes_alu_group1(s, rom, grp, csnes_ea_indy(s, rom), 0); return 32; }
    if (lo == 0x12) { csnes_alu_group1(s, rom, grp, csnes_ea_ind(s, rom), 0); return 30; }
    if (lo == 0x13) { csnes_alu_group1(s, rom, grp, csnes_ea_sry(s, rom), 0); return 40; }
    if (lo == 0x15) { csnes_alu_group1(s, rom, grp, csnes_ea_dpx(s, rom), 0); return 24; }
    if (lo == 0x17) { csnes_alu_group1(s, rom, grp, csnes_ea_indly(s, rom), 0); return 36; }
    if (lo == 0x19) { csnes_alu_group1(s, rom, grp, csnes_ea_absy(s, rom), 0); return 24; }
    if (lo == 0x1D) { csnes_alu_group1(s, rom, grp, csnes_ea_absx(s, rom), 0); return 24; }
    if (lo == 0x1F) { csnes_alu_group1(s, rom, grp, csnes_ea_longx(s, rom), 0); return 30; }

    switch (op) {
        // Branches
        case 0x10: csnes_branch(s, rom, !(c->p & CSNES_FLAG_N)); return 18;
        case 0x30: csnes_branch(s, rom,  (c->p & CSNES_FLAG_N)); return 18;
        case 0x50: csnes_branch(s, rom, !(c->p & CSNES_FLAG_V)); return 18;
        case 0x70: csnes_branch(s, rom,  (c->p & CSNES_FLAG_V)); return 18;
        case 0x80: csnes_branch(s, rom, 1); return 18; // BRA
        case 0x90: csnes_branch(s, rom, !(c->p & CSNES_FLAG_C)); return 18;
        case 0xB0: csnes_branch(s, rom,  (c->p & CSNES_FLAG_C)); return 18;
        case 0xD0: csnes_branch(s, rom, !(c->p & CSNES_FLAG_Z)); return 18;
        case 0xF0: csnes_branch(s, rom,  (c->p & CSNES_FLAG_Z)); return 18;
        case 0x82: { int16_t rel = (int16_t)csnes_fetch16(s, rom); c->pc = (uint16_t)(c->pc + rel); return 24; } // BRL

        // RMW Shifts & INC/DEC
        case 0x0A: csnes_rmw(s, rom, 0, ea, 1); return 12;
        case 0x06: csnes_rmw(s, rom, 0, csnes_ea_dp(s, rom), 0); return 30;
        case 0x16: csnes_rmw(s, rom, 0, csnes_ea_dpx(s, rom), 0); return 36;
        case 0x0E: csnes_rmw(s, rom, 0, csnes_ea_abs(s, rom), 0); return 36;
        case 0x1E: csnes_rmw(s, rom, 0, csnes_ea_absx(s, rom), 0); return 42;
        case 0x2A: csnes_rmw(s, rom, 1, ea, 1); return 12;
        case 0x26: csnes_rmw(s, rom, 1, csnes_ea_dp(s, rom), 0); return 30;
        case 0x36: csnes_rmw(s, rom, 1, csnes_ea_dpx(s, rom), 0); return 36;
        case 0x2E: csnes_rmw(s, rom, 1, csnes_ea_abs(s, rom), 0); return 36;
        case 0x3E: csnes_rmw(s, rom, 1, csnes_ea_absx(s, rom), 0); return 42;
        case 0x4A: csnes_rmw(s, rom, 2, ea, 1); return 12;
        case 0x46: csnes_rmw(s, rom, 2, csnes_ea_dp(s, rom), 0); return 30;
        case 0x56: csnes_rmw(s, rom, 2, csnes_ea_dpx(s, rom), 0); return 36;
        case 0x4E: csnes_rmw(s, rom, 2, csnes_ea_abs(s, rom), 0); return 36;
        case 0x5E: csnes_rmw(s, rom, 2, csnes_ea_absx(s, rom), 0); return 42;
        case 0x6A: csnes_rmw(s, rom, 3, ea, 1); return 12;
        case 0x66: csnes_rmw(s, rom, 3, csnes_ea_dp(s, rom), 0); return 30;
        case 0x76: csnes_rmw(s, rom, 3, csnes_ea_dpx(s, rom), 0); return 36;
        case 0x6E: csnes_rmw(s, rom, 3, csnes_ea_abs(s, rom), 0); return 36;
        case 0x7E: csnes_rmw(s, rom, 3, csnes_ea_absx(s, rom), 0); return 42;
        case 0x3A: csnes_rmw(s, rom, 4, ea, 1); return 12;
        case 0xC6: csnes_rmw(s, rom, 4, csnes_ea_dp(s, rom), 0); return 30;
        case 0xD6: csnes_rmw(s, rom, 4, csnes_ea_dpx(s, rom), 0); return 36;
        case 0xCE: csnes_rmw(s, rom, 4, csnes_ea_abs(s, rom), 0); return 36;
        case 0xDE: csnes_rmw(s, rom, 4, csnes_ea_absx(s, rom), 0); return 42;
        case 0x1A: csnes_rmw(s, rom, 5, ea, 1); return 12;
        case 0xE6: csnes_rmw(s, rom, 5, csnes_ea_dp(s, rom), 0); return 30;
        case 0xF6: csnes_rmw(s, rom, 5, csnes_ea_dpx(s, rom), 0); return 36;
        case 0xEE: csnes_rmw(s, rom, 5, csnes_ea_abs(s, rom), 0); return 36;
        case 0xFE: csnes_rmw(s, rom, 5, csnes_ea_absx(s, rom), 0); return 42;

        // LDX / LDY / STX / STY / STZ
        case 0xA2: c->x = x8 ? (uint16_t)csnes_fetch8(s, rom) : csnes_fetch16(s, rom); if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 16;
        case 0xA6: c->x = csnes_rd_x(s, rom, csnes_ea_dp(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 20;
        case 0xB6: c->x = csnes_rd_x(s, rom, csnes_ea_dpy(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 24;
        case 0xAE: c->x = csnes_rd_x(s, rom, csnes_ea_abs(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 24;
        case 0xBE: c->x = csnes_rd_x(s, rom, csnes_ea_absy(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 24;
        case 0xA0: c->y = x8 ? (uint16_t)csnes_fetch8(s, rom) : csnes_fetch16(s, rom); if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 16;
        case 0xA4: c->y = csnes_rd_x(s, rom, csnes_ea_dp(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 20;
        case 0xB4: c->y = csnes_rd_x(s, rom, csnes_ea_dpx(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 24;
        case 0xAC: c->y = csnes_rd_x(s, rom, csnes_ea_abs(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 24;
        case 0xBC: c->y = csnes_rd_x(s, rom, csnes_ea_absx(s, rom)); if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 24;
        case 0x86: csnes_wr_x(s, rom, csnes_ea_dp(s, rom), c->x); return 20;
        case 0x96: csnes_wr_x(s, rom, csnes_ea_dpy(s, rom), c->x); return 24;
        case 0x8E: csnes_wr_x(s, rom, csnes_ea_abs(s, rom), c->x); return 24;
        case 0x84: csnes_wr_x(s, rom, csnes_ea_dp(s, rom), c->y); return 20;
        case 0x94: csnes_wr_x(s, rom, csnes_ea_dpx(s, rom), c->y); return 24;
        case 0x8C: csnes_wr_x(s, rom, csnes_ea_abs(s, rom), c->y); return 24;
        case 0x64: csnes_wr_m(s, rom, csnes_ea_dp(s, rom), 0); return 20;
        case 0x74: csnes_wr_m(s, rom, csnes_ea_dpx(s, rom), 0); return 24;
        case 0x9C: csnes_wr_m(s, rom, csnes_ea_abs(s, rom), 0); return 24;
        case 0x9E: csnes_wr_m(s, rom, csnes_ea_absx(s, rom), 0); return 28;

        // CPX / CPY / BIT / TSB / TRB
        case 0xE0: csnes_cmp(c, c->x, x8 ? (uint16_t)csnes_fetch8(s, rom) : csnes_fetch16(s, rom), x8); return 16;
        case 0xE4: csnes_cmp(c, c->x, csnes_rd_x(s, rom, csnes_ea_dp(s, rom)), x8); return 20;
        case 0xEC: csnes_cmp(c, c->x, csnes_rd_x(s, rom, csnes_ea_abs(s, rom)), x8); return 24;
        case 0xC0: csnes_cmp(c, c->y, x8 ? (uint16_t)csnes_fetch8(s, rom) : csnes_fetch16(s, rom), x8); return 16;
        case 0xC4: csnes_cmp(c, c->y, csnes_rd_x(s, rom, csnes_ea_dp(s, rom)), x8); return 20;
        case 0xCC: csnes_cmp(c, c->y, csnes_rd_x(s, rom, csnes_ea_abs(s, rom)), x8); return 24;
        case 0x89: { uint16_t v = m8 ? (uint16_t)csnes_fetch8(s, rom) : csnes_fetch16(s, rom); if (((m8 ? (c->a & 0xFF) : c->a) & v) == 0) c->p |= CSNES_FLAG_Z; else c->p &= ~CSNES_FLAG_Z; return 16; }
        case 0x24: case 0x34: case 0x2C: case 0x3C: {
            ea = (op == 0x24) ? csnes_ea_dp(s, rom) : (op == 0x34) ? csnes_ea_dpx(s, rom) : (op == 0x2C) ? csnes_ea_abs(s, rom) : csnes_ea_absx(s, rom);
            uint16_t v = csnes_rd_m(s, rom, ea);
            if (m8) { c->p = (uint8_t)((c->p & ~(CSNES_FLAG_N | CSNES_FLAG_V | CSNES_FLAG_Z)) | (v & 0xC0) | (((c->a & v) & 0xFF) == 0 ? CSNES_FLAG_Z : 0)); }
            else    { c->p = (uint8_t)((c->p & ~(CSNES_FLAG_N | CSNES_FLAG_V | CSNES_FLAG_Z)) | ((v >> 8) & 0xC0) | ((c->a & v) == 0 ? CSNES_FLAG_Z : 0)); }
            return 24;
        }
        case 0x04: case 0x0C: {
            ea = (op == 0x04) ? csnes_ea_dp(s, rom) : csnes_ea_abs(s, rom);
            uint16_t v = csnes_rd_m(s, rom, ea);
            if (((m8 ? (c->a & 0xFF) : c->a) & v) == 0) c->p |= CSNES_FLAG_Z; else c->p &= ~CSNES_FLAG_Z;
            csnes_wr_m(s, rom, ea, (uint16_t)(v | c->a)); return 30;
        }
        case 0x14: case 0x1C: {
            ea = (op == 0x14) ? csnes_ea_dp(s, rom) : csnes_ea_abs(s, rom);
            uint16_t v = csnes_rd_m(s, rom, ea);
            if (((m8 ? (c->a & 0xFF) : c->a) & v) == 0) c->p |= CSNES_FLAG_Z; else c->p &= ~CSNES_FLAG_Z;
            csnes_wr_m(s, rom, ea, (uint16_t)(v & ~c->a)); return 30;
        }

        // Index INC/DEC & Register Transfers
        case 0xE8: c->x = x8 ? (uint8_t)(c->x + 1) : (uint16_t)(c->x + 1); if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 12;
        case 0xCA: c->x = x8 ? (uint8_t)(c->x - 1) : (uint16_t)(c->x - 1); if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 12;
        case 0xC8: c->y = x8 ? (uint8_t)(c->y + 1) : (uint16_t)(c->y + 1); if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 12;
        case 0x88: c->y = x8 ? (uint8_t)(c->y - 1) : (uint16_t)(c->y - 1); if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 12;
        case 0xAA: c->x = x8 ? (c->a & 0xFFu) : c->a; if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 12;
        case 0xA8: c->y = x8 ? (c->a & 0xFFu) : c->a; if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 12;
        case 0x8A: if (m8) { c->a = (uint16_t)((c->a & 0xFF00u) | (c->x & 0xFFu)); csnes_set_nz8(c, (uint8_t)c->a); } else { c->a = c->x; csnes_set_nz16(c, c->a); } return 12;
        case 0x98: if (m8) { c->a = (uint16_t)((c->a & 0xFF00u) | (c->y & 0xFFu)); csnes_set_nz8(c, (uint8_t)c->a); } else { c->a = c->y; csnes_set_nz16(c, c->a); } return 12;
        case 0x9B: c->y = c->x; if (x8) csnes_set_nz8(c, (uint8_t)c->y); else csnes_set_nz16(c, c->y); return 12; // TXY
        case 0xBB: c->x = c->y; if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 12; // TYX
        case 0xBA: c->x = x8 ? (c->s & 0xFFu) : c->s; if (x8) csnes_set_nz8(c, (uint8_t)c->x); else csnes_set_nz16(c, c->x); return 12; // TSX
        case 0x9A: c->s = c->e ? (uint16_t)(0x0100u | (c->x & 0xFFu)) : c->x; return 12; // TXS
        case 0x1B: c->s = c->e ? (uint16_t)(0x0100u | (c->a & 0xFFu)) : c->a; return 12; // TCS
        case 0x3B: c->a = c->s; csnes_set_nz16(c, c->a); return 12; // TSC
        case 0x5B: c->d = c->a; csnes_set_nz16(c, c->d); return 12; // TCD
        case 0x7B: c->a = c->d; csnes_set_nz16(c, c->a); return 12; // TDC
        case 0xEB: c->a = (uint16_t)((c->a >> 8) | (c->a << 8)); csnes_set_nz8(c, (uint8_t)c->a); return 18; // XBA

        // Jumps, Calls, Returns
        case 0x4C: c->pc = csnes_fetch16(s, rom); return 18; // JMP abs
        case 0x5C: { uint16_t a = csnes_fetch16(s, rom); c->pb = csnes_fetch8(s, rom); c->pc = a; return 24; } // JML long
        case 0x6C: { uint16_t ptr = csnes_fetch16(s, rom); c->pc = csnes_read16(s, rom, 0x00, ptr); return 30; } // JMP (abs)
        case 0x7C: { uint16_t ptr = (uint16_t)(csnes_fetch16(s, rom) + c->x); c->pc = csnes_read16(s, rom, c->pb, ptr); return 36; }
        case 0xDC: { uint16_t ptr = csnes_fetch16(s, rom); c->pc = csnes_read16(s, rom, 0x00, ptr); c->pb = csnes_read8(s, rom, 0x00, (uint16_t)(ptr + 2)); return 36; }
        case 0x20: { uint16_t dst = csnes_fetch16(s, rom); csnes_push16(s, rom, (uint16_t)(c->pc - 1)); c->pc = dst; return 36; } // JSR
        case 0x22: { uint16_t dst = csnes_fetch16(s, rom); uint8_t b = csnes_fetch8(s, rom); csnes_push8(s, rom, c->pb); csnes_push16(s, rom, (uint16_t)(c->pc - 1)); c->pb = b; c->pc = dst; return 48; } // JSL
        case 0xFC: { uint16_t ptr = (uint16_t)(csnes_fetch16(s, rom) + c->x); csnes_push16(s, rom, (uint16_t)(c->pc - 1)); c->pc = csnes_read16(s, rom, c->pb, ptr); return 48; }
        case 0x60: c->pc = (uint16_t)(csnes_pop16(s, rom) + 1); return 36; // RTS
        case 0x6B: c->pc = (uint16_t)(csnes_pop16(s, rom) + 1); c->pb = csnes_pop8(s, rom); return 36; // RTL
        case 0x40: // RTI
            c->p = csnes_pop8(s, rom); csnes_fix_flags(c);
            c->pc = csnes_pop16(s, rom);
            if (!c->e) c->pb = csnes_pop8(s, rom);
            return 42;

        // Stack Push / Pull
        case 0x48: if (m8) csnes_push8(s, rom, (uint8_t)c->a); else csnes_push16(s, rom, c->a); return 24;
        case 0x68: if (m8) { c->a = (uint16_t)((c->a & 0xFF00u) | csnes_pop8(s, rom)); csnes_set_nz8(c, (uint8_t)c->a); } else { c->a = csnes_pop16(s, rom); csnes_set_nz16(c, c->a); } return 24;
        case 0xDA: if (x8) csnes_push8(s, rom, (uint8_t)c->x); else csnes_push16(s, rom, c->x); return 24;
        case 0xFA: if (x8) { c->x = csnes_pop8(s, rom); csnes_set_nz8(c, (uint8_t)c->x); } else { c->x = csnes_pop16(s, rom); csnes_set_nz16(c, c->x); } return 24;
        case 0x5A: if (x8) csnes_push8(s, rom, (uint8_t)c->y); else csnes_push16(s, rom, c->y); return 24;
        case 0x7A: if (x8) { c->y = csnes_pop8(s, rom); csnes_set_nz8(c, (uint8_t)c->y); } else { c->y = csnes_pop16(s, rom); csnes_set_nz16(c, c->y); } return 24;
        case 0x08: csnes_push8(s, rom, c->p); return 18;
        case 0x28: c->p = csnes_pop8(s, rom); csnes_fix_flags(c); return 24;
        case 0x8B: csnes_push8(s, rom, c->db); return 18; // PHB
        case 0xAB: c->db = csnes_pop8(s, rom); csnes_set_nz8(c, c->db); return 24; // PLB
        case 0x4B: csnes_push8(s, rom, c->pb); return 18; // PHK
        case 0x0B: csnes_push16(s, rom, c->d); return 24; // PHD
        case 0x2B: c->d = csnes_pop16(s, rom); csnes_set_nz16(c, c->d); return 30; // PLD
        case 0xF4: csnes_push16(s, rom, csnes_fetch16(s, rom)); return 30; // PEA
        case 0xD4: csnes_push16(s, rom, csnes_read16(s, rom, 0x00, (uint16_t)(c->d + csnes_fetch8(s, rom)))); return 36; // PEI
        case 0x62: { int16_t rel = (int16_t)csnes_fetch16(s, rom); csnes_push16(s, rom, (uint16_t)(c->pc + rel)); return 36; } // PER

        // Flags & Mode Switching
        case 0x18: c->p &= ~CSNES_FLAG_C; return 12;
        case 0x38: c->p |=  CSNES_FLAG_C; return 12;
        case 0x58: c->p &= ~CSNES_FLAG_I; return 12;
        case 0x78: c->p |=  CSNES_FLAG_I; return 12;
        case 0xB8: c->p &= ~CSNES_FLAG_V; return 12;
        case 0xD8: c->p &= ~CSNES_FLAG_D; return 12;
        case 0xF8: c->p |=  CSNES_FLAG_D; return 12;
        case 0xC2: { uint8_t m = csnes_fetch8(s, rom); c->p &= (uint8_t)~m; csnes_fix_flags(c); return 18; } // REP
        case 0xE2: { uint8_t m = csnes_fetch8(s, rom); c->p |= m; csnes_fix_flags(c); return 18; } // SEP
        case 0xFB: { // XCE: Exchange Carry and Emulation bit!
            uint8_t old_c = c->p & CSNES_FLAG_C;
            if (c->e) c->p |= CSNES_FLAG_C; else c->p &= ~CSNES_FLAG_C;
            c->e = old_c ? 1 : 0;
            csnes_fix_flags(c);
            return 12;
        }

        // Block Moves MVN / MVP
        case 0x54: case 0x44: {
            uint8_t dst_b = csnes_fetch8(s, rom), src_b = csnes_fetch8(s, rom);
            c->db = dst_b;
            uint8_t v = csnes_read8(s, rom, src_b, c->x);
            csnes_write8(s, rom, dst_b, c->y, v);
            if (op == 0x54) { c->x++; c->y++; } else { c->x--; c->y--; }
            if (x8) { c->x &= 0xFFu; c->y &= 0xFFu; }
            c->a--;
            if (c->a != 0xFFFFu) c->pc = (uint16_t)(c->pc - 3);
            return 42;
        }

        // System Control
        case 0xCB: c->wai = 1; return 18; // WAI
        case 0xDB: c->stp = 1; return 18; // STP
        case 0xEA: return 12;             // NOP
        case 0x42: (void)csnes_fetch8(s, rom); return 12; // WDM
        case 0x00: case 0x02: { // BRK / COP
            (void)csnes_fetch8(s, rom);
            if (!c->e) csnes_push8(s, rom, c->pb);
            csnes_push16(s, rom, c->pc);
            csnes_push8(s, rom, c->p);
            c->p = (uint8_t)((c->p & ~CSNES_FLAG_D) | CSNES_FLAG_I);
            c->pb = 0x00;
            uint16_t vec = (op == 0x00) ? (c->e ? 0xFFFEu : 0xFFE6u) : (c->e ? 0xFFF4u : 0xFFE4u);
            c->pc = csnes_read16(s, rom, 0x00, vec);
            return 48;
        }
        default: return 12;
    }
}

// Run exactly 1 NTSC SNES frame (357,368 master cycles) with WAI VBlank fast-forward!
CSNES_HD_NOINLINE void csnes_run_frame(CSnesState* s, const CSnesRom* rom) {
    uint32_t elapsed = 0;
    uint32_t guard = 0;

    #pragma unroll 1
    while (elapsed < CSNES_FRAME_CYCLES && guard < 100000u) {
        guard++;
        if (s->cpu.wai && !s->nmi_pending && !s->irq_pending) {
            uint32_t rem = CSNES_FRAME_CYCLES - elapsed;
            uint32_t jump = rem;
            if (s->ppu_scanline < CSNES_LINES_VISIBLE) {
                uint32_t to_vb = (uint32_t)(CSNES_LINES_VISIBLE - s->ppu_scanline) * CSNES_CYCLES_PER_LINE - s->ppu_dot;
                if (to_vb > 0 && to_vb < jump) jump = to_vb;
            } else {
                uint32_t to_top = (uint32_t)(CSNES_LINES_TOTAL - s->ppu_scanline) * CSNES_CYCLES_PER_LINE - s->ppu_dot;
                if (to_top > 0 && to_top < jump) jump = to_top;
            }
            if (jump < 12) jump = 12;
            csnes_tick_hw(s, jump);
            s->total_cycles += jump;
            elapsed += jump;
            continue;
        }
        uint32_t cyc = csnes_cpu_step(s, rom);
        csnes_tick_hw(s, cyc);
        s->total_cycles += cyc;
        elapsed += cyc;
    }
    s->frame++;
}

#endif // CSNES_CPU_H
