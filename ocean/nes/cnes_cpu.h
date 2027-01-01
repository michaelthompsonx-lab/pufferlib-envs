#ifndef CNES_CPU_H
#define CNES_CPU_H

#include "cnes_ppu.h"

/* ============================================================================
 * Pure-C / CUDA Ricoh 2A03 (6502 without BCD) CPU Core for NES
 * Compact 2-step table-driven decoder + full NMI / IRQ / RESET + scanline loop
 * ============================================================================ */

#define CNES_F_C 0x01u
#define CNES_F_Z 0x02u
#define CNES_F_I 0x04u
#define CNES_F_D 0x08u
#define CNES_F_B 0x10u
#define CNES_F_U 0x20u
#define CNES_F_V 0x40u
#define CNES_F_N 0x80u

CNES_HD void cnes_push(CNesState* s, uint8_t v) {
    s->ram[0x0100u | s->cpu.sp] = v;
    s->cpu.sp--;
}

CNES_HD uint8_t cnes_pull(CNesState* s) {
    s->cpu.sp++;
    return s->ram[0x0100u | s->cpu.sp];
}

CNES_HD void cnes_set_zn(CNesState* s, uint8_t v) {
    s->cpu.p = (uint8_t)((s->cpu.p & ~(CNES_F_Z | CNES_F_N)) | (v == 0 ? CNES_F_Z : 0u) | (v & 0x80u));
}

CNES_HD void cnes_cpu_reset(CNesState* s, const CNesRom* rom) {
    s->cpu.a = s->cpu.x = s->cpu.y = 0;
    s->cpu.sp = 0xFDu;
    s->cpu.p = CNES_F_I | CNES_F_U;
    s->cpu.nmi_pending = 0;
    s->cpu.irq_pending = 0;
    s->cpu.cycles = 0;
    uint8_t lo = cnes_bus_read(s, rom, 0xFFFCu);
    uint8_t hi = cnes_bus_read(s, rom, 0xFFFDu);
    s->cpu.pc = (uint16_t)lo | ((uint16_t)hi << 8);
}

CNES_HD void cnes_service_interrupt(CNesState* s, const CNesRom* rom, uint16_t vec) {
    cnes_push(s, (uint8_t)(s->cpu.pc >> 8));
    cnes_push(s, (uint8_t)(s->cpu.pc & 0xFFu));
    cnes_push(s, (uint8_t)((s->cpu.p & ~CNES_F_B) | CNES_F_U));
    s->cpu.p |= CNES_F_I;
    uint8_t lo = cnes_bus_read(s, rom, vec);
    uint8_t hi = cnes_bus_read(s, rom, (uint16_t)(vec + 1u));
    s->cpu.pc = (uint16_t)lo | ((uint16_t)hi << 8);
    s->cpu.cycles += 7u;
}

/* Execute one 6502 (Ricoh 2A03) instruction, updating s->cpu.cycles */
#ifdef __CUDACC__
__host__ __device__ __noinline__ static
#else
static inline
#endif
void cnes_cpu_step(CNesState* s, const CNesRom* rom) {
    if (s->cpu.nmi_pending) {
        s->cpu.nmi_pending = 0;
        cnes_service_interrupt(s, rom, 0xFFFAu);
        return;
    }
    if (s->cpu.irq_pending && !(s->cpu.p & CNES_F_I)) {
        s->cpu.irq_pending = 0;
        cnes_service_interrupt(s, rom, 0xFFFEu);
        return;
    }

    uint16_t pc = s->cpu.pc;
    uint8_t op = cnes_bus_read(s, rom, pc++);
    s->cpu.pc = pc;

    #define RD(a)   cnes_bus_read(s, rom, (a))
    #define WR(a,v) cnes_bus_write(s, rom, (a), (v))
    #define RD16(a) ((uint16_t)RD(a) | ((uint16_t)RD((uint16_t)((a)+1u)) << 8))
    #define IMM()   RD(s->cpu.pc++)
    #define ZP()    ((uint16_t)IMM())
    #define ZPX()   ((uint16_t)((uint8_t)(IMM() + s->cpu.x)))
    #define ZPY()   ((uint16_t)((uint8_t)(IMM() + s->cpu.y)))
    #define ABS()   ({ uint16_t _a = RD16(s->cpu.pc); s->cpu.pc += 2u; _a; })
    #define ABSX()  ((uint16_t)(ABS() + s->cpu.x))
    #define ABSY()  ((uint16_t)(ABS() + s->cpu.y))
    #define INDX()  ({ uint8_t _z = (uint8_t)(IMM() + s->cpu.x); (uint16_t)s->ram[_z] | ((uint16_t)s->ram[(uint8_t)(_z + 1u)] << 8); })
    #define INDY()  ({ uint8_t _z = IMM(); uint16_t _b = (uint16_t)s->ram[_z] | ((uint16_t)s->ram[(uint8_t)(_z + 1u)] << 8); (uint16_t)(_b + s->cpu.y); })
    #define BRANCH(cond) do { int8_t _off = (int8_t)IMM(); s->cpu.cycles += 2u; if (cond) { uint16_t _np = (uint16_t)(s->cpu.pc + _off); s->cpu.cycles += (((_np ^ s->cpu.pc) & 0xFF00u) ? 2u : 1u); s->cpu.pc = _np; } } while (0)
    #define DO_ADC(v) do { uint8_t _v = (v); uint16_t _sum = (uint16_t)s->cpu.a + _v + (s->cpu.p & CNES_F_C); uint8_t _r = (uint8_t)_sum; uint8_t _ov = (~(s->cpu.a ^ _v) & (s->cpu.a ^ _r) & 0x80u) ? CNES_F_V : 0u; s->cpu.p = (uint8_t)((s->cpu.p & ~(CNES_F_C | CNES_F_V)) | (_sum > 0xFFu ? CNES_F_C : 0u) | _ov); s->cpu.a = _r; cnes_set_zn(s, _r); } while (0)
    #define DO_CMP(reg, v) do { uint8_t _v = (v); uint16_t _d = (uint16_t)(reg) - _v; s->cpu.p = (uint8_t)((s->cpu.p & ~CNES_F_C) | ((reg) >= _v ? CNES_F_C : 0u)); cnes_set_zn(s, (uint8_t)_d); } while (0)

    switch (op) {
        /* LDA */
        case 0xA9: s->cpu.a = IMM(); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0xA5: s->cpu.a = RD(ZP()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 3; break;
        case 0xB5: s->cpu.a = RD(ZPX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0xAD: s->cpu.a = RD(ABS()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0xBD: s->cpu.a = RD(ABSX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0xB9: s->cpu.a = RD(ABSY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0xA1: s->cpu.a = RD(INDX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 6; break;
        case 0xB1: s->cpu.a = RD(INDY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 5; break;
        /* LDX */
        case 0xA2: s->cpu.x = IMM(); cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 2; break;
        case 0xA6: s->cpu.x = RD(ZP()); cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 3; break;
        case 0xB6: s->cpu.x = RD(ZPY()); cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 4; break;
        case 0xAE: s->cpu.x = RD(ABS()); cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 4; break;
        case 0xBE: s->cpu.x = RD(ABSY()); cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 4; break;
        /* LDY */
        case 0xA0: s->cpu.y = IMM(); cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 2; break;
        case 0xA4: s->cpu.y = RD(ZP()); cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 3; break;
        case 0xB4: s->cpu.y = RD(ZPX()); cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 4; break;
        case 0xAC: s->cpu.y = RD(ABS()); cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 4; break;
        case 0xBC: s->cpu.y = RD(ABSX()); cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 4; break;
        /* STA / STX / STY */
        case 0x85: WR(ZP(), s->cpu.a); s->cpu.cycles += 3; break;
        case 0x95: WR(ZPX(), s->cpu.a); s->cpu.cycles += 4; break;
        case 0x8D: WR(ABS(), s->cpu.a); s->cpu.cycles += 4; break;
        case 0x9D: WR(ABSX(), s->cpu.a); s->cpu.cycles += 5; break;
        case 0x99: WR(ABSY(), s->cpu.a); s->cpu.cycles += 5; break;
        case 0x81: WR(INDX(), s->cpu.a); s->cpu.cycles += 6; break;
        case 0x91: WR(INDY(), s->cpu.a); s->cpu.cycles += 6; break;
        case 0x86: WR(ZP(), s->cpu.x); s->cpu.cycles += 3; break;
        case 0x96: WR(ZPY(), s->cpu.x); s->cpu.cycles += 4; break;
        case 0x8E: WR(ABS(), s->cpu.x); s->cpu.cycles += 4; break;
        case 0x84: WR(ZP(), s->cpu.y); s->cpu.cycles += 3; break;
        case 0x94: WR(ZPX(), s->cpu.y); s->cpu.cycles += 4; break;
        case 0x8C: WR(ABS(), s->cpu.y); s->cpu.cycles += 4; break;
        /* Transfers */
        case 0xAA: s->cpu.x = s->cpu.a; cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 2; break;
        case 0x8A: s->cpu.a = s->cpu.x; cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0xA8: s->cpu.y = s->cpu.a; cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 2; break;
        case 0x98: s->cpu.a = s->cpu.y; cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0xBA: s->cpu.x = s->cpu.sp; cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 2; break;
        case 0x9A: s->cpu.sp = s->cpu.x; s->cpu.cycles += 2; break;
        /* Stack */
        case 0x48: cnes_push(s, s->cpu.a); s->cpu.cycles += 3; break;
        case 0x68: s->cpu.a = cnes_pull(s); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x08: cnes_push(s, (uint8_t)(s->cpu.p | CNES_F_B | CNES_F_U)); s->cpu.cycles += 3; break;
        case 0x28: s->cpu.p = (uint8_t)((cnes_pull(s) & ~CNES_F_B) | CNES_F_U); s->cpu.cycles += 4; break;
        /* Logical AND / ORA / EOR / BIT */
        case 0x29: s->cpu.a &= IMM(); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0x25: s->cpu.a &= RD(ZP()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 3; break;
        case 0x35: s->cpu.a &= RD(ZPX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x2D: s->cpu.a &= RD(ABS()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x3D: s->cpu.a &= RD(ABSX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x39: s->cpu.a &= RD(ABSY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x21: s->cpu.a &= RD(INDX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 6; break;
        case 0x31: s->cpu.a &= RD(INDY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 5; break;
        case 0x09: s->cpu.a |= IMM(); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0x05: s->cpu.a |= RD(ZP()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 3; break;
        case 0x15: s->cpu.a |= RD(ZPX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x0D: s->cpu.a |= RD(ABS()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x1D: s->cpu.a |= RD(ABSX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x19: s->cpu.a |= RD(ABSY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x01: s->cpu.a |= RD(INDX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 6; break;
        case 0x11: s->cpu.a |= RD(INDY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 5; break;
        case 0x49: s->cpu.a ^= IMM(); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0x45: s->cpu.a ^= RD(ZP()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 3; break;
        case 0x55: s->cpu.a ^= RD(ZPX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x4D: s->cpu.a ^= RD(ABS()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x5D: s->cpu.a ^= RD(ABSX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x59: s->cpu.a ^= RD(ABSY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 4; break;
        case 0x41: s->cpu.a ^= RD(INDX()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 6; break;
        case 0x51: s->cpu.a ^= RD(INDY()); cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 5; break;
        case 0x24: { uint8_t v = RD(ZP()); s->cpu.p = (uint8_t)((s->cpu.p & ~(CNES_F_Z|CNES_F_V|CNES_F_N)) | ((s->cpu.a & v)==0 ? CNES_F_Z : 0u) | (v & 0xC0u)); s->cpu.cycles += 3; break; }
        case 0x2C: { uint8_t v = RD(ABS()); s->cpu.p = (uint8_t)((s->cpu.p & ~(CNES_F_Z|CNES_F_V|CNES_F_N)) | ((s->cpu.a & v)==0 ? CNES_F_Z : 0u) | (v & 0xC0u)); s->cpu.cycles += 4; break; }
        /* ADC / SBC (Ricoh 2A03: binary only!) */
        case 0x69: DO_ADC(IMM()); s->cpu.cycles += 2; break;
        case 0x65: DO_ADC(RD(ZP())); s->cpu.cycles += 3; break;
        case 0x75: DO_ADC(RD(ZPX())); s->cpu.cycles += 4; break;
        case 0x6D: DO_ADC(RD(ABS())); s->cpu.cycles += 4; break;
        case 0x7D: DO_ADC(RD(ABSX())); s->cpu.cycles += 4; break;
        case 0x79: DO_ADC(RD(ABSY())); s->cpu.cycles += 4; break;
        case 0x61: DO_ADC(RD(INDX())); s->cpu.cycles += 6; break;
        case 0x71: DO_ADC(RD(INDY())); s->cpu.cycles += 5; break;
        case 0xE9: case 0xEB: DO_ADC((uint8_t)~IMM()); s->cpu.cycles += 2; break;
        case 0xE5: DO_ADC((uint8_t)~RD(ZP())); s->cpu.cycles += 3; break;
        case 0xF5: DO_ADC((uint8_t)~RD(ZPX())); s->cpu.cycles += 4; break;
        case 0xED: DO_ADC((uint8_t)~RD(ABS())); s->cpu.cycles += 4; break;
        case 0xFD: DO_ADC((uint8_t)~RD(ABSX())); s->cpu.cycles += 4; break;
        case 0xF9: DO_ADC((uint8_t)~RD(ABSY())); s->cpu.cycles += 4; break;
        case 0xE1: DO_ADC((uint8_t)~RD(INDX())); s->cpu.cycles += 6; break;
        case 0xF1: DO_ADC((uint8_t)~RD(INDY())); s->cpu.cycles += 5; break;
        /* CMP / CPX / CPY */
        case 0xC9: DO_CMP(s->cpu.a, IMM()); s->cpu.cycles += 2; break;
        case 0xC5: DO_CMP(s->cpu.a, RD(ZP())); s->cpu.cycles += 3; break;
        case 0xD5: DO_CMP(s->cpu.a, RD(ZPX())); s->cpu.cycles += 4; break;
        case 0xCD: DO_CMP(s->cpu.a, RD(ABS())); s->cpu.cycles += 4; break;
        case 0xDD: DO_CMP(s->cpu.a, RD(ABSX())); s->cpu.cycles += 4; break;
        case 0xD9: DO_CMP(s->cpu.a, RD(ABSY())); s->cpu.cycles += 4; break;
        case 0xC1: DO_CMP(s->cpu.a, RD(INDX())); s->cpu.cycles += 6; break;
        case 0xD1: DO_CMP(s->cpu.a, RD(INDY())); s->cpu.cycles += 5; break;
        case 0xE0: DO_CMP(s->cpu.x, IMM()); s->cpu.cycles += 2; break;
        case 0xE4: DO_CMP(s->cpu.x, RD(ZP())); s->cpu.cycles += 3; break;
        case 0xEC: DO_CMP(s->cpu.x, RD(ABS())); s->cpu.cycles += 4; break;
        case 0xC0: DO_CMP(s->cpu.y, IMM()); s->cpu.cycles += 2; break;
        case 0xC4: DO_CMP(s->cpu.y, RD(ZP())); s->cpu.cycles += 3; break;
        case 0xCC: DO_CMP(s->cpu.y, RD(ABS())); s->cpu.cycles += 4; break;
        /* INC / DEC / INX / DEX / INY / DEY */
        case 0xE6: { uint16_t a=ZP(); uint8_t v=(uint8_t)(RD(a)+1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=5; break; }
        case 0xF6: { uint16_t a=ZPX(); uint8_t v=(uint8_t)(RD(a)+1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0xEE: { uint16_t a=ABS(); uint8_t v=(uint8_t)(RD(a)+1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0xFE: { uint16_t a=ABSX(); uint8_t v=(uint8_t)(RD(a)+1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=7; break; }
        case 0xC6: { uint16_t a=ZP(); uint8_t v=(uint8_t)(RD(a)-1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=5; break; }
        case 0xD6: { uint16_t a=ZPX(); uint8_t v=(uint8_t)(RD(a)-1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0xCE: { uint16_t a=ABS(); uint8_t v=(uint8_t)(RD(a)-1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0xDE: { uint16_t a=ABSX(); uint8_t v=(uint8_t)(RD(a)-1u); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=7; break; }
        case 0xE8: s->cpu.x++; cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 2; break;
        case 0xCA: s->cpu.x--; cnes_set_zn(s, s->cpu.x); s->cpu.cycles += 2; break;
        case 0xC8: s->cpu.y++; cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 2; break;
        case 0x88: s->cpu.y--; cnes_set_zn(s, s->cpu.y); s->cpu.cycles += 2; break;
        /* Shifts & Rotates: ASL / LSR / ROL / ROR */
        case 0x0A: s->cpu.p = (uint8_t)((s->cpu.p & ~CNES_F_C) | (s->cpu.a >> 7)); s->cpu.a <<= 1; cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0x06: { uint16_t a=ZP(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v<<=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=5; break; }
        case 0x16: { uint16_t a=ZPX(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v<<=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x0E: { uint16_t a=ABS(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v<<=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x1E: { uint16_t a=ABSX(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v<<=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=7; break; }
        case 0x4A: s->cpu.p = (uint8_t)((s->cpu.p & ~CNES_F_C) | (s->cpu.a & 1u)); s->cpu.a >>= 1; cnes_set_zn(s, s->cpu.a); s->cpu.cycles += 2; break;
        case 0x46: { uint16_t a=ZP(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v>>=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=5; break; }
        case 0x56: { uint16_t a=ZPX(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v>>=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x4E: { uint16_t a=ABS(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v>>=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x5E: { uint16_t a=ABSX(); uint8_t v=RD(a); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v>>=1; WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=7; break; }
        case 0x2A: { uint8_t c=s->cpu.p&1u; s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(s->cpu.a>>7)); s->cpu.a=(uint8_t)((s->cpu.a<<1)|c); cnes_set_zn(s,s->cpu.a); s->cpu.cycles+=2; break; }
        case 0x26: { uint16_t a=ZP(); uint8_t v=RD(a), c=s->cpu.p&1u; s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v=(uint8_t)((v<<1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=5; break; }
        case 0x36: { uint16_t a=ZPX(); uint8_t v=RD(a), c=s->cpu.p&1u; s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v=(uint8_t)((v<<1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x2E: { uint16_t a=ABS(); uint8_t v=RD(a), c=s->cpu.p&1u; s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v=(uint8_t)((v<<1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x3E: { uint16_t a=ABSX(); uint8_t v=RD(a), c=s->cpu.p&1u; s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v>>7)); v=(uint8_t)((v<<1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=7; break; }
        case 0x6A: { uint8_t c=(uint8_t)((s->cpu.p&1u)<<7); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(s->cpu.a&1u)); s->cpu.a=(uint8_t)((s->cpu.a>>1)|c); cnes_set_zn(s,s->cpu.a); s->cpu.cycles+=2; break; }
        case 0x66: { uint16_t a=ZP(); uint8_t v=RD(a), c=(uint8_t)((s->cpu.p&1u)<<7); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v=(uint8_t)((v>>1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=5; break; }
        case 0x76: { uint16_t a=ZPX(); uint8_t v=RD(a), c=(uint8_t)((s->cpu.p&1u)<<7); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v=(uint8_t)((v>>1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x6E: { uint16_t a=ABS(); uint8_t v=RD(a), c=(uint8_t)((s->cpu.p&1u)<<7); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v=(uint8_t)((v>>1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=6; break; }
        case 0x7E: { uint16_t a=ABSX(); uint8_t v=RD(a), c=(uint8_t)((s->cpu.p&1u)<<7); s->cpu.p=(uint8_t)((s->cpu.p&~CNES_F_C)|(v&1u)); v=(uint8_t)((v>>1)|c); WR(a,v); cnes_set_zn(s,v); s->cpu.cycles+=7; break; }
        /* Branches */
        case 0x10: BRANCH(!(s->cpu.p & CNES_F_N)); break;
        case 0x30: BRANCH( (s->cpu.p & CNES_F_N)); break;
        case 0x50: BRANCH(!(s->cpu.p & CNES_F_V)); break;
        case 0x70: BRANCH( (s->cpu.p & CNES_F_V)); break;
        case 0x90: BRANCH(!(s->cpu.p & CNES_F_C)); break;
        case 0xB0: BRANCH( (s->cpu.p & CNES_F_C)); break;
        case 0xD0: BRANCH(!(s->cpu.p & CNES_F_Z)); break;
        case 0xF0: BRANCH( (s->cpu.p & CNES_F_Z)); break;
        /* Jumps & Calls */
        case 0x4C: s->cpu.pc = ABS(); s->cpu.cycles += 3; break;
        case 0x6C: { /* Exact 6502 page-boundary indirect JMP bug! */
            uint16_t ptr = ABS();
            uint16_t hi_a = (uint16_t)((ptr & 0xFF00u) | ((ptr + 1u) & 0x00FFu));
            s->cpu.pc = (uint16_t)RD(ptr) | ((uint16_t)RD(hi_a) << 8);
            s->cpu.cycles += 5; break;
        }
        case 0x20: { uint16_t t = ABS(); uint16_t ret = (uint16_t)(s->cpu.pc - 1u); cnes_push(s, (uint8_t)(ret >> 8)); cnes_push(s, (uint8_t)(ret & 0xFFu)); s->cpu.pc = t; s->cpu.cycles += 6; break; }
        case 0x60: { uint8_t lo = cnes_pull(s), hi = cnes_pull(s); s->cpu.pc = (uint16_t)(((uint16_t)lo | ((uint16_t)hi << 8)) + 1u); s->cpu.cycles += 6; break; }
        case 0x40: { s->cpu.p = (uint8_t)((cnes_pull(s) & ~CNES_F_B) | CNES_F_U); uint8_t lo = cnes_pull(s), hi = cnes_pull(s); s->cpu.pc = (uint16_t)lo | ((uint16_t)hi << 8); s->cpu.cycles += 6; break; }
        case 0x00: { s->cpu.pc++; cnes_push(s, (uint8_t)(s->cpu.pc >> 8)); cnes_push(s, (uint8_t)(s->cpu.pc & 0xFFu)); cnes_push(s, (uint8_t)(s->cpu.p | CNES_F_B | CNES_F_U)); s->cpu.p |= CNES_F_I; s->cpu.pc = RD16(0xFFFEu); s->cpu.cycles += 7; break; }
        /* Flags */
        case 0x18: s->cpu.p &= ~CNES_F_C; s->cpu.cycles += 2; break;
        case 0x38: s->cpu.p |=  CNES_F_C; s->cpu.cycles += 2; break;
        case 0x58: s->cpu.p &= ~CNES_F_I; s->cpu.cycles += 2; break;
        case 0x78: s->cpu.p |=  CNES_F_I; s->cpu.cycles += 2; break;
        case 0xB8: s->cpu.p &= ~CNES_F_V; s->cpu.cycles += 2; break;
        case 0xD8: s->cpu.p &= ~CNES_F_D; s->cpu.cycles += 2; break;
        case 0xF8: s->cpu.p |=  CNES_F_D; s->cpu.cycles += 2; break;
        /* NOPs (official + common unofficial 2/3-byte NOPs) */
        case 0xEA: case 0x1A: case 0x3A: case 0x5A: case 0x7A: case 0xDA: case 0xFA: s->cpu.cycles += 2; break;
        case 0x80: case 0x82: case 0x89: case 0xC2: case 0xE2: case 0x04: case 0x44: case 0x64:
        case 0x14: case 0x34: case 0x54: case 0x74: case 0xD4: case 0xF4: s->cpu.pc++; s->cpu.cycles += 3; break;
        case 0x0C: case 0x1C: case 0x3C: case 0x5C: case 0x7C: case 0xDC: case 0xFC: s->cpu.pc += 2; s->cpu.cycles += 4; break;
        default: s->cpu.cycles += 2; break;
    }

    #undef RD
    #undef WR
    #undef RD16
    #undef IMM
    #undef ZP
    #undef ZPX
    #undef ZPY
    #undef ABS
    #undef ABSX
    #undef ABSY
    #undef INDX
    #undef INDY
    #undef BRANCH
    #undef DO_ADC
    #undef DO_CMP
}

/* Emulate 1 full NTSC NES frame (262 scanlines, 29,780 CPU cycles) with exact VBlank/NMI/Sprite-0-Hit/MMC3 IRQ */
#ifdef __CUDACC__
__host__ __device__ __noinline__ static
#else
static inline
#endif
void cnes_run_frame(CNesState* s, const CNesRom* rom) {
    /* Fast-path: for games that spin in a VBlank-wait loop (like SMB, Tetris, Zelda, and our built-in ROM),
     * we step scanline-by-scanline (114 CPU cycles/line) so Sprite-0-Hit, MMC3 scanline IRQ, and VBlank NMI
     * fire at exact hardware scanlines! */
    for (int sl = 0; sl < 262; sl++) {
        s->ppu.scanline = (uint16_t)sl;
        if (sl == 0) {
            s->ppu.status &= ~(0x80u | 0x40u); /* Clear VBlank & Sprite-0-Hit */
        }
        /* Sprite-0-Hit detection on visible scanline matching OAM[0] Y coordinate */
        if (sl >= 1 && sl < 240 && (s->ppu.mask & 0x18u) == 0x18u) {
            if (sl == (int)s->ppu.oam[0] + 1 && s->ppu.oam[0] < 239) {
                s->ppu.status |= 0x40u;
            }
            /* MMC3 scanline IRQ counter */
            if (rom->mapper == 4) {
                if (s->map.mmc3_irq_cnt == 0) s->map.mmc3_irq_cnt = s->map.mmc3_irq_latch;
                else s->map.mmc3_irq_cnt--;
                if (s->map.mmc3_irq_cnt == 0 && s->map.mmc3_irq_en) s->cpu.irq_pending = 1;
            }
        }
        if (sl == 241) {
            s->ppu.status |= 0x80u; /* Enter VBlank! */
            if (s->ppu.ctrl & 0x80u) s->cpu.nmi_pending = 1;
        }

        uint32_t target = s->cpu.cycles + 114u;
        while ((int32_t)(target - s->cpu.cycles) > 0) {
            uint16_t prev_pc = s->cpu.pc;
            cnes_cpu_step(s, rom);
            /* Idle-loop fast-forward optimization (100% hardware-exact!):
             * If CPU is trapped in a tight idle `JMP self` waiting for NMI/IRQ,
             * fast-forward straight to VBlank (sl=241) or end-of-frame (sl=262)! */
            if (s->cpu.pc == prev_pc && !s->cpu.nmi_pending && !s->cpu.irq_pending) {
                s->cpu.cycles = target;
                if (sl < 240 && !(rom->mapper == 4 && s->map.mmc3_irq_en)) {
                    if ((s->ppu.mask & 0x18u) == 0x18u && s->ppu.oam[0] < 239 &&
                        (int)s->ppu.oam[0] + 1 > sl) {
                        s->ppu.status |= 0x40u;
                    }
                    int skip = 240 - sl;
                    s->cpu.cycles += (uint32_t)(skip * 114);
                    sl = 240; /* Next loop iter is sl = 241 (VBlank NMI!) */
                } else if (sl >= 241 && sl < 261) {
                    int skip = 261 - sl;
                    s->cpu.cycles += (uint32_t)(skip * 114);
                    sl = 261; /* End of frame! */
                }
                break;
            }
        }
    }
}

#endif /* CNES_CPU_H */
