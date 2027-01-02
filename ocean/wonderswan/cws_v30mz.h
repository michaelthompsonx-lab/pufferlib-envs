#pragma once
#include "cws_types.h"
#include <string.h>

/* ============================================================================
 * Hardware Bandai WonderSwan / WSC — NEC V30MZ (16-bit 80186 / x86) Core
 * ============================================================================ */

enum {
    CWS_AX = 0, CWS_CX = 1, CWS_DX = 2, CWS_BX = 3,
    CWS_SP = 4, CWS_BP = 5, CWS_SI = 6, CWS_DI = 7
};
enum { CWS_ES = 0, CWS_CS = 1, CWS_SS = 2, CWS_DS = 3 };

static CWS_HD inline uint8_t cws_get_r8(const CWsState* st, int idx) {
    return (idx < 4) ? (uint8_t)(st->regs[idx] & 0xFFu) : (uint8_t)(st->regs[idx - 4] >> 8);
}

static CWS_HD inline void cws_set_r8(CWsState* st, int idx, uint8_t v) {
    if (idx < 4) st->regs[idx] = (uint16_t)((st->regs[idx] & 0xFF00u) | v);
    else         st->regs[idx - 4] = (uint16_t)((st->regs[idx - 4] & 0x00FFu) | ((uint16_t)v << 8));
}

static CWS_HD inline uint32_t cws_phys(uint16_t seg, uint16_t off) {
    return (((uint32_t)seg << 4) + (uint32_t)off) & 0xFFFFFu;
}

static CWS_HD inline uint8_t cws_mem_read8(const CWsState* st, const CWsRom* rom, uint32_t addr) {
    addr &= 0xFFFFFu;
    uint32_t seg_hi = addr >> 16;
    if (seg_hi == 0x0u) {
        return st->ram[addr & 0xFFFFu];
    } else if (seg_hi == 0x1u) {
        return st->sram[addr & (CWS_SRAM_BYTES - 1u)];
    } else if (seg_hi == 0x2u) {
        uint8_t nb = rom->num_banks ? rom->num_banks : 1u;
        uint32_t bank = (uint32_t)st->io[0xC2] % nb;
        return rom->data[(bank << 16) | (addr & 0xFFFFu)];
    } else if (seg_hi == 0x3u) {
        uint8_t nb = rom->num_banks ? rom->num_banks : 1u;
        uint32_t bank = (uint32_t)st->io[0xC3] % nb;
        return rom->data[(bank << 16) | (addr & 0xFFFFu)];
    } else {
        /* 0x40000..0xFFFFF: Top-aligned linear ROM mapping so 0xFFFF0 = ROM top - 16 */
        uint32_t rsz = rom->rom_size ? rom->rom_size : 65536u;
        uint32_t from_top = 0x100000u - addr;
        uint32_t off = (from_top <= rsz) ? (rsz - from_top) : ((addr) % rsz);
        return rom->data[off];
    }
}

static CWS_HD inline void cws_mem_write8(CWsState* st, uint32_t addr, uint8_t v) {
    addr &= 0xFFFFFu;
    uint32_t seg_hi = addr >> 16;
    if (seg_hi == 0x0u) st->ram[addr & 0xFFFFu] = v;
    else if (seg_hi == 0x1u) st->sram[addr & (CWS_SRAM_BYTES - 1u)] = v;
}

static CWS_HD inline uint16_t cws_mem_read16(const CWsState* st, const CWsRom* rom, uint32_t addr) {
    uint8_t lo = cws_mem_read8(st, rom, addr);
    uint8_t hi = cws_mem_read8(st, rom, (addr + 1u) & 0xFFFFFu);
    return (uint16_t)(lo | ((uint16_t)hi << 8));
}

static CWS_HD inline void cws_mem_write16(CWsState* st, uint32_t addr, uint16_t v) {
    cws_mem_write8(st, addr, (uint8_t)(v & 0xFFu));
    cws_mem_write8(st, (addr + 1u) & 0xFFFFFu, (uint8_t)(v >> 8));
}

static CWS_HD inline uint8_t cws_fetch8(CWsState* st, const CWsRom* rom) {
    return cws_mem_read8(st, rom, cws_phys(st->sregs[CWS_CS], st->IP++));
}

static CWS_HD inline uint16_t cws_fetch16(CWsState* st, const CWsRom* rom) {
    uint8_t lo = cws_fetch8(st, rom);
    uint8_t hi = cws_fetch8(st, rom);
    return (uint16_t)(lo | ((uint16_t)hi << 8));
}

static CWS_HD inline void cws_push16(CWsState* st, uint16_t v) {
    st->regs[CWS_SP] = (uint16_t)(st->regs[CWS_SP] - 2u);
    cws_mem_write16(st, cws_phys(st->sregs[CWS_SS], st->regs[CWS_SP]), v);
}

static CWS_HD inline uint16_t cws_pop16(CWsState* st, const CWsRom* rom) {
    uint16_t v = cws_mem_read16(st, rom, cws_phys(st->sregs[CWS_SS], st->regs[CWS_SP]));
    st->regs[CWS_SP] = (uint16_t)(st->regs[CWS_SP] + 2u);
    return v;
}

static CWS_HD inline uint8_t cws_io_read8(const CWsState* st, uint8_t port) {
    if (port == 0x02u) return st->scanline;
    if (port == 0xB5u) {
        uint8_t sel = st->io[0xB5];
        uint8_t out = 0;
        if (sel & 0x10u) out |= (uint8_t)((st->buttons >> 4) & 0x0Fu); /* Y1-Y4 */
        if (sel & 0x20u) out |= (uint8_t)(st->buttons & 0x0Fu);        /* X1-X4 */
        if (sel & 0x40u) out |= (uint8_t)((st->buttons >> 8) & 0x0Fu); /* Start,A,B */
        return (uint8_t)((sel & 0xF0u) | (out & 0x0Fu));
    }
    return st->io[port];
}

static CWS_HD inline void cws_io_write8(CWsState* st, const CWsRom* rom, uint8_t port, uint8_t val) {
    if (port == 0xB6u) {
        st->io[0xB4] &= (uint8_t)~val; /* IRQ Acknowledge */
        return;
    }
    st->io[port] = val;
    /* WonderSwan Color Hardware GDMA trigger ($48 bit 7) */
    if (port == 0x48u && (val & 0x80u)) {
        uint32_t src = (uint32_t)st->io[0x40] | ((uint32_t)st->io[0x41] << 8) | (((uint32_t)st->io[0x42] & 0x0Fu) << 16);
        uint16_t dst = (uint16_t)st->io[0x44] | ((uint16_t)st->io[0x45] << 8);
        uint16_t len = (uint16_t)st->io[0x46] | ((uint16_t)st->io[0x47] << 8);
        int dec = (val & 0x40u) != 0;
        if (len > 4096) len = 4096;
        for (uint16_t k = 0; k < len; k++) {
            uint8_t b = cws_mem_read8(st, rom, src);
            cws_mem_write8(st, dst, b);
            src = dec ? ((src - 1u) & 0xFFFFFu) : ((src + 1u) & 0xFFFFFu);
            dst = dec ? (uint16_t)(dst - 1u) : (uint16_t)(dst + 1u);
        }
        st->io[0x48] &= 0x7Fu;
    }
}

static CWS_HD inline uint16_t cws_parity(uint8_t v) {
    v ^= v >> 4; v ^= v >> 2; v ^= v >> 1;
    return (v & 1u) ? 0u : CWS_F_PF;
}

static CWS_HD inline void cws_set_szp8(CWsState* st, uint8_t r) {
    st->FLAGS = (uint16_t)((st->FLAGS & ~(CWS_F_SF | CWS_F_ZF | CWS_F_PF)) |
        ((r & 0x80u) ? CWS_F_SF : 0u) | (r == 0 ? CWS_F_ZF : 0u) | cws_parity(r));
}

static CWS_HD inline void cws_set_szp16(CWsState* st, uint16_t r) {
    st->FLAGS = (uint16_t)((st->FLAGS & ~(CWS_F_SF | CWS_F_ZF | CWS_F_PF)) |
        ((r & 0x8000u) ? CWS_F_SF : 0u) | (r == 0 ? CWS_F_ZF : 0u) | cws_parity((uint8_t)r));
}

static CWS_HD inline uint8_t cws_alu8(CWsState* st, int op, uint8_t a, uint8_t b) {
    uint32_t res = 0, cf = 0, of = 0;
    uint32_t c_in = (st->FLAGS & CWS_F_CF) ? 1u : 0u;
    switch (op & 7) {
        case 0: res = a + b; cf = (res > 0xFFu); of = ((~(a ^ b) & (a ^ res)) & 0x80u) != 0; break; /* ADD */
        case 1: res = a | b; break; /* OR */
        case 2: res = a + b + c_in; cf = (res > 0xFFu); of = ((~(a ^ b) & (a ^ res)) & 0x80u) != 0; break; /* ADC */
        case 3: res = (uint32_t)a - (uint32_t)b - c_in; cf = ((int32_t)a < (int32_t)b + (int32_t)c_in); of = (((a ^ b) & (a ^ res)) & 0x80u) != 0; break; /* SBB */
        case 4: res = a & b; break; /* AND */
        case 5: case 7: res = (uint32_t)a - (uint32_t)b; cf = (a < b); of = (((a ^ b) & (a ^ res)) & 0x80u) != 0; break; /* SUB/CMP */
        case 6: res = a ^ b; break; /* XOR */
    }
    st->FLAGS = (uint16_t)((st->FLAGS & ~(CWS_F_CF | CWS_F_OF)) | (cf ? CWS_F_CF : 0u) | (of ? CWS_F_OF : 0u));
    cws_set_szp8(st, (uint8_t)res);
    return (uint8_t)res;
}

static CWS_HD inline uint16_t cws_alu16(CWsState* st, int op, uint16_t a, uint16_t b) {
    uint32_t res = 0, cf = 0, of = 0;
    uint32_t c_in = (st->FLAGS & CWS_F_CF) ? 1u : 0u;
    switch (op & 7) {
        case 0: res = a + b; cf = (res > 0xFFFFu); of = ((~(a ^ b) & (a ^ res)) & 0x8000u) != 0; break;
        case 1: res = a | b; break;
        case 2: res = a + b + c_in; cf = (res > 0xFFFFu); of = ((~(a ^ b) & (a ^ res)) & 0x8000u) != 0; break;
        case 3: res = (uint32_t)a - (uint32_t)b - c_in; cf = ((int32_t)a < (int32_t)b + (int32_t)c_in); of = (((a ^ b) & (a ^ res)) & 0x8000u) != 0; break;
        case 4: res = a & b; break;
        case 5: case 7: res = (uint32_t)a - (uint32_t)b; cf = (a < b); of = (((a ^ b) & (a ^ res)) & 0x8000u) != 0; break;
        case 6: res = a ^ b; break;
    }
    st->FLAGS = (uint16_t)((st->FLAGS & ~(CWS_F_CF | CWS_F_OF)) | (cf ? CWS_F_CF : 0u) | (of ? CWS_F_OF : 0u));
    cws_set_szp16(st, (uint16_t)res);
    return (uint16_t)res;
}

static CWS_HD inline int cws_cond(const CWsState* st, int cc) {
    uint16_t f = st->FLAGS;
    int r = 0;
    switch (cc & 15) {
        case 0x0: r = (f & CWS_F_OF) != 0; break;
        case 0x2: r = (f & CWS_F_CF) != 0; break;
        case 0x4: r = (f & CWS_F_ZF) != 0; break;
        case 0x6: r = (f & (CWS_F_CF | CWS_F_ZF)) != 0; break;
        case 0x8: r = (f & CWS_F_SF) != 0; break;
        case 0xA: r = (f & CWS_F_PF) != 0; break;
        case 0xC: r = ((f & CWS_F_SF) != 0) != ((f & CWS_F_OF) != 0); break;
        case 0xE: r = ((f & CWS_F_ZF) != 0) || (((f & CWS_F_SF) != 0) != ((f & CWS_F_OF) != 0)); break;
        default: r = !cws_cond(st, cc ^ 1); return r;
    }
    return (cc & 1) ? !r : r;
}

/* Decode 16-bit x86 ModR/M effective address */
typedef struct {
    int      is_reg;
    int      reg_idx;
    uint32_t phys_addr;
    uint16_t ea_off;
} CWsEA;

static CWS_HD inline CWsEA cws_decode_ea(CWsState* st, const CWsRom* rom, uint8_t modrm, int seg_ov) {
    CWsEA ea = {0, 0, 0, 0};
    int mod = (modrm >> 6) & 3;
    int rm = modrm & 7;
    if (mod == 3) {
        ea.is_reg = 1;
        ea.reg_idx = rm;
        return ea;
    }
    int def_seg = CWS_DS;
    uint16_t off = 0;
    if (mod == 0 && rm == 6) {
        off = cws_fetch16(st, rom);
    } else {
        switch (rm) {
            case 0: off = (uint16_t)(st->regs[CWS_BX] + st->regs[CWS_SI]); break;
            case 1: off = (uint16_t)(st->regs[CWS_BX] + st->regs[CWS_DI]); break;
            case 2: off = (uint16_t)(st->regs[CWS_BP] + st->regs[CWS_SI]); def_seg = CWS_SS; break;
            case 3: off = (uint16_t)(st->regs[CWS_BP] + st->regs[CWS_DI]); def_seg = CWS_SS; break;
            case 4: off = st->regs[CWS_SI]; break;
            case 5: off = st->regs[CWS_DI]; break;
            case 6: off = st->regs[CWS_BP]; def_seg = CWS_SS; break;
            case 7: off = st->regs[CWS_BX]; break;
        }
        if (mod == 1) off = (uint16_t)(off + (int16_t)(int8_t)cws_fetch8(st, rom));
        else if (mod == 2) off = (uint16_t)(off + cws_fetch16(st, rom));
    }
    int seg = (seg_ov >= 0) ? seg_ov : def_seg;
    ea.ea_off = off;
    ea.phys_addr = cws_phys(st->sregs[seg], off);
    return ea;
}

static CWS_HD inline uint8_t cws_ea_read8(const CWsState* st, const CWsRom* rom, const CWsEA& ea) {
    return ea.is_reg ? cws_get_r8(st, ea.reg_idx) : cws_mem_read8(st, rom, ea.phys_addr);
}
static CWS_HD inline void cws_ea_write8(CWsState* st, const CWsEA& ea, uint8_t v) {
    if (ea.is_reg) cws_set_r8(st, ea.reg_idx, v); else cws_mem_write8(st, ea.phys_addr, v);
}
static CWS_HD inline uint16_t cws_ea_read16(const CWsState* st, const CWsRom* rom, const CWsEA& ea) {
    return ea.is_reg ? st->regs[ea.reg_idx] : cws_mem_read16(st, rom, ea.phys_addr);
}
static CWS_HD inline void cws_ea_write16(CWsState* st, const CWsEA& ea, uint16_t v) {
    if (ea.is_reg) st->regs[ea.reg_idx] = v; else cws_mem_write16(st, ea.phys_addr, v);
}

static CWS_HD inline void cws_do_int(CWsState* st, const CWsRom* rom, uint8_t vec) {
    cws_push16(st, st->FLAGS);
    cws_push16(st, st->sregs[CWS_CS]);
    cws_push16(st, st->IP);
    st->FLAGS &= (uint16_t)~(CWS_F_IF | CWS_F_TF);
    uint32_t ivt = (uint32_t)vec * 4u;
    st->IP = cws_mem_read16(st, rom, ivt);
    st->sregs[CWS_CS] = cws_mem_read16(st, rom, ivt + 2u);
    st->halted = 0;
}

static CWS_HD inline int cws_check_irq(CWsState* st, const CWsRom* rom) {
    if (!(st->FLAGS & CWS_F_IF)) return 0;
    uint8_t active = st->io[0xB2] & st->io[0xB4];
    if (!active) return 0;
    for (int bit = 7; bit >= 0; bit--) {
        if (active & (1u << bit)) {
            uint8_t vec = (uint8_t)((st->io[0xB0] & 0xF8u) | (uint8_t)bit);
            cws_do_int(st, rom, vec);
            return 24;
        }
    }
    return 0;
}

static CWS_HD inline uint16_t cws_shift16(CWsState* st, int grp, uint16_t v, int cnt) {
    cnt &= 31;
    if (cnt == 0) return v;
    uint16_t cf = (st->FLAGS & CWS_F_CF) ? 1u : 0u;
    for (int i = 0; i < cnt; i++) {
        switch (grp & 7) {
            case 0: cf = (v >> 15) & 1u; v = (uint16_t)((v << 1) | cf); break; /* ROL */
            case 1: cf = v & 1u; v = (uint16_t)((v >> 1) | (cf << 15)); break; /* ROR */
            case 2: { uint16_t nc = (v >> 15) & 1u; v = (uint16_t)((v << 1) | cf); cf = nc; break; } /* RCL */
            case 3: { uint16_t nc = v & 1u; v = (uint16_t)((v >> 1) | (cf << 15)); cf = nc; break; } /* RCR */
            case 4: case 6: cf = (v >> 15) & 1u; v <<= 1; break; /* SHL */
            case 5: cf = v & 1u; v >>= 1; break; /* SHR */
            case 7: cf = v & 1u; v = (uint16_t)((int16_t)v >> 1); break; /* SAR */
        }
    }
    st->FLAGS = (uint16_t)((st->FLAGS & ~CWS_F_CF) | (cf ? CWS_F_CF : 0u));
    if (grp >= 4) cws_set_szp16(st, v);
    return v;
}

static CWS_HD inline uint8_t cws_shift8(CWsState* st, int grp, uint8_t v, int cnt) {
    cnt &= 31;
    if (cnt == 0) return v;
    uint8_t cf = (st->FLAGS & CWS_F_CF) ? 1u : 0u;
    for (int i = 0; i < cnt; i++) {
        switch (grp & 7) {
            case 0: cf = (v >> 7) & 1u; v = (uint8_t)((v << 1) | cf); break;
            case 1: cf = v & 1u; v = (uint8_t)((v >> 1) | (cf << 7)); break;
            case 2: { uint8_t nc = (v >> 7) & 1u; v = (uint8_t)((v << 1) | cf); cf = nc; break; }
            case 3: { uint8_t nc = v & 1u; v = (uint8_t)((v >> 1) | (cf << 7)); cf = nc; break; }
            case 4: case 6: cf = (v >> 7) & 1u; v <<= 1; break;
            case 5: cf = v & 1u; v >>= 1; break;
            case 7: cf = v & 1u; v = (uint8_t)((int8_t)v >> 1); break;
        }
    }
    st->FLAGS = (uint16_t)((st->FLAGS & ~CWS_F_CF) | (cf ? CWS_F_CF : 0u));
    if (grp >= 4) cws_set_szp8(st, v);
    return v;
}

/* Execute one NEC V30MZ 16-bit x86 instruction; returns cycles */
static CWS_HD inline int cws_exec_op(CWsState* st, const CWsRom* rom) {
    int ic = cws_check_irq(st, rom);
    if (ic) return ic;
    if (st->halted) return 8;

    int seg_ov = -1;
    int rep = 0; /* 0=none, 1=REPNE, 2=REP/REPE */
    uint8_t op = 0;
    for (int pfx = 0; pfx < 4; pfx++) {
        op = cws_fetch8(st, rom);
        if (op == 0x26u) seg_ov = CWS_ES;
        else if (op == 0x2Eu) seg_ov = CWS_CS;
        else if (op == 0x36u) seg_ov = CWS_SS;
        else if (op == 0x3Eu) seg_ov = CWS_DS;
        else if (op == 0xF2u) rep = 1;
        else if (op == 0xF3u) rep = 2;
        else break;
    }

    int dseg = (seg_ov >= 0) ? seg_ov : CWS_DS;

    /* ALU r/m, r and r, r/m and AL/AX, imm (0x00..0x3D) */
    if ((op & 0xC0u) == 0x00u && (op & 7u) < 6u) {
        int alu = (op >> 3) & 7;
        int sub = op & 7;
        if (sub == 0) { /* r/m8, r8 */
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            uint8_t r = cws_alu8(st, alu, cws_ea_read8(st, rom, ea), cws_get_r8(st, (m >> 3) & 7));
            if (alu != 7) cws_ea_write8(st, ea, r); return 3;
        } else if (sub == 1) { /* r/m16, r16 */
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            uint16_t r = cws_alu16(st, alu, cws_ea_read16(st, rom, ea), st->regs[(m >> 3) & 7]);
            if (alu != 7) cws_ea_write16(st, ea, r); return 3;
        } else if (sub == 2) { /* r8, r/m8 */
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int reg = (m >> 3) & 7;
            uint8_t r = cws_alu8(st, alu, cws_get_r8(st, reg), cws_ea_read8(st, rom, ea));
            if (alu != 7) cws_set_r8(st, reg, r); return 3;
        } else if (sub == 3) { /* r16, r/m16 */
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int reg = (m >> 3) & 7;
            uint16_t r = cws_alu16(st, alu, st->regs[reg], cws_ea_read16(st, rom, ea));
            if (alu != 7) st->regs[reg] = r; return 3;
        } else if (sub == 4) { /* AL, imm8 */
            uint8_t r = cws_alu8(st, alu, (uint8_t)st->regs[CWS_AX], cws_fetch8(st, rom));
            if (alu != 7) cws_set_r8(st, 0, r); return 2;
        } else { /* AX, imm16 */
            uint16_t r = cws_alu16(st, alu, st->regs[CWS_AX], cws_fetch16(st, rom));
            if (alu != 7) st->regs[CWS_AX] = r; return 2;
        }
    }

    /* INC/DEC/PUSH/POP r16 (0x40..0x5F) */
    if (op >= 0x40u && op <= 0x47u) {
        int r = op & 7; uint16_t cf = st->FLAGS & CWS_F_CF;
        st->regs[r] = cws_alu16(st, 0, st->regs[r], 1);
        st->FLAGS = (uint16_t)((st->FLAGS & ~CWS_F_CF) | cf); return 2;
    }
    if (op >= 0x48u && op <= 0x4Fu) {
        int r = op & 7; uint16_t cf = st->FLAGS & CWS_F_CF;
        st->regs[r] = cws_alu16(st, 5, st->regs[r], 1);
        st->FLAGS = (uint16_t)((st->FLAGS & ~CWS_F_CF) | cf); return 2;
    }
    if (op >= 0x50u && op <= 0x57u) { cws_push16(st, st->regs[op & 7]); return 3; }
    if (op >= 0x58u && op <= 0x5Fu) { st->regs[op & 7] = cws_pop16(st, rom); return 3; }

    /* Conditional Jumps Jcc rel8 (0x70..0x7F) */
    if (op >= 0x70u && op <= 0x7Fu) {
        int8_t rel = (int8_t)cws_fetch8(st, rom);
        if (cws_cond(st, op & 15)) st->IP = (uint16_t)(st->IP + rel);
        return 3;
    }

    /* XCHG AX, r16 (0x90..0x97) */
    if (op >= 0x90u && op <= 0x97u) {
        int r = op & 7; uint16_t t = st->regs[CWS_AX]; st->regs[CWS_AX] = st->regs[r]; st->regs[r] = t; return 2;
    }

    /* MOV r8, imm8 (0xB0..0xB7) & MOV r16, imm16 (0xB8..0xBF) */
    if (op >= 0xB0u && op <= 0xB7u) { cws_set_r8(st, op & 7, cws_fetch8(st, rom)); return 2; }
    if (op >= 0xB8u && op <= 0xBFu) { st->regs[op & 7] = cws_fetch16(st, rom); return 2; }

    switch (op) {
        /* Segment PUSH/POP */
        case 0x06: cws_push16(st, st->sregs[CWS_ES]); return 3;
        case 0x07: st->sregs[CWS_ES] = cws_pop16(st, rom); return 3;
        case 0x0E: cws_push16(st, st->sregs[CWS_CS]); return 3;
        case 0x16: cws_push16(st, st->sregs[CWS_SS]); return 3;
        case 0x17: st->sregs[CWS_SS] = cws_pop16(st, rom); return 3;
        case 0x1E: cws_push16(st, st->sregs[CWS_DS]); return 3;
        case 0x1F: st->sregs[CWS_DS] = cws_pop16(st, rom); return 3;

        /* 80186 PUSHA / POPA / PUSH imm */
        case 0x60: {
            uint16_t sp = st->regs[CWS_SP];
            for (int r = 0; r < 8; r++) cws_push16(st, (r == CWS_SP) ? sp : st->regs[r]);
            return 10;
        }
        case 0x61: {
            for (int r = 7; r >= 0; r--) { uint16_t v = cws_pop16(st, rom); if (r != CWS_SP) st->regs[r] = v; }
            return 10;
        }
        case 0x68: cws_push16(st, cws_fetch16(st, rom)); return 3;
        case 0x6A: cws_push16(st, (uint16_t)(int16_t)(int8_t)cws_fetch8(st, rom)); return 3;

        /* Group 1 ALU r/m, imm (0x80..0x83) */
        case 0x80: case 0x82: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            uint8_t imm = cws_fetch8(st, rom); int alu = (m >> 3) & 7;
            uint8_t r = cws_alu8(st, alu, cws_ea_read8(st, rom, ea), imm);
            if (alu != 7) cws_ea_write8(st, ea, r); return 4;
        }
        case 0x81: case 0x83: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            uint16_t imm = (op == 0x81) ? cws_fetch16(st, rom) : (uint16_t)(int16_t)(int8_t)cws_fetch8(st, rom);
            int alu = (m >> 3) & 7;
            uint16_t r = cws_alu16(st, alu, cws_ea_read16(st, rom, ea), imm);
            if (alu != 7) cws_ea_write16(st, ea, r); return 4;
        }

        /* TEST / XCHG / MOV / LEA */
        case 0x84: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_alu8(st, 4, cws_ea_read8(st, rom, ea), cws_get_r8(st, (m >> 3) & 7)); return 3; }
        case 0x85: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_alu16(st, 4, cws_ea_read16(st, rom, ea), st->regs[(m >> 3) & 7]); return 3; }
        case 0x86: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); int r = (m >> 3) & 7; uint8_t v = cws_ea_read8(st, rom, ea); cws_ea_write8(st, ea, cws_get_r8(st, r)); cws_set_r8(st, r, v); return 4; }
        case 0x87: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); int r = (m >> 3) & 7; uint16_t v = cws_ea_read16(st, rom, ea); cws_ea_write16(st, ea, st->regs[r]); st->regs[r] = v; return 4; }
        case 0x88: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_ea_write8(st, ea, cws_get_r8(st, (m >> 3) & 7)); return 3; }
        case 0x89: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_ea_write16(st, ea, st->regs[(m >> 3) & 7]); return 3; }
        case 0x8A: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_set_r8(st, (m >> 3) & 7, cws_ea_read8(st, rom, ea)); return 3; }
        case 0x8B: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); st->regs[(m >> 3) & 7] = cws_ea_read16(st, rom, ea); return 3; }
        case 0x8C: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_ea_write16(st, ea, st->sregs[(m >> 3) & 3]); return 3; }
        case 0x8D: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); st->regs[(m >> 3) & 7] = ea.ea_off; return 2; }
        case 0x8E: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); st->sregs[(m >> 3) & 3] = cws_ea_read16(st, rom, ea); return 3; }
        case 0xC6: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_ea_write8(st, ea, cws_fetch8(st, rom)); return 3; }
        case 0xC7: { uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov); cws_ea_write16(st, ea, cws_fetch16(st, rom)); return 3; }

        /* CBW / CWD / PUSHF / POPF / MOV moffs */
        case 0x98: st->regs[CWS_AX] = (uint16_t)(int16_t)(int8_t)(st->regs[CWS_AX] & 0xFFu); return 2;
        case 0x99: st->regs[CWS_DX] = (st->regs[CWS_AX] & 0x8000u) ? 0xFFFFu : 0x0000u; return 2;
        case 0x9C: cws_push16(st, st->FLAGS); return 3;
        case 0x9D: st->FLAGS = cws_pop16(st, rom); return 3;
        case 0xA0: { uint16_t o = cws_fetch16(st, rom); cws_set_r8(st, 0, cws_mem_read8(st, rom, cws_phys(st->sregs[dseg], o))); return 3; }
        case 0xA1: { uint16_t o = cws_fetch16(st, rom); st->regs[CWS_AX] = cws_mem_read16(st, rom, cws_phys(st->sregs[dseg], o)); return 3; }
        case 0xA2: { uint16_t o = cws_fetch16(st, rom); cws_mem_write8(st, cws_phys(st->sregs[dseg], o), (uint8_t)st->regs[CWS_AX]); return 3; }
        case 0xA3: { uint16_t o = cws_fetch16(st, rom); cws_mem_write16(st, cws_phys(st->sregs[dseg], o), st->regs[CWS_AX]); return 3; }
        case 0xA8: cws_alu8(st, 4, (uint8_t)st->regs[CWS_AX], cws_fetch8(st, rom)); return 2;
        case 0xA9: cws_alu16(st, 4, st->regs[CWS_AX], cws_fetch16(st, rom)); return 2;

        /* String instructions (with REP/REPNE support!) */
        case 0xA4: case 0xA5: case 0xAA: case 0xAB: case 0xAC: case 0xAD: {
            int step = (st->FLAGS & CWS_F_DF) ? -1 : 1;
            int w = (op & 1);
            int delta = w ? (step * 2) : step;
            uint32_t cnt = rep ? st->regs[CWS_CX] : 1u;
            if (cnt > 2048u) cnt = 2048u;
            for (uint32_t k = 0; k < cnt; k++) {
                if (op == 0xA4) { cws_mem_write8(st, cws_phys(st->sregs[CWS_ES], st->regs[CWS_DI]), cws_mem_read8(st, rom, cws_phys(st->sregs[dseg], st->regs[CWS_SI]))); st->regs[CWS_SI] += delta; st->regs[CWS_DI] += delta; }
                else if (op == 0xA5) { cws_mem_write16(st, cws_phys(st->sregs[CWS_ES], st->regs[CWS_DI]), cws_mem_read16(st, rom, cws_phys(st->sregs[dseg], st->regs[CWS_SI]))); st->regs[CWS_SI] += delta; st->regs[CWS_DI] += delta; }
                else if (op == 0xAA) { cws_mem_write8(st, cws_phys(st->sregs[CWS_ES], st->regs[CWS_DI]), (uint8_t)st->regs[CWS_AX]); st->regs[CWS_DI] += delta; }
                else if (op == 0xAB) { cws_mem_write16(st, cws_phys(st->sregs[CWS_ES], st->regs[CWS_DI]), st->regs[CWS_AX]); st->regs[CWS_DI] += delta; }
                else if (op == 0xAC) { cws_set_r8(st, 0, cws_mem_read8(st, rom, cws_phys(st->sregs[dseg], st->regs[CWS_SI]))); st->regs[CWS_SI] += delta; }
                else { st->regs[CWS_AX] = cws_mem_read16(st, rom, cws_phys(st->sregs[dseg], st->regs[CWS_SI])); st->regs[CWS_SI] += delta; }
            }
            if (rep) st->regs[CWS_CX] = (uint16_t)(st->regs[CWS_CX] - cnt);
            return 4 + (int)(cnt * 2u);
        }

        /* Shifts & Rotates (0xC0/C1/D0..D3) */
        case 0xC0: case 0xD0: case 0xD2: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int cnt = (op == 0xC0) ? (int)cws_fetch8(st, rom) : ((op == 0xD0) ? 1 : (int)(st->regs[CWS_CX] & 0xFFu));
            cws_ea_write8(st, ea, cws_shift8(st, (m >> 3) & 7, cws_ea_read8(st, rom, ea), cnt));
            return 3;
        }
        case 0xC1: case 0xD1: case 0xD3: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int cnt = (op == 0xC1) ? (int)cws_fetch8(st, rom) : ((op == 0xD1) ? 1 : (int)(st->regs[CWS_CX] & 0xFFu));
            cws_ea_write16(st, ea, cws_shift16(st, (m >> 3) & 7, cws_ea_read16(st, rom, ea), cnt));
            return 3;
        }

        /* CALL / RET / RETF / IRET / JMP / LOOP / INT */
        case 0xC2: { uint16_t n = cws_fetch16(st, rom); st->IP = cws_pop16(st, rom); st->regs[CWS_SP] += n; return 6; }
        case 0xC3: st->IP = cws_pop16(st, rom); return 5;
        case 0xCB: st->IP = cws_pop16(st, rom); st->sregs[CWS_CS] = cws_pop16(st, rom); return 7;
        case 0xCD: { uint8_t v = cws_fetch8(st, rom); cws_do_int(st, rom, v); return 16; }
        case 0xCF: st->IP = cws_pop16(st, rom); st->sregs[CWS_CS] = cws_pop16(st, rom); st->FLAGS = cws_pop16(st, rom); return 8;
        case 0xE0: case 0xE1: case 0xE2: {
            int8_t rel = (int8_t)cws_fetch8(st, rom);
            st->regs[CWS_CX]--;
            int take = (st->regs[CWS_CX] != 0);
            if (op == 0xE0) take = take && !(st->FLAGS & CWS_F_ZF);
            else if (op == 0xE1) take = take && (st->FLAGS & CWS_F_ZF);
            if (take) st->IP = (uint16_t)(st->IP + rel);
            return 4;
        }
        case 0xE3: { int8_t rel = (int8_t)cws_fetch8(st, rom); if (st->regs[CWS_CX] == 0) st->IP = (uint16_t)(st->IP + rel); return 4; }
        case 0xE8: { int16_t rel = (int16_t)cws_fetch16(st, rom); cws_push16(st, st->IP); st->IP = (uint16_t)(st->IP + rel); return 5; }
        case 0xE9: { int16_t rel = (int16_t)cws_fetch16(st, rom); st->IP = (uint16_t)(st->IP + rel); return 4; }
        case 0xEA: { uint16_t nip = cws_fetch16(st, rom); uint16_t ncs = cws_fetch16(st, rom); st->IP = nip; st->sregs[CWS_CS] = ncs; return 6; }
        case 0xEB: { int8_t rel = (int8_t)cws_fetch8(st, rom); st->IP = (uint16_t)(st->IP + rel); return 3; }

        /* I/O Ports: IN / OUT */
        case 0xE4: { uint8_t p = cws_fetch8(st, rom); cws_set_r8(st, 0, cws_io_read8(st, p)); return 4; }
        case 0xE5: { uint8_t p = cws_fetch8(st, rom); st->regs[CWS_AX] = (uint16_t)(cws_io_read8(st, p) | ((uint16_t)cws_io_read8(st, (uint8_t)(p + 1u)) << 8)); return 4; }
        case 0xE6: { uint8_t p = cws_fetch8(st, rom); cws_io_write8(st, rom, p, (uint8_t)st->regs[CWS_AX]); return 4; }
        case 0xE7: { uint8_t p = cws_fetch8(st, rom); cws_io_write8(st, rom, p, (uint8_t)st->regs[CWS_AX]); cws_io_write8(st, rom, (uint8_t)(p + 1u), (uint8_t)(st->regs[CWS_AX] >> 8)); return 4; }
        case 0xEC: cws_set_r8(st, 0, cws_io_read8(st, (uint8_t)st->regs[CWS_DX])); return 4;
        case 0xED: { uint8_t p = (uint8_t)st->regs[CWS_DX]; st->regs[CWS_AX] = (uint16_t)(cws_io_read8(st, p) | ((uint16_t)cws_io_read8(st, (uint8_t)(p + 1u)) << 8)); return 4; }
        case 0xEE: cws_io_write8(st, rom, (uint8_t)st->regs[CWS_DX], (uint8_t)st->regs[CWS_AX]); return 4;
        case 0xEF: { uint8_t p = (uint8_t)st->regs[CWS_DX]; cws_io_write8(st, rom, p, (uint8_t)st->regs[CWS_AX]); cws_io_write8(st, rom, (uint8_t)(p + 1u), (uint8_t)(st->regs[CWS_AX] >> 8)); return 4; }

        /* Flags & HLT */
        case 0xF4: st->halted = 1; return 4; /* HLT -> fast-forward to VBlank IRQ */
        case 0xF5: st->FLAGS ^= CWS_F_CF; return 2;
        case 0xF8: st->FLAGS &= (uint16_t)~CWS_F_CF; return 2;
        case 0xF9: st->FLAGS |= CWS_F_CF; return 2;
        case 0xFA: st->FLAGS &= (uint16_t)~CWS_F_IF; return 2;
        case 0xFB: st->FLAGS |= CWS_F_IF; return 2;
        case 0xFC: st->FLAGS &= (uint16_t)~CWS_F_DF; return 2;
        case 0xFD: st->FLAGS |= CWS_F_DF; return 2;

        /* Group 3 (0xF6/0xF7): TEST, NOT, NEG, MUL, IMUL, DIV, IDIV */
        case 0xF6: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int g = (m >> 3) & 7; uint8_t v = cws_ea_read8(st, rom, ea);
            if (g <= 1) cws_alu8(st, 4, v, cws_fetch8(st, rom));
            else if (g == 2) cws_ea_write8(st, ea, (uint8_t)~v);
            else if (g == 3) cws_ea_write8(st, ea, cws_alu8(st, 5, 0, v));
            else if (g == 4) { st->regs[CWS_AX] = (uint16_t)((uint16_t)(st->regs[CWS_AX] & 0xFFu) * (uint16_t)v); }
            else if (g == 5) { st->regs[CWS_AX] = (uint16_t)((int16_t)(int8_t)(st->regs[CWS_AX] & 0xFFu) * (int16_t)(int8_t)v); }
            else if (g == 6 && v) { uint16_t q = st->regs[CWS_AX] / v, r = st->regs[CWS_AX] % v; st->regs[CWS_AX] = (uint16_t)((r << 8) | (q & 0xFFu)); }
            else if (g == 7 && v) { int16_t q = (int16_t)st->regs[CWS_AX] / (int8_t)v, r = (int16_t)st->regs[CWS_AX] % (int8_t)v; st->regs[CWS_AX] = (uint16_t)(((r & 0xFF) << 8) | (q & 0xFF)); }
            return 6;
        }
        case 0xF7: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int g = (m >> 3) & 7; uint16_t v = cws_ea_read16(st, rom, ea);
            if (g <= 1) cws_alu16(st, 4, v, cws_fetch16(st, rom));
            else if (g == 2) cws_ea_write16(st, ea, (uint16_t)~v);
            else if (g == 3) cws_ea_write16(st, ea, cws_alu16(st, 5, 0, v));
            else if (g == 4) { uint32_t p = (uint32_t)st->regs[CWS_AX] * (uint32_t)v; st->regs[CWS_AX] = (uint16_t)p; st->regs[CWS_DX] = (uint16_t)(p >> 16); }
            else if (g == 5) { int32_t p = (int32_t)(int16_t)st->regs[CWS_AX] * (int32_t)(int16_t)v; st->regs[CWS_AX] = (uint16_t)p; st->regs[CWS_DX] = (uint16_t)((uint32_t)p >> 16); }
            else if (g == 6 && v) { uint32_t n = ((uint32_t)st->regs[CWS_DX] << 16) | st->regs[CWS_AX]; st->regs[CWS_AX] = (uint16_t)(n / v); st->regs[CWS_DX] = (uint16_t)(n % v); }
            else if (g == 7 && v) { int32_t n = (int32_t)(((uint32_t)st->regs[CWS_DX] << 16) | st->regs[CWS_AX]); st->regs[CWS_AX] = (uint16_t)(n / (int16_t)v); st->regs[CWS_DX] = (uint16_t)(n % (int16_t)v); }
            return 6;
        }

        /* Group 4/5 (0xFE/0xFF): INC/DEC/CALL/JMP/PUSH r/m */
        case 0xFE: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int g = (m >> 3) & 7; uint16_t cf = st->FLAGS & CWS_F_CF;
            if (g == 0) cws_ea_write8(st, ea, cws_alu8(st, 0, cws_ea_read8(st, rom, ea), 1));
            else if (g == 1) cws_ea_write8(st, ea, cws_alu8(st, 5, cws_ea_read8(st, rom, ea), 1));
            st->FLAGS = (uint16_t)((st->FLAGS & ~CWS_F_CF) | cf); return 4;
        }
        case 0xFF: {
            uint8_t m = cws_fetch8(st, rom); CWsEA ea = cws_decode_ea(st, rom, m, seg_ov);
            int g = (m >> 3) & 7;
            if (g == 0 || g == 1) {
                uint16_t cf = st->FLAGS & CWS_F_CF;
                cws_ea_write16(st, ea, cws_alu16(st, g == 0 ? 0 : 5, cws_ea_read16(st, rom, ea), 1));
                st->FLAGS = (uint16_t)((st->FLAGS & ~CWS_F_CF) | cf);
            } else if (g == 2) { cws_push16(st, st->IP); st->IP = cws_ea_read16(st, rom, ea); }
            else if (g == 4) { st->IP = cws_ea_read16(st, rom, ea); }
            else if (g == 6) { cws_push16(st, cws_ea_read16(st, rom, ea)); }
            return 5;
        }

        default:
            return 2;
    }
}

static CWS_HD inline void cws_step_frame(CWsState* st, const CWsRom* rom) {
    /* WonderSwan: 159 scanlines/frame (144 active + 15 VBlank), 256 V30MZ cycles/line @ 3.072 MHz (~75 Hz).
     * HLT fast-forwards directly to VBlank (line 144) or Line Compare IRQ!
     */
    for (int line = 0; line < 159; line++) {
        st->scanline = (uint8_t)line;
        if (line == (int)st->io[0x03] && (st->io[0xB2] & 0x10u)) {
            st->io[0xB4] |= 0x10u; /* Line Compare IRQ */
        }
        if (line == 144) {
            st->io[0xB4] |= 0x40u; /* VBlank IRQ (bit 6) */
        }
        if (st->halted) {
            if ((st->FLAGS & CWS_F_IF) && (st->io[0xB2] & st->io[0xB4])) {
                st->halted = 0;
            } else {
                continue;
            }
        }
        int budget = 256;
        while (budget > 0 && !st->halted) {
            budget -= cws_exec_op(st, rom);
        }
    }
    st->frame_count++;
}
