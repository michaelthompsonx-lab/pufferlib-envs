#pragma once
#include "csms_types.h"

/* =========================================================================
 * Sega Master System / Game Gear Bus + 315-5124 VDP + Zilog Z80 Core
 * Strict C11 + CUDA __host__ __device__ implementation
 * ========================================================================= */

static CSMS_HD inline uint8_t z80_parity(uint8_t v) {
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return (v & 1u) ? 0u : Z80_F_PV;
}

static CSMS_HD inline uint8_t z80_szp(uint8_t v) {
    return (uint8_t)((v & Z80_F_S) | (v == 0u ? Z80_F_Z : 0u) | z80_parity(v));
}

static CSMS_HD inline uint8_t csms_read8(const CSmsState* st, const CSmsRom* rom, uint16_t addr) {
    if (addr < 0x0400u) {
        return (addr < rom->rom_size) ? rom->rom[addr] : 0xFFu;
    }
    if (addr < 0xC000u) {
        uint8_t slot = (uint8_t)(addr >> 14); /* 0, 1, or 2 */
        uint8_t bank = st->bank[slot + 1u];
        uint32_t nb = rom->num_banks ? (uint32_t)rom->num_banks : 1u;
        uint32_t off = ((uint32_t)(bank % nb) << 14) | (addr & 0x3FFFu);
        return (off < rom->rom_size) ? rom->rom[off] : 0xFFu;
    }
    return st->ram[addr & 0x1FFFu];
}

static CSMS_HD inline void csms_write8(CSmsState* st, uint16_t addr, uint8_t val) {
    if (addr >= 0xC000u) {
        st->ram[addr & 0x1FFFu] = val;
        if (addr >= 0xFFFCu) {
            st->bank[addr - 0xFFFCu] = val;
        }
    }
}

static CSMS_HD inline uint16_t csms_read16(const CSmsState* st, const CSmsRom* rom, uint16_t addr) {
    uint16_t lo = csms_read8(st, rom, addr);
    uint16_t hi = csms_read8(st, rom, (uint16_t)(addr + 1u));
    return (uint16_t)(lo | (hi << 8));
}

static CSMS_HD inline void csms_write16(CSmsState* st, uint16_t addr, uint16_t val) {
    csms_write8(st, addr, (uint8_t)(val & 0xFFu));
    csms_write8(st, (uint16_t)(addr + 1u), (uint8_t)(val >> 8));
}

static CSMS_HD inline uint8_t csms_in_port(CSmsState* st, uint8_t port) {
    if (port == 0x00u) {
        /* Game Gear Start button port (bit 7 active-low) */
        return (st->joy_state & CSMS_BTN_START) ? 0x7Fu : 0xFFu;
    }
    uint8_t p = port & 0xC1u;
    if (p == 0x40u) { /* $7E V-Counter */
        return (uint8_t)(st->scanline <= 0xDAu ? st->scanline : (st->scanline - 6u));
    }
    if (p == 0x41u) { /* $7F H-Counter */
        return (uint8_t)(st->cycles & 0xFFu);
    }
    if (p == 0x80u) { /* $BE VDP Data read */
        st->vdp_latch_flag = 0;
        uint8_t res = st->vdp_read_buf;
        st->vdp_read_buf = st->vram[st->vdp_addr & 0x3FFFu];
        st->vdp_addr = (uint16_t)((st->vdp_addr + 1u) & 0x3FFFu);
        return res;
    }
    if (p == 0x81u) { /* $BF VDP Status read (clears VBlank IRQ!) */
        st->vdp_latch_flag = 0;
        uint8_t s = st->vdp_status;
        st->vdp_status &= (uint8_t)~0xE0u;
        st->irq_line = 0;
        return s;
    }
    if (p == 0xC0u) { /* $DC Joypad Port A (active-low bits 0..5 = U,D,L,R,Btn1,Btn2) */
        return (uint8_t)(~(st->joy_state & 0x3Fu));
    }
    if (p == 0xC1u) { /* $DD Joypad Port B */
        return 0xFFu;
    }
    return 0xFFu;
}

static CSMS_HD inline void csms_out_port(CSmsState* st, uint8_t port, uint8_t val) {
    uint8_t p = port & 0xC1u;
    if (p == 0x80u) { /* $BE VDP Data write */
        st->vdp_latch_flag = 0;
        if (st->vdp_code == 3u) {
            st->cram[st->vdp_addr & 31u] = val;
        } else {
            st->vram[st->vdp_addr & 0x3FFFu] = val;
        }
        st->vdp_read_buf = val;
        st->vdp_addr = (uint16_t)((st->vdp_addr + 1u) & 0x3FFFu);
    } else if (p == 0x81u) { /* $BF VDP Control / Register write */
        if (!st->vdp_latch_flag) {
            st->vdp_latch = val;
            st->vdp_addr = (uint16_t)((st->vdp_addr & 0x3F00u) | val);
            st->vdp_latch_flag = 1;
        } else {
            st->vdp_latch_flag = 0;
            st->vdp_code = (uint8_t)((val >> 6) & 3u);
            st->vdp_addr = (uint16_t)(((uint16_t)(val & 0x3Fu) << 8) | st->vdp_latch);
            if (st->vdp_code == 0u) {
                st->vdp_read_buf = st->vram[st->vdp_addr & 0x3FFFu];
                st->vdp_addr = (uint16_t)((st->vdp_addr + 1u) & 0x3FFFu);
            } else if (st->vdp_code == 2u) {
                uint8_t reg = val & 0x0Fu;
                if (reg < 11u) st->vdp_reg[reg] = st->vdp_latch;
            }
        }
    }
}

/* =========================================================================
 * Z80 Register & ALU Helpers
 * ========================================================================= */
static CSMS_HD inline uint16_t z80_get_bc(const CSmsState* s) { return (uint16_t)(((uint16_t)s->b << 8) | s->c); }
static CSMS_HD inline uint16_t z80_get_de(const CSmsState* s) { return (uint16_t)(((uint16_t)s->d << 8) | s->e); }
static CSMS_HD inline uint16_t z80_get_hl(const CSmsState* s) { return (uint16_t)(((uint16_t)s->h << 8) | s->l); }
static CSMS_HD inline void z80_set_bc(CSmsState* s, uint16_t v) { s->b = (uint8_t)(v >> 8); s->c = (uint8_t)(v & 0xFFu); }
static CSMS_HD inline void z80_set_de(CSmsState* s, uint16_t v) { s->d = (uint8_t)(v >> 8); s->e = (uint8_t)(v & 0xFFu); }
static CSMS_HD inline void z80_set_hl(CSmsState* s, uint16_t v) { s->h = (uint8_t)(v >> 8); s->l = (uint8_t)(v & 0xFFu); }

static CSMS_HD inline uint16_t z80_get_rp(const CSmsState* s, int rp, int idx_mode) {
    if (rp == 0) return z80_get_bc(s);
    if (rp == 1) return z80_get_de(s);
    if (rp == 2) return (idx_mode == 1) ? s->ix : (idx_mode == 2 ? s->iy : z80_get_hl(s));
    return s->sp;
}
static CSMS_HD inline void z80_set_rp(CSmsState* s, int rp, uint16_t v, int idx_mode) {
    if (rp == 0) z80_set_bc(s, v);
    else if (rp == 1) z80_set_de(s, v);
    else if (rp == 2) { if (idx_mode == 1) s->ix = v; else if (idx_mode == 2) s->iy = v; else z80_set_hl(s, v); }
    else s->sp = v;
}

static CSMS_HD inline uint8_t z80_fetch8(CSmsState* s, const CSmsRom* rom) {
    uint8_t v = csms_read8(s, rom, s->pc);
    s->pc = (uint16_t)(s->pc + 1u);
    return v;
}
static CSMS_HD inline uint16_t z80_fetch16(CSmsState* s, const CSmsRom* rom) {
    uint16_t lo = z80_fetch8(s, rom);
    uint16_t hi = z80_fetch8(s, rom);
    return (uint16_t)(lo | (hi << 8));
}
static CSMS_HD inline void z80_push16(CSmsState* s, uint16_t v) {
    s->sp = (uint16_t)(s->sp - 2u);
    csms_write16(s, s->sp, v);
}
static CSMS_HD inline uint16_t z80_pop16(CSmsState* s, const CSmsRom* rom) {
    uint16_t v = csms_read16(s, rom, s->sp);
    s->sp = (uint16_t)(s->sp + 2u);
    return v;
}

static CSMS_HD inline uint8_t z80_get_r8(const CSmsState* s, const CSmsRom* rom, int r, int idx_mode, uint16_t idx_addr) {
    switch (r & 7) {
        case 0: return s->b;
        case 1: return s->c;
        case 2: return s->d;
        case 3: return s->e;
        case 4: return (idx_mode == 1) ? (uint8_t)(s->ix >> 8) : (idx_mode == 2 ? (uint8_t)(s->iy >> 8) : s->h);
        case 5: return (idx_mode == 1) ? (uint8_t)(s->ix & 0xFFu) : (idx_mode == 2 ? (uint8_t)(s->iy & 0xFFu) : s->l);
        case 6: return csms_read8(s, rom, idx_mode ? idx_addr : z80_get_hl(s));
        default: return s->a;
    }
}
static CSMS_HD inline void z80_set_r8(CSmsState* s, int r, uint8_t v, int idx_mode, uint16_t idx_addr) {
    switch (r & 7) {
        case 0: s->b = v; break;
        case 1: s->c = v; break;
        case 2: s->d = v; break;
        case 3: s->e = v; break;
        case 4: if (idx_mode == 1) s->ix = (uint16_t)((s->ix & 0x00FFu) | ((uint16_t)v << 8));
                else if (idx_mode == 2) s->iy = (uint16_t)((s->iy & 0x00FFu) | ((uint16_t)v << 8));
                else s->h = v; break;
        case 5: if (idx_mode == 1) s->ix = (uint16_t)((s->ix & 0xFF00u) | v);
                else if (idx_mode == 2) s->iy = (uint16_t)((s->iy & 0xFF00u) | v);
                else s->l = v; break;
        case 6: csms_write8(s, idx_mode ? idx_addr : z80_get_hl(s), v); break;
        default: s->a = v; break;
    }
}

static CSMS_HD inline void z80_alu8(CSmsState* s, int op, uint8_t val) {
    uint8_t a = s->a;
    uint8_t c = (s->f & Z80_F_C) ? 1u : 0u;
    switch (op & 7) {
        case 0: case 1: { /* ADD / ADC */
            uint8_t ci = (op == 1) ? c : 0u;
            uint16_t sum = (uint16_t)a + (uint16_t)val + ci;
            uint8_t res = (uint8_t)sum;
            uint8_t f = (uint8_t)((res & Z80_F_S) | (res == 0u ? Z80_F_Z : 0u));
            if (((a & 0x0Fu) + (val & 0x0Fu) + ci) > 0x0Fu) f |= Z80_F_H;
            if ((~(a ^ val) & (a ^ res)) & 0x80u) f |= Z80_F_PV;
            if (sum > 0xFFu) f |= Z80_F_C;
            s->a = res; s->f = f; break;
        }
        case 2: case 3: case 7: { /* SUB / SBC / CP */
            uint8_t ci = (op == 3) ? c : 0u;
            int diff = (int)a - (int)val - (int)ci;
            uint8_t res = (uint8_t)diff;
            uint8_t f = (uint8_t)(Z80_F_N | (res & Z80_F_S) | (res == 0u ? Z80_F_Z : 0u));
            if ((int)(a & 0x0Fu) - (int)(val & 0x0Fu) - (int)ci < 0) f |= Z80_F_H;
            if (((a ^ val) & (a ^ res)) & 0x80u) f |= Z80_F_PV;
            if (diff < 0) f |= Z80_F_C;
            if (op != 7) s->a = res;
            s->f = f; break;
        }
        case 4: s->a = (uint8_t)(a & val); s->f = (uint8_t)(z80_szp(s->a) | Z80_F_H); break;
        case 5: s->a = (uint8_t)(a ^ val); s->f = z80_szp(s->a); break;
        case 6: s->a = (uint8_t)(a | val); s->f = z80_szp(s->a); break;
    }
}

static CSMS_HD inline uint8_t z80_inc8(CSmsState* s, uint8_t v) {
    uint8_t r = (uint8_t)(v + 1u);
    uint8_t f = (uint8_t)((s->f & Z80_F_C) | (r & Z80_F_S) | (r == 0u ? Z80_F_Z : 0u));
    if ((v & 0x0Fu) == 0x0Fu) f |= Z80_F_H;
    if (v == 0x7Fu) f |= Z80_F_PV;
    s->f = f;
    return r;
}

static CSMS_HD inline uint8_t z80_dec8(CSmsState* s, uint8_t v) {
    uint8_t r = (uint8_t)(v - 1u);
    uint8_t f = (uint8_t)((s->f & Z80_F_C) | Z80_F_N | (r & Z80_F_S) | (r == 0u ? Z80_F_Z : 0u));
    if ((v & 0x0Fu) == 0x00u) f |= Z80_F_H;
    if (v == 0x80u) f |= Z80_F_PV;
    s->f = f;
    return r;
}

static CSMS_HD inline int z80_cond(uint8_t f, int cc) {
    switch (cc & 7) {
        case 0: return !(f & Z80_F_Z);
        case 1: return  (f & Z80_F_Z) != 0;
        case 2: return !(f & Z80_F_C);
        case 3: return  (f & Z80_F_C) != 0;
        case 4: return !(f & Z80_F_PV);
        case 5: return  (f & Z80_F_PV) != 0;
        case 6: return !(f & Z80_F_S);
        default: return (f & Z80_F_S) != 0;
    }
}

static CSMS_HD inline uint32_t z80_step_cb(CSmsState* s, const CSmsRom* rom, int idx_mode, uint16_t idx_addr) {
    uint8_t op = z80_fetch8(s, rom);
    int r = op & 7;
    uint8_t v = idx_mode ? csms_read8(s, rom, idx_addr) : z80_get_r8(s, rom, r, 0, 0);
    int grp = op >> 6;
    int bit = (op >> 3) & 7;
    if (grp == 0) {
        uint8_t c_in = (s->f & Z80_F_C) ? 1u : 0u;
        uint8_t c_out = 0u, res = v;
        switch (bit) {
            case 0: c_out = v >> 7; res = (uint8_t)((v << 1) | c_out); break;              /* RLC */
            case 1: c_out = v & 1u; res = (uint8_t)((v >> 1) | (c_out << 7)); break;       /* RRC */
            case 2: c_out = v >> 7; res = (uint8_t)((v << 1) | c_in); break;               /* RL */
            case 3: c_out = v & 1u; res = (uint8_t)((v >> 1) | (c_in << 7)); break;        /* RR */
            case 4: c_out = v >> 7; res = (uint8_t)(v << 1); break;                        /* SLA */
            case 5: c_out = v & 1u; res = (uint8_t)((v >> 1) | (v & 0x80u)); break;        /* SRA */
            case 6: c_out = v >> 7; res = (uint8_t)((v << 1) | 1u); break;                 /* SLL */
            default: c_out = v & 1u; res = (uint8_t)(v >> 1); break;                       /* SRL */
        }
        s->f = (uint8_t)(z80_szp(res) | (c_out ? Z80_F_C : 0u));
        if (idx_mode) { csms_write8(s, idx_addr, res); if (r != 6) z80_set_r8(s, r, res, 0, 0); }
        else z80_set_r8(s, r, res, 0, 0);
    } else if (grp == 1) { /* BIT */
        uint8_t res = (uint8_t)(v & (1u << bit));
        uint8_t f = (uint8_t)((s->f & Z80_F_C) | Z80_F_H);
        if (res == 0u) f |= (Z80_F_Z | Z80_F_PV);
        if (bit == 7 && res) f |= Z80_F_S;
        s->f = f;
    } else if (grp == 2) { /* RES */
        uint8_t res = (uint8_t)(v & ~(1u << bit));
        if (idx_mode) { csms_write8(s, idx_addr, res); if (r != 6) z80_set_r8(s, r, res, 0, 0); }
        else z80_set_r8(s, r, res, 0, 0);
    } else { /* SET */
        uint8_t res = (uint8_t)(v | (1u << bit));
        if (idx_mode) { csms_write8(s, idx_addr, res); if (r != 6) z80_set_r8(s, r, res, 0, 0); }
        else z80_set_r8(s, r, res, 0, 0);
    }
    return idx_mode ? 20u : (r == 6 ? 15u : 8u);
}

static CSMS_HD inline uint32_t z80_step_ed(CSmsState* s, const CSmsRom* rom) {
    uint8_t op = z80_fetch8(s, rom);
    switch (op) {
        case 0x44: case 0x4C: case 0x54: case 0x5C: case 0x64: case 0x6C: case 0x74: case 0x7C: { /* NEG */
            uint8_t a = s->a; s->a = 0; z80_alu8(s, 2, a); return 8u;
        }
        case 0x45: case 0x4D: case 0x55: case 0x5D: case 0x65: case 0x6D: case 0x75: case 0x7D: /* RETN / RETI */
            s->iff1 = s->iff2; s->pc = z80_pop16(s, rom); return 14u;
        case 0x46: case 0x66: s->im = 0; return 8u;
        case 0x56: case 0x76: s->im = 1; return 8u;
        case 0x5E: case 0x7E: s->im = 2; return 8u;
        case 0x47: s->i_reg = s->a; return 9u;
        case 0x4F: s->r_reg = s->a; return 9u;
        case 0x57: s->a = s->i_reg; s->f = (uint8_t)((s->f & Z80_F_C) | (s->a & Z80_F_S) | (s->a == 0u ? Z80_F_Z : 0u) | (s->iff2 ? Z80_F_PV : 0u)); return 9u;
        case 0x5F: s->a = s->r_reg; s->f = (uint8_t)((s->f & Z80_F_C) | (s->a & Z80_F_S) | (s->a == 0u ? Z80_F_Z : 0u) | (s->iff2 ? Z80_F_PV : 0u)); return 9u;
        case 0x42: case 0x52: case 0x62: case 0x72: { /* SBC HL, rp */
            int rp = (op >> 4) & 3;
            uint16_t hl = z80_get_hl(s), v = z80_get_rp(s, rp, 0);
            int c = (s->f & Z80_F_C) ? 1 : 0;
            int diff = (int)hl - (int)v - c;
            uint16_t res = (uint16_t)diff;
            uint8_t f = (uint8_t)(Z80_F_N | ((res & 0x8000u) ? Z80_F_S : 0u) | (res == 0u ? Z80_F_Z : 0u));
            if (((int)(hl & 0x0FFFu) - (int)(v & 0x0FFFu) - c) < 0) f |= Z80_F_H;
            if (((hl ^ v) & (hl ^ res)) & 0x8000u) f |= Z80_F_PV;
            if (diff < 0) f |= Z80_F_C;
            z80_set_hl(s, res); s->f = f; return 15u;
        }
        case 0x4A: case 0x5A: case 0x6A: case 0x7A: { /* ADC HL, rp */
            int rp = (op >> 4) & 3;
            uint16_t hl = z80_get_hl(s), v = z80_get_rp(s, rp, 0);
            int c = (s->f & Z80_F_C) ? 1 : 0;
            uint32_t sum = (uint32_t)hl + (uint32_t)v + (uint32_t)c;
            uint16_t res = (uint16_t)sum;
            uint8_t f = (uint8_t)(((res & 0x8000u) ? Z80_F_S : 0u) | (res == 0u ? Z80_F_Z : 0u));
            if (((hl & 0x0FFFu) + (v & 0x0FFFu) + (uint16_t)c) > 0x0FFFu) f |= Z80_F_H;
            if ((~(hl ^ v) & (hl ^ res)) & 0x8000u) f |= Z80_F_PV;
            if (sum > 0xFFFFu) f |= Z80_F_C;
            z80_set_hl(s, res); s->f = f; return 15u;
        }
        case 0x43: case 0x53: case 0x63: case 0x73: { /* LD (nn), rp */
            uint16_t nn = z80_fetch16(s, rom);
            csms_write16(s, nn, z80_get_rp(s, (op >> 4) & 3, 0)); return 20u;
        }
        case 0x4B: case 0x5B: case 0x6B: case 0x7B: { /* LD rp, (nn) */
            uint16_t nn = z80_fetch16(s, rom);
            z80_set_rp(s, (op >> 4) & 3, csms_read16(s, rom, nn), 0); return 20u;
        }
        case 0x40: case 0x48: case 0x50: case 0x58: case 0x60: case 0x68: case 0x70: case 0x78: { /* IN r, (C) */
            uint8_t v = csms_in_port(s, s->c);
            int r = (op >> 3) & 7;
            if (r != 6) z80_set_r8(s, r, v, 0, 0);
            s->f = (uint8_t)((s->f & Z80_F_C) | z80_szp(v)); return 12u;
        }
        case 0x41: case 0x49: case 0x51: case 0x59: case 0x61: case 0x69: case 0x71: case 0x79: { /* OUT (C), r */
            int r = (op >> 3) & 7;
            uint8_t v = (r == 6) ? 0u : z80_get_r8(s, rom, r, 0, 0);
            csms_out_port(s, s->c, v); return 12u;
        }
        case 0xA0: case 0xA8: case 0xB0: case 0xB8: { /* LDI / LDD / LDIR / LDDR */
            int dir = (op & 0x08u) ? -1 : 1;
            uint16_t hl = z80_get_hl(s), de = z80_get_de(s), bc = z80_get_bc(s);
            csms_write8(s, de, csms_read8(s, rom, hl));
            z80_set_hl(s, (uint16_t)(hl + dir));
            z80_set_de(s, (uint16_t)(de + dir));
            bc = (uint16_t)(bc - 1u); z80_set_bc(s, bc);
            s->f = (uint8_t)((s->f & (Z80_F_S | Z80_F_Z | Z80_F_C)) | (bc ? Z80_F_PV : 0u));
            if ((op & 0x10u) && bc != 0u) { s->pc = (uint16_t)(s->pc - 2u); return 21u; }
            return 16u;
        }
        case 0xA1: case 0xA9: case 0xB1: case 0xB9: { /* CPI / CPD / CPIR / CPDR */
            int dir = (op & 0x08u) ? -1 : 1;
            uint16_t hl = z80_get_hl(s), bc = z80_get_bc(s);
            uint8_t m = csms_read8(s, rom, hl);
            uint8_t res = (uint8_t)(s->a - m);
            z80_set_hl(s, (uint16_t)(hl + dir));
            bc = (uint16_t)(bc - 1u); z80_set_bc(s, bc);
            uint8_t f = (uint8_t)((s->f & Z80_F_C) | Z80_F_N | (res & Z80_F_S) | (res == 0u ? Z80_F_Z : 0u) | (bc ? Z80_F_PV : 0u));
            if ((s->a & 0x0Fu) < (m & 0x0Fu)) f |= Z80_F_H;
            s->f = f;
            if ((op & 0x10u) && bc != 0u && res != 0u) { s->pc = (uint16_t)(s->pc - 2u); return 21u; }
            return 16u;
        }
        case 0xA3: case 0xAB: case 0xB3: case 0xBB: { /* OUTI / OUTD / OTIR / OTDR */
            int dir = (op & 0x08u) ? -1 : 1;
            uint16_t hl = z80_get_hl(s);
            uint8_t v = csms_read8(s, rom, hl);
            s->b = (uint8_t)(s->b - 1u);
            csms_out_port(s, s->c, v);
            z80_set_hl(s, (uint16_t)(hl + dir));
            s->f = (uint8_t)(Z80_F_N | (s->b == 0u ? Z80_F_Z : 0u));
            if ((op & 0x10u) && s->b != 0u) { s->pc = (uint16_t)(s->pc - 2u); return 21u; }
            return 16u;
        }
        default: return 8u;
    }
}

static CSMS_HD inline uint32_t z80_step_one(CSmsState* s, const CSmsRom* rom) {
    if (s->irq_line && s->iff1) {
        s->halted = 0;
        s->iff1 = 0; s->iff2 = 0;
        s->irq_line = 0;
        z80_push16(s, s->pc);
        s->pc = 0x0038u; /* IM 1 VBlank IRQ vector */
        return 13u;
    }
    if (s->halted) return 4u;

    int idx_mode = 0; /* 0=HL, 1=IX, 2=IY */
    uint8_t op = z80_fetch8(s, rom);
    s->r_reg = (uint8_t)((s->r_reg & 0x80u) | ((s->r_reg + 1u) & 0x7Fu));
    while (op == 0xDDu || op == 0xFDu) {
        idx_mode = (op == 0xDDu) ? 1 : 2;
        op = z80_fetch8(s, rom);
    }

    if (op == 0xCBu) {
        uint16_t idx_addr = 0;
        if (idx_mode) {
            int8_t d = (int8_t)z80_fetch8(s, rom);
            idx_addr = (uint16_t)(((idx_mode == 1) ? s->ix : s->iy) + (int16_t)d);
        }
        return z80_step_cb(s, rom, idx_mode, idx_addr);
    }
    if (op == 0xEDu) return z80_step_ed(s, rom);

    /* Helper: compute indexed (IX+d)/(IY+d) address only when opcode references (HL) */
    uint16_t idx_addr = 0;
    int uses_mem = 0;
    if (idx_mode) {
        if ((op >= 0x40u && op < 0xC0u && op != 0x76u) && ((op & 7u) == 6u || ((op >> 3) & 7u) == 6u)) uses_mem = 1;
        else if (op == 0x34u || op == 0x35u || op == 0x36u) uses_mem = 1;
        if (uses_mem) {
            int8_t d = (int8_t)z80_fetch8(s, rom);
            idx_addr = (uint16_t)(((idx_mode == 1) ? s->ix : s->iy) + (int16_t)d);
        }
    }

    /* 0x40..0x7F: LD r, r' (0x76 = HALT) */
    if (op >= 0x40u && op <= 0x7Fu) {
        if (op == 0x76u) { s->halted = 1; return 4u; }
        int dst = (op >> 3) & 7, src = op & 7;
        int sm = (src == 6) ? idx_mode : (dst == 6 ? 0 : idx_mode);
        int dm = (dst == 6) ? idx_mode : (src == 6 ? 0 : idx_mode);
        uint8_t v = z80_get_r8(s, rom, src, sm, idx_addr);
        z80_set_r8(s, dst, v, dm, idx_addr);
        return (dst == 6 || src == 6) ? 7u : 4u;
    }
    /* 0x80..0xBF: ALU A, r */
    if (op >= 0x80u && op <= 0xBFu) {
        uint8_t v = z80_get_r8(s, rom, op & 7, idx_mode, idx_addr);
        z80_alu8(s, (op >> 3) & 7, v);
        return ((op & 7) == 6) ? 7u : 4u;
    }

    switch (op) {
        case 0x00: return 4u; /* NOP */
        case 0x08: { uint8_t ta = s->a, tf = s->f; s->a = s->a2; s->f = s->f2; s->a2 = ta; s->f2 = tf; return 4u; } /* EX AF,AF' */
        case 0xD9: { /* EXX */
            uint8_t t;
            t=s->b; s->b=s->b2; s->b2=t; t=s->c; s->c=s->c2; s->c2=t;
            t=s->d; s->d=s->d2; s->d2=t; t=s->e; s->e=s->e2; s->e2=t;
            t=s->h; s->h=s->h2; s->h2=t; t=s->l; s->l=s->l2; s->l2=t;
            return 4u;
        }
        case 0xEB: { uint16_t de = z80_get_de(s), hl = z80_get_hl(s); z80_set_de(s, hl); z80_set_hl(s, de); return 4u; } /* EX DE,HL */
        case 0xE3: { /* EX (SP), HL/IX/IY */
            uint16_t m = csms_read16(s, rom, s->sp);
            csms_write16(s, s->sp, z80_get_rp(s, 2, idx_mode));
            z80_set_rp(s, 2, m, idx_mode); return 19u;
        }
        case 0x10: { /* DJNZ d */
            int8_t d = (int8_t)z80_fetch8(s, rom);
            s->b = (uint8_t)(s->b - 1u);
            if (s->b != 0u) { s->pc = (uint16_t)(s->pc + (int16_t)d); return 13u; }
            return 8u;
        }
        case 0x18: { int8_t d = (int8_t)z80_fetch8(s, rom); s->pc = (uint16_t)(s->pc + (int16_t)d); return 12u; } /* JR d */
        case 0x20: case 0x28: case 0x30: case 0x38: { /* JR cc, d */
            int8_t d = (int8_t)z80_fetch8(s, rom);
            if (z80_cond(s->f, (op - 0x20u) >> 3)) { s->pc = (uint16_t)(s->pc + (int16_t)d); return 12u; }
            return 7u;
        }
        case 0x01: case 0x11: case 0x21: case 0x31: z80_set_rp(s, (op >> 4) & 3, z80_fetch16(s, rom), idx_mode); return 10u;
        case 0x03: case 0x13: case 0x23: case 0x33: { int rp=(op>>4)&3; z80_set_rp(s, rp, (uint16_t)(z80_get_rp(s, rp, idx_mode)+1u), idx_mode); return 6u; }
        case 0x0B: case 0x1B: case 0x2B: case 0x3B: { int rp=(op>>4)&3; z80_set_rp(s, rp, (uint16_t)(z80_get_rp(s, rp, idx_mode)-1u), idx_mode); return 6u; }
        case 0x09: case 0x19: case 0x29: case 0x39: { /* ADD HL/IX/IY, rp */
            int rp = (op >> 4) & 3;
            uint16_t a = z80_get_rp(s, 2, idx_mode), b = z80_get_rp(s, rp, idx_mode);
            uint32_t sum = (uint32_t)a + (uint32_t)b;
            uint8_t f = (uint8_t)(s->f & (Z80_F_S | Z80_F_Z | Z80_F_PV));
            if (((a & 0x0FFFu) + (b & 0x0FFFu)) > 0x0FFFu) f |= Z80_F_H;
            if (sum > 0xFFFFu) f |= Z80_F_C;
            z80_set_rp(s, 2, (uint16_t)sum, idx_mode); s->f = f; return 11u;
        }
        case 0x02: csms_write8(s, z80_get_bc(s), s->a); return 7u;
        case 0x12: csms_write8(s, z80_get_de(s), s->a); return 7u;
        case 0x0A: s->a = csms_read8(s, rom, z80_get_bc(s)); return 7u;
        case 0x1A: s->a = csms_read8(s, rom, z80_get_de(s)); return 7u;
        case 0x22: csms_write16(s, z80_fetch16(s, rom), z80_get_rp(s, 2, idx_mode)); return 16u;
        case 0x2A: z80_set_rp(s, 2, csms_read16(s, rom, z80_fetch16(s, rom)), idx_mode); return 16u;
        case 0x32: csms_write8(s, z80_fetch16(s, rom), s->a); return 13u;
        case 0x3A: s->a = csms_read8(s, rom, z80_fetch16(s, rom)); return 13u;

        case 0x04: case 0x0C: case 0x14: case 0x1C: case 0x24: case 0x2C: case 0x34: case 0x3C: { /* INC r */
            int r = (op >> 3) & 7;
            uint8_t v = z80_inc8(s, z80_get_r8(s, rom, r, idx_mode, idx_addr));
            z80_set_r8(s, r, v, idx_mode, idx_addr); return (r == 6) ? 11u : 4u;
        }
        case 0x05: case 0x0D: case 0x15: case 0x1D: case 0x25: case 0x2D: case 0x35: case 0x3D: { /* DEC r */
            int r = (op >> 3) & 7;
            uint8_t v = z80_dec8(s, z80_get_r8(s, rom, r, idx_mode, idx_addr));
            z80_set_r8(s, r, v, idx_mode, idx_addr); return (r == 6) ? 11u : 4u;
        }
        case 0x06: case 0x0E: case 0x16: case 0x1E: case 0x26: case 0x2E: case 0x36: case 0x3E: { /* LD r, n */
            int r = (op >> 3) & 7;
            uint8_t n = z80_fetch8(s, rom);
            z80_set_r8(s, r, n, idx_mode, idx_addr); return (r == 6) ? 10u : 7u;
        }
        case 0x07: { uint8_t c = s->a >> 7; s->a = (uint8_t)((s->a << 1) | c); s->f = (uint8_t)((s->f & (Z80_F_S | Z80_F_Z | Z80_F_PV)) | c); return 4u; }
        case 0x0F: { uint8_t c = s->a & 1u; s->a = (uint8_t)((s->a >> 1) | (c << 7)); s->f = (uint8_t)((s->f & (Z80_F_S | Z80_F_Z | Z80_F_PV)) | c); return 4u; }
        case 0x17: { uint8_t ci = s->f & 1u, co = s->a >> 7; s->a = (uint8_t)((s->a << 1) | ci); s->f = (uint8_t)((s->f & (Z80_F_S | Z80_F_Z | Z80_F_PV)) | co); return 4u; }
        case 0x1F: { uint8_t ci = s->f & 1u, co = s->a & 1u; s->a = (uint8_t)((s->a >> 1) | (ci << 7)); s->f = (uint8_t)((s->f & (Z80_F_S | Z80_F_Z | Z80_F_PV)) | co); return 4u; }
        case 0x27: { /* DAA */
            uint8_t a = s->a, corr = 0u, c = s->f & Z80_F_C;
            if ((s->f & Z80_F_H) || (a & 0x0Fu) > 9u) corr |= 0x06u;
            if (c || a > 0x99u) { corr |= 0x60u; c = Z80_F_C; }
            a = (s->f & Z80_F_N) ? (uint8_t)(a - corr) : (uint8_t)(a + corr);
            s->a = a; s->f = (uint8_t)((s->f & Z80_F_N) | z80_szp(a) | c); return 4u;
        }
        case 0x2F: s->a = (uint8_t)~s->a; s->f |= (Z80_F_H | Z80_F_N); return 4u;
        case 0x37: s->f = (uint8_t)((s->f & (Z80_F_S | Z80_F_Z | Z80_F_PV)) | Z80_F_C); return 4u;
        case 0x3F: s->f = (uint8_t)((s->f & (Z80_F_S | Z80_F_Z | Z80_F_PV)) | ((s->f & Z80_F_C) ? Z80_F_H : Z80_F_C)); return 4u;

        case 0xC6: case 0xCE: case 0xD6: case 0xDE: case 0xE6: case 0xEE: case 0xF6: case 0xFE:
            z80_alu8(s, (op >> 3) & 7, z80_fetch8(s, rom)); return 7u;

        case 0xC3: s->pc = z80_fetch16(s, rom); return 10u; /* JP nn */
        case 0xE9: s->pc = z80_get_rp(s, 2, idx_mode); return 4u; /* JP (HL/IX/IY) */
        case 0xF9: s->sp = z80_get_rp(s, 2, idx_mode); return 6u; /* LD SP, HL/IX/IY */
        case 0xC2: case 0xCA: case 0xD2: case 0xDA: case 0xE2: case 0xEA: case 0xF2: case 0xFA: {
            uint16_t nn = z80_fetch16(s, rom);
            if (z80_cond(s->f, (op >> 3) & 7)) s->pc = nn;
            return 10u;
        }
        case 0xCD: { uint16_t nn = z80_fetch16(s, rom); z80_push16(s, s->pc); s->pc = nn; return 17u; }
        case 0xC4: case 0xCC: case 0xD4: case 0xDC: case 0xE4: case 0xEC: case 0xF4: case 0xFC: {
            uint16_t nn = z80_fetch16(s, rom);
            if (z80_cond(s->f, (op >> 3) & 7)) { z80_push16(s, s->pc); s->pc = nn; return 17u; }
            return 10u;
        }
        case 0xC9: s->pc = z80_pop16(s, rom); return 10u; /* RET */
        case 0xC0: case 0xC8: case 0xD0: case 0xD8: case 0xE0: case 0xE8: case 0xF0: case 0xF8:
            if (z80_cond(s->f, (op >> 3) & 7)) { s->pc = z80_pop16(s, rom); return 11u; }
            return 5u;
        case 0xC7: case 0xCF: case 0xD7: case 0xDF: case 0xE7: case 0xEF: case 0xF7: case 0xFF: /* RST */
            z80_push16(s, s->pc); s->pc = (uint16_t)(op & 0x38u); return 11u;

        case 0xC5: z80_push16(s, z80_get_bc(s)); return 11u;
        case 0xD5: z80_push16(s, z80_get_de(s)); return 11u;
        case 0xE5: z80_push16(s, z80_get_rp(s, 2, idx_mode)); return 11u;
        case 0xF5: z80_push16(s, (uint16_t)(((uint16_t)s->a << 8) | s->f)); return 11u;
        case 0xC1: z80_set_bc(s, z80_pop16(s, rom)); return 10u;
        case 0xD1: z80_set_de(s, z80_pop16(s, rom)); return 10u;
        case 0xE1: z80_set_rp(s, 2, z80_pop16(s, rom), idx_mode); return 10u;
        case 0xF1: { uint16_t af = z80_pop16(s, rom); s->a = (uint8_t)(af >> 8); s->f = (uint8_t)(af & 0xFFu); return 10u; }

        case 0xD3: csms_out_port(s, z80_fetch8(s, rom), s->a); return 11u; /* OUT (n), A */
        case 0xDB: s->a = csms_in_port(s, z80_fetch8(s, rom)); return 11u; /* IN A, (n) */
        case 0xF3: s->iff1 = 0; s->iff2 = 0; return 4u; /* DI */
        case 0xFB: s->iff1 = 1; s->iff2 = 1; return 4u; /* EI */
        default: return 4u;
    }
}

static CSMS_HD inline void csms_run_frame(CSmsState* st, const CSmsRom* rom) {
    for (int line = 0; line < CSMS_SCANLINES; line++) {
        st->scanline = (uint16_t)line;
        if (line == CSMS_VBLANK_LINE) {
            st->vdp_status |= 0x80u;
            if (st->vdp_reg[1] & 0x20u) st->irq_line = 1;
        }
        if (st->halted && !(st->irq_line && st->iff1)) {
            st->cycles += CSMS_CYCLES_PER_LINE;
            continue;
        }
        uint32_t budget = CSMS_CYCLES_PER_LINE;
        while (budget > 0u) {
            uint32_t cyc = z80_step_one(st, rom);
            st->cycles += cyc;
            if (st->halted && !(st->irq_line && st->iff1)) break;
            if (cyc >= budget) break;
            budget -= cyc;
        }
    }
    st->frame_count++;
}
