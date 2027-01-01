#ifndef CGB_HW_H
#define CGB_HW_H

#include "cgb_types.h"

// ============================================================================
// Game Boy (DMG-01) Memory Bus, MBC0/1/2/3/5, PPU Timing, Timer, Joypad, DMA
// ============================================================================

CGB_HD uint8_t cgb_joypad_read(const CGbState* s) {
    uint8_t p1 = s->io[0x00] & 0x30;
    uint8_t res = 0xC0 | p1 | 0x0F;
    uint8_t btn = s->joypad_state;
    // Active low: bit 4 == 0 selects D-pad; bit 5 == 0 selects Action buttons
    if ((p1 & 0x10) == 0) {
        if (btn & CGB_BTN_RIGHT) res &= ~0x01;
        if (btn & CGB_BTN_LEFT)  res &= ~0x02;
        if (btn & CGB_BTN_UP)    res &= ~0x04;
        if (btn & CGB_BTN_DOWN)  res &= ~0x08;
    }
    if ((p1 & 0x20) == 0) {
        if (btn & CGB_BTN_A)      res &= ~0x01;
        if (btn & CGB_BTN_B)      res &= ~0x02;
        if (btn & CGB_BTN_SELECT) res &= ~0x04;
        if (btn & CGB_BTN_START)  res &= ~0x08;
    }
    return res;
}

CGB_HD_NOINLINE uint8_t cgb_read8(const CGbState* s, const CGbRom* rom, uint16_t addr) {
    if (addr < 0x4000) {
        uint32_t bank0 = 0;
        if (rom->mbc_type == CGB_MBC_1 && s->mbc_mode == 1) {
            bank0 = ((uint32_t)(s->mbc_ram_bank & 0x03) << 5);
            if (rom->rom_banks > 0) bank0 %= rom->rom_banks;
        }
        uint32_t off = (bank0 << 14) | addr;
        return (off < rom->rom_size) ? rom->rom[off] : 0xFF;
    }
    if (addr < 0x8000) {
        uint32_t bank = s->mbc_rom_bank;
        if (rom->mbc_type == CGB_MBC_NONE) {
            bank = 1;
        } else if (rom->mbc_type == CGB_MBC_1) {
            uint32_t lo = bank & 0x1F;
            if (lo == 0) lo = 1;
            bank = ((uint32_t)(s->mbc_ram_bank & 0x03) << 5) | lo;
        } else if (rom->mbc_type == CGB_MBC_3) {
            bank &= 0x7F;
            if (bank == 0) bank = 1;
        } else if (rom->mbc_type == CGB_MBC_5) {
            bank &= 0x1FF;
        }
        if (rom->rom_banks > 0) bank %= rom->rom_banks;
        uint32_t off = (bank << 14) | (addr & 0x3FFF);
        return (off < rom->rom_size) ? rom->rom[off] : 0xFF;
    }
    if (addr < 0xA000) {
        return s->vram[addr - 0x8000];
    }
    if (addr < 0xC000) {
        if (!s->mbc_ram_en) return 0xFF;
        if (rom->mbc_type == CGB_MBC_3 && s->mbc_ram_bank >= 0x08 && s->mbc_ram_bank <= 0x0C) {
            return s->rtc_regs[s->mbc_ram_bank - 0x08];
        }
        if (rom->mbc_type == CGB_MBC_2) {
            return 0xF0 | (s->eram[addr & 0x01FF] & 0x0F);
        }
        uint32_t rbank = 0;
        if (rom->mbc_type == CGB_MBC_1) {
            rbank = (s->mbc_mode == 1) ? (s->mbc_ram_bank & 0x03) : 0;
        } else if (rom->mbc_type == CGB_MBC_3) {
            rbank = s->mbc_ram_bank & 0x03;
        } else if (rom->mbc_type == CGB_MBC_5) {
            rbank = s->mbc_ram_bank & 0x03;
        }
        return s->eram[(rbank << 13) | (addr & 0x1FFF)];
    }
    if (addr < 0xE000) {
        return s->wram[addr - 0xC000];
    }
    if (addr < 0xFE00) {
        return s->wram[addr - 0xE000]; // Echo RAM
    }
    if (addr < 0xFEA0) {
        return s->oam[addr - 0xFE00];
    }
    if (addr < 0xFF00) {
        return 0xFF; // Prohibited OAM gap
    }
    if (addr < 0xFF80) {
        uint8_t reg = (uint8_t)(addr & 0x7F);
        switch (reg) {
            case 0x00: return cgb_joypad_read(s);
            case 0x04: return (uint8_t)(s->div_counter >> 8);
            case 0x0F: return (uint8_t)(s->io[0x0F] | 0xE0);
            case 0x41: {
                uint8_t lyc_eq = (s->ppu_ly == s->io[0x45]) ? 0x04 : 0x00;
                uint8_t mode = (s->io[0x40] & 0x80) ? (s->ppu_mode & 0x03) : 0;
                return (uint8_t)(0x80 | (s->io[0x41] & 0x78) | lyc_eq | mode);
            }
            case 0x44: return s->ppu_ly;
            default:   return s->io[reg];
        }
    }
    if (addr < 0xFFFF) {
        return s->hram[addr - 0xFF80];
    }
    return s->ie;
}

CGB_HD void cgb_oam_dma(CGbState* s, const CGbRom* rom, uint8_t page) {
    uint16_t base = (uint16_t)page << 8;
    for (int i = 0; i < 160; ++i) {
        s->oam[i] = cgb_read8(s, rom, (uint16_t)(base + i));
    }
}

CGB_HD_NOINLINE void cgb_write8(CGbState* s, const CGbRom* rom, uint16_t addr, uint8_t val) {
    if (addr < 0x8000) {
        // Cartridge MBC control registers
        switch (rom->mbc_type) {
            case CGB_MBC_1:
                if (addr < 0x2000) {
                    s->mbc_ram_en = ((val & 0x0F) == 0x0A) ? 1 : 0;
                } else if (addr < 0x4000) {
                    uint8_t b = val & 0x1F;
                    if (b == 0) b = 1;
                    s->mbc_rom_bank = b;
                } else if (addr < 0x6000) {
                    s->mbc_ram_bank = val & 0x03;
                } else {
                    s->mbc_mode = val & 0x01;
                }
                break;
            case CGB_MBC_2:
                if (addr < 0x4000) {
                    if ((addr & 0x0100) == 0) {
                        s->mbc_ram_en = ((val & 0x0F) == 0x0A) ? 1 : 0;
                    } else {
                        uint8_t b = val & 0x0F;
                        if (b == 0) b = 1;
                        s->mbc_rom_bank = b;
                    }
                }
                break;
            case CGB_MBC_3:
                if (addr < 0x2000) {
                    s->mbc_ram_en = ((val & 0x0F) == 0x0A) ? 1 : 0;
                } else if (addr < 0x4000) {
                    uint8_t b = val & 0x7F;
                    if (b == 0) b = 1;
                    s->mbc_rom_bank = b;
                } else if (addr < 0x6000) {
                    s->mbc_ram_bank = val;
                } else {
                    // RTC latch sequence 0x00 -> 0x01
                    if (s->rtc_latch == 0x00 && val == 0x01) {
                        uint32_t sec = s->frame / 60;
                        s->rtc_regs[0] = (uint8_t)(sec % 60);
                        s->rtc_regs[1] = (uint8_t)((sec / 60) % 60);
                        s->rtc_regs[2] = (uint8_t)((sec / 3600) % 24);
                        s->rtc_regs[3] = (uint8_t)((sec / 86400) & 0xFF);
                        s->rtc_regs[4] = (uint8_t)(((sec / 86400) >> 8) & 0x01);
                    }
                    s->rtc_latch = val;
                }
                break;
            case CGB_MBC_5:
                if (addr < 0x2000) {
                    s->mbc_ram_en = ((val & 0x0F) == 0x0A) ? 1 : 0;
                } else if (addr < 0x3000) {
                    s->mbc_rom_bank = (s->mbc_rom_bank & 0x100) | val;
                } else if (addr < 0x4000) {
                    s->mbc_rom_bank = (s->mbc_rom_bank & 0x0FF) | ((uint16_t)(val & 0x01) << 8);
                } else if (addr < 0x6000) {
                    s->mbc_ram_bank = val & 0x0F;
                }
                break;
            default:
                break;
        }
        return;
    }
    if (addr < 0xA000) {
        s->vram[addr - 0x8000] = val;
        return;
    }
    if (addr < 0xC000) {
        if (!s->mbc_ram_en) return;
        if (rom->mbc_type == CGB_MBC_3 && s->mbc_ram_bank >= 0x08 && s->mbc_ram_bank <= 0x0C) {
            s->rtc_regs[s->mbc_ram_bank - 0x08] = val;
            return;
        }
        if (rom->mbc_type == CGB_MBC_2) {
            s->eram[addr & 0x01FF] = val & 0x0F;
            return;
        }
        uint32_t rbank = 0;
        if (rom->mbc_type == CGB_MBC_1) {
            rbank = (s->mbc_mode == 1) ? (s->mbc_ram_bank & 0x03) : 0;
        } else if (rom->mbc_type == CGB_MBC_3 || rom->mbc_type == CGB_MBC_5) {
            rbank = s->mbc_ram_bank & 0x03;
        }
        s->eram[(rbank << 13) | (addr & 0x1FFF)] = val;
        return;
    }
    if (addr < 0xE000) {
        s->wram[addr - 0xC000] = val;
        return;
    }
    if (addr < 0xFE00) {
        s->wram[addr - 0xE000] = val;
        return;
    }
    if (addr < 0xFEA0) {
        s->oam[addr - 0xFE00] = val;
        return;
    }
    if (addr < 0xFF00) {
        return;
    }
    if (addr < 0xFF80) {
        uint8_t reg = (uint8_t)(addr & 0x7F);
        switch (reg) {
            case 0x00:
                s->io[0x00] = (s->io[0x00] & 0xCF) | (val & 0x30);
                break;
            case 0x04:
                s->div_counter = 0;
                break;
            case 0x0F:
                s->io[0x0F] = val & 0x1F;
                break;
            case 0x40: {
                uint8_t was_on = s->io[0x40] & 0x80;
                s->io[0x40] = val;
                if (was_on && !(val & 0x80)) {
                    s->ppu_ly = 0;
                    s->ppu_dot = 0;
                    s->ppu_mode = 0;
                }
                break;
            }
            case 0x41:
                s->io[0x41] = (s->io[0x41] & 0x07) | (val & 0x78);
                break;
            case 0x44:
                // LY is read-only
                break;
            case 0x46:
                s->io[0x46] = val;
                cgb_oam_dma(s, rom, val);
                break;
            default:
                s->io[reg] = val;
                break;
        }
        return;
    }
    if (addr < 0xFFFF) {
        s->hram[addr - 0xFF80] = val;
        return;
    }
    s->ie = val;
}

CGB_HD uint16_t cgb_read16(const CGbState* s, const CGbRom* rom, uint16_t addr) {
    uint8_t lo = cgb_read8(s, rom, addr);
    uint8_t hi = cgb_read8(s, rom, (uint16_t)(addr + 1));
    return (uint16_t)lo | ((uint16_t)hi << 8);
}

CGB_HD void cgb_write16(CGbState* s, const CGbRom* rom, uint16_t addr, uint16_t val) {
    cgb_write8(s, rom, addr, (uint8_t)(val & 0xFF));
    cgb_write8(s, rom, (uint16_t)(addr + 1), (uint8_t)(val >> 8));
}

// Advance DMG Timer (DIV / TIMA / TMA / TAC) and PPU (LY / LYC / STAT / VBlank)
CGB_HD void cgb_tick_hw(CGbState* s, uint32_t t_cycles) {
    // 1. Timer: DIV & TIMA
    uint16_t old_div = s->div_counter;
    uint16_t new_div = (uint16_t)(old_div + t_cycles);
    s->div_counter = new_div;

    uint8_t tac = s->io[0x07];
    if (tac & 0x04) {
        // Clock bit shifts: 00->1024T (>>10), 01->16T (>>4), 10->64T (>>6), 11->256T (>>8)
        uint32_t shift = (tac & 0x03) == 0 ? 10 :
                         (tac & 0x03) == 1 ? 4  :
                         (tac & 0x03) == 2 ? 6  : 8;
        uint32_t old_tick = (uint32_t)old_div >> shift;
        uint32_t new_tick = ((uint32_t)old_div + t_cycles) >> shift;
        uint32_t incs = new_tick - old_tick;
        if (incs > 0) {
            uint32_t tima = (uint32_t)s->io[0x05] + incs;
            if (tima >= 256) {
                s->io[0x0F] |= CGB_INT_TIMER;
                uint32_t tma = s->io[0x06];
                uint32_t period = 256u - tma;
                uint32_t rem = (tima - 256u) % (period > 0 ? period : 1u);
                s->io[0x05] = (uint8_t)(tma + rem);
            } else {
                s->io[0x05] = (uint8_t)tima;
            }
        }
    }

    // 2. PPU timing (if LCD enabled)
    if (!(s->io[0x40] & 0x80)) {
        return;
    }

    uint32_t dot = (uint32_t)s->ppu_dot + t_cycles;
    if (dot >= CGB_DOTS_PER_LINE) {
        uint32_t lines = dot / CGB_DOTS_PER_LINE;
        dot %= CGB_DOTS_PER_LINE;
        uint32_t old_ly = s->ppu_ly;
        uint32_t new_ly = old_ly + lines;
        if (old_ly < CGB_LINES_VISIBLE && new_ly >= CGB_LINES_VISIBLE) {
            s->io[0x0F] |= CGB_INT_VBLANK;
        }
        s->ppu_ly = (uint8_t)(new_ly % CGB_LINES_TOTAL);
    }
    s->ppu_dot = (uint16_t)dot;

    if (s->ppu_ly >= CGB_LINES_VISIBLE) {
        s->ppu_mode = 1;
    } else if (dot < 80) {
        s->ppu_mode = 2;
    } else if (dot < 252) {
        s->ppu_mode = 3;
    } else {
        s->ppu_mode = 0;
    }

    // STAT interrupt (rising edge of OR of enabled sources)
    uint8_t stat = s->io[0x41];
    uint8_t line = 0;
    if ((stat & 0x40) && (s->ppu_ly == s->io[0x45])) line = 1;
    if ((stat & 0x20) && (s->ppu_mode == 2))         line = 1;
    if ((stat & 0x10) && (s->ppu_mode == 1))         line = 1;
    if ((stat & 0x08) && (s->ppu_mode == 0))         line = 1;
    if (line && !s->ppu_stat_irq_line) {
        s->io[0x0F] |= CGB_INT_STAT;
    }
    s->ppu_stat_irq_line = line;
}

#endif // CGB_HW_H
