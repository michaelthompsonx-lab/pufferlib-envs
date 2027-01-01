#ifndef CBIO_ENV_H
#define CBIO_ENV_H

#include "cbio_types.h"

#ifdef CBIO_GPU_BUILD
#include <cuda_bf16.h>
#endif

// ============================================================================
// Pure-C / CUDA Bio RL Suite: 2D/3D HP Protein Folding & Eterna RNA Design
// ============================================================================

CBIO_HD void cbio_dir_delta(int dir, int* dx, int* dy, int* dz) {
    static const int8_t DX[6] = { 1, -1,  0,  0,  0,  0 };
    static const int8_t DY[6] = { 0,  0,  1, -1,  0,  0 };
    static const int8_t DZ[6] = { 0,  0,  0,  0,  1, -1 };
    *dx = DX[dir]; *dy = DY[dir]; *dz = DZ[dir];
}

CBIO_HD int cbio_occupied(const CBioState* s, int x, int y, int z) {
    for (int i = 0; i < s->cur; ++i) {
        if (s->pos_x[i] == x && s->pos_y[i] == y && s->pos_z[i] == z) return 1;
    }
    return 0;
}

// Watson-Crick + wobble RNA base-pair binding energy (A=1, U=2, G=3, C=4)
CBIO_HD int cbio_rna_pair_score(uint8_t b1, uint8_t b2) {
    if ((b1 == 3 && b2 == 4) || (b1 == 4 && b2 == 3)) return 3; // G-C strong triple H-bond
    if ((b1 == 1 && b2 == 2) || (b1 == 2 && b2 == 1)) return 2; // A-U Watson-Crick
    if ((b1 == 3 && b2 == 2) || (b1 == 2 && b2 == 3)) return 1; // G-U wobble
    return 0;
}

CBIO_HD uint32_t cbio_compute_legal(const CBioState* s) {
    if (s->active_scen >= CBIO_SCEN_RNA_HAIRPIN) {
        return 0x0Fu; // Bases A(0), U(1), G(2), C(3)
    }
    int ndirs = (s->active_scen == CBIO_SCEN_HP3D_FOLD) ? 6 : 4;
    if (s->cur == 0) return (1u << ndirs) - 1u;
    int px = s->pos_x[s->cur - 1], py = s->pos_y[s->cur - 1], pz = s->pos_z[s->cur - 1];
    uint32_t m = 0u;
    for (int d = 0; d < ndirs; ++d) {
        int dx, dy, dz; cbio_dir_delta(d, &dx, &dy, &dz);
        if (!cbio_occupied(s, px + dx, py + dy, pz + dz)) m |= (1u << d);
    }
    return m; // 0 means trapped self-avoiding walk!
}

CBIO_HD_NOINLINE void cbio_reset(CBioState* s, int scenario, uint32_t seed) {
    memset(s, 0, sizeof(CBioState));
    s->rng = seed ? seed : 0xB1000001u;
    s->scenario = (uint8_t)((scenario >= 0 && scenario <= CBIO_SCEN_ALL) ? scenario : CBIO_SCEN_HP2D_FOLD);
    s->active_scen = (s->scenario == CBIO_SCEN_ALL) ? (uint8_t)(cbio_xorshift32(&s->rng) & 3u) : s->scenario;

    if (s->active_scen == CBIO_SCEN_HP2D_FOLD || s->active_scen == CBIO_SCEN_HP3D_FOLD) {
        s->len = (s->active_scen == CBIO_SCEN_HP3D_FOLD) ? 24 : 20;
        // Classic Dill HP benchmark motif with procedural jitter
        static const uint8_t BASE_HP[24] = {1,0,1,0,0,1,1,0,1,0,0,1,0,1,1,0,0,1,0,1, 1,0,1,1};
        for (int i = 0; i < s->len; ++i) {
            uint8_t v = BASE_HP[i];
            if ((cbio_xorshift32(&s->rng) & 7u) == 0u) v ^= 1u;
            s->seq[i] = v;
        }
        // Fix first 2 residues at (0,0,0) and (1,0,0) to remove rotational symmetry
        s->pos_x[0] = 0; s->pos_y[0] = 0; s->pos_z[0] = 0;
        s->pos_x[1] = 1; s->pos_y[1] = 0; s->pos_z[1] = 0;
        s->cur = 2;
    } else if (s->active_scen == CBIO_SCEN_RNA_HAIRPIN) {
        // 20-nt Hairpin: 7-bp stem (0..6 paired with 19..13) + 6-nt apical loop (7..12)
        s->len = 20;
        for (int i = 0; i < 20; ++i) s->pos_x[i] = -1;
        int stem = 6 + (int)(cbio_xorshift32(&s->rng) & 1u); // 6 or 7 bp stem
        for (int i = 0; i < stem; ++i) {
            int j = s->len - 1 - i;
            s->pos_x[i] = (int8_t)j;
            s->pos_x[j] = (int8_t)i;
        }
        s->cur = 0;
    } else {
        // 24-nt Multi-Stem Eterna RNA (two hairpins: [0..11] + [12..23])
        s->len = 24;
        for (int i = 0; i < 24; ++i) s->pos_x[i] = -1;
        for (int i = 0; i < 4; ++i) {
            s->pos_x[i] = (int8_t)(11 - i); s->pos_x[11 - i] = (int8_t)i;
            s->pos_x[12 + i] = (int8_t)(23 - i); s->pos_x[23 - i] = (int8_t)(12 + i);
        }
        s->cur = 0;
    }
    s->legal_mask = cbio_compute_legal(s);
}

CBIO_HD_NOINLINE float cbio_step(CBioState* s, int action) {
    if (s->terminal) return 0.0f;
    int32_t r_milli = -5;

    if (s->active_scen <= CBIO_SCEN_HP3D_FOLD) {
        int ndirs = (s->active_scen == CBIO_SCEN_HP3D_FOLD) ? 6 : 4;
        if (action < 0 || action >= ndirs) action = 0;
        if (s->legal_mask == 0u) {
            // Trapped dead-end self-avoiding walk!
            s->terminal = 1; s->won = 0; r_milli -= 1500;
            s->ep_return_milli += r_milli;
            return (float)r_milli * 0.001f;
        }
        if (!((s->legal_mask >> action) & 1u)) {
            for (int d = 0; d < ndirs; ++d) if ((s->legal_mask >> d) & 1u) { action = d; break; }
        }
        int dx, dy, dz; cbio_dir_delta(action, &dx, &dy, &dz);
        int nx = s->pos_x[s->cur - 1] + dx;
        int ny = s->pos_y[s->cur - 1] + dy;
        int nz = s->pos_z[s->cur - 1] + dz;
        int idx = s->cur;
        s->pos_x[idx] = (int8_t)nx; s->pos_y[idx] = (int8_t)ny; s->pos_z[idx] = (int8_t)nz;

        // Count newly formed non-sequential H-H topological contacts!
        int new_contacts = 0;
        if (s->seq[idx] == 1) {
            for (int j = 0; j < idx - 1; ++j) {
                if (s->seq[j] == 1) {
                    int md = abs(nx - s->pos_x[j]) + abs(ny - s->pos_y[j]) + abs(nz - s->pos_z[j]);
                    if (md == 1) new_contacts++;
                }
            }
        }
        s->energy += (int16_t)new_contacts;
        r_milli += new_contacts * 500 + 25;
        s->score += (uint32_t)(new_contacts * 10);
        s->cur++;

        s->legal_mask = cbio_compute_legal(s);
        if (s->cur >= s->len) {
            s->terminal = 1;
            int target = (s->active_scen == CBIO_SCEN_HP3D_FOLD) ? 10 : 7;
            if (s->energy >= target) { s->won = 1; r_milli += 2000; }
        } else if (s->legal_mask == 0u) {
            s->terminal = 1; s->won = 0; r_milli -= 1500;
        }
    } else {
        // Eterna RNA Base Assignment (action 0..3 -> A=1, U=2, G=3, C=4)
        uint8_t base = (uint8_t)(1 + (action & 3));
        int idx = s->cur;
        s->seq[idx] = base;
        int partner = (int)s->pos_x[idx];
        if (partner >= 0 && partner < idx) {
            // Closing a base pair! Score Watson-Crick / GC stack energy
            int ps = cbio_rna_pair_score(s->seq[partner], base);
            if (ps > 0) {
                s->energy += (int16_t)ps;
                r_milli += ps * 350;
                s->score += (uint32_t)(ps * 10);
                // Adjacent stacking bonus (authentic Turner nearest-neighbor energy!)
                if (partner + 1 < idx - 1 && s->pos_x[idx - 1] == partner + 1 &&
                    cbio_rna_pair_score(s->seq[partner + 1], s->seq[idx - 1]) > 0) {
                    r_milli += 150;
                }
            } else {
                r_milli -= 400; // Mismatch disrupts target stem!
            }
        } else if (partner < 0) {
            // Loop nucleotide: Adenine/Uracil stabilizes apical loops (prevents misfolding!)
            if (base == 1 || base == 2) r_milli += 40;
        }
        s->cur++;
        if (s->cur >= s->len) {
            s->terminal = 1;
            // Verify ALL target base pairs are valid Watson-Crick/wobble!
            int valid_pairs = 0, total_pairs = 0;
            for (int i = 0; i < s->len; ++i) {
                int j = (int)s->pos_x[i];
                if (j > i) {
                    total_pairs++;
                    if (cbio_rna_pair_score(s->seq[i], s->seq[j]) > 0) valid_pairs++;
                }
            }
            if (valid_pairs == total_pairs && total_pairs > 0) {
                s->won = 1; r_milli += 2500; s->score += 50;
            }
        }
        s->legal_mask = cbio_compute_legal(s);
    }

    s->ep_return_milli += r_milli;
    return (float)r_milli * 0.001f;
}

// 160-float Bio folding / RNA observation
CBIO_HD_NOINLINE void cbio_write_obs_f32(const CBioState* s, float* out) {
    int k = 0;
    for (int i = 0; i < CBIO_MAX_LEN; ++i) out[k++] = (float)s->seq[i] / 4.0f;
    for (int i = 0; i < CBIO_MAX_LEN; ++i) out[k++] = (float)s->pos_x[i] / 24.0f;
    for (int i = 0; i < CBIO_MAX_LEN; ++i) out[k++] = (float)s->pos_y[i] / 24.0f;
    for (int i = 0; i < CBIO_MAX_LEN; ++i) out[k++] = (float)s->pos_z[i] / 24.0f;
    // 96 floats so far; add relative partner/prev features + legal mask (64 floats -> 160)
    int cur = s->cur < s->len ? s->cur : s->len - 1;
    out[k++] = (float)s->cur / (float)CBIO_MAX_LEN;
    out[k++] = (float)s->len / (float)CBIO_MAX_LEN;
    out[k++] = (float)s->energy / 20.0f;
    out[k++] = (float)s->score / 150.0f;
    for (int sc = 0; sc < 4; ++sc) out[k++] = (s->active_scen == sc) ? 1.0f : 0.0f;
    for (int a = 0; a < CBIO_NUM_ACTIONS; ++a) out[k++] = ((s->legal_mask >> a) & 1u) ? 1.0f : 0.0f;
    // Current RNA partner base one-hot (5 floats) + next 4 HP residues (4 floats)
    int p = (s->active_scen >= CBIO_SCEN_RNA_HAIRPIN) ? (int)s->pos_x[cur] : -1;
    uint8_t pb = (p >= 0 && p < s->cur) ? s->seq[p] : 0;
    for (int b = 0; b <= 4; ++b) out[k++] = (pb == b) ? 1.0f : 0.0f;
    for (int o = 0; o < 4; ++o) out[k++] = (cur + o < s->len) ? (float)s->seq[cur + o] : -1.0f;
    while (k < CBIO_OBS_SIZE) out[k++] = 0.0f;
}

#ifdef CBIO_GPU_BUILD
CBIO_HD void cbio_write_obs_bf16(const CBioState* s, __nv_bfloat16* out) {
    float tmp[CBIO_OBS_SIZE];
    cbio_write_obs_f32(s, tmp);
    for (int i = 0; i < CBIO_OBS_SIZE; ++i) out[i] = __float2bfloat16(tmp[i]);
}
#endif

#endif // CBIO_ENV_H
