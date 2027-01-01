#pragma once
#include "cpce_types.h"
#include <string.h>

/* ============================================================================
 * Hardware PC Engine / TurboGrafx-16 — Hudson Soft HuC6280 CPU + MMU + VDC
 * ============================================================================ */

static CPCE_HD inline uint16_t cpce_vdc_inc(const CPceState* st) {
    static const uint16_t inc_tbl[4] = {1, 32, 64, 128};
    return inc_tbl[(st->vdc_regs[5] >> 11) & 3u];
}

static CPCE_HD inline void cpce_vdc_write(CPceState* st, uint16_t reg_addr, uint8_t val) {
    uint8_t port = (uint8_t)(reg_addr & 3u);
    if (port == 0) {
        st->vdc_reg = val & 0x1Fu;
    } else if (port == 2) {
        /* LSB write */
        st->vdc_latch = val;
        if (st->vdc_reg < 20) {
            st->vdc_regs[st->vdc_reg] = (uint16_t)((st->vdc_regs[st->vdc_reg] & 0xFF00u) | val);
        }
    } else if (port == 3) {
        /* MSB write (commits 16-bit register or VRAM write!) */
        uint16_t w = (uint16_t)(((uint16_t)val << 8) | st->vdc_latch);
        if (st->vdc_reg == 2) {
            /* VWR: Write 16-bit word to VRAM at MAWR and auto-increment */
            uint16_t ma = st->vdc_regs[0] & 0x7FFFu;
            st->vram[ma] = w;
            st->vdc_regs[0] = (uint16_t)((st->vdc_regs[0] + cpce_vdc_inc(st)) & 0xFFFFu);
        } else if (st->vdc_reg == 1) {
            /* MARR: prefetch VRAM read buffer */
            st->vdc_regs[1] = w;
            st->vdc_read_buf = st->vram[w & 0x7FFFu];
            st->vdc_regs[1] = (uint16_t)((st->vdc_regs[1] + cpce_vdc_inc(st)) & 0xFFFFu);
        } else if (st->vdc_reg == 19) {
            /* DVSSR: VRAM -> SATB DMA transfer (256 words) */
            st->vdc_regs[19] = w;
            uint16_t src = w & 0x7FFFu;
            for (int i = 0; i < 256; i++) {
                st->satb[i] = st->vram[(src + i) & 0x7FFFu];
            }
            st->vdc_status |= 0x08u; /* DS flag */
        } else if (st->vdc_reg < 20) {
            st->vdc_regs[st->vdc_reg] = w;
        }
    }
}

static CPCE_HD inline uint8_t cpce_vdc_read(CPceState* st, uint16_t reg_addr) {
    uint8_t port = (uint8_t)(reg_addr & 3u);
    if (port == 0) {
        /* Reading VDC status acknowledges VDC IRQ1 and clears status bits */
        uint8_t s = st->vdc_status;
        st->vdc_status = 0;
        st->irq_status &= (uint8_t)~0x02u;
        return s;
    } else if (port == 2) {
        return (uint8_t)(st->vdc_read_buf & 0xFFu);
    } else if (port == 3) {
        uint8_t hi = (uint8_t)(st->vdc_read_buf >> 8);
        if (st->vdc_reg == 2) {
            st->vdc_read_buf = st->vram[st->vdc_regs[1] & 0x7FFFu];
            st->vdc_regs[1] = (uint16_t)((st->vdc_regs[1] + cpce_vdc_inc(st)) & 0xFFFFu);
        }
        return hi;
    }
    return 0;
}

static CPCE_HD inline uint8_t cpce_io_read(CPceState* st, uint16_t off) {
    uint16_t block = off & 0x1C00u;
    if (block == 0x0000u) {
        return cpce_vdc_read(st, off);
    } else if (block == 0x0400u) {
        /* HuC6260 VCE */
        uint8_t p = (uint8_t)(off & 7u);
        if (p == 4) return (uint8_t)(st->cram[st->vce_addr & 0x1FFu] & 0xFFu);
        if (p == 5) {
            uint8_t hi = (uint8_t)(st->cram[st->vce_addr & 0x1FFu] >> 8);
            st->vce_addr = (uint16_t)((st->vce_addr + 1u) & 0x1FFu);
            return hi;
        }
        return 0xFFu;
    } else if (block == 0x0C00u) {
        return st->timer_counter & 0x7Fu;
    } else if (block == 0x1000u) {
        /* Muxed PC Engine Joypad Port (active-low bits 0..3) */
        if (st->joy_port & 0x02u) return 0x30u; /* CLR high: ID */
        uint8_t nib = (st->joy_port & 0x01u)
            ? (uint8_t)(st->joy_buttons & 0x0Fu)        /* SEL=1: U,R,D,L */
            : (uint8_t)((st->joy_buttons >> 4) & 0x0Fu);/* SEL=0: I,II,Sel,Run */
        return (uint8_t)(0x30u | ((~nib) & 0x0Fu));
    } else if (block == 0x1400u) {
        uint8_t p = (uint8_t)(off & 3u);
        if (p == 2) return st->irq_disable;
        if (p == 3) return st->irq_status;
    }
    return 0xFFu;
}

static CPCE_HD inline void cpce_io_write(CPceState* st, uint16_t off, uint8_t val) {
    uint16_t block = off & 0x1C00u;
    if (block == 0x0000u) {
        cpce_vdc_write(st, off, val);
    } else if (block == 0x0400u) {
        /* HuC6260 VCE */
        uint8_t p = (uint8_t)(off & 7u);
        if (p == 2) st->vce_addr = (uint16_t)((st->vce_addr & 0x100u) | val);
        else if (p == 3) st->vce_addr = (uint16_t)((st->vce_addr & 0xFFu) | (((uint16_t)val & 1u) << 8));
        else if (p == 4) st->cram[st->vce_addr & 0x1FFu] = (uint16_t)((st->cram[st->vce_addr & 0x1FFu] & 0x100u) | val);
        else if (p == 5) {
            st->cram[st->vce_addr & 0x1FFu] = (uint16_t)((st->cram[st->vce_addr & 0x1FFu] & 0xFFu) | (((uint16_t)val & 1u) << 8));
            st->vce_addr = (uint16_t)((st->vce_addr + 1u) & 0x1FFu);
        }
    } else if (block == 0x0C00u) {
        if ((off & 1u) == 0) {
            st->timer_reload = val & 0x7Fu;
        } else {
            uint8_t en = val & 1u;
            if (en && !st->timer_enabled) {
                st->timer_counter = st->timer_reload;
                st->timer_prescale = 1024;
            }
            st->timer_enabled = en;
        }
    } else if (block == 0x1000u) {
        st->joy_port = val & 3u;
    } else if (block == 0x1400u) {
        uint8_t p = (uint8_t)(off & 3u);
        if (p == 2) st->irq_disable = val & 7u;
        else if (p == 3) st->irq_status &= (uint8_t)~0x04u; /* Ack TIQ */
    }
}

static CPCE_HD inline uint8_t cpce_read8(CPceState* st, const CPceRom* rom, uint16_t addr) {
    uint8_t bank = st->mpr[addr >> 13];
    uint16_t off = addr & 0x1FFFu;
    if (bank == 0xFFu) return cpce_io_read(st, off);
    if (bank >= 0xF8u && bank <= 0xFBu) return st->wram[off];
    if (bank < 0x80u) {
        uint8_t nb = rom->num_banks ? rom->num_banks : 1u;
        uint32_t phys = ((uint32_t)(bank % nb) << 13) | off;
        return rom->data[phys];
    }
    return 0xFFu;
}

static CPCE_HD inline void cpce_write8(CPceState* st, uint16_t addr, uint8_t val) {
    uint8_t bank = st->mpr[addr >> 13];
    uint16_t off = addr & 0x1FFFu;
    if (bank == 0xFFu) cpce_io_write(st, off, val);
    else if (bank >= 0xF8u && bank <= 0xFBu) st->wram[off] = val;
}

static CPCE_HD inline uint16_t cpce_read16(CPceState* st, const CPceRom* rom, uint16_t addr) {
    uint8_t lo = cpce_read8(st, rom, addr);
    uint8_t hi = cpce_read8(st, rom, (uint16_t)(addr + 1u));
    return (uint16_t)(lo | ((uint16_t)hi << 8));
}

static CPCE_HD inline void cpce_set_zn(CPceState* st, uint8_t v) {
    st->P = (uint8_t)((st->P & ~(CPCE_F_Z | CPCE_F_N)) | (v == 0 ? CPCE_F_Z : 0) | (v & 0x80u));
}

static CPCE_HD inline void cpce_push8(CPceState* st, uint8_t v) {
    /* HuC6280 stack is ALWAYS at logical $2100 + S (MPR1 = WRAM) */
    cpce_write8(st, (uint16_t)(0x2100u | st->S), v);
    st->S--;
}

static CPCE_HD inline uint8_t cpce_pull8(CPceState* st, const CPceRom* rom) {
    st->S++;
    return cpce_read8(st, rom, (uint16_t)(0x2100u | st->S));
}

static CPCE_HD inline uint8_t cpce_zp_read(CPceState* st, const CPceRom* rom, uint8_t zp) {
    return cpce_read8(st, rom, (uint16_t)(0x2000u | zp));
}

static CPCE_HD inline void cpce_zp_write(CPceState* st, uint8_t zp, uint8_t val) {
    cpce_write8(st, (uint16_t)(0x2000u | zp), val);
}

static CPCE_HD inline uint16_t cpce_zp_read16(CPceState* st, const CPceRom* rom, uint8_t zp) {
    uint8_t lo = cpce_zp_read(st, rom, zp);
    uint8_t hi = cpce_zp_read(st, rom, (uint8_t)(zp + 1u));
    return (uint16_t)(lo | ((uint16_t)hi << 8));
}

static CPCE_HD inline uint8_t cpce_adc_val(CPceState* st, uint8_t lhs, uint8_t rhs) {
    uint32_t c = (st->P & CPCE_F_C) ? 1u : 0u;
    if (st->P & CPCE_F_D) {
        uint32_t lo = (lhs & 0x0Fu) + (rhs & 0x0Fu) + c;
        uint32_t hi = (lhs >> 4) + (rhs >> 4);
        if (lo > 9u) { lo -= 10u; hi++; }
        uint32_t bin = (uint32_t)lhs + (uint32_t)rhs + c;
        uint8_t ov = ((~(lhs ^ rhs) & (lhs ^ (uint8_t)bin)) & 0x80u) ? CPCE_F_V : 0;
        uint8_t cf = (hi > 9u) ? CPCE_F_C : 0;
        if (hi > 9u) hi -= 10u;
        uint8_t res = (uint8_t)(((hi & 0x0Fu) << 4) | (lo & 0x0Fu));
        st->P = (uint8_t)((st->P & ~(CPCE_F_C | CPCE_F_V)) | cf | ov);
        cpce_set_zn(st, res);
        return res;
    }
    uint32_t sum = (uint32_t)lhs + (uint32_t)rhs + c;
    uint8_t res = (uint8_t)sum;
    uint8_t ov = ((~(lhs ^ rhs) & (lhs ^ res)) & 0x80u) ? CPCE_F_V : 0;
    st->P = (uint8_t)((st->P & ~(CPCE_F_C | CPCE_F_V)) | (sum > 0xFFu ? CPCE_F_C : 0) | ov);
    cpce_set_zn(st, res);
    return res;
}

static CPCE_HD inline uint8_t cpce_sbc_val(CPceState* st, uint8_t lhs, uint8_t rhs) {
    uint32_t b = (st->P & CPCE_F_C) ? 0u : 1u;
    if (st->P & CPCE_F_D) {
        int lo = (int)(lhs & 0x0Fu) - (int)(rhs & 0x0Fu) - (int)b;
        int hi = (int)(lhs >> 4) - (int)(rhs >> 4);
        if (lo < 0) { lo += 10; hi--; }
        uint8_t cf = (hi >= 0) ? CPCE_F_C : 0;
        if (hi < 0) hi += 10;
        uint8_t res = (uint8_t)(((hi & 0x0F) << 4) | (lo & 0x0F));
        st->P = (uint8_t)((st->P & ~CPCE_F_C) | cf);
        cpce_set_zn(st, res);
        return res;
    }
    return cpce_adc_val(st, lhs, (uint8_t)~rhs);
}

static CPCE_HD inline void cpce_cmp(CPceState* st, uint8_t reg, uint8_t val) {
    uint16_t diff = (uint16_t)reg - (uint16_t)val;
    st->P = (uint8_t)((st->P & ~CPCE_F_C) | (reg >= val ? CPCE_F_C : 0));
    cpce_set_zn(st, (uint8_t)diff);
}

static CPCE_HD inline void cpce_branch(CPceState* st, const CPceRom* rom, int cond) {
    int8_t rel = (int8_t)cpce_read8(st, rom, st->PC++);
    if (cond) st->PC = (uint16_t)(st->PC + rel);
}

static CPCE_HD inline int cpce_service_irq(CPceState* st, const CPceRom* rom) {
    if (st->P & CPCE_F_I) return 0;
    uint8_t active = st->irq_status & (uint8_t)(~st->irq_disable & 7u);
    if (!active) return 0;
    uint16_t vec = 0xFFF8u;
    if (active & 0x04u) vec = 0xFFFAu;      /* Timer IRQ (TIQ) */
    else if (active & 0x02u) vec = 0xFFF8u; /* VDC IRQ1 */
    else vec = 0xFFF6u;                     /* IRQ2 */

    cpce_push8(st, (uint8_t)(st->PC >> 8));
    cpce_push8(st, (uint8_t)(st->PC & 0xFFu));
    cpce_push8(st, (uint8_t)(st->P & ~(CPCE_F_B | CPCE_F_T)));
    st->P = (uint8_t)((st->P | CPCE_F_I) & ~(CPCE_F_D | CPCE_F_T));
    st->PC = cpce_read16(st, rom, vec);
    st->waiting_irq = 0;
    return 8;
}

/* Execute one HuC6280 instruction; returns cycles consumed */
static CPCE_HD inline int cpce_exec_op(CPceState* st, const CPceRom* rom) {
    int irq_cyc = cpce_service_irq(st, rom);
    if (irq_cyc) return irq_cyc;

    uint8_t op = cpce_read8(st, rom, st->PC++);
    uint8_t t_flag = st->P & CPCE_F_T;
    st->P &= (uint8_t)~CPCE_F_T; /* T-flag only lasts 1 instruction (except SET) */

    /* Handle HuC6280 bit-manipulation opcodes: RMB/SMB ($x7), BBR/BBS ($xF) */
    if ((op & 0x0Fu) == 0x07u) {
        int bit = (op >> 4) & 7;
        uint8_t zp = cpce_read8(st, rom, st->PC++);
        uint8_t v = cpce_zp_read(st, rom, zp);
        if (op & 0x80u) v |= (uint8_t)(1u << bit);
        else            v &= (uint8_t)~(1u << bit);
        cpce_zp_write(st, zp, v);
        return 7;
    }
    if ((op & 0x0Fu) == 0x0Fu) {
        int bit = (op >> 4) & 7;
        uint8_t zp = cpce_read8(st, rom, st->PC++);
        int8_t rel = (int8_t)cpce_read8(st, rom, st->PC++);
        uint8_t v = cpce_zp_read(st, rom, zp);
        int set = (v >> bit) & 1;
        if ((op & 0x80u) ? set : !set) st->PC = (uint16_t)(st->PC + rel);
        return 7;
    }

    uint16_t addr = 0;
    uint8_t val = 0;
    int cyc = 2;

    switch (op) {
        /* HuC6280 Exclusive Instructions */
        case 0x02: { uint8_t t = st->X; st->X = st->Y; st->Y = t; return 3; } /* SXY */
        case 0x22: { uint8_t t = st->A; st->A = st->X; st->X = t; return 3; } /* SAX */
        case 0x42: { uint8_t t = st->A; st->A = st->Y; st->Y = t; return 3; } /* SAY */
        case 0x62: st->A = 0; return 2; /* CLA */
        case 0x82: st->X = 0; return 2; /* CLX */
        case 0xC2: st->Y = 0; return 2; /* CLY */
        case 0x54: st->cpu_speed = 0; return 3; /* CSL (1.79MHz) */
        case 0xD4: st->cpu_speed = 1; return 3; /* CSH (7.16MHz) */
        case 0xF4: st->P |= CPCE_F_T; return 2; /* SET (T-flag) */

        case 0x03: /* ST0 #imm -> VDC port 0 */
            cpce_vdc_write(st, 0, cpce_read8(st, rom, st->PC++)); return 5;
        case 0x13: /* ST1 #imm -> VDC port 2 */
            cpce_vdc_write(st, 2, cpce_read8(st, rom, st->PC++)); return 5;
        case 0x23: /* ST2 #imm -> VDC port 3 */
            cpce_vdc_write(st, 3, cpce_read8(st, rom, st->PC++)); return 5;

        case 0x43: { /* TMA #mask -> A = MPR[bit] */
            uint8_t m = cpce_read8(st, rom, st->PC++);
            for (int i = 0; i < 8; i++) if (m & (1u << i)) { st->A = st->mpr[i]; break; }
            return 4;
        }
        case 0x53: { /* TAM #mask -> MPR[bits] = A */
            uint8_t m = cpce_read8(st, rom, st->PC++);
            for (int i = 0; i < 8; i++) if (m & (1u << i)) st->mpr[i] = st->A;
            return 5;
        }

        case 0x44: { /* BSR rel */
            int8_t rel = (int8_t)cpce_read8(st, rom, st->PC++);
            uint16_t ret = (uint16_t)(st->PC - 1u);
            cpce_push8(st, (uint8_t)(ret >> 8));
            cpce_push8(st, (uint8_t)(ret & 0xFFu));
            st->PC = (uint16_t)(st->PC + rel);
            return 8;
        }

        /* HuC6280 Hardware Block Transfers: TII, TDD, TIN, TIA, TAI */
        case 0x73: case 0xC3: case 0xD3: case 0xE3: case 0xF3: {
            uint16_t src = cpce_read16(st, rom, st->PC); st->PC += 2;
            uint16_t dst = cpce_read16(st, rom, st->PC); st->PC += 2;
            uint16_t len = cpce_read16(st, rom, st->PC); st->PC += 2;
            uint32_t cnt = (len == 0) ? 65536u : (uint32_t)len;
            if (cnt > 2048u) cnt = 2048u; /* Bound safety for pathological ROMs */
            int alt = 0;
            for (uint32_t k = 0; k < cnt; k++) {
                uint8_t b = cpce_read8(st, rom, src);
                cpce_write8(st, dst, b);
                if (op == 0x73) { src++; dst++; }                          /* TII */
                else if (op == 0xC3) { src--; dst--; }                     /* TDD */
                else if (op == 0xD3) { src++; }                            /* TIN */
                else if (op == 0xE3) { src++; dst = (uint16_t)(dst + (alt ? -1 : 1)); alt ^= 1; } /* TIA */
                else { src = (uint16_t)(src + (alt ? -1 : 1)); dst++; alt ^= 1; } /* TAI */
            }
            return 17 + (int)(cnt * 6u);
        }

        /* Branches */
        case 0x80: cpce_branch(st, rom, 1); return 4;                              /* BRA */
        case 0x10: cpce_branch(st, rom, !(st->P & CPCE_F_N)); return 3;            /* BPL */
        case 0x30: cpce_branch(st, rom,  (st->P & CPCE_F_N)); return 3;            /* BMI */
        case 0x50: cpce_branch(st, rom, !(st->P & CPCE_F_V)); return 3;            /* BVC */
        case 0x70: cpce_branch(st, rom,  (st->P & CPCE_F_V)); return 3;            /* BVS */
        case 0x90: cpce_branch(st, rom, !(st->P & CPCE_F_C)); return 3;            /* BCC */
        case 0xB0: cpce_branch(st, rom,  (st->P & CPCE_F_C)); return 3;            /* BCS */
        case 0xD0: cpce_branch(st, rom, !(st->P & CPCE_F_Z)); return 3;            /* BNE */
        case 0xF0: cpce_branch(st, rom,  (st->P & CPCE_F_Z)); return 3;            /* BEQ */

        /* Jumps, Calls, Returns, Stack */
        case 0x4C: st->PC = cpce_read16(st, rom, st->PC); return 4;                /* JMP abs */
        case 0x6C: addr = cpce_read16(st, rom, st->PC); st->PC = cpce_read16(st, rom, addr); return 7; /* JMP (abs) */
        case 0x7C: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC = cpce_read16(st, rom, addr); return 7; /* JMP (abs,X) */
        case 0x20: { /* JSR abs */
            uint16_t tgt = cpce_read16(st, rom, st->PC); st->PC += 2;
            uint16_t ret = (uint16_t)(st->PC - 1u);
            cpce_push8(st, (uint8_t)(ret >> 8));
            cpce_push8(st, (uint8_t)(ret & 0xFFu));
            st->PC = tgt;
            return 7;
        }
        case 0x60: { /* RTS */
            uint8_t lo = cpce_pull8(st, rom), hi = cpce_pull8(st, rom);
            st->PC = (uint16_t)(((uint16_t)hi << 8 | lo) + 1u);
            return 7;
        }
        case 0x40: { /* RTI */
            st->P = (uint8_t)(cpce_pull8(st, rom) & ~CPCE_F_T);
            uint8_t lo = cpce_pull8(st, rom), hi = cpce_pull8(st, rom);
            st->PC = (uint16_t)((uint16_t)hi << 8 | lo);
            return 7;
        }
        case 0x00: { /* BRK */
            st->PC++;
            cpce_push8(st, (uint8_t)(st->PC >> 8));
            cpce_push8(st, (uint8_t)(st->PC & 0xFFu));
            cpce_push8(st, (uint8_t)(st->P | CPCE_F_B));
            st->P = (uint8_t)((st->P | CPCE_F_I) & ~CPCE_F_D);
            st->PC = cpce_read16(st, rom, 0xFFF6u);
            return 8;
        }
        case 0x48: cpce_push8(st, st->A); return 3;                                /* PHA */
        case 0x68: st->A = cpce_pull8(st, rom); cpce_set_zn(st, st->A); return 4;  /* PLA */
        case 0x08: cpce_push8(st, (uint8_t)(st->P | CPCE_F_B)); return 3;          /* PHP */
        case 0x28: st->P = (uint8_t)(cpce_pull8(st, rom) & ~CPCE_F_T); return 4;   /* PLP */
        case 0xDA: cpce_push8(st, st->X); return 3;                                /* PHX */
        case 0xFA: st->X = cpce_pull8(st, rom); cpce_set_zn(st, st->X); return 4;  /* PLX */
        case 0x5A: cpce_push8(st, st->Y); return 3;                                /* PHY */
        case 0x7A: st->Y = cpce_pull8(st, rom); cpce_set_zn(st, st->Y); return 4;  /* PLY */

        /* Flags & Transfers */
        case 0x18: st->P &= (uint8_t)~CPCE_F_C; return 2;
        case 0x38: st->P |= CPCE_F_C; return 2;
        case 0x58: st->P &= (uint8_t)~CPCE_F_I; return 2;
        case 0x78: st->P |= CPCE_F_I; return 2;
        case 0xB8: st->P &= (uint8_t)~CPCE_F_V; return 2;
        case 0xD8: st->P &= (uint8_t)~CPCE_F_D; return 2;
        case 0xF8: st->P |= CPCE_F_D; return 2;
        case 0xAA: st->X = st->A; cpce_set_zn(st, st->X); return 2;
        case 0xA8: st->Y = st->A; cpce_set_zn(st, st->Y); return 2;
        case 0xBA: st->X = st->S; cpce_set_zn(st, st->X); return 2;
        case 0x8A: st->A = st->X; cpce_set_zn(st, st->A); return 2;
        case 0x9A: st->S = st->X; return 2;
        case 0x98: st->A = st->Y; cpce_set_zn(st, st->A); return 2;
        case 0xEA: return 2; /* NOP */
        case 0xCB: st->waiting_irq = 1; return 3; /* WAI (wait for IRQ / VBlank fast-forward) */

        /* Register INC/DEC */
        case 0x1A: st->A++; cpce_set_zn(st, st->A); return 2;
        case 0x3A: st->A--; cpce_set_zn(st, st->A); return 2;
        case 0xE8: st->X++; cpce_set_zn(st, st->X); return 2;
        case 0xCA: st->X--; cpce_set_zn(st, st->X); return 2;
        case 0xC8: st->Y++; cpce_set_zn(st, st->Y); return 2;
        case 0x88: st->Y--; cpce_set_zn(st, st->Y); return 2;

        /* LDA */
        case 0xA9: st->A = cpce_read8(st, rom, st->PC++); cpce_set_zn(st, st->A); return 2;
        case 0xA5: st->A = cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++)); cpce_set_zn(st, st->A); return 4;
        case 0xB5: st->A = cpce_zp_read(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X)); cpce_set_zn(st, st->A); return 4;
        case 0xAD: addr = cpce_read16(st, rom, st->PC); st->PC += 2; st->A = cpce_read8(st, rom, addr); cpce_set_zn(st, st->A); return 5;
        case 0xBD: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; st->A = cpce_read8(st, rom, addr); cpce_set_zn(st, st->A); return 5;
        case 0xB9: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->Y); st->PC += 2; st->A = cpce_read8(st, rom, addr); cpce_set_zn(st, st->A); return 5;
        case 0xB2: addr = cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)); st->A = cpce_read8(st, rom, addr); cpce_set_zn(st, st->A); return 7;
        case 0xA1: addr = cpce_zp_read16(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X)); st->A = cpce_read8(st, rom, addr); cpce_set_zn(st, st->A); return 7;
        case 0xB1: addr = (uint16_t)(cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)) + st->Y); st->A = cpce_read8(st, rom, addr); cpce_set_zn(st, st->A); return 7;

        /* LDX / LDY */
        case 0xA2: st->X = cpce_read8(st, rom, st->PC++); cpce_set_zn(st, st->X); return 2;
        case 0xA6: st->X = cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++)); cpce_set_zn(st, st->X); return 4;
        case 0xB6: st->X = cpce_zp_read(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->Y)); cpce_set_zn(st, st->X); return 4;
        case 0xAE: addr = cpce_read16(st, rom, st->PC); st->PC += 2; st->X = cpce_read8(st, rom, addr); cpce_set_zn(st, st->X); return 5;
        case 0xBE: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->Y); st->PC += 2; st->X = cpce_read8(st, rom, addr); cpce_set_zn(st, st->X); return 5;

        case 0xA0: st->Y = cpce_read8(st, rom, st->PC++); cpce_set_zn(st, st->Y); return 2;
        case 0xA4: st->Y = cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++)); cpce_set_zn(st, st->Y); return 4;
        case 0xB4: st->Y = cpce_zp_read(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X)); cpce_set_zn(st, st->Y); return 4;
        case 0xAC: addr = cpce_read16(st, rom, st->PC); st->PC += 2; st->Y = cpce_read8(st, rom, addr); cpce_set_zn(st, st->Y); return 5;
        case 0xBC: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; st->Y = cpce_read8(st, rom, addr); cpce_set_zn(st, st->Y); return 5;

        /* STA / STX / STY / STZ */
        case 0x85: cpce_zp_write(st, cpce_read8(st, rom, st->PC++), st->A); return 4;
        case 0x95: cpce_zp_write(st, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X), st->A); return 4;
        case 0x8D: addr = cpce_read16(st, rom, st->PC); st->PC += 2; cpce_write8(st, addr, st->A); return 5;
        case 0x9D: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; cpce_write8(st, addr, st->A); return 5;
        case 0x99: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->Y); st->PC += 2; cpce_write8(st, addr, st->A); return 5;
        case 0x92: addr = cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)); cpce_write8(st, addr, st->A); return 7;
        case 0x81: addr = cpce_zp_read16(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X)); cpce_write8(st, addr, st->A); return 7;
        case 0x91: addr = (uint16_t)(cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)) + st->Y); cpce_write8(st, addr, st->A); return 7;

        case 0x86: cpce_zp_write(st, cpce_read8(st, rom, st->PC++), st->X); return 4;
        case 0x96: cpce_zp_write(st, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->Y), st->X); return 4;
        case 0x8E: addr = cpce_read16(st, rom, st->PC); st->PC += 2; cpce_write8(st, addr, st->X); return 5;

        case 0x84: cpce_zp_write(st, cpce_read8(st, rom, st->PC++), st->Y); return 4;
        case 0x94: cpce_zp_write(st, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X), st->Y); return 4;
        case 0x8C: addr = cpce_read16(st, rom, st->PC); st->PC += 2; cpce_write8(st, addr, st->Y); return 5;

        case 0x64: cpce_zp_write(st, cpce_read8(st, rom, st->PC++), 0); return 4;
        case 0x74: cpce_zp_write(st, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X), 0); return 4;
        case 0x9C: addr = cpce_read16(st, rom, st->PC); st->PC += 2; cpce_write8(st, addr, 0); return 5;
        case 0x9E: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; cpce_write8(st, addr, 0); return 5;

        /* ALU: ORA / AND / EOR / ADC / SBC (supports HuC6280 T-flag memory-ALU mode!) */
        case 0x09: case 0x05: case 0x15: case 0x0D: case 0x1D: case 0x19: case 0x12: case 0x01: case 0x11:
        case 0x29: case 0x25: case 0x35: case 0x2D: case 0x3D: case 0x39: case 0x32: case 0x21: case 0x31:
        case 0x49: case 0x45: case 0x55: case 0x4D: case 0x5D: case 0x59: case 0x52: case 0x41: case 0x51:
        case 0x69: case 0x65: case 0x75: case 0x6D: case 0x7D: case 0x79: case 0x72: case 0x61: case 0x71:
        case 0xE9: case 0xE5: case 0xF5: case 0xED: case 0xFD: case 0xF9: case 0xF2: case 0xE1: case 0xF1: {
            uint8_t lo = op & 0x1Fu;
            if (lo == 0x09u) { val = cpce_read8(st, rom, st->PC++); cyc = 2; }
            else if (lo == 0x05u) { val = cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++)); cyc = 4; }
            else if (lo == 0x15u) { val = cpce_zp_read(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X)); cyc = 4; }
            else if (lo == 0x0Du) { addr = cpce_read16(st, rom, st->PC); st->PC += 2; val = cpce_read8(st, rom, addr); cyc = 5; }
            else if (lo == 0x1Du) { addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; val = cpce_read8(st, rom, addr); cyc = 5; }
            else if (lo == 0x19u) { addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->Y); st->PC += 2; val = cpce_read8(st, rom, addr); cyc = 5; }
            else if (lo == 0x12u) { addr = cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)); val = cpce_read8(st, rom, addr); cyc = 7; }
            else if (lo == 0x01u) { addr = cpce_zp_read16(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X)); val = cpce_read8(st, rom, addr); cyc = 7; }
            else                  { addr = (uint16_t)(cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)) + st->Y); val = cpce_read8(st, rom, addr); cyc = 7; }

            uint8_t lhs = t_flag ? cpce_zp_read(st, rom, st->X) : st->A;
            uint8_t res = 0;
            uint8_t grp = op >> 5;
            if (grp == 0)      { res = lhs | val; cpce_set_zn(st, res); }
            else if (grp == 1) { res = lhs & val; cpce_set_zn(st, res); }
            else if (grp == 2) { res = lhs ^ val; cpce_set_zn(st, res); }
            else if (grp == 3) { res = cpce_adc_val(st, lhs, val); }
            else               { res = cpce_sbc_val(st, lhs, val); }
            if (t_flag && grp != 7) cpce_zp_write(st, st->X, res);
            else st->A = res;
            return cyc + (t_flag ? 3 : 0);
        }

        /* CMP / CPX / CPY */
        case 0xC9: cpce_cmp(st, st->A, cpce_read8(st, rom, st->PC++)); return 2;
        case 0xC5: cpce_cmp(st, st->A, cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++))); return 4;
        case 0xD5: cpce_cmp(st, st->A, cpce_zp_read(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X))); return 4;
        case 0xCD: addr = cpce_read16(st, rom, st->PC); st->PC += 2; cpce_cmp(st, st->A, cpce_read8(st, rom, addr)); return 5;
        case 0xDD: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; cpce_cmp(st, st->A, cpce_read8(st, rom, addr)); return 5;
        case 0xD9: addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->Y); st->PC += 2; cpce_cmp(st, st->A, cpce_read8(st, rom, addr)); return 5;
        case 0xD2: addr = cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)); cpce_cmp(st, st->A, cpce_read8(st, rom, addr)); return 7;
        case 0xC1: addr = cpce_zp_read16(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X)); cpce_cmp(st, st->A, cpce_read8(st, rom, addr)); return 7;
        case 0xD1: addr = (uint16_t)(cpce_zp_read16(st, rom, cpce_read8(st, rom, st->PC++)) + st->Y); cpce_cmp(st, st->A, cpce_read8(st, rom, addr)); return 7;

        case 0xE0: cpce_cmp(st, st->X, cpce_read8(st, rom, st->PC++)); return 2;
        case 0xE4: cpce_cmp(st, st->X, cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++))); return 4;
        case 0xEC: addr = cpce_read16(st, rom, st->PC); st->PC += 2; cpce_cmp(st, st->X, cpce_read8(st, rom, addr)); return 5;

        case 0xC0: cpce_cmp(st, st->Y, cpce_read8(st, rom, st->PC++)); return 2;
        case 0xC4: cpce_cmp(st, st->Y, cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++))); return 4;
        case 0xCC: addr = cpce_read16(st, rom, st->PC); st->PC += 2; cpce_cmp(st, st->Y, cpce_read8(st, rom, addr)); return 5;

        /* BIT / TSB / TRB */
        case 0x89: val = cpce_read8(st, rom, st->PC++); st->P = (uint8_t)((st->P & ~CPCE_F_Z) | ((st->A & val) == 0 ? CPCE_F_Z : 0)); return 2;
        case 0x24: case 0x34: case 0x2C: case 0x3C: {
            if (op == 0x24) val = cpce_zp_read(st, rom, cpce_read8(st, rom, st->PC++));
            else if (op == 0x34) val = cpce_zp_read(st, rom, (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X));
            else if (op == 0x2C) { addr = cpce_read16(st, rom, st->PC); st->PC += 2; val = cpce_read8(st, rom, addr); }
            else { addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; val = cpce_read8(st, rom, addr); }
            st->P = (uint8_t)((st->P & ~(CPCE_F_N | CPCE_F_V | CPCE_F_Z)) | (val & 0xC0u) | ((st->A & val) == 0 ? CPCE_F_Z : 0));
            return 4;
        }
        case 0x04: case 0x0C: case 0x14: case 0x1C: {
            int is_abs = (op & 0x08u) != 0;
            if (is_abs) { addr = cpce_read16(st, rom, st->PC); st->PC += 2; }
            else { addr = (uint16_t)(0x2000u | cpce_read8(st, rom, st->PC++)); }
            val = cpce_read8(st, rom, addr);
            st->P = (uint8_t)((st->P & ~(CPCE_F_N | CPCE_F_V | CPCE_F_Z)) | (val & 0xC0u) | ((st->A & val) == 0 ? CPCE_F_Z : 0));
            cpce_write8(st, addr, (op & 0x10u) ? (uint8_t)(val & ~st->A) : (uint8_t)(val | st->A));
            return 6;
        }

        /* Shifts & Rotates (Accumulator) */
        case 0x0A: st->P = (uint8_t)((st->P & ~CPCE_F_C) | (st->A >> 7)); st->A <<= 1; cpce_set_zn(st, st->A); return 2;
        case 0x4A: st->P = (uint8_t)((st->P & ~CPCE_F_C) | (st->A & 1u)); st->A >>= 1; cpce_set_zn(st, st->A); return 2;
        case 0x2A: { uint8_t c = st->P & 1u; st->P = (uint8_t)((st->P & ~CPCE_F_C) | (st->A >> 7)); st->A = (uint8_t)((st->A << 1) | c); cpce_set_zn(st, st->A); return 2; }
        case 0x6A: { uint8_t c = (uint8_t)((st->P & 1u) << 7); st->P = (uint8_t)((st->P & ~CPCE_F_C) | (st->A & 1u)); st->A = (uint8_t)((st->A >> 1) | c); cpce_set_zn(st, st->A); return 2; }

        /* Memory RMW: ASL, ROL, LSR, ROR, DEC, INC */
        case 0x06: case 0x16: case 0x0E: case 0x1E:
        case 0x26: case 0x36: case 0x2E: case 0x3E:
        case 0x46: case 0x56: case 0x4E: case 0x5E:
        case 0x66: case 0x76: case 0x6E: case 0x7E:
        case 0xC6: case 0xD6: case 0xCE: case 0xDE:
        case 0xE6: case 0xF6: case 0xEE: case 0xFE: {
            uint8_t mode = op & 0x1Fu;
            if (mode == 0x06u) addr = (uint16_t)(0x2000u | cpce_read8(st, rom, st->PC++));
            else if (mode == 0x16u) addr = (uint16_t)(0x2000u | (uint8_t)(cpce_read8(st, rom, st->PC++) + st->X));
            else if (mode == 0x0Eu) { addr = cpce_read16(st, rom, st->PC); st->PC += 2; }
            else { addr = (uint16_t)(cpce_read16(st, rom, st->PC) + st->X); st->PC += 2; }
            val = cpce_read8(st, rom, addr);
            uint8_t grp = op >> 5;
            if (grp == 0)      { st->P = (uint8_t)((st->P & ~CPCE_F_C) | (val >> 7)); val <<= 1; }
            else if (grp == 1) { uint8_t c = st->P & 1u; st->P = (uint8_t)((st->P & ~CPCE_F_C) | (val >> 7)); val = (uint8_t)((val << 1) | c); }
            else if (grp == 2) { st->P = (uint8_t)((st->P & ~CPCE_F_C) | (val & 1u)); val >>= 1; }
            else if (grp == 3) { uint8_t c = (uint8_t)((st->P & 1u) << 7); st->P = (uint8_t)((st->P & ~CPCE_F_C) | (val & 1u)); val = (uint8_t)((val >> 1) | c); }
            else if (grp == 6) { val--; }
            else               { val++; }
            cpce_set_zn(st, val);
            cpce_write8(st, addr, val);
            return 6;
        }

        default:
            return 2;
    }
}

static CPCE_HD inline void cpce_step_frame(CPceState* st, const CPceRom* rom) {
    /* NTSC PC Engine: 262 scanlines, 455 master/CPU cycles per scanline at 7.16MHz (~119,210 cycles/frame).
     * Built-in ROM polls VBlank flag in tight loop, so step up to 455 cycles/line (or skip idle wait after VBlank).
     */
    const int cyc_per_line = 228;
    for (int line = 0; line < 262; line++) {
        st->scanline = (uint16_t)line;
        /* RCR scanline compare IRQ1 */
        if ((st->vdc_regs[5] & 0x0004u) && (uint16_t)(line + 64) == (st->vdc_regs[6] & 0x03FFu)) {
            st->vdc_status |= 0x04u;
            st->irq_status |= 0x02u;
        }
        /* VBlank at scanline 242 */
        if (line == 242) {
            st->vdc_status |= 0x20u;
            if (st->vdc_regs[5] & 0x0008u) {
                st->irq_status |= 0x02u;
            }
        }
        int budget = cyc_per_line;
        if (st->waiting_irq) {
            if (!(st->P & CPCE_F_I) && (st->irq_status & (uint8_t)(~st->irq_disable & 7u))) {
                st->waiting_irq = 0;
            } else {
                if (st->timer_enabled) {
                    if (st->timer_prescale > (uint16_t)budget) {
                        st->timer_prescale = (uint16_t)(st->timer_prescale - (uint16_t)budget);
                    } else {
                        st->timer_prescale = 1024;
                        if (st->timer_counter == 0) {
                            st->timer_counter = st->timer_reload;
                            st->irq_status |= 0x04u;
                        } else {
                            st->timer_counter--;
                        }
                    }
                }
                continue;
            }
        }
        while (budget > 0) {
            int c = cpce_exec_op(st, rom);
            budget -= c;
            if (st->timer_enabled) {
                if (st->timer_prescale > (uint16_t)c) {
                    st->timer_prescale = (uint16_t)(st->timer_prescale - (uint16_t)c);
                } else {
                    st->timer_prescale = 1024;
                    if (st->timer_counter == 0) {
                        st->timer_counter = st->timer_reload;
                        st->irq_status |= 0x04u;
                    } else {
                        st->timer_counter--;
                    }
                }
            }
            if (st->waiting_irq) break;
        }
    }
    st->frame_count++;
}
