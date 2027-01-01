#ifndef CSNES_BUS_H
#define CSNES_BUS_H

#include "csnes_types.h"

// ============================================================================
// SNES 24-bit Memory Bus, LoROM/HiROM Mapper, S-PPU Ports, 8-ch DMA, Mul/Div
// ============================================================================

CSNES_HD uint16_t csnes_vram_inc(uint8_t vmain) {
    switch (vmain & 3u) {
        case 0: return 1;
        case 1: return 32;
        default: return 128;
    }
}

CSNES_HD uint8_t csnes_rom_read(const CSnesRom* rom, uint8_t bank, uint16_t addr) {
    if (rom->rom_size == 0) return 0x00;
    uint32_t off;
    if (rom->map_mode == CSNES_MAP_LOROM) {
        off = (((uint32_t)(bank & 0x7Fu)) << 15) | (uint32_t)(addr & 0x7FFFu);
    } else {
        off = (((uint32_t)(bank & 0x3Fu)) << 16) | (uint32_t)addr;
    }
    return rom->rom[off % rom->rom_size];
}

CSNES_HD_NOINLINE uint8_t csnes_read8(CSnesState* s, const CSnesRom* rom, uint8_t bank, uint16_t addr);
CSNES_HD_NOINLINE void csnes_write8(CSnesState* s, const CSnesRom* rom, uint8_t bank, uint16_t addr, uint8_t val);

// Execute SNES General-Purpose DMA ($420B MDMAEN) across channels 0..7
CSNES_HD_NOINLINE void csnes_run_dma(CSnesState* s, const CSnesRom* rom, uint8_t mask) {
    static const uint8_t PAT[8][4] = {
        {0,0,0,0}, {0,1,0,1}, {0,0,0,0}, {0,0,1,1},
        {0,1,2,3}, {0,1,0,1}, {0,0,0,0}, {0,0,1,1}
    };
    for (int ch = 0; ch < 8; ++ch) {
        if (!(mask & (1u << ch))) continue;
        uint8_t dmap = s->dma_dmap[ch];
        int to_a = (dmap & 0x80u) ? 1 : 0; // 0 = A->B (CPU->PPU), 1 = B->A (PPU->CPU)
        int step = (dmap & 0x08u) ? 0 : ((dmap & 0x10u) ? -1 : 1);
        int mode = dmap & 7;
        uint32_t count = s->dma_das[ch];
        if (count == 0) count = 0x10000u;
        uint16_t a_addr = s->dma_a1t[ch];
        uint8_t  a_bank = s->dma_a1b[ch];
        uint8_t  b_base = s->dma_bbad[ch];

        for (uint32_t i = 0; i < count; ++i) {
            uint16_t b_addr = (uint16_t)(0x2100u | ((uint8_t)(b_base + PAT[mode][i & 3u])));
            if (!to_a) {
                uint8_t v = csnes_read8(s, rom, a_bank, a_addr);
                csnes_write8(s, rom, 0x00, b_addr, v);
            } else {
                uint8_t v = csnes_read8(s, rom, 0x00, b_addr);
                csnes_write8(s, rom, a_bank, a_addr, v);
            }
            a_addr = (uint16_t)(a_addr + step);
        }
        s->dma_a1t[ch] = a_addr;
        s->dma_das[ch] = 0;
    }
}

CSNES_HD_NOINLINE uint8_t csnes_read8(CSnesState* s, const CSnesRom* rom, uint8_t bank, uint16_t addr) {
    // 1. WRAM banks $7E, $7F
    if (bank == 0x7E) return s->wram[addr];
    if (bank == 0x7F) return s->wram[0x10000u + addr];

    // 2. LoROM SRAM ($70-$7D:0000-$7FFF)
    if (rom->map_mode == CSNES_MAP_LOROM && (bank & 0x7Fu) >= 0x70 && (bank & 0x7Fu) <= 0x7D && addr < 0x8000) {
        return s->sram[addr & 0x7FFFu];
    }

    // 3. System Area ($00-$3F and $80-$BF, addr < $8000)
    if ((bank & 0x7Fu) < 0x40 && addr < 0x8000) {
        if (addr < 0x2000) return s->wram[addr]; // Low 8 KB WRAM mirror
        if (addr >= 0x6000 && rom->map_mode == CSNES_MAP_HIROM && (bank & 0x7Fu) >= 0x20) {
            return s->sram[(addr - 0x6000) & 0x7FFFu];
        }
        // S-PPU Read Registers ($2134-$213F) & WRAM Port ($2180)
        if (addr == 0x2138) {
            uint8_t v = (s->oamadd < CSNES_OAM_SIZE) ? s->oam[s->oamadd] : 0;
            s->oamadd = (uint16_t)((s->oamadd + 1) % CSNES_OAM_SIZE);
            return v;
        }
        if (addr == 0x2139) {
            uint8_t v = (uint8_t)(s->vmread_buf & 0xFF);
            if (!(s->vmain & 0x80u)) {
                uint32_t wa = (s->vmadd & 0x7FFFu) << 1;
                s->vmread_buf = (uint16_t)s->vram[wa] | ((uint16_t)s->vram[wa + 1] << 8);
                s->vmadd = (uint16_t)(s->vmadd + csnes_vram_inc(s->vmain));
            }
            return v;
        }
        if (addr == 0x213A) {
            uint8_t v = (uint8_t)(s->vmread_buf >> 8);
            if (s->vmain & 0x80u) {
                uint32_t wa = (s->vmadd & 0x7FFFu) << 1;
                s->vmread_buf = (uint16_t)s->vram[wa] | ((uint16_t)s->vram[wa + 1] << 8);
                s->vmadd = (uint16_t)(s->vmadd + csnes_vram_inc(s->vmain));
            }
            return v;
        }
        if (addr == 0x213B) {
            uint8_t v = s->cgram[s->cgadd & 0x1FFu];
            s->cgadd = (uint16_t)((s->cgadd + 1) & 0x1FFu);
            return v;
        }
        if (addr == 0x213F) return 0x01; // STAT78 NTSC
        if (addr == 0x2180) {
            uint8_t v = s->wram[s->wmadd & 0x1FFFFu];
            s->wmadd = (s->wmadd + 1) & 0x1FFFFu;
            return v;
        }
        // CPU Internal I/O ($4210-$421F)
        if (addr == 0x4210) {
            uint8_t v = s->rdnmi | 0x02;
            s->rdnmi &= 0x7Fu; // Clear NMI flag on read!
            return v;
        }
        if (addr == 0x4211) {
            uint8_t v = s->timeup;
            s->timeup &= 0x7Fu;
            return v;
        }
        if (addr == 0x4212) {
            uint8_t v = 0;
            if (s->ppu_scanline >= CSNES_LINES_VISIBLE) v |= 0x80; // VBlank
            if (s->ppu_dot >= 1024) v |= 0x40; // HBlank
            return v;
        }
        if (addr == 0x4214) return (uint8_t)(s->rddiv & 0xFF);
        if (addr == 0x4215) return (uint8_t)(s->rddiv >> 8);
        if (addr == 0x4216) return (uint8_t)(s->rdmpy & 0xFF);
        if (addr == 0x4217) return (uint8_t)(s->rdmpy >> 8);
        if (addr == 0x4218) return (uint8_t)(s->joy1 & 0xFF);
        if (addr == 0x4219) return (uint8_t)(s->joy1 >> 8);
        // DMA Registers ($4300-$437F)
        if (addr >= 0x4300 && addr < 0x4380) {
            int ch = (addr >> 4) & 7;
            switch (addr & 0x0F) {
                case 0x0: return s->dma_dmap[ch];
                case 0x1: return s->dma_bbad[ch];
                case 0x2: return (uint8_t)(s->dma_a1t[ch] & 0xFF);
                case 0x3: return (uint8_t)(s->dma_a1t[ch] >> 8);
                case 0x4: return s->dma_a1b[ch];
                case 0x5: return (uint8_t)(s->dma_das[ch] & 0xFF);
                case 0x6: return (uint8_t)(s->dma_das[ch] >> 8);
                case 0x7: return s->dma_dasb[ch];
                default:  return 0xFF;
            }
        }
        return 0x00;
    }

    // 4. Cartridge ROM
    return csnes_rom_read(rom, bank, addr);
}

CSNES_HD_NOINLINE void csnes_write8(CSnesState* s, const CSnesRom* rom, uint8_t bank, uint16_t addr, uint8_t val) {
    if (bank == 0x7E) { s->wram[addr] = val; return; }
    if (bank == 0x7F) { s->wram[0x10000u + addr] = val; return; }
    if (rom->map_mode == CSNES_MAP_LOROM && (bank & 0x7Fu) >= 0x70 && (bank & 0x7Fu) <= 0x7D && addr < 0x8000) {
        s->sram[addr & 0x7FFFu] = val;
        return;
    }
    if ((bank & 0x7Fu) < 0x40 && addr < 0x8000) {
        if (addr < 0x2000) { s->wram[addr] = val; return; }
        if (addr >= 0x6000 && rom->map_mode == CSNES_MAP_HIROM && (bank & 0x7Fu) >= 0x20) {
            s->sram[(addr - 0x6000) & 0x7FFFu] = val;
            return;
        }
        switch (addr) {
            case 0x2100: s->inidisp = val; break;
            case 0x2102: s->oam_reload = (uint16_t)((s->oam_reload & 0x0200u) | ((uint16_t)val << 1)); s->oamadd = s->oam_reload; break;
            case 0x2103: s->oam_reload = (uint16_t)((s->oam_reload & 0x01FEu) | ((uint16_t)(val & 1u) << 9)); s->oamadd = s->oam_reload; break;
            case 0x2104:
                if (s->oamadd < CSNES_OAM_SIZE) s->oam[s->oamadd] = val;
                s->oamadd = (uint16_t)((s->oamadd + 1) % CSNES_OAM_SIZE);
                break;
            case 0x2105: s->bgmode = val; break;
            case 0x210D: case 0x210F: case 0x2111: case 0x2113: {
                int bg = (addr - 0x210D) >> 1;
                s->bg_hofs[bg] = (uint16_t)(((uint16_t)val << 8) | (s->bg_ofs_latch & ~7u) | ((s->bg_hofs[bg] >> 8) & 7u));
                s->bg_ofs_latch = val;
                break;
            }
            case 0x210E: case 0x2110: case 0x2112: case 0x2114: {
                int bg = (addr - 0x210E) >> 1;
                s->bg_vofs[bg] = (uint16_t)(((uint16_t)val << 8) | s->bg_ofs_latch);
                s->bg_ofs_latch = val;
                break;
            }
            case 0x2115: s->vmain = val; break;
            case 0x2116: s->vmadd = (uint16_t)((s->vmadd & 0xFF00u) | val); {
                uint32_t wa = (s->vmadd & 0x7FFFu) << 1;
                s->vmread_buf = (uint16_t)s->vram[wa] | ((uint16_t)s->vram[wa + 1] << 8);
                break;
            }
            case 0x2117: s->vmadd = (uint16_t)((s->vmadd & 0x00FFu) | ((uint16_t)val << 8)); {
                uint32_t wa = (s->vmadd & 0x7FFFu) << 1;
                s->vmread_buf = (uint16_t)s->vram[wa] | ((uint16_t)s->vram[wa + 1] << 8);
                break;
            }
            case 0x2118: {
                uint32_t wa = (s->vmadd & 0x7FFFu) << 1;
                s->vram[wa] = val;
                if (!(s->vmain & 0x80u)) s->vmadd = (uint16_t)(s->vmadd + csnes_vram_inc(s->vmain));
                break;
            }
            case 0x2119: {
                uint32_t wa = (s->vmadd & 0x7FFFu) << 1;
                s->vram[wa + 1] = val;
                if (s->vmain & 0x80u) s->vmadd = (uint16_t)(s->vmadd + csnes_vram_inc(s->vmain));
                break;
            }
            case 0x2121: s->cgadd = (uint16_t)((uint16_t)val << 1); break;
            case 0x2122:
                s->cgram[s->cgadd & 0x1FFu] = val;
                s->cgadd = (uint16_t)((s->cgadd + 1) & 0x1FFu);
                break;
            case 0x2180:
                s->wram[s->wmadd & 0x1FFFFu] = val;
                s->wmadd = (s->wmadd + 1) & 0x1FFFFu;
                break;
            case 0x2181: s->wmadd = (s->wmadd & 0x1FF00u) | val; break;
            case 0x2182: s->wmadd = (s->wmadd & 0x100FFu) | ((uint32_t)val << 8); break;
            case 0x2183: s->wmadd = (s->wmadd & 0x0FFFFu) | ((uint32_t)(val & 1u) << 16); break;
            case 0x4200: s->nmitimen = val; break;
            case 0x4202: s->wrmpya = val; break;
            case 0x4203:
                s->wrmpyb = val;
                s->rdmpy = (uint16_t)((uint16_t)s->wrmpya * (uint16_t)s->wrmpyb); // Hardware 8x8 unsigned multiply!
                break;
            case 0x4204: s->wrdiv = (uint16_t)((s->wrdiv & 0xFF00u) | val); break;
            case 0x4205: s->wrdiv = (uint16_t)((s->wrdiv & 0x00FFu) | ((uint16_t)val << 8)); break;
            case 0x4206:
                s->wrdivb = val;
                if (val == 0) { s->rddiv = 0xFFFF; s->rdmpy = s->wrdiv; }
                else { s->rddiv = (uint16_t)(s->wrdiv / val); s->rdmpy = (uint16_t)(s->wrdiv % val); } // Hardware 16/8 divide!
                break;
            case 0x4207: s->htime = (uint16_t)((s->htime & 0x0100u) | val); break;
            case 0x4208: s->htime = (uint16_t)((s->htime & 0x00FFu) | ((uint16_t)(val & 1u) << 8)); break;
            case 0x4209: s->vtime = (uint16_t)((s->vtime & 0x0100u) | val); break;
            case 0x420A: s->vtime = (uint16_t)((s->vtime & 0x00FFu) | ((uint16_t)(val & 1u) << 8)); break;
            case 0x420B: csnes_run_dma(s, rom, val); break;
            default:
                if (addr >= 0x4300 && addr < 0x4380) {
                    int ch = (addr >> 4) & 7;
                    switch (addr & 0x0F) {
                        case 0x0: s->dma_dmap[ch] = val; break;
                        case 0x1: s->dma_bbad[ch] = val; break;
                        case 0x2: s->dma_a1t[ch] = (uint16_t)((s->dma_a1t[ch] & 0xFF00u) | val); break;
                        case 0x3: s->dma_a1t[ch] = (uint16_t)((s->dma_a1t[ch] & 0x00FFu) | ((uint16_t)val << 8)); break;
                        case 0x4: s->dma_a1b[ch] = val; break;
                        case 0x5: s->dma_das[ch] = (uint16_t)((s->dma_das[ch] & 0xFF00u) | val); break;
                        case 0x6: s->dma_das[ch] = (uint16_t)((s->dma_das[ch] & 0x00FFu) | ((uint16_t)val << 8)); break;
                        case 0x7: s->dma_dasb[ch] = val; break;
                        default: break;
                    }
                }
                break;
        }
    }
}

CSNES_HD uint16_t csnes_read16(CSnesState* s, const CSnesRom* rom, uint8_t bank, uint16_t addr) {
    uint8_t lo = csnes_read8(s, rom, bank, addr);
    uint8_t hi = csnes_read8(s, rom, bank, (uint16_t)(addr + 1));
    return (uint16_t)lo | ((uint16_t)hi << 8);
}

CSNES_HD void csnes_write16(CSnesState* s, const CSnesRom* rom, uint8_t bank, uint16_t addr, uint16_t val) {
    csnes_write8(s, rom, bank, addr, (uint8_t)(val & 0xFF));
    csnes_write8(s, rom, bank, (uint16_t)(addr + 1), (uint8_t)(val >> 8));
}

// Advance SNES PPU scanlines & trigger VBlank NMI / V-IRQ
CSNES_HD void csnes_tick_hw(CSnesState* s, uint32_t master_cyc) {
    uint32_t dot = (uint32_t)s->ppu_dot + master_cyc;
    if (dot >= CSNES_CYCLES_PER_LINE) {
        uint32_t lines = dot / CSNES_CYCLES_PER_LINE;
        dot %= CSNES_CYCLES_PER_LINE;
        uint32_t old_sl = s->ppu_scanline;
        uint32_t new_sl = old_sl + lines;
        if ((old_sl < CSNES_LINES_VISIBLE && new_sl >= CSNES_LINES_VISIBLE) ||
            (new_sl >= CSNES_LINES_TOTAL + CSNES_LINES_VISIBLE)) {
            s->rdnmi |= 0x80;
            if (s->nmitimen & 0x80) s->nmi_pending = 1;
        }
        if (new_sl >= CSNES_LINES_TOTAL) {
            s->rdnmi &= 0x7Fu; // Clear VBlank flag at scanline 0
        }
        s->ppu_scanline = (uint16_t)(new_sl % CSNES_LINES_TOTAL);
        if ((s->nmitimen & 0x20) && s->ppu_scanline == s->vtime) {
            s->timeup |= 0x80;
            s->irq_pending = 1;
        }
    }
    s->ppu_dot = (uint16_t)dot;
}

#endif // CSNES_BUS_H
