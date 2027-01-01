#ifndef CALE_PIA_H
#define CALE_PIA_H

#include "cale_types.h"

/* Read a controller digital pin matching Stella's Joystick + Paddles + SwapPorts + SwapPaddles.
 * port: 0 = Left jack, 1 = Right jack.
 * pin: 1..4 (SWCHA), 6 (INPT4/5).
 */
static inline CALE_HD int cale_ctrl_read_digital(const CAleState *s, const CAleRom *rom, int port, int pin) {
    /* Effective jack after Console_SwapPorts */
    int eff = rom->swap_ports ? (port ^ 1) : port;
    int ctrl = (eff == 0) ? rom->left_ctrl : rom->right_ctrl;
    const CAleInput *in = &s->input;

    if (ctrl == CALE_CTRL_PADDLES) {
        if (pin == 3) {
            int p = (eff == 0) ? (rom->swap_paddles ? 0 : 1) : (rom->swap_paddles ? 2 : 3);
            return ((in->pad_fire >> p) & 1) == 0;
        }
        if (pin == 4) {
            int p = (eff == 0) ? (rom->swap_paddles ? 1 : 0) : (rom->swap_paddles ? 3 : 2);
            return ((in->pad_fire >> p) & 1) == 0;
        }
        return 1; /* floating high */
    } else {
        uint8_t bits = (eff == 0) ? in->joy0_bits : in->joy1_bits;
        switch (pin) {
            case 1: return (bits & 0x01) == 0; /* Up */
            case 2: return (bits & 0x02) == 0; /* Down */
            case 3: return (bits & 0x04) == 0; /* Left */
            case 4: return (bits & 0x08) == 0; /* Right */
            case 6: return (bits & 0x10) == 0; /* Fire */
            default: return 1;
        }
    }
}

/* Read an analog paddle pin (pin 5 or pin 9) matching Stella's Paddles.cxx. */
static inline CALE_HD int32_t cale_ctrl_read_analog(const CAleState *s, const CAleRom *rom, int port, int pin) {
    int eff = rom->swap_ports ? (port ^ 1) : port;
    int ctrl = (eff == 0) ? rom->left_ctrl : rom->right_ctrl;
    if (ctrl != CALE_CTRL_PADDLES) return CALE_RESISTANCE_MAX;

    if (pin == 5) {
        int p = (eff == 0) ? (rom->swap_paddles ? 0 : 1) : (rom->swap_paddles ? 2 : 3);
        return s->input.paddle_res[p];
    }
    if (pin == 9) {
        int p = (eff == 0) ? (rom->swap_paddles ? 1 : 0) : (rom->swap_paddles ? 3 : 2);
        return s->input.paddle_res[p];
    }
    return CALE_RESISTANCE_MAX;
}

static inline CALE_HD void cale_pia_init_ram(CAleState *s) {
    for (int i = 0; i < CALE_RAM_SIZE; i++) {
        s->pia.ram[i] = (uint8_t)cale_rng_next(s);
    }
}

static inline CALE_HD void cale_pia_reset(CAleState *s) {
    s->pia.timer = 25u + (cale_rng_next(s) % 75u);
    s->pia.interval_shift = 6;
    s->pia.cycles_when_timer_set = 0;
    s->pia.cycles_when_irq_reset = 0;
    s->pia.timer_read_after_irq = 0;
    s->pia.ddra = 0;
    s->pia.ddrb = 0;
}

static inline CALE_HD void cale_pia_cycles_reset(CAleState *s) {
    s->pia.cycles_when_timer_set -= s->sys_cycles;
    s->pia.cycles_when_irq_reset -= s->sys_cycles;
}

static CALE_NOINLINE CALE_HD uint8_t cale_pia_peek(CAleState *s, const CAleRom *rom, uint16_t addr) {
    switch (addr & 0x07) {
        case 0x00: { /* SWCHA */
            uint8_t v = 0;
            if (cale_ctrl_read_digital(s, rom, 0, 1)) v |= 0x10;
            if (cale_ctrl_read_digital(s, rom, 0, 2)) v |= 0x20;
            if (cale_ctrl_read_digital(s, rom, 0, 3)) v |= 0x40;
            if (cale_ctrl_read_digital(s, rom, 0, 4)) v |= 0x80;
            if (cale_ctrl_read_digital(s, rom, 1, 1)) v |= 0x01;
            if (cale_ctrl_read_digital(s, rom, 1, 2)) v |= 0x02;
            if (cale_ctrl_read_digital(s, rom, 1, 3)) v |= 0x04;
            if (cale_ctrl_read_digital(s, rom, 1, 4)) v |= 0x08;
            return v;
        }
        case 0x01:
            return s->pia.ddra;
        case 0x02: { /* SWCHB */
            uint8_t sw = s->input.switches;
            if (s->input.console_select) sw &= (uint8_t)~0x02; else sw |= 0x02;
            if (s->input.console_reset)  sw &= (uint8_t)~0x01; else sw |= 0x01;
            return sw;
        }
        case 0x03:
            return s->pia.ddrb;
        case 0x04:
        case 0x06: { /* INTIM */
            uint32_t cycles = s->sys_cycles - 1u;
            uint32_t delta = cycles - s->pia.cycles_when_timer_set;
            int32_t timer = (int32_t)s->pia.timer - (int32_t)(delta >> s->pia.interval_shift) - 1;
            if (timer >= 0) {
                return (uint8_t)timer;
            }
            timer = (int32_t)(s->pia.timer << s->pia.interval_shift) - (int32_t)delta - 1;
            if ((timer <= -2) && !s->pia.timer_read_after_irq) {
                s->pia.timer_read_after_irq = 1;
                s->pia.cycles_when_irq_reset = s->sys_cycles;
            }
            if (s->pia.timer_read_after_irq) {
                int32_t offset = (int32_t)(s->pia.cycles_when_irq_reset -
                    (s->pia.cycles_when_timer_set + (s->pia.timer << s->pia.interval_shift)));
                timer = (int32_t)s->pia.timer - (int32_t)(delta >> s->pia.interval_shift) - offset;
            }
            return (uint8_t)timer;
        }
        case 0x05:
        case 0x07: { /* TIMINT / INSTAT */
            uint32_t cycles = s->sys_cycles - 1u;
            uint32_t delta = cycles - s->pia.cycles_when_timer_set;
            int32_t timer = (int32_t)s->pia.timer - (int32_t)(delta >> s->pia.interval_shift) - 1;
            return ((timer >= 0) || s->pia.timer_read_after_irq) ? 0x00 : 0x80;
        }
        default:
            return 0;
    }
}

static CALE_NOINLINE CALE_HD void cale_pia_poke(CAleState *s, uint16_t addr, uint8_t val) {
    if ((addr & 0x07) == 0x01) {
        s->pia.ddra = val;
    } else if ((addr & 0x17) == 0x14) {
        s->pia.timer = val;
        s->pia.interval_shift = 0;
        s->pia.cycles_when_timer_set = s->sys_cycles;
        s->pia.timer_read_after_irq = 0;
    } else if ((addr & 0x17) == 0x15) {
        s->pia.timer = val;
        s->pia.interval_shift = 3;
        s->pia.cycles_when_timer_set = s->sys_cycles;
        s->pia.timer_read_after_irq = 0;
    } else if ((addr & 0x17) == 0x16) {
        s->pia.timer = val;
        s->pia.interval_shift = 6;
        s->pia.cycles_when_timer_set = s->sys_cycles;
        s->pia.timer_read_after_irq = 0;
    } else if ((addr & 0x17) == 0x17) {
        s->pia.timer = val;
        s->pia.interval_shift = 10;
        s->pia.cycles_when_timer_set = s->sys_cycles;
        s->pia.timer_read_after_irq = 0;
    }
}

#endif /* CALE_PIA_H */
