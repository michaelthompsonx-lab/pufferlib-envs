#ifndef CBIO_TYPES_H
#define CBIO_TYPES_H

#include <stdint.h>
#include <string.h>

#ifdef __CUDACC__
#define CBIO_HD __host__ __device__ static inline
#define CBIO_HD_NOINLINE __host__ __device__ __noinline__ static
#else
#define CBIO_HD static inline
#define CBIO_HD_NOINLINE static inline
#endif

// Bio RL Suite: 2D/3D HP Protein Lattice Folding & Eterna RNA Secondary-Structure Design
//   - HP Protein Folding: Dill's Hydrophobic-Polar (HP) self-avoiding lattice walk (2D 4-dir / 3D 6-dir)
//     maximizing non-sequential H-H topological contacts (exact native energy!)
//   - Eterna RNA Design: 24-nt sequence design (A, U, G, C) matching target dot-bracket hairpin/bulge
//     secondary structures with authentic Watson-Crick (GC=-3, AU=-2) & wobble (GU=-1) stack energies!
#define CBIO_MAX_LEN     24
#define CBIO_OBS_SIZE    160
#define CBIO_NUM_ACTIONS 6   // HP2D: 0..3 (N/E/S/W), HP3D: 0..5 (±X/±Y/±Z), RNA: 0..3 (A/U/G/C)
#define CBIO_MAX_STEPS   24

enum CBioScenario {
    CBIO_SCEN_HP2D_FOLD   = 0, // 20-residue 2D HP protein folding
    CBIO_SCEN_HP3D_FOLD   = 1, // 24-residue 3D cubic-lattice HP protein folding
    CBIO_SCEN_RNA_HAIRPIN = 2, // 20-nt Eterna RNA hairpin & stem-loop design
    CBIO_SCEN_RNA_MULTI   = 3, // 24-nt multi-stem Eterna RNA secondary-structure design
    CBIO_SCEN_ALL         = 4
};

// Full Per-Environment Bio Folding/RNA POD State (208 bytes exact, 16-byte aligned!)
typedef struct CBioState {
    uint8_t  seq[CBIO_MAX_LEN];     // 24B HP sequence (0=P,1=H) or RNA assigned base (0=unset,1=A,2=U,3=G,4=C)
    int8_t   pos_x[CBIO_MAX_LEN];   // 24B Lattice X coords (or RNA pair_partner[i], -1 if unpaired)
    int8_t   pos_y[CBIO_MAX_LEN];   // 24B Lattice Y coords
    int8_t   pos_z[CBIO_MAX_LEN];   // 24B Lattice Z coords
    uint32_t legal_mask;            // 4B  6-bit exact self-avoiding / base legal mask
    uint32_t rng;                   // 4B
    uint32_t score;                 // 4B
    int32_t  ep_return_milli;       // 4B
    int16_t  energy;                // 2B  Native contacts (HP) or negative free-energy proxy (RNA)
    uint8_t  len;                   // 1B  Chain length (20 or 24)
    uint8_t  cur;                   // 1B  Current residue/nucleotide index
    uint8_t  scenario;              // 1B
    uint8_t  active_scen;           // 1B
    uint8_t  terminal;              // 1B
    uint8_t  won;                   // 1B
    uint8_t  pad[88];               // 96+16+8+88 = 208 bytes exact (13 * 16)!
} CBioState;

CBIO_HD uint32_t cbio_xorshift32(uint32_t* s) {
    uint32_t x = *s;
    if (x == 0u) x = 0x9e3779b9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static inline int cbio_scen_from_name(const char* name) {
    if (!name || !name[0]) return CBIO_SCEN_HP2D_FOLD;
    if (strcmp(name, "hp2d_fold") == 0 || strcmp(name, "hp2d") == 0) return CBIO_SCEN_HP2D_FOLD;
    if (strcmp(name, "hp3d_fold") == 0 || strcmp(name, "hp3d") == 0) return CBIO_SCEN_HP3D_FOLD;
    if (strcmp(name, "rna_hairpin") == 0 || strcmp(name, "rna") == 0) return CBIO_SCEN_RNA_HAIRPIN;
    if (strcmp(name, "rna_multi") == 0 || strcmp(name, "multi") == 0) return CBIO_SCEN_RNA_MULTI;
    if (strcmp(name, "all") == 0) return CBIO_SCEN_ALL;
    return CBIO_SCEN_HP2D_FOLD;
}

#endif // CBIO_TYPES_H
