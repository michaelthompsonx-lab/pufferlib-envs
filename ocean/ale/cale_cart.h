#ifndef CALE_CART_H
#define CALE_CART_H

#include "cale_types.h"

/* ---------- DPC (Pitfall II) helpers ---------- */
static inline CALE_HD void cale_dpc_clock_rng(CAleDpc *d) {
    static const uint8_t f[16] = {
        1, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 1
    };
    uint8_t bit = f[((d->rng >> 3) & 0x07) | ((d->rng & 0x80) ? 0x08 : 0x00)];
    d->rng = (uint8_t)((d->rng << 1) | bit);
}

static inline CALE_HD void cale_dpc_update_music(CAleState *s) {
    CAleDpc *d = &s->cart.dpc;
    int32_t cycles = (int32_t)(s->sys_cycles - d->sys_cycles);
    d->sys_cycles = s->sys_cycles;
    double clocks = ((15750.0 * (double)cycles) / 1193191.66666667) + d->frac_clocks;
    int32_t whole = (int32_t)clocks;
    d->frac_clocks = clocks - (double)whole;
    if (whole <= 0) return;
    for (int x = 5; x <= 7; x++) {
        if (d->music_mode[x - 5]) {
            int32_t top = (int32_t)d->tops[x] + 1;
            int32_t nl = (int32_t)(d->counters[x] & 0x00FF);
            if (d->tops[x] != 0) {
                nl -= (whole % top);
                if (nl < 0) nl += top;
            } else {
                nl = 0;
            }
            if (nl <= d->bottoms[x]) d->flags[x] = 0x00;
            else if (nl <= d->tops[x]) d->flags[x] = 0xFF;
            d->counters[x] = (uint16_t)((d->counters[x] & 0x0700) | (uint16_t)nl);
        }
    }
}

static inline CALE_HD void cale_cart_reset(CAleState *s, const CAleRom *rom) {
    CAleCart *c = &s->cart;
    switch (rom->cart_type) {
        case CALE_CART_F8:
        case CALE_CART_F8SC:
            c->current_bank = 1;
            if (rom->cart_type == CALE_CART_F8SC) {
                for (int i = 0; i < 128; i++) c->ram[i] = (uint8_t)cale_rng_next(s);
            }
            break;
        case CALE_CART_F8_SWAP:
            c->current_bank = 0;
            break;
        case CALE_CART_F6:
        case CALE_CART_F6SC:
            c->current_bank = 0;
            if (rom->cart_type == CALE_CART_F6SC) {
                for (int i = 0; i < 128; i++) c->ram[i] = (uint8_t)cale_rng_next(s);
            }
            break;
        case CALE_CART_F4:
        case CALE_CART_F4SC:
            c->current_bank = 0;
            if (rom->cart_type == CALE_CART_F4SC) {
                for (int i = 0; i < 128; i++) c->ram[i] = (uint8_t)cale_rng_next(s);
            }
            break;
        case CALE_CART_E0:
            c->e0_slices[0] = 4;
            c->e0_slices[1] = 5;
            c->e0_slices[2] = 6;
            c->e0_slices[3] = 7;
            break;
        case CALE_CART_E7:
            c->current_bank = 0;
            c->e7_ram_bank = 0;
            for (int i = 0; i < CALE_CART_RAM_MAX; i++) c->ram[i] = (uint8_t)cale_rng_next(s);
            break;
        case CALE_CART_FASC:
            c->current_bank = 0;
            for (int i = 0; i < 256; i++) c->ram[i] = (uint8_t)cale_rng_next(s);
            break;
        case CALE_CART_DPC:
            c->current_bank = 1;
            c->dpc.sys_cycles = s->sys_cycles;
            c->dpc.frac_clocks = 0.0;
            break;
        case CALE_CART_3F:
        case CALE_CART_UA:
            c->current_bank = 0;
            break;
        case CALE_CART_CV:
            for (int i = 0; i < CALE_CART_RAM_MAX; i++) c->ram[i] = (uint8_t)cale_rng_next(s);
            break;
        default:
            c->current_bank = 0;
            break;
    }
}

static inline CALE_HD void cale_cart_init(CAleState *s, const CAleRom *rom) {
    memset(&s->cart, 0, sizeof(s->cart));
    if (rom->cart_type == CALE_CART_DPC) {
        s->cart.dpc.rng = 1;
    }
    cale_cart_reset(s, rom);
}

static inline CALE_HD void cale_cart_cycles_reset(CAleState *s, const CAleRom *rom) {
    if (rom->cart_type == CALE_CART_DPC) {
        s->cart.dpc.sys_cycles -= s->sys_cycles;
    }
}

/* Slow-path cartridge peek (bank-switching hotspots, cart RAM, DPC, E0, etc.) */
static CALE_NOINLINE CALE_HD uint8_t cale_cart_peek_slow(CAleState *s, const CAleRom *rom, uint16_t raw_addr) {
    uint16_t a = raw_addr & 0x0FFF;
    CAleCart *c = &s->cart;
    switch (rom->cart_type) {
        case CALE_CART_2K:
            return rom->data[a & 0x07FF];
        case CALE_CART_4K:
            return rom->data[a];
        case CALE_CART_F8:
        case CALE_CART_F8_SWAP:
            if (a == 0x0FF8) c->current_bank = 0;
            else if (a == 0x0FF9) c->current_bank = 1;
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_F8SC:
            if (a >= 0x0080 && a < 0x0100) return c->ram[a & 0x7F];
            if (a == 0x0FF8) c->current_bank = 0;
            else if (a == 0x0FF9) c->current_bank = 1;
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_F6:
            if (a >= 0x0FF6 && a <= 0x0FF9) c->current_bank = (uint8_t)(a - 0x0FF6);
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_F6SC:
            if (a >= 0x0080 && a < 0x0100) return c->ram[a & 0x7F];
            if (a >= 0x0FF6 && a <= 0x0FF9) c->current_bank = (uint8_t)(a - 0x0FF6);
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_F4:
            if (a >= 0x0FF4 && a <= 0x0FFB) c->current_bank = (uint8_t)(a - 0x0FF4);
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_F4SC:
            if (a >= 0x0080 && a < 0x0100) return c->ram[a & 0x7F];
            if (a >= 0x0FF4 && a <= 0x0FFB) c->current_bank = (uint8_t)(a - 0x0FF4);
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_E0:
            if (a >= 0x0FE0 && a <= 0x0FE7) c->e0_slices[0] = (uint8_t)(a & 7);
            else if (a >= 0x0FE8 && a <= 0x0FEF) c->e0_slices[1] = (uint8_t)(a & 7);
            else if (a >= 0x0FF0 && a <= 0x0FF7) c->e0_slices[2] = (uint8_t)(a & 7);
            return rom->data[((uint32_t)c->e0_slices[a >> 10] << 10) + (a & 0x03FF)];
        case CALE_CART_FE:
            return rom->data[a + (((raw_addr & 0x2000) == 0) ? 4096u : 0u)];
        case CALE_CART_FASC:
            if (a >= 0x0100 && a < 0x0200) return c->ram[a & 0xFF];
            if (a >= 0x0FF8 && a <= 0x0FFA) c->current_bank = (uint8_t)(a - 0x0FF8);
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_E7:
            if (a >= 0x0FE0 && a <= 0x0FE7) c->current_bank = (uint8_t)(a - 0x0FE0);
            else if (a >= 0x0FE8 && a <= 0x0FEB) c->e7_ram_bank = (uint8_t)(a - 0x0FE8);
            if (a < 0x0800) {
                if (c->current_bank == 7) {
                    if (a >= 0x0400) return c->ram[a & (CALE_CART_RAM_MAX - 1)];
                    return 0;
                }
                return rom->data[((uint32_t)c->current_bank << 11) + a];
            } else if (a >= 0x0900 && a < 0x0A00) {
                return c->ram[a & (CALE_CART_RAM_MAX - 1)];
            } else {
                return rom->data[7u * 2048u + (a & 0x07FF)];
            }
        case CALE_CART_3F:
            if (a < 0x0800) return rom->data[((uint32_t)c->current_bank << 11) + a];
            return rom->data[(rom->size - 2048u) + (a & 0x07FF)];
        case CALE_CART_CV:
            if (a < 0x0400) return c->ram[a & (CALE_CART_RAM_MAX - 1)];
            if (a >= 0x0800) return rom->data[a & 0x07FF];
            return 0;
        case CALE_CART_UA:
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        case CALE_CART_DPC: {
            if (a < 0x0040) {
                CAleDpc *d = &c->dpc;
                cale_dpc_clock_rng(d);
                uint32_t idx = a & 7u;
                uint32_t fn = (a >> 3) & 7u;
                if ((d->counters[idx] & 0x00FF) == d->tops[idx]) d->flags[idx] = 0xFF;
                else if ((d->counters[idx] & 0x00FF) == d->bottoms[idx]) d->flags[idx] = 0x00;
                uint8_t res = 0;
                if (fn == 0) {
                    if (idx < 4) {
                        res = d->rng;
                    } else {
                        static const uint8_t amp[8] = {0,4,5,9,6,10,11,15};
                        cale_dpc_update_music(s);
                        uint8_t m = 0;
                        if (d->music_mode[0] && d->flags[5]) m |= 1;
                        if (d->music_mode[1] && d->flags[6]) m |= 2;
                        if (d->music_mode[2] && d->flags[7]) m |= 4;
                        res = amp[m];
                    }
                } else if (fn == 1) {
                    res = rom->data[8192u + (2047u - d->counters[idx])];
                } else if (fn == 2) {
                    res = rom->data[8192u + (2047u - d->counters[idx])] & d->flags[idx];
                } else if (fn == 7) {
                    res = d->flags[idx];
                }
                if (idx < 5 || !d->music_mode[idx - 5]) {
                    d->counters[idx] = (uint16_t)((d->counters[idx] - 1u) & 0x07FFu);
                }
                return res;
            }
            if (a >= 0x0FC0) {
                cale_dpc_clock_rng(&c->dpc);
                if (a == 0x0FF8) c->current_bank = 0;
                else if (a == 0x0FF9) c->current_bank = 1;
            }
            return rom->data[((uint32_t)c->current_bank << 12) + a];
        }
        default:
            return rom->data[a & 0x0FFF];
    }
}

/* Fast inline cartridge peek: 99% of ROM fetches hit direct constant-cache load! */
static inline CALE_HD uint8_t cale_cart_peek(CAleState *s, const CAleRom *rom, uint16_t raw_addr) {
    uint16_t a = raw_addr & 0x0FFFu;
    uint8_t ct = rom->cart_type;
    if (ct == CALE_CART_4K) return rom->data[a];
    if (ct == CALE_CART_2K) return rom->data[a & 0x07FFu];
    if ((ct == CALE_CART_F8 || ct == CALE_CART_F8_SWAP) && a < 0x0FF8u) {
        return rom->data[((uint32_t)s->cart.current_bank << 12) + a];
    }
    if (ct == CALE_CART_F6 && a < 0x0FF6u) {
        return rom->data[((uint32_t)s->cart.current_bank << 12) + a];
    }
    return cale_cart_peek_slow(s, rom, raw_addr);
}

static CALE_NOINLINE CALE_HD void cale_cart_poke(CAleState *s, const CAleRom *rom, uint16_t raw_addr, uint8_t val) {
    uint16_t a = raw_addr & 0x0FFF;
    CAleCart *c = &s->cart;
    switch (rom->cart_type) {
        case CALE_CART_F8:
        case CALE_CART_F8_SWAP:
            if (a == 0x0FF8) c->current_bank = 0;
            else if (a == 0x0FF9) c->current_bank = 1;
            break;
        case CALE_CART_F8SC:
            if (a < 0x0080) c->ram[a] = val;
            else if (a == 0x0FF8) c->current_bank = 0;
            else if (a == 0x0FF9) c->current_bank = 1;
            break;
        case CALE_CART_F6:
            if (a >= 0x0FF6 && a <= 0x0FF9) c->current_bank = (uint8_t)(a - 0x0FF6);
            break;
        case CALE_CART_F6SC:
            if (a < 0x0080) c->ram[a] = val;
            else if (a >= 0x0FF6 && a <= 0x0FF9) c->current_bank = (uint8_t)(a - 0x0FF6);
            break;
        case CALE_CART_F4:
            if (a >= 0x0FF4 && a <= 0x0FFB) c->current_bank = (uint8_t)(a - 0x0FF4);
            break;
        case CALE_CART_F4SC:
            if (a < 0x0080) c->ram[a] = val;
            else if (a >= 0x0FF4 && a <= 0x0FFB) c->current_bank = (uint8_t)(a - 0x0FF4);
            break;
        case CALE_CART_E0:
            if (a >= 0x0FE0 && a <= 0x0FE7) c->e0_slices[0] = (uint8_t)(a & 7);
            else if (a >= 0x0FE8 && a <= 0x0FEF) c->e0_slices[1] = (uint8_t)(a & 7);
            else if (a >= 0x0FF0 && a <= 0x0FF7) c->e0_slices[2] = (uint8_t)(a & 7);
            break;
        case CALE_CART_FASC:
            if (a < 0x0100) c->ram[a] = val;
            else if (a >= 0x0FF8 && a <= 0x0FFA) c->current_bank = (uint8_t)(a - 0x0FF8);
            break;
        case CALE_CART_E7:
            if (a >= 0x0FE0 && a <= 0x0FE7) c->current_bank = (uint8_t)(a - 0x0FE0);
            else if (a >= 0x0FE8 && a <= 0x0FEB) c->e7_ram_bank = (uint8_t)(a - 0x0FE8);
            else if (a < 0x0400 && c->current_bank == 7) c->ram[a & (CALE_CART_RAM_MAX - 1)] = val;
            else if (a >= 0x0800 && a < 0x0900) c->ram[a & (CALE_CART_RAM_MAX - 1)] = val;
            break;
        case CALE_CART_CV:
            if (a >= 0x0400 && a < 0x0800) c->ram[a & (CALE_CART_RAM_MAX - 1)] = val;
            break;
        case CALE_CART_DPC: {
            CAleDpc *d = &c->dpc;
            if (a >= 0x0040 && a < 0x0080) {
                cale_dpc_clock_rng(d);
                uint32_t idx = a & 7u;
                uint32_t fn = (a >> 3) & 7u;
                if (fn == 0) {
                    d->tops[idx] = val;
                    d->flags[idx] = 0x00;
                } else if (fn == 1) {
                    d->bottoms[idx] = val;
                } else if (fn == 2) {
                    if (idx >= 5 && d->music_mode[idx - 5])
                        d->counters[idx] = (uint16_t)((d->counters[idx] & 0x0700) | d->tops[idx]);
                    else
                        d->counters[idx] = (uint16_t)((d->counters[idx] & 0x0700) | val);
                } else if (fn == 3) {
                    d->counters[idx] = (uint16_t)((((uint16_t)val & 0x07) << 8) | (d->counters[idx] & 0x00FF));
                    if (idx >= 5) d->music_mode[idx - 5] = (uint8_t)((val & 0x10) != 0);
                } else if (fn == 6) {
                    d->rng = 1;
                }
            } else if (a >= 0x0FC0) {
                cale_dpc_clock_rng(d);
                if (a == 0x0FF8) c->current_bank = 0;
                else if (a == 0x0FF9) c->current_bank = 1;
            }
            break;
        }
        default:
            break;
    }
}

/* ---------- Host-side MD5 & Stella cartridge auto-detection ---------- */
static inline void cale_md5_hex(const uint8_t *msg, size_t len, char out_hex[33]) {
    static const uint32_t k[64] = {
        0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
        0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
        0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
        0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
        0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
        0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
        0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
        0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391
    };
    static const uint32_t r[64] = {
        7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
        5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
        4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
        6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
    };
    uint32_t h0 = 0x67452301u, h1 = 0xefcdab89u, h2 = 0x98badcfeu, h3 = 0x10325476u;
    size_t new_len = (((len + 8u) / 64u) + 1u) * 64u;
    uint8_t block[64];
    uint64_t bit_len = (uint64_t)len * 8u;

    for (size_t off = 0; off < new_len; off += 64u) {
        for (size_t i = 0; i < 64u; i++) {
            size_t idx = off + i;
            if (idx < len) block[i] = msg[idx];
            else if (idx == len) block[i] = 0x80u;
            else if (idx >= new_len - 8u) block[i] = (uint8_t)((bit_len >> ((idx - (new_len - 8u)) * 8u)) & 0xFFu);
            else block[i] = 0;
        }
        uint32_t w[16];
        for (int i = 0; i < 16; i++) {
            w[i] = (uint32_t)block[i*4] | ((uint32_t)block[i*4+1] << 8) |
                   ((uint32_t)block[i*4+2] << 16) | ((uint32_t)block[i*4+3] << 24);
        }
        uint32_t a = h0, b = h1, c = h2, d = h3;
        for (int i = 0; i < 64; i++) {
            uint32_t f, g;
            if (i < 16)      { f = (b & c) | ((~b) & d); g = (uint32_t)i; }
            else if (i < 32) { f = (d & b) | ((~d) & c); g = (uint32_t)((5*i + 1) & 15); }
            else if (i < 48) { f = b ^ c ^ d;            g = (uint32_t)((3*i + 5) & 15); }
            else             { f = c ^ (b | (~d));       g = (uint32_t)((7*i) & 15); }
            uint32_t tmp = d;
            d = c; c = b;
            uint32_t x = a + f + k[i] + w[g];
            b = b + ((x << r[i]) | (x >> (32 - r[i])));
            a = tmp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d;
    }
    uint32_t dig[4] = {h0, h1, h2, h3};
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 4; i++) {
        for (int b = 0; b < 4; b++) {
            uint8_t byte = (uint8_t)((dig[i] >> (b * 8)) & 0xFFu);
            out_hex[(i*4 + b)*2]     = hex[byte >> 4];
            out_hex[(i*4 + b)*2 + 1] = hex[byte & 0xF];
        }
    }
    out_hex[32] = '\0';
}

static inline int cale_search_bytes(const uint8_t *img, uint32_t sz, const uint8_t *sig, uint32_t ssz, uint32_t minhits) {
    if (ssz > sz) return 0;
    uint32_t hits = 0;
    for (uint32_t i = 0; i < sz - ssz; i++) {
        uint32_t j = 0;
        for (; j < ssz; j++) if (img[i + j] != sig[j]) break;
        if (j == ssz) {
            hits++;
            if (hits >= minhits) return 1;
            i += ssz;
        }
    }
    return 0;
}

static inline int cale_is_sc(const uint8_t *img, uint32_t sz) {
    uint32_t banks = sz / 4096u;
    for (uint32_t b = 0; b < banks; b++) {
        uint8_t first = img[b * 4096u];
        for (uint32_t j = 0; j < 256u; j++) {
            if (img[b * 4096u + j] != first) return 0;
        }
    }
    return 1;
}

static inline uint8_t cale_autodetect_cart(const uint8_t *img, uint32_t sz, const char *md5) {
    if (strcmp(md5, "bc24440b59092559a1ec26055fd1270e") == 0 ||
        strcmp(md5, "75ee371ccfc4f43e7d9b8f24e1266b55") == 0) {
        return CALE_CART_F8_SWAP;
    }
    static const uint8_t sig_cv[2][3] = {{0x9D,0xFF,0xF3},{0x99,0x00,0xF4}};
    static const uint8_t sig_e0[6][3] = {
        {0x8D,0xE0,0x1F},{0x8D,0xE0,0x5F},{0x8D,0xE9,0xFF},
        {0xAD,0xE9,0xFF},{0xAD,0xED,0xFF},{0xAD,0xF3,0xBF}
    };
    static const uint8_t sig_3f[2] = {0x85, 0x3F};
    static const uint8_t sig_ua[3][3] = {{0x8D,0x40,0x02},{0xAD,0x40,0x02},{0xBD,0x1F,0x02}};
    static const uint8_t sig_fe[4][5] = {
        {0x20,0x00,0xD0,0xC6,0xC5},{0x20,0xC3,0xF8,0xA5,0x82},
        {0xD0,0xFB,0x20,0x73,0xFE},{0x20,0x00,0xF0,0x84,0xD6}
    };

    if (sz == 2048u || (sz == 4096u && memcmp(img, img + 2048, 2048) == 0)) {
        for (int i = 0; i < 2; i++) if (cale_search_bytes(img, sz, sig_cv[i], 3, 1)) return CALE_CART_CV;
        return CALE_CART_2K;
    }
    if (sz == 4096u) {
        for (int i = 0; i < 2; i++) if (cale_search_bytes(img, sz, sig_cv[i], 3, 1)) return CALE_CART_CV;
        return CALE_CART_4K;
    }
    if (sz == 8192u) {
        if (cale_is_sc(img, sz)) return CALE_CART_F8SC;
        if (memcmp(img, img + 4096, 4096) == 0) return CALE_CART_4K;
        for (int i = 0; i < 6; i++) if (cale_search_bytes(img, sz, sig_e0[i], 3, 1)) return CALE_CART_E0;
        if (cale_search_bytes(img, sz, sig_3f, 2, 2)) return CALE_CART_3F;
        for (int i = 0; i < 3; i++) if (cale_search_bytes(img, sz, sig_ua[i], 3, 1)) return CALE_CART_UA;
        for (int i = 0; i < 4; i++) if (cale_search_bytes(img, sz, sig_fe[i], 5, 1)) return CALE_CART_FE;
        return CALE_CART_F8;
    }
    if (sz == 10495u || sz == 10496u || sz == 10240u) return CALE_CART_DPC;
    if (sz == 12288u) return CALE_CART_FASC;
    if (sz == 16384u) {
        if (cale_is_sc(img, sz)) return CALE_CART_F6SC;
        uint8_t first = img[0x3800];
        int same = 1;
        for (uint32_t i = 0x3800; i < 0x3A00; i++) if (img[i] != first) { same = 0; break; }
        if (same) {
            int diff = 0;
            for (uint32_t i = 0x3800 - 32; i < 0x3800; i++) if (img[i] != first) diff++;
            for (uint32_t i = 0x3A00; i < 0x3A00 + 32; i++) if (img[i] != first) diff++;
            if (diff > 0) return CALE_CART_E7;
        }
        if (cale_search_bytes(img, sz, sig_3f, 2, 2)) return CALE_CART_3F;
        return CALE_CART_F6;
    }
    if (sz == 32768u) {
        if (cale_is_sc(img, sz)) return CALE_CART_F4SC;
        if (cale_search_bytes(img, sz, sig_3f, 2, 2)) return CALE_CART_3F;
        return CALE_CART_F4;
    }
    return CALE_CART_4K;
}

#endif /* CALE_CART_H */
