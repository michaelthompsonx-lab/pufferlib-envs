#ifndef CNES_PPU_H
#define CNES_PPU_H

#include "cnes_types.h"

/* ============================================================================
 * Ricoh 2C02 PPU + iNES Mappers 0/1/2/3/4 Bus Interface (Headless + Exact Timing)
 * ============================================================================ */

CNES_HD uint16_t cnes_ppu_mirror_nt(uint8_t mirroring, uint16_t addr) {
    uint16_t a = addr & 0x0FFFu;
    if (mirroring == 1) { /* Vertical mirroring: $2000==$2800, $2400==$2C00 */
        return a & 0x07FFu;
    }
    /* Horizontal mirroring: $2000==$2400, $2800==$2C00 */
    return ((a & 0x0800u) >> 1) | (a & 0x03FFu);
}

CNES_HD uint8_t cnes_ppu_read_mem(const CNesState* s, const CNesRom* rom, uint16_t addr) {
    addr &= 0x3FFFu;
    if (addr < 0x2000u) {
        if (rom->chr_size > 0) {
            uint32_t off = ((uint32_t)s->map.chr_bank0 * 4096u + (addr & 0x0FFFu));
            if (addr >= 0x1000u) off = ((uint32_t)s->map.chr_bank1 * 4096u + (addr & 0x0FFFu));
            return rom->chr[off % rom->chr_size];
        }
        return 0;
    }
    if (addr < 0x3F00u) {
        return s->ppu.vram[cnes_ppu_mirror_nt(s->map.mirroring, addr)];
    }
    uint16_t pa = addr & 0x1Fu;
    if ((pa & 0x13u) == 0x10u) pa &= ~0x10u;
    return s->ppu.pal[pa];
}

CNES_HD void cnes_ppu_write_mem(CNesState* s, uint16_t addr, uint8_t val) {
    addr &= 0x3FFFu;
    if (addr >= 0x2000u && addr < 0x3F00u) {
        s->ppu.vram[cnes_ppu_mirror_nt(s->map.mirroring, addr)] = val;
    } else if (addr >= 0x3F00u) {
        uint16_t pa = addr & 0x1Fu;
        if ((pa & 0x13u) == 0x10u) pa &= ~0x10u;
        s->ppu.pal[pa] = val & 0x3Fu;
    }
}

CNES_HD uint8_t cnes_ppu_reg_read(CNesState* s, const CNesRom* rom, uint16_t reg) {
    switch (reg & 7u) {
        case 2: { /* PPUSTATUS ($2002) */
            uint8_t st = s->ppu.status;
            s->ppu.status &= ~0x80u; /* Clear VBlank flag */
            s->ppu.addr_latch = 0;   /* Reset scroll/addr write toggle */
            return st;
        }
        case 4: /* OAMDATA ($2004) */
            return s->ppu.oam[s->ppu.oam_addr];
        case 7: { /* PPUDATA ($2007) */
            uint16_t a = s->ppu.vram_addr & 0x3FFFu;
            uint8_t val = cnes_ppu_read_mem(s, rom, a);
            uint8_t ret;
            if (a >= 0x3F00u) {
                ret = val;
                s->ppu.read_buf = cnes_ppu_read_mem(s, rom, a - 0x1000u);
            } else {
                ret = s->ppu.read_buf;
                s->ppu.read_buf = val;
            }
            s->ppu.vram_addr = (uint16_t)((s->ppu.vram_addr + ((s->ppu.ctrl & 0x04u) ? 32u : 1u)) & 0x3FFFu);
            return ret;
        }
        default: return 0;
    }
}

CNES_HD void cnes_ppu_reg_write(CNesState* s, uint16_t reg, uint8_t val) {
    switch (reg & 7u) {
        case 0: /* PPUCTRL ($2000) */
            if (!(s->ppu.ctrl & 0x80u) && (val & 0x80u) && (s->ppu.status & 0x80u)) {
                s->cpu.nmi_pending = 1;
            }
            s->ppu.ctrl = val;
            break;
        case 1: /* PPUMASK ($2001) */
            s->ppu.mask = val;
            break;
        case 3: /* OAMADDR ($2003) */
            s->ppu.oam_addr = val;
            break;
        case 4: /* OAMDATA ($2004) */
            s->ppu.oam[s->ppu.oam_addr++] = val;
            break;
        case 5: /* PPUSCROLL ($2005) */
            if (!s->ppu.addr_latch) s->ppu.scroll_x = val;
            else s->ppu.scroll_y = val;
            s->ppu.addr_latch ^= 1u;
            break;
        case 6: /* PPUADDR ($2006) */
            if (!s->ppu.addr_latch) s->ppu.vram_addr = (uint16_t)((s->ppu.vram_addr & 0x00FFu) | ((uint16_t)(val & 0x3Fu) << 8));
            else s->ppu.vram_addr = (uint16_t)((s->ppu.vram_addr & 0xFF00u) | val);
            s->ppu.addr_latch ^= 1u;
            break;
        case 7: /* PPUDATA ($2007) */
            cnes_ppu_write_mem(s, s->ppu.vram_addr, val);
            s->ppu.vram_addr = (uint16_t)((s->ppu.vram_addr + ((s->ppu.ctrl & 0x04u) ? 32u : 1u)) & 0x3FFFu);
            break;
        default: break;
    }
}

/* Mapper PRG-ROM Read ($8000-$FFFF) supporting NROM(0), MMC1(1), UxROM(2), CNROM(3), MMC3(4) */
CNES_HD uint8_t cnes_prg_read(const CNesState* s, const CNesRom* rom, uint16_t addr) {
    uint32_t psz = rom->prg_size ? rom->prg_size : 16384u;
    uint32_t nb16 = psz >> 14;
    if (rom->mapper == 0 || rom->mapper == 3) {
        return rom->prg[(uint32_t)(addr - 0x8000u) % psz];
    }
    if (rom->mapper == 2) { /* UxROM: $8000-$BFFF switchable 16KB, $C000-$FFFF fixed last */
        uint32_t bank = (addr < 0xC000u) ? ((uint32_t)s->map.prg_bank0 % nb16) : (nb16 - 1u);
        return rom->prg[(bank << 14) + (addr & 0x3FFFu)];
    }
    if (rom->mapper == 1) { /* MMC1 */
        uint8_t mode = (s->map.mmc1_ctrl >> 2) & 3u;
        uint32_t bank;
        if (mode < 2) {
            uint32_t b32 = ((uint32_t)(s->map.prg_bank0 & 0xFEu)) % nb16;
            return rom->prg[((b32 << 14) + (addr - 0x8000u)) % psz];
        } else if (mode == 2) {
            bank = (addr < 0xC000u) ? 0u : ((uint32_t)s->map.prg_bank0 % nb16);
        } else {
            bank = (addr < 0xC000u) ? ((uint32_t)s->map.prg_bank0 % nb16) : (nb16 - 1u);
        }
        return rom->prg[(bank << 14) + (addr & 0x3FFFu)];
    }
    /* Mapper 4 (MMC3): 4 x 8KB banks */
    uint32_t nb8 = psz >> 13;
    uint8_t prg_mode = (s->map.mmc3_cmd >> 6) & 1u;
    uint32_t b8;
    if (addr < 0xA000u) b8 = prg_mode ? (nb8 - 2u) : ((uint32_t)s->map.mmc3_regs[6] % nb8);
    else if (addr < 0xC000u) b8 = (uint32_t)s->map.mmc3_regs[7] % nb8;
    else if (addr < 0xE000u) b8 = prg_mode ? ((uint32_t)s->map.mmc3_regs[6] % nb8) : (nb8 - 2u);
    else b8 = nb8 - 1u;
    return rom->prg[(b8 << 13) + (addr & 0x1FFFu)];
}

CNES_HD void cnes_mapper_write(CNesState* s, const CNesRom* rom, uint16_t addr, uint8_t val) {
    if (rom->mapper == 2) {
        s->map.prg_bank0 = val & 0x0Fu;
    } else if (rom->mapper == 3) {
        s->map.chr_bank0 = (uint8_t)((val & 3u) * 2u);
        s->map.chr_bank1 = (uint8_t)(s->map.chr_bank0 + 1u);
    } else if (rom->mapper == 1) {
        if (val & 0x80u) {
            s->map.mmc1_shift = 0x10u;
            s->map.mmc1_ctrl |= 0x0Cu;
        } else {
            int done = (s->map.mmc1_shift & 1u);
            s->map.mmc1_shift = (uint8_t)((s->map.mmc1_shift >> 1) | ((val & 1u) << 4));
            if (done) {
                uint8_t reg = s->map.mmc1_shift & 0x1Fu;
                if (addr < 0xA000u) {
                    s->map.mmc1_ctrl = reg;
                    s->map.mirroring = ((reg & 3u) == 2u) ? 1 : 0;
                } else if (addr < 0xC000u) s->map.chr_bank0 = reg;
                else if (addr < 0xE000u) s->map.chr_bank1 = reg;
                else s->map.prg_bank0 = reg & 0x0Fu;
                s->map.mmc1_shift = 0x10u;
            }
        }
    } else if (rom->mapper == 4) {
        if (addr < 0xA000u) {
            if (!(addr & 1u)) s->map.mmc3_cmd = val;
            else s->map.mmc3_regs[s->map.mmc3_cmd & 7u] = val;
        } else if (addr < 0xC000u) {
            if (!(addr & 1u)) s->map.mirroring = (val & 1u) ? 0 : 1;
        } else if (addr < 0xE000u) {
            if (!(addr & 1u)) s->map.mmc3_irq_latch = val;
            else s->map.mmc3_irq_cnt = 0;
        } else {
            s->map.mmc3_irq_en = (addr & 1u) ? 1 : 0;
            if (!s->map.mmc3_irq_en) s->cpu.irq_pending = 0;
        }
    }
}

/* Full NES CPU Memory Bus Read/Write */
CNES_HD_NOINLINE uint8_t cnes_bus_read(CNesState* s, const CNesRom* rom, uint16_t addr) {
    if (addr < 0x2000u) return s->ram[addr & 0x07FFu];
    if (addr >= 0x8000u) return cnes_prg_read(s, rom, addr);
    if (addr < 0x4000u) return cnes_ppu_reg_read(s, rom, addr);
    if (addr == 0x4016u) {
        if (s->joy_strobe) return (uint8_t)(0x40u | (s->joy_state & 1u));
        uint8_t bit = s->joy_shift & 1u;
        s->joy_shift = (uint8_t)((s->joy_shift >> 1) | 0x80u);
        return (uint8_t)(0x40u | bit);
    }
    if (addr >= 0x6000u) return s->sram[addr & 0x07FFu];
    return 0;
}

CNES_HD_NOINLINE void cnes_bus_write(CNesState* s, const CNesRom* rom, uint16_t addr, uint8_t val) {
    if (addr < 0x2000u) { s->ram[addr & 0x07FFu] = val; return; }
    if (addr >= 0x8000u) { cnes_mapper_write(s, rom, addr, val); return; }
    if (addr < 0x4000u) { cnes_ppu_reg_write(s, addr, val); return; }
    if (addr == 0x4014u) {
        /* OAM DMA: copy 256 bytes from page (val << 8) to PPU OAM! */
        uint16_t base = (uint16_t)val << 8;
        for (int i = 0; i < 256; i++) {
            s->ppu.oam[(uint8_t)(s->ppu.oam_addr + i)] = cnes_bus_read(s, rom, (uint16_t)(base + i));
        }
        s->cpu.cycles += 513u;
        return;
    }
    if (addr == 0x4016u) {
        s->joy_strobe = val & 1u;
        if (s->joy_strobe) s->joy_shift = s->joy_state;
        return;
    }
    if (addr >= 0x6000u) { s->sram[addr & 0x07FFu] = val; }
}

#endif /* CNES_PPU_H */
