#ifndef CGBA_BUS_H
#define CGBA_BUS_H

#include "cgba_types.h"

// ============================================================================
// Game Boy Advance Memory Bus, DMA0-3, Timers 0-3, PPU Timing & HLE BIOS SWIs
// ============================================================================

CGBA_HD uint16_t cgba_rd16_le(const uint8_t* p, uint32_t off) {
    return (uint16_t)p[off] | ((uint16_t)p[off + 1] << 8);
}
CGBA_HD uint32_t cgba_rd32_le(const uint8_t* p, uint32_t off) {
    return (uint32_t)p[off] | ((uint32_t)p[off + 1] << 8) |
           ((uint32_t)p[off + 2] << 16) | ((uint32_t)p[off + 3] << 24);
}
CGBA_HD void cgba_wr16_le(uint8_t* p, uint32_t off, uint16_t v) {
    p[off] = (uint8_t)(v & 0xFF); p[off + 1] = (uint8_t)(v >> 8);
}
CGBA_HD void cgba_wr32_le(uint8_t* p, uint32_t off, uint32_t v) {
    p[off] = (uint8_t)(v & 0xFF); p[off + 1] = (uint8_t)((v >> 8) & 0xFF);
    p[off + 2] = (uint8_t)((v >> 16) & 0xFF); p[off + 3] = (uint8_t)(v >> 24);
}

CGBA_HD_NOINLINE uint8_t cgba_read8(const CGbaState* s, const CGbaRom* rom, uint32_t addr) {
    uint32_t region = addr >> 24;
    switch (region) {
        case 0x02: return s->ewram[addr & 0x3FFFFu];
        case 0x03: return s->iwram[addr & 0x7FFFu];
        case 0x04: {
            uint32_t r = addr & 0x3FFu;
            if (r == 0x006) return (uint8_t)(s->ppu_vcount & 0xFF);
            if (r == 0x007) return (uint8_t)(s->ppu_vcount >> 8);
            if (r == 0x130) return (uint8_t)((~s->key_state) & 0xFF);
            if (r == 0x131) return (uint8_t)(((~s->key_state) >> 8) & 0x03);
            if (r >= 0x100 && r < 0x110) {
                int t = (r - 0x100) >> 2;
                int b = r & 3;
                uint16_t v = (b < 2) ? s->tm_cnt[t] : s->tm_ctrl[t];
                return (b & 1) ? (uint8_t)(v >> 8) : (uint8_t)(v & 0xFF);
            }
            if (r == 0x200) return (uint8_t)(s->ie & 0xFF);
            if (r == 0x201) return (uint8_t)(s->ie >> 8);
            if (r == 0x202) return (uint8_t)(s->if_reg & 0xFF);
            if (r == 0x203) return (uint8_t)(s->if_reg >> 8);
            if (r == 0x208) return (uint8_t)(s->ime & 0xFF);
            if (r == 0x209) return (uint8_t)(s->ime >> 8);
            return s->io[r];
        }
        case 0x05: return s->pram[addr & 0x3FFu];
        case 0x06: {
            uint32_t off = addr & 0x1FFFFu;
            if (off >= CGBA_VRAM_SIZE) off -= 0x8000u;
            return s->vram[off];
        }
        case 0x07: return s->oam[addr & 0x3FFu];
        case 0x08: case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: {
            uint32_t off = addr & 0x01FFFFFFu;
            return (off < rom->rom_size) ? rom->rom[off] : 0xFF;
        }
        case 0x0E: case 0x0F: return s->sram[addr & 0xFFFFu];
        default: return 0x00;
    }
}

CGBA_HD_NOINLINE uint16_t cgba_read16(const CGbaState* s, const CGbaRom* rom, uint32_t addr) {
    addr &= ~1u;
    uint32_t region = addr >> 24;
    switch (region) {
        case 0x02: return cgba_rd16_le(s->ewram, addr & 0x3FFFFu);
        case 0x03: return cgba_rd16_le(s->iwram, addr & 0x7FFFu);
        case 0x04: {
            uint32_t r = addr & 0x3FFu;
            if (r == 0x006) return s->ppu_vcount;
            if (r == 0x130) return (uint16_t)((~s->key_state) & 0x03FFu);
            if (r >= 0x100 && r < 0x110) {
                int t = (r - 0x100) >> 2;
                return (r & 2) ? s->tm_ctrl[t] : s->tm_cnt[t];
            }
            if (r == 0x200) return s->ie;
            if (r == 0x202) return s->if_reg;
            if (r == 0x208) return s->ime;
            return cgba_rd16_le(s->io, r);
        }
        case 0x05: return cgba_rd16_le(s->pram, addr & 0x3FFu);
        case 0x06: {
            uint32_t off = addr & 0x1FFFFu;
            if (off >= CGBA_VRAM_SIZE) off -= 0x8000u;
            return cgba_rd16_le(s->vram, off);
        }
        case 0x07: return cgba_rd16_le(s->oam, addr & 0x3FFu);
        case 0x08: case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: {
            uint32_t off = addr & 0x01FFFFFFu;
            return (off + 1 < rom->rom_size) ? cgba_rd16_le(rom->rom, off) : 0xFFFF;
        }
        case 0x0E: case 0x0F: {
            uint8_t b = s->sram[addr & 0xFFFFu];
            return (uint16_t)b | ((uint16_t)b << 8);
        }
        default: return 0;
    }
}

CGBA_HD_NOINLINE uint32_t cgba_read32(const CGbaState* s, const CGbaRom* rom, uint32_t addr) {
    uint32_t rot = (addr & 3u) << 3;
    addr &= ~3u;
    uint32_t v = 0;
    uint32_t region = addr >> 24;
    switch (region) {
        case 0x02: v = cgba_rd32_le(s->ewram, addr & 0x3FFFFu); break;
        case 0x03: v = cgba_rd32_le(s->iwram, addr & 0x7FFFu); break;
        case 0x04:
            v = (uint32_t)cgba_read16(s, rom, addr) | ((uint32_t)cgba_read16(s, rom, addr + 2) << 16);
            break;
        case 0x05: v = cgba_rd32_le(s->pram, addr & 0x3FFu); break;
        case 0x06: {
            uint32_t off = addr & 0x1FFFFu;
            if (off >= CGBA_VRAM_SIZE) off -= 0x8000u;
            v = cgba_rd32_le(s->vram, off);
            break;
        }
        case 0x07: v = cgba_rd32_le(s->oam, addr & 0x3FFu); break;
        case 0x08: case 0x09: case 0x0A: case 0x0B: case 0x0C: case 0x0D: {
            uint32_t off = addr & 0x01FFFFFFu;
            v = (off + 3 < rom->rom_size) ? cgba_rd32_le(rom->rom, off) : 0xFFFFFFFFu;
            break;
        }
        case 0x0E: case 0x0F: {
            uint32_t b = s->sram[addr & 0xFFFFu];
            v = b * 0x01010101u;
            break;
        }
        default: v = 0; break;
    }
    if (rot) v = (v >> rot) | (v << (32 - rot));
    return v;
}

CGBA_HD_NOINLINE void cgba_write8(CGbaState* s, const CGbaRom* rom, uint32_t addr, uint8_t val);
CGBA_HD_NOINLINE void cgba_write16(CGbaState* s, const CGbaRom* rom, uint32_t addr, uint16_t val);
CGBA_HD_NOINLINE void cgba_write32(CGbaState* s, const CGbaRom* rom, uint32_t addr, uint32_t val);

// Execute GBA DMA channel ch (0..3)
CGBA_HD_NOINLINE void cgba_run_dma(CGbaState* s, const CGbaRom* rom, int ch) {
    uint16_t ctrl = s->dma_cnt_h[ch];
    if (!(ctrl & 0x8000u)) return;
    uint32_t count = s->dma_cnt_l[ch];
    if (count == 0) count = (ch == 3) ? 0x10000u : 0x4000u;
    if (count > 0x10000u) count = 0x10000u;

    int is32 = (ctrl & 0x0400u) ? 1 : 0;
    uint32_t step = is32 ? 4u : 2u;
    int dst_mode = (ctrl >> 5) & 3;
    int src_mode = (ctrl >> 7) & 3;
    uint32_t sad = s->dma_sad[ch] & (is32 ? ~3u : ~1u);
    uint32_t dad = s->dma_dad[ch] & (is32 ? ~3u : ~1u);
    uint32_t orig_dad = dad;

    for (uint32_t i = 0; i < count; ++i) {
        if (is32) {
            uint32_t v = cgba_read32(s, rom, sad);
            cgba_write32(s, rom, dad, v);
        } else {
            uint16_t v = cgba_read16(s, rom, sad);
            cgba_write16(s, rom, dad, v);
        }
        if (src_mode == 0) sad += step; else if (src_mode == 1) sad -= step;
        if (dst_mode == 0 || dst_mode == 3) dad += step; else if (dst_mode == 1) dad -= step;
    }
    s->dma_sad[ch] = sad;
    s->dma_dad[ch] = (dst_mode == 3) ? orig_dad : dad;
    if (ctrl & 0x4000u) s->if_reg |= (uint16_t)(CGBA_IRQ_DMA0 << ch);
    if (!(ctrl & 0x0200u) || ((ctrl >> 12) & 3) == 0) {
        s->dma_cnt_h[ch] &= (uint16_t)~0x8000u;
    }
}

CGBA_HD void cgba_trigger_dma_timing(CGbaState* s, const CGbaRom* rom, int timing) {
    for (int ch = 0; ch < 4; ++ch) {
        uint16_t ctrl = s->dma_cnt_h[ch];
        if ((ctrl & 0x8000u) && (((ctrl >> 12) & 3) == timing)) {
            cgba_run_dma(s, rom, ch);
        }
    }
}

CGBA_HD_NOINLINE void cgba_write8(CGbaState* s, const CGbaRom* rom, uint32_t addr, uint8_t val) {
    uint32_t region = addr >> 24;
    switch (region) {
        case 0x02: s->ewram[addr & 0x3FFFFu] = val; break;
        case 0x03: s->iwram[addr & 0x7FFFu] = val; break;
        case 0x04: {
            uint32_t r = addr & 0x3FFu;
            if (r == 0x301) { s->halted = 1; return; } // HALTCNT
            if (r == 0x200) { s->ie = (s->ie & 0xFF00u) | val; return; }
            if (r == 0x201) { s->ie = (s->ie & 0x00FFu) | ((uint16_t)val << 8); return; }
            if (r == 0x202) { s->if_reg &= (uint16_t)~(uint16_t)val; return; }
            if (r == 0x203) { s->if_reg &= (uint16_t)~((uint16_t)val << 8); return; }
            if (r == 0x208) { s->ime = val & 1u; return; }
            s->io[r] = val;
            break;
        }
        case 0x05: {
            uint32_t off = addr & 0x3FEu;
            s->pram[off] = val; s->pram[off + 1] = val;
            break;
        }
        case 0x06: {
            uint32_t off = addr & 0x1FFFEu;
            if (off >= CGBA_VRAM_SIZE) off -= 0x8000u;
            if (off < 0x10000u) { s->vram[off] = val; s->vram[off + 1] = val; }
            break;
        }
        case 0x0E: case 0x0F: s->sram[addr & 0xFFFFu] = val; break;
        default: break;
    }
}

CGBA_HD_NOINLINE void cgba_write16(CGbaState* s, const CGbaRom* rom, uint32_t addr, uint16_t val) {
    addr &= ~1u;
    uint32_t region = addr >> 24;
    switch (region) {
        case 0x02: cgba_wr16_le(s->ewram, addr & 0x3FFFFu, val); break;
        case 0x03: cgba_wr16_le(s->iwram, addr & 0x7FFFu, val); break;
        case 0x04: {
            uint32_t r = addr & 0x3FFu;
            if (r >= 0x0B0 && r < 0x0E0) {
                int ch = (r - 0x0B0) / 12;
                int off = (r - 0x0B0) % 12;
                if (off == 0) s->dma_sad[ch] = (s->dma_sad[ch] & 0xFFFF0000u) | val;
                else if (off == 2) s->dma_sad[ch] = (s->dma_sad[ch] & 0x0000FFFFu) | ((uint32_t)val << 16);
                else if (off == 4) s->dma_dad[ch] = (s->dma_dad[ch] & 0xFFFF0000u) | val;
                else if (off == 6) s->dma_dad[ch] = (s->dma_dad[ch] & 0x0000FFFFu) | ((uint32_t)val << 16);
                else if (off == 8) s->dma_cnt_l[ch] = val;
                else if (off == 10) {
                    uint16_t old = s->dma_cnt_h[ch];
                    s->dma_cnt_h[ch] = val;
                    if (!(old & 0x8000u) && (val & 0x8000u) && (((val >> 12) & 3) == 0)) {
                        cgba_run_dma(s, rom, ch);
                    }
                }
                cgba_wr16_le(s->io, r, val);
                return;
            }
            if (r >= 0x100 && r < 0x110) {
                int t = (r - 0x100) >> 2;
                if ((r & 2) == 0) {
                    s->tm_reload[t] = val;
                } else {
                    uint16_t old = s->tm_ctrl[t];
                    s->tm_ctrl[t] = val;
                    if (!(old & 0x0080u) && (val & 0x0080u)) {
                        s->tm_cnt[t] = s->tm_reload[t];
                        s->tm_sub[t] = 0;
                    }
                }
                cgba_wr16_le(s->io, r, val);
                return;
            }
            if (r == 0x200) { s->ie = val; return; }
            if (r == 0x202) { s->if_reg &= (uint16_t)~val; return; }
            if (r == 0x208) { s->ime = val & 1u; return; }
            if (r == 0x300) { if (val >> 8) s->halted = 1; return; }
            cgba_wr16_le(s->io, r, val);
            break;
        }
        case 0x05: cgba_wr16_le(s->pram, addr & 0x3FFu, val); break;
        case 0x06: {
            uint32_t off = addr & 0x1FFFFu;
            if (off >= CGBA_VRAM_SIZE) off -= 0x8000u;
            cgba_wr16_le(s->vram, off, val);
            break;
        }
        case 0x07: cgba_wr16_le(s->oam, addr & 0x3FFu, val); break;
        case 0x0E: case 0x0F: s->sram[addr & 0xFFFFu] = (uint8_t)(val & 0xFF); break;
        default: break;
    }
}

CGBA_HD_NOINLINE void cgba_write32(CGbaState* s, const CGbaRom* rom, uint32_t addr, uint32_t val) {
    addr &= ~3u;
    uint32_t region = addr >> 24;
    switch (region) {
        case 0x02: cgba_wr32_le(s->ewram, addr & 0x3FFFFu, val); break;
        case 0x03: cgba_wr32_le(s->iwram, addr & 0x7FFFu, val); break;
        case 0x04:
            cgba_write16(s, rom, addr, (uint16_t)(val & 0xFFFFu));
            cgba_write16(s, rom, addr + 2, (uint16_t)(val >> 16));
            break;
        case 0x05: cgba_wr32_le(s->pram, addr & 0x3FFu, val); break;
        case 0x06: {
            uint32_t off = addr & 0x1FFFFu;
            if (off >= CGBA_VRAM_SIZE) off -= 0x8000u;
            cgba_wr32_le(s->vram, off, val);
            break;
        }
        case 0x07: cgba_wr32_le(s->oam, addr & 0x3FFu, val); break;
        case 0x0E: case 0x0F: s->sram[addr & 0xFFFFu] = (uint8_t)(val & 0xFF); break;
        default: break;
    }
}

// HLE GBA BIOS SWI implementations (no copyrighted BIOS binary needed!)
CGBA_HD_NOINLINE void cgba_swi(CGbaState* s, const CGbaRom* rom, uint8_t swi_num) {
    CGbaCpu* c = &s->cpu;
    switch (swi_num) {
        case 0x02: // Halt
            s->halted = 1;
            break;
        case 0x04: // IntrWait(r0=discard, r1=flags)
        case 0x05: // VBlankIntrWait()
            s->ime = 1;
            s->ie |= CGBA_IRQ_VBLANK;
            s->halted = 2;
            break;
        case 0x06: // Div(r0=num, r1=den) -> r0=q, r1=rem, r3=|q|
        case 0x07: { // DivArm(r0=den, r1=num)
            int32_t num = (swi_num == 0x06) ? (int32_t)c->r[0] : (int32_t)c->r[1];
            int32_t den = (swi_num == 0x06) ? (int32_t)c->r[1] : (int32_t)c->r[0];
            if (den == 0) {
                c->r[0] = (num < 0) ? 0xFFFFFFFFu : 1u;
                c->r[1] = (uint32_t)num;
                c->r[3] = 1u;
            } else {
                int32_t q = num / den;
                int32_t r = num % den;
                c->r[0] = (uint32_t)q;
                c->r[1] = (uint32_t)r;
                c->r[3] = (uint32_t)(q < 0 ? -q : q);
            }
            break;
        }
        case 0x08: { // Sqrt(r0)
            uint32_t x = c->r[0];
            uint32_t res = 0, bit = 1u << 30;
            while (bit > x) bit >>= 2;
            while (bit != 0) {
                if (x >= res + bit) { x -= res + bit; res = (res >> 1) + bit; }
                else { res >>= 1; }
                bit >>= 2;
            }
            c->r[0] = res;
            break;
        }
        case 0x0B: // CpuSet(r0=src, r1=dst, r2=cnt)
        case 0x0C: { // CpuFastSet(r0=src, r1=dst, r2=cnt)
            uint32_t src = c->r[0], dst = c->r[1], cnt = c->r[2];
            uint32_t words = cnt & 0x1FFFFFu;
            int fill = (cnt & (1u << 24)) ? 1 : 0;
            int is32 = (swi_num == 0x0C) || ((cnt & (1u << 26)) != 0);
            if (swi_num == 0x0C) words = (words + 7u) & ~7u;
            if (words > 0x20000u) words = 0x20000u;
            if (is32) {
                uint32_t fv = fill ? cgba_read32(s, rom, src) : 0;
                for (uint32_t i = 0; i < words; ++i) {
                    cgba_write32(s, rom, dst + i * 4, fill ? fv : cgba_read32(s, rom, src + i * 4));
                }
            } else {
                uint16_t fv = fill ? cgba_read16(s, rom, src) : 0;
                for (uint32_t i = 0; i < words; ++i) {
                    cgba_write16(s, rom, dst + i * 2, fill ? fv : cgba_read16(s, rom, src + i * 2));
                }
            }
            break;
        }
        case 0x11: // LZ77UnCompWram
        case 0x12: { // LZ77UnCompVram
            uint32_t src = c->r[0], dst = c->r[1];
            uint32_t hdr = cgba_read32(s, rom, src);
            src += 4;
            uint32_t out_len = hdr >> 8;
            if (out_len > 0x40000u) out_len = 0x40000u;
            uint32_t written = 0;
            while (written < out_len) {
                uint8_t flags = cgba_read8(s, rom, src++);
                for (int b = 7; b >= 0 && written < out_len; --b) {
                    if (!(flags & (1u << b))) {
                        uint8_t v = cgba_read8(s, rom, src++);
                        cgba_write8(s, rom, dst + written, v);
                        written++;
                    } else {
                        uint8_t b1 = cgba_read8(s, rom, src++);
                        uint8_t b2 = cgba_read8(s, rom, src++);
                        uint32_t len = ((uint32_t)(b1 >> 4)) + 3u;
                        uint32_t disp = (((uint32_t)(b1 & 0x0F) << 8) | b2) + 1u;
                        for (uint32_t k = 0; k < len && written < out_len; ++k) {
                            uint8_t v = cgba_read8(s, rom, dst + written - disp);
                            cgba_write8(s, rom, dst + written, v);
                            written++;
                        }
                    }
                }
            }
            break;
        }
        default:
            break;
    }
}

// Tick Timers 0..3 & PPU scanlines
CGBA_HD void cgba_tick_hw(CGbaState* s, const CGbaRom* rom, uint32_t cyc) {
    // 1. Timers 0..3
    uint32_t carry = 0;
    for (int t = 0; t < 4; ++t) {
        uint16_t ctrl = s->tm_ctrl[t];
        if (!(ctrl & 0x0080u)) { carry = 0; continue; }
        uint32_t inc = 0;
        if (t > 0 && (ctrl & 0x0004u)) {
            inc = carry;
        } else {
            uint32_t shift = (ctrl & 3u) == 0 ? 0 : (ctrl & 3u) == 1 ? 6 : (ctrl & 3u) == 2 ? 8 : 10;
            uint32_t tot = (uint32_t)s->tm_sub[t] + cyc;
            inc = tot >> shift;
            s->tm_sub[t] = (uint16_t)(tot & ((1u << shift) - 1u));
        }
        carry = 0;
        if (inc > 0) {
            uint32_t next = (uint32_t)s->tm_cnt[t] + inc;
            if (next >= 0x10000u) {
                uint32_t period = 0x10000u - s->tm_reload[t];
                carry = 1u + (next - 0x10000u) / (period ? period : 1u);
                s->tm_cnt[t] = (uint16_t)(s->tm_reload[t] + ((next - 0x10000u) % (period ? period : 1u)));
                if (ctrl & 0x0040u) s->if_reg |= (uint16_t)(CGBA_IRQ_TIMER0 << t);
            } else {
                s->tm_cnt[t] = (uint16_t)next;
            }
        }
    }

    // 2. PPU scanline counter
    uint32_t old_dot = s->ppu_dot;
    uint32_t dot = old_dot + cyc;
    uint16_t dispstat = cgba_rd16_le(s->io, 0x004);
    if (old_dot < 960 && dot >= 960 && s->ppu_vcount < CGBA_LINES_VISIBLE) {
        if (dispstat & 0x0010u) s->if_reg |= CGBA_IRQ_HBLANK;
        cgba_trigger_dma_timing(s, rom, 2); // HBlank DMA
    }
    if (dot >= CGBA_CYCLES_PER_LINE) {
        uint32_t lines = dot / CGBA_CYCLES_PER_LINE;
        dot %= CGBA_CYCLES_PER_LINE;
        uint32_t old_v = s->ppu_vcount;
        uint32_t new_v = old_v + lines;
        if ((old_v < CGBA_LINES_VISIBLE && new_v >= CGBA_LINES_VISIBLE) ||
            (new_v >= CGBA_LINES_TOTAL + CGBA_LINES_VISIBLE)) {
            if (dispstat & 0x0008u) s->if_reg |= CGBA_IRQ_VBLANK;
            cgba_trigger_dma_timing(s, rom, 1); // VBlank DMA
        }
        s->ppu_vcount = (uint16_t)(new_v % CGBA_LINES_TOTAL);
        uint8_t lyc = (uint8_t)(dispstat >> 8);
        if (s->ppu_vcount == lyc) {
            dispstat |= 0x0004u;
            if (dispstat & 0x0020u) s->if_reg |= CGBA_IRQ_VCOUNT;
        } else {
            dispstat &= (uint16_t)~0x0004u;
        }
    }
    s->ppu_dot = (uint16_t)dot;
    dispstat = (uint16_t)((dispstat & ~3u) | (s->ppu_vcount >= CGBA_LINES_VISIBLE ? 1u : 0u) | (dot >= 960 ? 2u : 0u));
    cgba_wr16_le(s->io, 0x004, dispstat);
}

#endif // CGBA_BUS_H
