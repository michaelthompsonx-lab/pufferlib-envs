#pragma once
#include "cgen_types.h"

/* =========================================================================
 * Sega Genesis / Mega Drive Bus & VDP + Motorola 68000 (MC68000) Core
 * Strict C11 + CUDA __host__ __device__ big-endian implementation
 * ========================================================================= */

static CGEN_HD inline uint16_t cgen_vdp_read_data(CGenState* st) {
    st->vdp_pending = 0;
    uint16_t val = 0;
    uint8_t code = st->vdp_code & 0x0Fu;
    uint32_t addr = st->vdp_addr;
    if (code == 0u) { /* VRAM read */
        uint32_t a = addr & 0xFFFEu;
        val = (uint16_t)(((uint16_t)st->vram[a] << 8) | st->vram[a + 1u]);
    } else if (code == 8u) { /* CRAM read */
        val = st->cram[(addr >> 1) & 63u];
    } else if (code == 4u) { /* VSRAM read */
        uint32_t idx = (addr >> 1) & 63u;
        val = (idx < 40u) ? st->vsram[idx] : 0u;
    }
    st->vdp_addr = (st->vdp_addr + (uint32_t)st->vdp_reg[15]) & 0xFFFFu;
    return val;
}

static CGEN_HD inline void cgen_vdp_write_data(CGenState* st, uint16_t val) {
    st->vdp_pending = 0;
    uint8_t code = st->vdp_code & 0x0Fu;
    uint32_t addr = st->vdp_addr;
    if (code == 1u) { /* VRAM write */
        uint32_t a = addr & 0xFFFEu;
        if (addr & 1u) {
            st->vram[a] = (uint8_t)(val & 0xFFu);
            st->vram[a + 1u] = (uint8_t)(val >> 8);
        } else {
            st->vram[a] = (uint8_t)(val >> 8);
            st->vram[a + 1u] = (uint8_t)(val & 0xFFu);
        }
    } else if (code == 3u) { /* CRAM write */
        st->cram[(addr >> 1) & 63u] = val & 0x0EEEu;
    } else if (code == 5u) { /* VSRAM write */
        uint32_t idx = (addr >> 1) & 63u;
        if (idx < 40u) st->vsram[idx] = val & 0x03FFu;
    }
    uint32_t inc = st->vdp_reg[15];
    st->vdp_addr = (st->vdp_addr + inc) & 0xFFFFu;

    /* VRAM Fill DMA triggered on data port write */
    if (st->dma_len > 0u && ((st->vdp_reg[23] >> 6) == 2u)) {
        uint8_t fill = (uint8_t)(val >> 8);
        uint32_t cnt = st->dma_len;
        if (cnt > 4096u) cnt = 4096u;
        for (uint32_t i = 0; i < cnt; i++) {
            st->vram[(st->vdp_addr ^ 1u) & 0xFFFFu] = fill;
            st->vdp_addr = (st->vdp_addr + inc) & 0xFFFFu;
        }
        st->dma_len = 0u;
    }
}

static CGEN_HD inline uint16_t cgen_read16_bus(CGenState* st, const CGenRom* rom, uint32_t addr);

static CGEN_HD inline void cgen_vdp_do_dma(CGenState* st, const CGenRom* rom) {
    if (!(st->vdp_reg[1] & 0x10u)) return;
    uint32_t len = (uint32_t)st->vdp_reg[19] | ((uint32_t)st->vdp_reg[20] << 8);
    if (len == 0u) len = 0x10000u;
    uint8_t mode = st->vdp_reg[23] >> 6;
    uint32_t inc = st->vdp_reg[15];
    if (mode < 2u) {
        /* 68K -> VDP DMA */
        uint32_t src = ((uint32_t)st->vdp_reg[21] |
                       ((uint32_t)st->vdp_reg[22] << 8) |
                       ((uint32_t)(st->vdp_reg[23] & 0x7Fu) << 16)) << 1;
        uint32_t limit = len > 8192u ? 8192u : len;
        uint8_t target = st->vdp_code & 0x0Fu;
        for (uint32_t i = 0; i < limit; i++) {
            uint16_t w = cgen_read16_bus(st, rom, src);
            src = (src & 0xFE0000u) | ((src + 2u) & 0x01FFFFu);
            if (target == 1u) {
                uint32_t a = st->vdp_addr & 0xFFFEu;
                st->vram[a] = (uint8_t)(w >> 8);
                st->vram[a + 1u] = (uint8_t)(w & 0xFFu);
            } else if (target == 3u) {
                st->cram[(st->vdp_addr >> 1) & 63u] = w & 0x0EEEu;
            } else if (target == 5u) {
                uint32_t idx = (st->vdp_addr >> 1) & 63u;
                if (idx < 40u) st->vsram[idx] = w & 0x03FFu;
            }
            st->vdp_addr = (st->vdp_addr + inc) & 0xFFFFu;
        }
        st->vdp_reg[19] = 0; st->vdp_reg[20] = 0;
    } else if (mode == 2u) {
        /* VRAM Fill: waits for next data port write */
        st->dma_len = len;
    } else {
        /* VRAM Copy */
        uint32_t src = (uint32_t)st->vdp_reg[21] | ((uint32_t)st->vdp_reg[22] << 8);
        uint32_t limit = len > 4096u ? 4096u : len;
        for (uint32_t i = 0; i < limit; i++) {
            uint8_t b = st->vram[(src ^ 1u) & 0xFFFFu];
            st->vram[(st->vdp_addr ^ 1u) & 0xFFFFu] = b;
            src = (src + 1u) & 0xFFFFu;
            st->vdp_addr = (st->vdp_addr + inc) & 0xFFFFu;
        }
        st->vdp_reg[19] = 0; st->vdp_reg[20] = 0;
    }
}

static CGEN_HD inline void cgen_vdp_write_ctrl(CGenState* st, const CGenRom* rom, uint16_t val) {
    if (!st->vdp_pending && ((val & 0xC000u) == 0x8000u)) {
        uint8_t reg = (uint8_t)((val >> 8) & 0x1Fu);
        if (reg < 24u) st->vdp_reg[reg] = (uint8_t)(val & 0xFFu);
        st->vdp_code = 0;
        return;
    }
    if (!st->vdp_pending) {
        st->vdp_cmd_hi = val;
        st->vdp_addr = (st->vdp_addr & 0xC000u) | (val & 0x3FFFu);
        st->vdp_code = (uint8_t)((st->vdp_code & 0x3Cu) | ((val >> 14) & 0x03u));
        st->vdp_pending = 1;
    } else {
        st->vdp_pending = 0;
        st->vdp_addr = (st->vdp_addr & 0x3FFFu) | (((uint32_t)(val & 0x03u)) << 14);
        st->vdp_code = (uint8_t)((st->vdp_code & 0x03u) | ((val >> 2) & 0x3Cu));
        if (st->vdp_code & 0x20u) {
            cgen_vdp_do_dma(st, rom);
        }
    }
}

static CGEN_HD inline uint8_t cgen_read_joy1(const CGenState* st) {
    uint16_t j = st->joy_state;
    if (st->joy_th) {
        uint8_t v = 0x40u;
        if (!(j & CGEN_BTN_C))     v |= 0x20u;
        if (!(j & CGEN_BTN_B))     v |= 0x10u;
        if (!(j & CGEN_BTN_RIGHT)) v |= 0x08u;
        if (!(j & CGEN_BTN_LEFT))  v |= 0x04u;
        if (!(j & CGEN_BTN_DOWN))  v |= 0x02u;
        if (!(j & CGEN_BTN_UP))    v |= 0x01u;
        return v;
    } else {
        uint8_t v = 0x00u;
        if (!(j & CGEN_BTN_START)) v |= 0x20u;
        if (!(j & CGEN_BTN_A))     v |= 0x10u;
        if (!(j & CGEN_BTN_DOWN))  v |= 0x02u;
        if (!(j & CGEN_BTN_UP))    v |= 0x01u;
        return v;
    }
}

static CGEN_HD inline uint8_t cgen_read8_bus(CGenState* st, const CGenRom* rom, uint32_t addr) {
    addr &= 0xFFFFFFu;
    if (addr < 0x400000u) {
        if (addr >= 0x200000u && addr < 0x200000u + CGEN_SRAM_SIZE && addr >= rom->rom_size) {
            return st->sram[addr - 0x200000u];
        }
        return (addr < rom->rom_size) ? rom->rom[addr] : 0u;
    }
    if (addr >= 0xE00000u) {
        return st->wram[addr & 0xFFFFu];
    }
    if (addr >= 0xA10000u && addr < 0xA10020u) {
        uint32_t r = addr & 0x1Eu;
        if (r == 0x00u) return 0xA0u; /* Overseas NTSC Genesis */
        if (r == 0x02u) return cgen_read_joy1(st);
        if (r == 0x04u) return 0x7Fu;
        if (r == 0x08u) return st->joy_ctrl;
        return 0xFFu;
    }
    if (addr >= 0xA11100u && addr < 0xA11200u) {
        return st->z80_busreq ? 0x00u : 0x01u;
    }
    if (addr >= 0xC00000u && addr < 0xC00020u) {
        uint32_t r = addr & 0x1Fu;
        if (r < 4u) {
            uint16_t w = cgen_vdp_read_data(st);
            return (addr & 1u) ? (uint8_t)(w & 0xFFu) : (uint8_t)(w >> 8);
        }
        if (r < 8u) {
            st->vdp_pending = 0;
            uint16_t s = st->vdp_status | 0x3400u;
            if (st->scanline >= CGEN_VBLANK_LINE) s |= 0x0008u;
            return (addr & 1u) ? (uint8_t)(s & 0xFFu) : (uint8_t)(s >> 8);
        }
        if (r == 8u) return (uint8_t)(st->scanline & 0xFFu);
        if (r == 9u) return (uint8_t)((st->cycles >> 1) & 0xFFu);
    }
    return 0u;
}

static CGEN_HD inline uint16_t cgen_read16_bus(CGenState* st, const CGenRom* rom, uint32_t addr) {
    addr &= 0xFFFFFEu;
    if (addr < 0x400000u) {
        if (addr + 1u < rom->rom_size) {
            return (uint16_t)(((uint16_t)rom->rom[addr] << 8) | rom->rom[addr + 1u]);
        }
        if (addr >= 0x200000u && addr + 1u < 0x200000u + CGEN_SRAM_SIZE) {
            uint32_t o = addr - 0x200000u;
            return (uint16_t)(((uint16_t)st->sram[o] << 8) | st->sram[o + 1u]);
        }
        return 0u;
    }
    if (addr >= 0xE00000u) {
        uint32_t o = addr & 0xFFFEu;
        return (uint16_t)(((uint16_t)st->wram[o] << 8) | st->wram[o + 1u]);
    }
    if (addr >= 0xC00000u && addr < 0xC00020u) {
        uint32_t r = addr & 0x1Eu;
        if (r < 4u) return cgen_vdp_read_data(st);
        if (r < 8u) {
            st->vdp_pending = 0;
            uint16_t s = st->vdp_status | 0x3400u;
            if (st->scanline >= CGEN_VBLANK_LINE) s |= 0x0008u;
            return s;
        }
        if (r == 8u) return (uint16_t)(((st->scanline & 0xFFu) << 8) | ((st->cycles >> 1) & 0xFFu));
        return 0u;
    }
    if (addr >= 0xA11100u && addr < 0xA11200u) {
        return st->z80_busreq ? 0x0000u : 0x0100u;
    }
    uint16_t hi = cgen_read8_bus(st, rom, addr);
    uint16_t lo = cgen_read8_bus(st, rom, addr + 1u);
    return (uint16_t)((hi << 8) | lo);
}

static CGEN_HD inline uint32_t cgen_read32_bus(CGenState* st, const CGenRom* rom, uint32_t addr) {
    uint32_t hi = cgen_read16_bus(st, rom, addr);
    uint32_t lo = cgen_read16_bus(st, rom, addr + 2u);
    return (hi << 16) | lo;
}

static CGEN_HD inline void cgen_write8_bus(CGenState* st, const CGenRom* rom, uint32_t addr, uint8_t val) {
    addr &= 0xFFFFFFu;
    if (addr >= 0xE00000u) {
        st->wram[addr & 0xFFFFu] = val;
        return;
    }
    if (addr >= 0x200000u && addr < 0x200000u + CGEN_SRAM_SIZE) {
        st->sram[addr - 0x200000u] = val;
        return;
    }
    if (addr >= 0xA10000u && addr < 0xA10020u) {
        uint32_t r = addr & 0x1Eu;
        if (r == 0x02u) st->joy_th = (val & 0x40u) ? 1u : 0u;
        else if (r == 0x08u) st->joy_ctrl = val;
        return;
    }
    if (addr >= 0xA11100u && addr < 0xA11200u) {
        st->z80_busreq = (val & 1u);
        return;
    }
    if (addr >= 0xA11200u && addr < 0xA11300u) {
        st->z80_reset = (val & 1u);
        return;
    }
    if (addr >= 0xC00000u && addr < 0xC00020u) {
        uint32_t r = addr & 0x1Eu;
        uint16_t w = (uint16_t)(((uint16_t)val << 8) | val);
        if (r < 4u) cgen_vdp_write_data(st, w);
        else if (r < 8u) cgen_vdp_write_ctrl(st, rom, w);
        return;
    }
}

static CGEN_HD inline void cgen_write16_bus(CGenState* st, const CGenRom* rom, uint32_t addr, uint16_t val) {
    addr &= 0xFFFFFEu;
    if (addr >= 0xE00000u) {
        uint32_t o = addr & 0xFFFEu;
        st->wram[o] = (uint8_t)(val >> 8);
        st->wram[o + 1u] = (uint8_t)(val & 0xFFu);
        return;
    }
    if (addr >= 0xC00000u && addr < 0xC00020u) {
        uint32_t r = addr & 0x1Eu;
        if (r < 4u) cgen_vdp_write_data(st, val);
        else if (r < 8u) cgen_vdp_write_ctrl(st, rom, val);
        return;
    }
    if (addr >= 0xA11100u && addr < 0xA11200u) {
        st->z80_busreq = (val & 0x0100u) ? 1u : 0u;
        return;
    }
    if (addr >= 0xA11200u && addr < 0xA11300u) {
        st->z80_reset = (val & 0x0100u) ? 1u : 0u;
        return;
    }
    if (addr >= 0xA10000u && addr < 0xA10020u) {
        uint32_t r = addr & 0x1Eu;
        if (r == 0x02u) st->joy_th = (val & 0x40u) ? 1u : 0u;
        else if (r == 0x08u) st->joy_ctrl = (uint8_t)(val & 0xFFu);
        return;
    }
    if (addr >= 0x200000u && addr + 1u < 0x200000u + CGEN_SRAM_SIZE) {
        uint32_t o = addr - 0x200000u;
        st->sram[o] = (uint8_t)(val >> 8);
        st->sram[o + 1u] = (uint8_t)(val & 0xFFu);
    }
}

static CGEN_HD inline void cgen_write32_bus(CGenState* st, const CGenRom* rom, uint32_t addr, uint32_t val) {
    cgen_write16_bus(st, rom, addr, (uint16_t)(val >> 16));
    cgen_write16_bus(st, rom, addr + 2u, (uint16_t)(val & 0xFFFFu));
}

/* =========================================================================
 * MC68000 Helpers: Fetch, SR/Flags, Condition Codes, Effective Addressing
 * ========================================================================= */

static CGEN_HD inline uint16_t m68k_fetch16(CGenState* st, const CGenRom* rom) {
    uint16_t w = cgen_read16_bus(st, rom, st->pc);
    st->pc = (st->pc + 2u) & 0xFFFFFFu;
    return w;
}

static CGEN_HD inline uint32_t m68k_fetch32(CGenState* st, const CGenRom* rom) {
    uint32_t hi = m68k_fetch16(st, rom);
    uint32_t lo = m68k_fetch16(st, rom);
    return (hi << 16) | lo;
}

static CGEN_HD inline void m68k_set_sr(CGenState* st, uint16_t nsr) {
    int old_s = (st->sr & M68K_SR_S) != 0;
    int new_s = (nsr & M68K_SR_S) != 0;
    if (old_s != new_s) {
        if (old_s) { st->ssp = st->a[7]; st->a[7] = st->usp; }
        else       { st->usp = st->a[7]; st->a[7] = st->ssp; }
    }
    st->sr = nsr & 0xA71Fu;
}

static CGEN_HD inline void m68k_push16(CGenState* st, const CGenRom* rom, uint16_t v) {
    st->a[7] -= 2u;
    cgen_write16_bus(st, rom, st->a[7], v);
}

static CGEN_HD inline void m68k_push32(CGenState* st, const CGenRom* rom, uint32_t v) {
    st->a[7] -= 4u;
    cgen_write32_bus(st, rom, st->a[7], v);
}

static CGEN_HD inline uint16_t m68k_pop16(CGenState* st, const CGenRom* rom) {
    uint16_t v = cgen_read16_bus(st, rom, st->a[7]);
    st->a[7] += 2u;
    return v;
}

static CGEN_HD inline uint32_t m68k_pop32(CGenState* st, const CGenRom* rom) {
    uint32_t v = cgen_read32_bus(st, rom, st->a[7]);
    st->a[7] += 4u;
    return v;
}

static CGEN_HD inline int m68k_cond(uint16_t sr, int cc) {
    int c = (sr & M68K_SR_C) != 0;
    int v = (sr & M68K_SR_V) != 0;
    int z = (sr & M68K_SR_Z) != 0;
    int n = (sr & M68K_SR_N) != 0;
    switch (cc & 0xF) {
        case 0x0: return 1;                   /* T  */
        case 0x1: return 0;                   /* F  */
        case 0x2: return !c && !z;            /* HI */
        case 0x3: return c || z;              /* LS */
        case 0x4: return !c;                  /* CC */
        case 0x5: return c;                   /* CS */
        case 0x6: return !z;                  /* NE */
        case 0x7: return z;                   /* EQ */
        case 0x8: return !v;                  /* VC */
        case 0x9: return v;                   /* VS */
        case 0xA: return !n;                  /* PL */
        case 0xB: return n;                   /* MI */
        case 0xC: return n == v;              /* GE */
        case 0xD: return n != v;              /* LT */
        case 0xE: return !z && (n == v);      /* GT */
        case 0xF: return z || (n != v);       /* LE */
    }
    return 0;
}

static CGEN_HD inline uint32_t m68k_mask_sz(int sz) {
    return (sz == 1) ? 0xFFu : (sz == 2 ? 0xFFFFu : 0xFFFFFFFFu);
}

static CGEN_HD inline uint32_t m68k_msb_sz(int sz) {
    return (sz == 1) ? 0x80u : (sz == 2 ? 0x8000u : 0x80000000u);
}

static CGEN_HD inline void m68k_flags_nz(CGenState* st, uint32_t res, int sz) {
    uint32_t m = m68k_mask_sz(sz);
    uint32_t msb = m68k_msb_sz(sz);
    res &= m;
    st->sr &= (uint16_t)~(M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C);
    if (res == 0u) st->sr |= M68K_SR_Z;
    if (res & msb) st->sr |= M68K_SR_N;
}

static CGEN_HD inline uint32_t m68k_add_flags(CGenState* st, uint32_t dst, uint32_t src, int sz, int with_x) {
    uint32_t m = m68k_mask_sz(sz);
    uint32_t msb = m68k_msb_sz(sz);
    uint32_t x = (with_x && (st->sr & M68K_SR_X)) ? 1u : 0u;
    uint64_t a = dst & m, b = src & m;
    uint64_t sum = a + b + x;
    uint32_t res = (uint32_t)(sum & m);
    int carry = (sum > m) ? 1 : 0;
    int ovf = (((~(a ^ b)) & (a ^ res)) & msb) != 0;
    uint16_t nsr = (uint16_t)(st->sr & ~(M68K_SR_X | M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C));
    if (res & msb) nsr |= M68K_SR_N;
    if (with_x) {
        if (res == 0u && (st->sr & M68K_SR_Z)) nsr |= M68K_SR_Z;
    } else {
        if (res == 0u) nsr |= M68K_SR_Z;
    }
    if (ovf) nsr |= M68K_SR_V;
    if (carry) nsr |= (M68K_SR_C | M68K_SR_X);
    st->sr = nsr;
    return res;
}

static CGEN_HD inline uint32_t m68k_sub_flags(CGenState* st, uint32_t dst, uint32_t src, int sz, int with_x, int is_cmp) {
    uint32_t m = m68k_mask_sz(sz);
    uint32_t msb = m68k_msb_sz(sz);
    uint32_t x = (with_x && (st->sr & M68K_SR_X)) ? 1u : 0u;
    uint64_t a = dst & m, b = src & m;
    uint64_t diff = a - b - x;
    uint32_t res = (uint32_t)(diff & m);
    int borrow = (a < b + x) ? 1 : 0;
    int ovf = (((a ^ b) & (a ^ res)) & msb) != 0;
    uint16_t clear_mask = is_cmp ? (uint16_t)(M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C)
                                 : (uint16_t)(M68K_SR_X | M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C);
    uint16_t nsr = (uint16_t)(st->sr & ~clear_mask);
    if (res & msb) nsr |= M68K_SR_N;
    if (with_x) {
        if (res == 0u && (st->sr & M68K_SR_Z)) nsr |= M68K_SR_Z;
    } else {
        if (res == 0u) nsr |= M68K_SR_Z;
    }
    if (ovf) nsr |= M68K_SR_V;
    if (borrow) nsr |= is_cmp ? M68K_SR_C : (M68K_SR_C | M68K_SR_X);
    st->sr = nsr;
    return res;
}

typedef struct M68kEA {
    int      kind; /* 0=Dreg, 1=Areg, 2=Mem, 3=Imm */
    int      reg;
    uint32_t addr;
    uint32_t imm;
} M68kEA;

static CGEN_HD inline uint32_t m68k_calc_ext(CGenState* st, const CGenRom* rom, uint32_t base) {
    uint16_t ext = m68k_fetch16(st, rom);
    int8_t disp = (int8_t)(ext & 0xFFu);
    int xr = (ext >> 12) & 7;
    uint32_t idx = (ext & 0x8000u) ? st->a[xr] : st->d[xr];
    if (!(ext & 0x0800u)) idx = (uint32_t)(int32_t)(int16_t)(idx & 0xFFFFu);
    return base + (uint32_t)(int32_t)disp + idx;
}

static CGEN_HD inline M68kEA m68k_decode_ea(CGenState* st, const CGenRom* rom, int mode, int reg, int sz) {
    M68kEA ea;
    ea.kind = 2; ea.reg = reg; ea.addr = 0; ea.imm = 0;
    int step = (sz == 1 && reg == 7) ? 2 : sz;
    switch (mode) {
        case 0: ea.kind = 0; ea.reg = reg; break;
        case 1: ea.kind = 1; ea.reg = reg; break;
        case 2: ea.addr = st->a[reg]; break;
        case 3: ea.addr = st->a[reg]; st->a[reg] += (uint32_t)step; break;
        case 4: st->a[reg] -= (uint32_t)step; ea.addr = st->a[reg]; break;
        case 5: { int16_t d = (int16_t)m68k_fetch16(st, rom); ea.addr = st->a[reg] + (uint32_t)(int32_t)d; break; }
        case 6: ea.addr = m68k_calc_ext(st, rom, st->a[reg]); break;
        case 7:
            switch (reg) {
                case 0: ea.addr = (uint32_t)(int32_t)(int16_t)m68k_fetch16(st, rom); break;
                case 1: ea.addr = m68k_fetch32(st, rom); break;
                case 2: { uint32_t base = st->pc; int16_t d = (int16_t)m68k_fetch16(st, rom); ea.addr = base + (uint32_t)(int32_t)d; break; }
                case 3: { uint32_t base = st->pc; ea.addr = m68k_calc_ext(st, rom, base); break; }
                case 4:
                    ea.kind = 3;
                    if (sz == 1) ea.imm = m68k_fetch16(st, rom) & 0xFFu;
                    else if (sz == 2) ea.imm = m68k_fetch16(st, rom);
                    else ea.imm = m68k_fetch32(st, rom);
                    break;
            }
            break;
    }
    return ea;
}

static CGEN_HD inline uint32_t m68k_read_ea(CGenState* st, const CGenRom* rom, M68kEA ea, int sz) {
    if (ea.kind == 0) return st->d[ea.reg] & m68k_mask_sz(sz);
    if (ea.kind == 1) return st->a[ea.reg] & m68k_mask_sz(sz);
    if (ea.kind == 3) return ea.imm & m68k_mask_sz(sz);
    if (sz == 1) return cgen_read8_bus(st, rom, ea.addr);
    if (sz == 2) return cgen_read16_bus(st, rom, ea.addr);
    return cgen_read32_bus(st, rom, ea.addr);
}

static CGEN_HD inline void m68k_write_ea(CGenState* st, const CGenRom* rom, M68kEA ea, int sz, uint32_t val) {
    if (ea.kind == 0) {
        if (sz == 1) st->d[ea.reg] = (st->d[ea.reg] & 0xFFFFFF00u) | (val & 0xFFu);
        else if (sz == 2) st->d[ea.reg] = (st->d[ea.reg] & 0xFFFF0000u) | (val & 0xFFFFu);
        else st->d[ea.reg] = val;
        return;
    }
    if (ea.kind == 1) {
        if (sz == 2) st->a[ea.reg] = (uint32_t)(int32_t)(int16_t)(val & 0xFFFFu);
        else st->a[ea.reg] = val;
        return;
    }
    if (ea.kind == 2) {
        if (sz == 1) cgen_write8_bus(st, rom, ea.addr, (uint8_t)val);
        else if (sz == 2) cgen_write16_bus(st, rom, ea.addr, (uint16_t)val);
        else cgen_write32_bus(st, rom, ea.addr, val);
    }
}

static CGEN_HD inline void m68k_take_irq(CGenState* st, const CGenRom* rom, int level) {
    uint16_t old_sr = st->sr;
    uint16_t new_sr = (uint16_t)((old_sr & ~0x0700u) | M68K_SR_S | ((uint16_t)(level & 7) << 8));
    m68k_set_sr(st, new_sr);
    m68k_push32(st, rom, st->pc);
    m68k_push16(st, rom, old_sr);
    uint32_t vec_addr = (uint32_t)(24 + level) * 4u;
    st->pc = cgen_read32_bus(st, rom, vec_addr) & 0xFFFFFFu;
    st->stopped = 0;
    st->cycles += 44u;
}

static CGEN_HD inline uint32_t m68k_shift_op(CGenState* st, uint32_t val, int sz, int dir_left, int type, int cnt) {
    uint32_t m = m68k_mask_sz(sz);
    uint32_t msb = m68k_msb_sz(sz);
    val &= m;
    cnt &= 63;
    if (cnt == 0) {
        m68k_flags_nz(st, val, sz);
        return val;
    }
    int last_c = 0, ovf = 0;
    uint32_t res = val;
    for (int i = 0; i < cnt; i++) {
        if (type == 0) { /* ASL / ASR */
            if (dir_left) {
                last_c = (res & msb) != 0;
                uint32_t nxt = (res << 1) & m;
                if (((res ^ nxt) & msb) != 0) ovf = 1;
                res = nxt;
            } else {
                last_c = (res & 1u) != 0;
                uint32_t sign = res & msb;
                res = (res >> 1) | sign;
            }
        } else if (type == 1) { /* LSL / LSR */
            if (dir_left) { last_c = (res & msb) != 0; res = (res << 1) & m; }
            else          { last_c = (res & 1u) != 0; res = res >> 1; }
        } else if (type == 2) { /* ROXL / ROXR */
            int x = (st->sr & M68K_SR_X) ? 1 : 0;
            if (dir_left) {
                last_c = (res & msb) != 0;
                res = ((res << 1) | (uint32_t)x) & m;
            } else {
                last_c = (res & 1u) != 0;
                res = (res >> 1) | (x ? msb : 0u);
            }
            if (last_c) st->sr |= M68K_SR_X; else st->sr &= (uint16_t)~M68K_SR_X;
        } else { /* ROL / ROR */
            if (dir_left) {
                last_c = (res & msb) != 0;
                res = ((res << 1) | (uint32_t)last_c) & m;
            } else {
                last_c = (res & 1u) != 0;
                res = (res >> 1) | (last_c ? msb : 0u);
            }
        }
    }
    st->sr &= (uint16_t)~(M68K_SR_N | M68K_SR_Z | M68K_SR_V | M68K_SR_C);
    if (res == 0u) st->sr |= M68K_SR_Z;
    if (res & msb) st->sr |= M68K_SR_N;
    if (ovf) st->sr |= M68K_SR_V;
    if (last_c) st->sr |= M68K_SR_C;
    if (type <= 2) {
        if (last_c) st->sr |= M68K_SR_X; else st->sr &= (uint16_t)~M68K_SR_X;
    }
    return res;
}

/* Execute a single MC68000 instruction; returns cycles elapsed */
static CGEN_HD inline uint32_t m68k_step_one(CGenState* st, const CGenRom* rom) {
    if (st->stopped) return 4u;
    uint16_t op = m68k_fetch16(st, rom);
    int grp = (op >> 12) & 0xF;
    int rx = (op >> 9) & 7;
    int mode = (op >> 3) & 7;
    int ry = op & 7;

    switch (grp) {
        case 0x0: {
            /* Dynamic bit ops (op & 0x0100) or Immediate ALU/Bit ops */
            if (op & 0x0100u) {
                if (mode == 1) { /* MOVEP */
                    int16_t d = (int16_t)m68k_fetch16(st, rom);
                    uint32_t addr = st->a[ry] + (uint32_t)(int32_t)d;
                    int opm = (op >> 6) & 7;
                    if (opm == 4) {
                        uint16_t v = (uint16_t)(((uint16_t)cgen_read8_bus(st, rom, addr) << 8) | cgen_read8_bus(st, rom, addr + 2u));
                        st->d[rx] = (st->d[rx] & 0xFFFF0000u) | v;
                    } else if (opm == 5) {
                        st->d[rx] = ((uint32_t)cgen_read8_bus(st, rom, addr) << 24) |
                                    ((uint32_t)cgen_read8_bus(st, rom, addr + 2u) << 16) |
                                    ((uint32_t)cgen_read8_bus(st, rom, addr + 4u) << 8) |
                                    (uint32_t)cgen_read8_bus(st, rom, addr + 6u);
                    } else if (opm == 6) {
                        cgen_write8_bus(st, rom, addr, (uint8_t)(st->d[rx] >> 8));
                        cgen_write8_bus(st, rom, addr + 2u, (uint8_t)(st->d[rx] & 0xFFu));
                    } else if (opm == 7) {
                        cgen_write8_bus(st, rom, addr, (uint8_t)(st->d[rx] >> 24));
                        cgen_write8_bus(st, rom, addr + 2u, (uint8_t)(st->d[rx] >> 16));
                        cgen_write8_bus(st, rom, addr + 4u, (uint8_t)(st->d[rx] >> 8));
                        cgen_write8_bus(st, rom, addr + 6u, (uint8_t)(st->d[rx] & 0xFFu));
                    }
                    return 16u;
                }
                int btype = (op >> 6) & 3;
                int sz = (mode == 0) ? 4 : 1;
                int bit = (int)(st->d[rx] & (mode == 0 ? 31u : 7u));
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                if (v & (1u << bit)) st->sr &= (uint16_t)~M68K_SR_Z; else st->sr |= M68K_SR_Z;
                if (btype == 1) m68k_write_ea(st, rom, ea, sz, v ^ (1u << bit));
                else if (btype == 2) m68k_write_ea(st, rom, ea, sz, v & ~(1u << bit));
                else if (btype == 3) m68k_write_ea(st, rom, ea, sz, v | (1u << bit));
                return 8u;
            }
            if (rx == 4) { /* Static bit op BTST/BCHG/BCLR/BSET #imm */
                int btype = (op >> 6) & 3;
                int sz = (mode == 0) ? 4 : 1;
                int bit = (int)(m68k_fetch16(st, rom) & (mode == 0 ? 31u : 7u));
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                if (v & (1u << bit)) st->sr &= (uint16_t)~M68K_SR_Z; else st->sr |= M68K_SR_Z;
                if (btype == 1) m68k_write_ea(st, rom, ea, sz, v ^ (1u << bit));
                else if (btype == 2) m68k_write_ea(st, rom, ea, sz, v & ~(1u << bit));
                else if (btype == 3) m68k_write_ea(st, rom, ea, sz, v | (1u << bit));
                return 10u;
            }
            /* ORI/ANDI/SUBI/ADDI/EORI/CMPI */
            int sc = (op >> 6) & 3;
            int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
            uint32_t imm = (sz == 4) ? m68k_fetch32(st, rom) : (m68k_fetch16(st, rom) & m68k_mask_sz(sz));
            if (mode == 7 && ry == 4) { /* to CCR / SR */
                uint16_t cur = st->sr;
                uint16_t msk = (sz == 1) ? 0x001Fu : 0xA71Fu;
                uint16_t nv = cur;
                if (rx == 0) nv = (uint16_t)(cur | (imm & msk));
                else if (rx == 1) nv = (uint16_t)((cur & ~msk) | (cur & imm & msk));
                else if (rx == 5) nv = (uint16_t)(cur ^ (imm & msk));
                m68k_set_sr(st, nv);
                return 16u;
            }
            M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
            uint32_t dst = m68k_read_ea(st, rom, ea, sz);
            uint32_t res = dst;
            if (rx == 0) { res = dst | imm; m68k_flags_nz(st, res, sz); m68k_write_ea(st, rom, ea, sz, res); }
            else if (rx == 1) { res = dst & imm; m68k_flags_nz(st, res, sz); m68k_write_ea(st, rom, ea, sz, res); }
            else if (rx == 2) { res = m68k_sub_flags(st, dst, imm, sz, 0, 0); m68k_write_ea(st, rom, ea, sz, res); }
            else if (rx == 3) { res = m68k_add_flags(st, dst, imm, sz, 0); m68k_write_ea(st, rom, ea, sz, res); }
            else if (rx == 5) { res = dst ^ imm; m68k_flags_nz(st, res, sz); m68k_write_ea(st, rom, ea, sz, res); }
            else if (rx == 6) { (void)m68k_sub_flags(st, dst, imm, sz, 0, 1); }
            return 12u;
        }

        case 0x1: case 0x2: case 0x3: {
            /* MOVE.B / MOVE.L / MOVE.W & MOVEA */
            int sz = (grp == 1) ? 1 : (grp == 3 ? 2 : 4);
            M68kEA src_ea = m68k_decode_ea(st, rom, mode, ry, sz);
            uint32_t val = m68k_read_ea(st, rom, src_ea, sz);
            int dmode = (op >> 6) & 7;
            int dreg = rx;
            if (dmode == 1) { /* MOVEA (does not affect flags) */
                st->a[dreg] = (sz == 2) ? (uint32_t)(int32_t)(int16_t)(val & 0xFFFFu) : val;
                return 8u;
            }
            M68kEA dst_ea = m68k_decode_ea(st, rom, dmode, dreg, sz);
            m68k_write_ea(st, rom, dst_ea, sz, val);
            m68k_flags_nz(st, val, sz);
            return 8u;
        }

        case 0x4: {
            if (op == 0x4E71u) return 4u; /* NOP */
            if (op == 0x4E70u) return 132u; /* RESET */
            if (op == 0x4E72u) { /* STOP #imm */
                uint16_t nsr = m68k_fetch16(st, rom);
                m68k_set_sr(st, nsr);
                st->stopped = 1;
                return 4u;
            }
            if (op == 0x4E73u) { /* RTE */
                uint16_t nsr = m68k_pop16(st, rom);
                st->pc = m68k_pop32(st, rom) & 0xFFFFFFu;
                m68k_set_sr(st, nsr);
                return 20u;
            }
            if (op == 0x4E75u) { /* RTS */
                st->pc = m68k_pop32(st, rom) & 0xFFFFFFu;
                return 16u;
            }
            if (op == 0x4E77u) { /* RTR */
                uint16_t ccr = m68k_pop16(st, rom) & 0x1Fu;
                st->sr = (uint16_t)((st->sr & ~0x1Fu) | ccr);
                st->pc = m68k_pop32(st, rom) & 0xFFFFFFu;
                return 20u;
            }
            if ((op & 0xFFF0u) == 0x4E40u) { /* TRAP #v */
                uint16_t old_sr = st->sr;
                m68k_set_sr(st, (uint16_t)(old_sr | M68K_SR_S));
                m68k_push32(st, rom, st->pc);
                m68k_push16(st, rom, old_sr);
                st->pc = cgen_read32_bus(st, rom, (uint32_t)(32 + (op & 15)) * 4u) & 0xFFFFFFu;
                return 34u;
            }
            if ((op & 0xFFF8u) == 0x4E50u) { /* LINK */
                int16_t d = (int16_t)m68k_fetch16(st, rom);
                m68k_push32(st, rom, st->a[ry]);
                st->a[ry] = st->a[7];
                st->a[7] += (uint32_t)(int32_t)d;
                return 16u;
            }
            if ((op & 0xFFF8u) == 0x4E58u) { /* UNLK */
                st->a[7] = st->a[ry];
                st->a[ry] = m68k_pop32(st, rom);
                return 12u;
            }
            if ((op & 0xFFF0u) == 0x4E60u) { /* MOVE USP */
                if (op & 8u) st->a[ry] = st->usp;
                else st->usp = st->a[ry];
                return 4u;
            }
            if ((op & 0xFFC0u) == 0x4E80u) { /* JSR */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 4);
                m68k_push32(st, rom, st->pc);
                st->pc = ea.addr & 0xFFFFFFu;
                return 16u;
            }
            if ((op & 0xFFC0u) == 0x4EC0u) { /* JMP */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 4);
                st->pc = ea.addr & 0xFFFFFFu;
                return 10u;
            }
            if ((op & 0xF1C0u) == 0x41C0u) { /* LEA */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 4);
                st->a[rx] = ea.addr;
                return 8u;
            }
            if ((op & 0xFFF8u) == 0x4840u) { /* SWAP */
                uint32_t v = st->d[ry];
                v = (v >> 16) | (v << 16);
                st->d[ry] = v;
                m68k_flags_nz(st, v, 4);
                return 4u;
            }
            if ((op & 0xFFC0u) == 0x4840u) { /* PEA */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 4);
                m68k_push32(st, rom, ea.addr);
                return 12u;
            }
            if ((op & 0xFFF8u) == 0x4880u) { /* EXT.W */
                uint16_t v = (uint16_t)(int16_t)(int8_t)(st->d[ry] & 0xFFu);
                st->d[ry] = (st->d[ry] & 0xFFFF0000u) | v;
                m68k_flags_nz(st, v, 2);
                return 4u;
            }
            if ((op & 0xFFF8u) == 0x48C0u) { /* EXT.L */
                uint32_t v = (uint32_t)(int32_t)(int16_t)(st->d[ry] & 0xFFFFu);
                st->d[ry] = v;
                m68k_flags_nz(st, v, 4);
                return 4u;
            }
            if ((op & 0xFB80u) == 0x4880u) { /* MOVEM */
                int dir_to_reg = (op & 0x0400u) != 0;
                int sz = (op & 0x0040u) ? 4 : 2;
                uint16_t mask = m68k_fetch16(st, rom);
                if (!dir_to_reg) {
                    if (mode == 4) { /* -(An) reversed mask order: bit 0 = A7 .. bit 15 = D0 */
                        uint32_t addr = st->a[ry];
                        for (int i = 0; i < 16; i++) {
                            if (mask & (1u << i)) {
                                int idx = 15 - i;
                                uint32_t val = (idx < 8) ? st->d[idx] : st->a[idx - 8];
                                addr -= (uint32_t)sz;
                                if (sz == 2) cgen_write16_bus(st, rom, addr, (uint16_t)val);
                                else cgen_write32_bus(st, rom, addr, val);
                            }
                        }
                        st->a[ry] = addr;
                    } else {
                        M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                        uint32_t addr = ea.addr;
                        for (int i = 0; i < 16; i++) {
                            if (mask & (1u << i)) {
                                uint32_t val = (i < 8) ? st->d[i] : st->a[i - 8];
                                if (sz == 2) cgen_write16_bus(st, rom, addr, (uint16_t)val);
                                else cgen_write32_bus(st, rom, addr, val);
                                addr += (uint32_t)sz;
                            }
                        }
                    }
                } else {
                    uint32_t addr;
                    if (mode == 3) addr = st->a[ry];
                    else { M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz); addr = ea.addr; }
                    for (int i = 0; i < 16; i++) {
                        if (mask & (1u << i)) {
                            uint32_t val = (sz == 2) ? (uint32_t)(int32_t)(int16_t)cgen_read16_bus(st, rom, addr)
                                                     : cgen_read32_bus(st, rom, addr);
                            if (i < 8) st->d[i] = val; else st->a[i - 8] = val;
                            addr += (uint32_t)sz;
                        }
                    }
                    if (mode == 3) st->a[ry] = addr;
                }
                return 24u;
            }
            if ((op & 0xFFC0u) == 0x40C0u) { /* MOVE SR, <ea> */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                m68k_write_ea(st, rom, ea, 2, st->sr);
                return 8u;
            }
            if ((op & 0xFFC0u) == 0x44C0u) { /* MOVE <ea>, CCR */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                uint16_t v = (uint16_t)m68k_read_ea(st, rom, ea, 2);
                st->sr = (uint16_t)((st->sr & ~0x1Fu) | (v & 0x1Fu));
                return 12u;
            }
            if ((op & 0xFFC0u) == 0x46C0u) { /* MOVE <ea>, SR */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                uint16_t v = (uint16_t)m68k_read_ea(st, rom, ea, 2);
                m68k_set_sr(st, v);
                return 12u;
            }
            if ((op & 0xFF00u) == 0x4200u) { /* CLR */
                int sc = (op >> 6) & 3;
                int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                m68k_write_ea(st, rom, ea, sz, 0u);
                st->sr = (uint16_t)((st->sr & ~(M68K_SR_N | M68K_SR_V | M68K_SR_C)) | M68K_SR_Z);
                return 6u;
            }
            if ((op & 0xFF00u) == 0x4400u) { /* NEG */
                int sc = (op >> 6) & 3;
                int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                uint32_t r = m68k_sub_flags(st, 0u, v, sz, 0, 0);
                m68k_write_ea(st, rom, ea, sz, r);
                return 6u;
            }
            if ((op & 0xFF00u) == 0x4000u) { /* NEGX */
                int sc = (op >> 6) & 3;
                int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                uint32_t r = m68k_sub_flags(st, 0u, v, sz, 1, 0);
                m68k_write_ea(st, rom, ea, sz, r);
                return 6u;
            }
            if ((op & 0xFF00u) == 0x4600u) { /* NOT */
                int sc = (op >> 6) & 3;
                int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = ~m68k_read_ea(st, rom, ea, sz);
                m68k_flags_nz(st, v, sz);
                m68k_write_ea(st, rom, ea, sz, v);
                return 6u;
            }
            if ((op & 0xFF00u) == 0x4A00u) { /* TST / TAS */
                int sc = (op >> 6) & 3;
                if (sc == 3) { /* TAS */
                    M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 1);
                    uint32_t v = m68k_read_ea(st, rom, ea, 1);
                    m68k_flags_nz(st, v, 1);
                    m68k_write_ea(st, rom, ea, 1, v | 0x80u);
                    return 14u;
                }
                int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                m68k_flags_nz(st, v, sz);
                return 4u;
            }
            return 4u;
        }

        case 0x5: {
            int sc = (op >> 6) & 3;
            if (sc == 3) {
                int cc = (op >> 8) & 0xF;
                if (mode == 1) { /* DBcc */
                    uint32_t base = st->pc;
                    int16_t disp = (int16_t)m68k_fetch16(st, rom);
                    if (!m68k_cond(st->sr, cc)) {
                        uint16_t cnt = (uint16_t)((st->d[ry] & 0xFFFFu) - 1u);
                        st->d[ry] = (st->d[ry] & 0xFFFF0000u) | cnt;
                        if (cnt != 0xFFFFu) {
                            st->pc = (base + (uint32_t)(int32_t)disp) & 0xFFFFFFu;
                            return 10u;
                        }
                    }
                    return 14u;
                }
                /* Scc */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 1);
                m68k_write_ea(st, rom, ea, 1, m68k_cond(st->sr, cc) ? 0xFFu : 0x00u);
                return 6u;
            }
            /* ADDQ / SUBQ */
            uint32_t q = (rx == 0) ? 8u : (uint32_t)rx;
            int is_sub = (op & 0x0100u) != 0;
            int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
            if (mode == 1) { /* Address register: always 32-bit, no flags */
                st->a[ry] = is_sub ? (st->a[ry] - q) : (st->a[ry] + q);
                return 8u;
            }
            M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
            uint32_t v = m68k_read_ea(st, rom, ea, sz);
            uint32_t r = is_sub ? m68k_sub_flags(st, v, q, sz, 0, 0) : m68k_add_flags(st, v, q, sz, 0);
            m68k_write_ea(st, rom, ea, sz, r);
            return 8u;
        }

        case 0x6: { /* BRA / BSR / Bcc */
            int cc = (op >> 8) & 0xF;
            uint32_t base = st->pc;
            int8_t d8 = (int8_t)(op & 0xFFu);
            int32_t disp = (d8 == 0) ? (int32_t)(int16_t)m68k_fetch16(st, rom) : (int32_t)d8;
            if (cc == 0) { /* BRA */
                st->pc = (base + (uint32_t)disp) & 0xFFFFFFu;
                return 10u;
            }
            if (cc == 1) { /* BSR */
                m68k_push32(st, rom, st->pc);
                st->pc = (base + (uint32_t)disp) & 0xFFFFFFu;
                return 18u;
            }
            if (m68k_cond(st->sr, cc)) {
                st->pc = (base + (uint32_t)disp) & 0xFFFFFFu;
                return 10u;
            }
            return 8u;
        }

        case 0x7: { /* MOVEQ */
            uint32_t v = (uint32_t)(int32_t)(int8_t)(op & 0xFFu);
            st->d[rx] = v;
            m68k_flags_nz(st, v, 4);
            return 4u;
        }

        case 0x8: { /* OR / DIVU / DIVS */
            int opm = (op >> 6) & 7;
            if (opm == 3) { /* DIVU */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                uint16_t dv = (uint16_t)m68k_read_ea(st, rom, ea, 2);
                if (dv == 0u) return 38u;
                uint32_t q = st->d[rx] / dv;
                uint32_t rem = st->d[rx] % dv;
                if (q > 0xFFFFu) { st->sr |= M68K_SR_V; }
                else {
                    st->d[rx] = ((rem & 0xFFFFu) << 16) | (q & 0xFFFFu);
                    m68k_flags_nz(st, q, 2);
                }
                return 70u;
            }
            if (opm == 7) { /* DIVS */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                int16_t dv = (int16_t)m68k_read_ea(st, rom, ea, 2);
                if (dv == 0) return 38u;
                int32_t dd = (int32_t)st->d[rx];
                if (dd == (int32_t)0x80000000u && dv == -1) { st->sr |= M68K_SR_V; return 70u; }
                int32_t q = dd / (int32_t)dv;
                int32_t rem = dd % (int32_t)dv;
                if (q < -32768 || q > 32767) { st->sr |= M68K_SR_V; }
                else {
                    st->d[rx] = (((uint32_t)(uint16_t)rem) << 16) | (uint16_t)q;
                    m68k_flags_nz(st, (uint32_t)q, 2);
                }
                return 70u;
            }
            int sz = (opm & 3) == 0 ? 1 : ((opm & 3) == 1 ? 2 : 4);
            M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
            uint32_t v = m68k_read_ea(st, rom, ea, sz);
            uint32_t r = (st->d[rx] | v) & m68k_mask_sz(sz);
            m68k_flags_nz(st, r, sz);
            if (opm < 4) {
                M68kEA dea; dea.kind = 0; dea.reg = rx; dea.addr = 0; dea.imm = 0;
                m68k_write_ea(st, rom, dea, sz, r);
            } else {
                m68k_write_ea(st, rom, ea, sz, r);
            }
            return 8u;
        }

        case 0x9: case 0xD: { /* SUB/SUBA/SUBX (9) & ADD/ADDA/ADDX (D) */
            int is_sub = (grp == 9);
            int opm = (op >> 6) & 7;
            if (opm == 3 || opm == 7) { /* SUBA / ADDA */
                int sz = (opm == 3) ? 2 : 4;
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                if (sz == 2) v = (uint32_t)(int32_t)(int16_t)(v & 0xFFFFu);
                st->a[rx] = is_sub ? (st->a[rx] - v) : (st->a[rx] + v);
                return 8u;
            }
            if ((op & 0x0130u) == 0x0100u && (mode == 0 || mode == 1)) { /* SUBX / ADDX */
                int sc = (op >> 6) & 3;
                int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
                if (mode == 0) {
                    uint32_t r = is_sub ? m68k_sub_flags(st, st->d[rx], st->d[ry], sz, 1, 0)
                                        : m68k_add_flags(st, st->d[rx], st->d[ry], sz, 1);
                    M68kEA dea; dea.kind = 0; dea.reg = rx; dea.addr = 0; dea.imm = 0;
                    m68k_write_ea(st, rom, dea, sz, r);
                } else {
                    M68kEA s_ea = m68k_decode_ea(st, rom, 4, ry, sz);
                    M68kEA d_ea = m68k_decode_ea(st, rom, 4, rx, sz);
                    uint32_t sv = m68k_read_ea(st, rom, s_ea, sz);
                    uint32_t dv = m68k_read_ea(st, rom, d_ea, sz);
                    uint32_t r = is_sub ? m68k_sub_flags(st, dv, sv, sz, 1, 0)
                                        : m68k_add_flags(st, dv, sv, sz, 1);
                    m68k_write_ea(st, rom, d_ea, sz, r);
                }
                return 8u;
            }
            int sz = (opm & 3) == 0 ? 1 : ((opm & 3) == 1 ? 2 : 4);
            M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
            uint32_t v = m68k_read_ea(st, rom, ea, sz);
            if (opm < 4) {
                uint32_t r = is_sub ? m68k_sub_flags(st, st->d[rx], v, sz, 0, 0)
                                    : m68k_add_flags(st, st->d[rx], v, sz, 0);
                M68kEA dea; dea.kind = 0; dea.reg = rx; dea.addr = 0; dea.imm = 0;
                m68k_write_ea(st, rom, dea, sz, r);
            } else {
                uint32_t r = is_sub ? m68k_sub_flags(st, v, st->d[rx], sz, 0, 0)
                                    : m68k_add_flags(st, v, st->d[rx], sz, 0);
                m68k_write_ea(st, rom, ea, sz, r);
            }
            return 8u;
        }

        case 0xB: { /* CMP / CMPA / CMPM / EOR */
            int opm = (op >> 6) & 7;
            if (opm == 3 || opm == 7) { /* CMPA */
                int sz = (opm == 3) ? 2 : 4;
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                if (sz == 2) v = (uint32_t)(int32_t)(int16_t)(v & 0xFFFFu);
                (void)m68k_sub_flags(st, st->a[rx], v, 4, 0, 1);
                return 6u;
            }
            int sz = (opm & 3) == 0 ? 1 : ((opm & 3) == 1 ? 2 : 4);
            if (opm < 4) { /* CMP */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
                uint32_t v = m68k_read_ea(st, rom, ea, sz);
                (void)m68k_sub_flags(st, st->d[rx], v, sz, 0, 1);
                return 6u;
            }
            if (mode == 1) { /* CMPM (Ay)+, (Ax)+ */
                M68kEA s_ea = m68k_decode_ea(st, rom, 3, ry, sz);
                M68kEA d_ea = m68k_decode_ea(st, rom, 3, rx, sz);
                uint32_t sv = m68k_read_ea(st, rom, s_ea, sz);
                uint32_t dv = m68k_read_ea(st, rom, d_ea, sz);
                (void)m68k_sub_flags(st, dv, sv, sz, 0, 1);
                return 12u;
            }
            /* EOR Dn, <ea> */
            M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
            uint32_t v = m68k_read_ea(st, rom, ea, sz);
            uint32_t r = (v ^ st->d[rx]) & m68k_mask_sz(sz);
            m68k_flags_nz(st, r, sz);
            m68k_write_ea(st, rom, ea, sz, r);
            return 8u;
        }

        case 0xC: { /* AND / MULU / MULS / EXG */
            int opm = (op >> 6) & 7;
            if (opm == 3) { /* MULU */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                uint32_t a = st->d[rx] & 0xFFFFu;
                uint32_t b = m68k_read_ea(st, rom, ea, 2) & 0xFFFFu;
                st->d[rx] = a * b;
                m68k_flags_nz(st, st->d[rx], 4);
                return 40u;
            }
            if (opm == 7) { /* MULS */
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                int32_t a = (int16_t)(st->d[rx] & 0xFFFFu);
                int32_t b = (int16_t)(m68k_read_ea(st, rom, ea, 2) & 0xFFFFu);
                st->d[rx] = (uint32_t)(a * b);
                m68k_flags_nz(st, st->d[rx], 4);
                return 40u;
            }
            if ((op & 0x01F8u) == 0x0140u) { uint32_t t = st->d[rx]; st->d[rx] = st->d[ry]; st->d[ry] = t; return 6u; }
            if ((op & 0x01F8u) == 0x0148u) { uint32_t t = st->a[rx]; st->a[rx] = st->a[ry]; st->a[ry] = t; return 6u; }
            if ((op & 0x01F8u) == 0x0188u) { uint32_t t = st->d[rx]; st->d[rx] = st->a[ry]; st->a[ry] = t; return 6u; }
            int sz = (opm & 3) == 0 ? 1 : ((opm & 3) == 1 ? 2 : 4);
            M68kEA ea = m68k_decode_ea(st, rom, mode, ry, sz);
            uint32_t v = m68k_read_ea(st, rom, ea, sz);
            uint32_t r = (st->d[rx] & v) & m68k_mask_sz(sz);
            m68k_flags_nz(st, r, sz);
            if (opm < 4) {
                M68kEA dea; dea.kind = 0; dea.reg = rx; dea.addr = 0; dea.imm = 0;
                m68k_write_ea(st, rom, dea, sz, r);
            } else {
                m68k_write_ea(st, rom, ea, sz, r);
            }
            return 8u;
        }

        case 0xE: { /* Shifts & Rotates */
            int sc = (op >> 6) & 3;
            int dir_left = (op & 0x0100u) != 0;
            if (sc == 3) { /* Memory shift by 1 (word) */
                int type = (op >> 9) & 3;
                M68kEA ea = m68k_decode_ea(st, rom, mode, ry, 2);
                uint32_t v = m68k_read_ea(st, rom, ea, 2);
                uint32_t r = m68k_shift_op(st, v, 2, dir_left, type, 1);
                m68k_write_ea(st, rom, ea, 2, r);
                return 8u;
            }
            int sz = (sc == 0) ? 1 : (sc == 1 ? 2 : 4);
            int type = (op >> 3) & 3;
            int cnt = (op & 0x0020u) ? (int)(st->d[rx] & 63u) : ((rx == 0) ? 8 : rx);
            uint32_t r = m68k_shift_op(st, st->d[ry], sz, dir_left, type, cnt);
            M68kEA dea; dea.kind = 0; dea.reg = ry; dea.addr = 0; dea.imm = 0;
            m68k_write_ea(st, rom, dea, sz, r);
            return 6u + (uint32_t)(cnt * 2);
        }

        default: /* A-line / F-line unimplemented -> NOP */
            return 4u;
    }
}

/* Run 1 full NTSC Sega Genesis frame (262 scanlines, 488 68K cycles/line = 127,856 cycles) */
static CGEN_HD inline void cgen_run_frame(CGenState* st, const CGenRom* rom) {
    for (int line = 0; line < CGEN_SCANLINES; line++) {
        st->scanline = (uint16_t)line;
        if (line == CGEN_VBLANK_LINE) {
            st->vdp_status |= 0x0088u; /* VBlank + VInt pending */
            if ((st->vdp_reg[1] & 0x20u) && (((st->sr >> 8) & 7u) < 6u)) {
                st->vdp_status &= (uint16_t)~0x0080u;
                m68k_take_irq(st, rom, 6);
            }
        } else if (line == 0) {
            st->vdp_status &= (uint16_t)~0x0008u;
        }
        /* Fast-forward if CPU executed STOP #$2000 waiting for VBlank */
        if (st->stopped) {
            st->cycles += CGEN_CYCLES_PER_LINE;
            continue;
        }
        uint32_t budget = CGEN_CYCLES_PER_LINE;
        while (budget > 0u) {
            uint32_t cyc = m68k_step_one(st, rom);
            st->cycles += cyc;
            if (st->stopped) break;
            if (cyc >= budget) break;
            budget -= cyc;
        }
    }
    st->frame_count++;
}
