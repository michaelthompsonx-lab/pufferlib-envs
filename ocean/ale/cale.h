#ifndef CALE_H
#define CALE_H

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "cale_types.h"
#include "cale_pia.h"
#include "cale_cart.h"
#include "cale_tia.h"
#include "cale_cpu.h"
#include "cale_games.h"

/* Standard Atari 2600 NTSC 128-entry RGB palette (indexed by color >> 1). */
static const uint32_t CALE_NTSC_PALETTE[128] = {
    0x000000,0x404040,0x6C6C6C,0x909090,0xB0B0B0,0xC8C8C8,0xDCDCDC,0xECECEC,
    0x444400,0x646410,0x848424,0xA0A034,0xB8B840,0xD0D050,0xE8E85C,0xFCFC68,
    0x702800,0x844414,0x985C28,0xAC783C,0xBC8C4C,0xCCA05C,0xDCB468,0xECC878,
    0x841800,0x983418,0xAC5030,0xC06848,0xD0805C,0xE09470,0xECA880,0xFCBC94,
    0x880000,0x9C2020,0xB03C3C,0xC05858,0xD07070,0xE08888,0xECA0A0,0xFCB4B4,
    0x78005C,0x8C2074,0xA03C88,0xB0589C,0xC070B0,0xD084C0,0xDC9CD0,0xECB0E0,
    0x480078,0x602090,0x783CA4,0x8C58B8,0xA070CC,0xB484DC,0xC49CEC,0xD4B0FC,
    0x140084,0x302098,0x4C3CAC,0x6858C0,0x7C70D0,0x9488E0,0xA8A0EC,0xBCB4FC,
    0x000088,0x1C209C,0x3840B0,0x505CC0,0x6874D0,0x7C8CE0,0x90A4EC,0xA4B8FC,
    0x00187C,0x1C3890,0x3854A8,0x5070BC,0x6888CC,0x7C9CDC,0x90B4EC,0xA4C8FC,
    0x002C5C,0x1C4C78,0x386890,0x5084AC,0x689CC0,0x7CB4D4,0x90CCE8,0xA4E0FC,
    0x003C2C,0x1C5C48,0x387C64,0x509C80,0x68B494,0x7CD0AC,0x90E4C0,0xA4FCD4,
    0x003C00,0x205C20,0x407C40,0x5C9C5C,0x74B474,0x8CD08C,0xA4E4A4,0xB8FCB8,
    0x143800,0x345C1C,0x507C38,0x6C9850,0x84B468,0x9CCC7C,0xB4E490,0xC8FCA4,
    0x2C3000,0x4C501C,0x687034,0x848C4C,0x9CA864,0xB4C078,0xCCD488,0xE0EC9C,
    0x442800,0x644818,0x846830,0xA08444,0xB89C58,0xD0B46C,0xE8CC7C,0xFCE08C
};

static inline CALE_HD void cale_input_reset_keys(CAleState *s) {
    s->input.joy0_bits = 0;
    s->input.joy1_bits = 0;
    s->input.pad_fire = 0;
    s->input.console_reset = 0;
    s->input.console_select = 0;
}

static inline CALE_HD void cale_set_paddles(CAleState *s, int32_t left, int32_t right) {
    s->left_paddle = left;
    s->right_paddle = right;
    s->input.paddle_res[0] = left;
    s->input.paddle_res[1] = right;
}

static inline CALE_HD void cale_reset_paddles(CAleState *s) {
    int32_t def = (s->paddle_min + s->paddle_max) / 2;
    cale_set_paddles(s, def, def);
    s->input.paddle_res[2] = 0;
    s->input.paddle_res[3] = 0;
}

static inline CALE_HD void cale_apply_action_paddles(CAleState *s, int act_a, int act_b) {
    cale_input_reset_keys(s);
    int32_t da = 0, db = 0;
    switch (act_a) {
        case CALE_ACT_RIGHT: case CALE_ACT_RIGHTFIRE:
        case CALE_ACT_UPRIGHT: case CALE_ACT_DOWNRIGHT:
        case CALE_ACT_UPRIGHTFIRE: case CALE_ACT_DOWNRIGHTFIRE:
            da = -CALE_PADDLE_DELTA;
            break;
        case CALE_ACT_LEFT: case CALE_ACT_LEFTFIRE:
        case CALE_ACT_UPLEFT: case CALE_ACT_DOWNLEFT:
        case CALE_ACT_UPLEFTFIRE: case CALE_ACT_DOWNLEFTFIRE:
            da = CALE_PADDLE_DELTA;
            break;
        default: break;
    }
    int32_t lp = s->left_paddle + da;
    if (lp < s->paddle_min) lp = s->paddle_min;
    if (lp > s->paddle_max) lp = s->paddle_max;
    int32_t rp = s->right_paddle + db;
    if (rp < s->paddle_min) rp = s->paddle_min;
    if (rp > s->paddle_max) rp = s->paddle_max;
    cale_set_paddles(s, lp, rp);

    if (act_a == CALE_ACT_RESET || act_b == CALE_ACT_RESET) {
        s->input.console_reset = 1;
    }
    switch (act_a) {
        case CALE_ACT_FIRE: case CALE_ACT_UPFIRE: case CALE_ACT_RIGHTFIRE:
        case CALE_ACT_LEFTFIRE: case CALE_ACT_DOWNFIRE: case CALE_ACT_UPRIGHTFIRE:
        case CALE_ACT_UPLEFTFIRE: case CALE_ACT_DOWNRIGHTFIRE: case CALE_ACT_DOWNLEFTFIRE:
            s->input.pad_fire |= 0x01u;
            break;
        default: break;
    }
}

static inline CALE_HD void cale_apply_difficulty(CAleState *s) {
    if (s->difficulty & 1) s->input.switches |= 0x40u; else s->input.switches &= (uint8_t)~0x40u;
    if (s->difficulty & 2) s->input.switches |= 0x80u; else s->input.switches &= (uint8_t)~0x80u;
}

static inline CALE_HD void cale_apply_action_joysticks(CAleState *s, int act_a, int act_b) {
    cale_input_reset_keys(s);
    cale_apply_difficulty(s);
    uint8_t j0 = 0;
    switch (act_a) {
        case CALE_ACT_NOOP:          break;
        case CALE_ACT_FIRE:          j0 = 0x10; break;
        case CALE_ACT_UP:            j0 = 0x01; break;
        case CALE_ACT_RIGHT:         j0 = 0x08; break;
        case CALE_ACT_LEFT:          j0 = 0x04; break;
        case CALE_ACT_DOWN:          j0 = 0x02; break;
        case CALE_ACT_UPRIGHT:       j0 = 0x09; break;
        case CALE_ACT_UPLEFT:        j0 = 0x05; break;
        case CALE_ACT_DOWNRIGHT:     j0 = 0x0A; break;
        case CALE_ACT_DOWNLEFT:      j0 = 0x06; break;
        case CALE_ACT_UPFIRE:        j0 = 0x11; break;
        case CALE_ACT_RIGHTFIRE:     j0 = 0x18; break;
        case CALE_ACT_LEFTFIRE:      j0 = 0x14; break;
        case CALE_ACT_DOWNFIRE:      j0 = 0x12; break;
        case CALE_ACT_UPRIGHTFIRE:   j0 = 0x19; break;
        case CALE_ACT_UPLEFTFIRE:    j0 = 0x15; break;
        case CALE_ACT_DOWNRIGHTFIRE: j0 = 0x1A; break;
        case CALE_ACT_DOWNLEFTFIRE:  j0 = 0x16; break;
        case CALE_ACT_RESET:         s->input.console_reset = 1; break;
        default: break;
    }
    s->input.joy0_bits = j0;
    if (act_b == CALE_ACT_RESET) s->input.console_reset = 1;
}

static inline CALE_HD void cale_emulate(CAleState *s, const CAleRom *rom, int act_a, int num_steps, uint8_t *fb) {
    if (rom->use_paddles) {
        for (int t = 0; t < num_steps; t++) {
            cale_apply_action_paddles(s, act_a, CALE_ACT_B_NOOP);
            cale_tia_update(s, rom, (t == num_steps - 1) ? fb : NULL);
            cale_game_step(s, rom);
        }
    } else {
        cale_apply_action_joysticks(s, act_a, CALE_ACT_B_NOOP);
        for (int t = 0; t < num_steps; t++) {
            cale_tia_update(s, rom, (t == num_steps - 1) ? fb : NULL);
            cale_game_step(s, rom);
        }
    }
}

static inline CALE_HD void cale_system_reset(CAleState *s, const CAleRom *rom) {
    s->sys_cycles = 0;
    s->data_bus_state = 0;
    cale_pia_reset(s);
    cale_tia_reset(s, rom);
    cale_cart_reset(s, rom);
    cale_cpu_reset(s, rom);
}

static inline CALE_HD void cale_press_select(CAleState *s, const CAleRom *rom, int num_steps) {
    cale_input_reset_keys(s);
    s->input.console_select = 1;
    for (int t = 0; t < num_steps; t++) {
        cale_tia_update(s, rom, NULL);
    }
    cale_emulate(s, rom, CALE_ACT_NOOP, 1, NULL);
    s->frame_number++;
    s->episode_frame_number++;
}

static inline CALE_HD void cale_soft_reset(CAleState *s, const CAleRom *rom) {
    cale_emulate(s, rom, CALE_ACT_RESET, 4, NULL);
    s->player_a_action = CALE_ACT_NOOP;
    s->player_b_action = CALE_ACT_B_NOOP;
}

/* Exact match to StellaEnvironment::reset() */
static CALE_NOINLINE CALE_HD void cale_reset(CAleState *s, const CAleRom *rom) {
    s->episode_frame_number = 0;
    cale_reset_paddles(s);
    cale_system_reset(s, rom);
    cale_emulate(s, rom, CALE_ACT_NOOP, 60, NULL);
    cale_soft_reset(s, rom);
    cale_game_reset(s, rom);
    /* Apply default mode 0 (which may pressSelect/softReset on some games), then softReset */
    cale_game_set_default_mode(s, rom);
    cale_soft_reset(s, rom);

    /* Apply game-specific starting actions */
    if (rom->start_noop_prefix > 0) {
        cale_emulate(s, rom, CALE_ACT_NOOP, (int)rom->start_noop_prefix, NULL);
    }
    for (int i = 0; i < rom->num_start_acts; i++) {
        cale_emulate(s, rom, (int)rom->start_acts[i], 1, NULL);
    }
    s->max_lives = cale_game_lives(s, rom);
}

static inline CALE_HD void cale_init(CAleState *s, const CAleRom *rom, uint32_t seed) {
    memset(s, 0, sizeof(*s));
    cale_rng_seed(s, seed);
    s->paddle_min = CALE_PADDLE_MIN;
    s->paddle_max = rom->default_paddle_max ? rom->default_paddle_max : CALE_PADDLE_MAX;
    s->input.switches = rom->init_switches;
    cale_pia_init_ram(s);
    cale_cart_init(s, rom);
    cale_reset(s, rom);
}

static inline CALE_HD int cale_is_terminal(const CAleState *s, const CAleRom *rom,
        int max_episode_frames, int episodic_life) {
    if (s->game.terminal) return 1;
    if (max_episode_frames > 0 && s->episode_frame_number >= max_episode_frames) return 1;
    if (episodic_life && cale_game_lives(s, rom) < s->max_lives) return 1;
    return 0;
}

/* Step the environment with ALE frameskip and optional sticky actions.
 * Pass fb == NULL for fast headless RAM-only stepping, or a 160*height uint8_t buffer to render the last frame.
 */
static inline CALE_HD int32_t cale_act(CAleState *s, const CAleRom *rom,
        int action, int frameskip, float repeat_action_prob,
        int max_episode_frames, int episodic_life,
        int *out_terminal, uint8_t *fb) {
    if (frameskip < 1) frameskip = 1;
    int32_t sum_reward = 0;

    uint32_t repeat_thresh = (repeat_action_prob <= 0.0f) ? 0u :
                             (repeat_action_prob >= 1.0f ? 0xFFFFFFFFu :
                              (uint32_t)(repeat_action_prob * 4294967296.0f));
    for (int i = 0; i < frameskip; i++) {
        if (repeat_thresh == 0u || cale_rng_next(s) >= repeat_thresh) {
            s->player_a_action = (uint8_t)action;
        }
        if (cale_is_terminal(s, rom, max_episode_frames, episodic_life)) {
            continue;
        }
        int act = (int)s->player_a_action;
        if (act < 0 || act >= CALE_NUM_ACTIONS) act = CALE_ACT_NOOP;
        uint8_t *frame_fb = (i == frameskip - 1) ? fb : NULL;
        cale_emulate(s, rom, act, 1, frame_fb);
        s->frame_number++;
        s->episode_frame_number++;
        sum_reward += s->game.reward;
    }

    if (out_terminal) {
        *out_terminal = cale_is_terminal(s, rom, max_episode_frames, episodic_life);
    }
    return sum_reward;
}

/* Extract normalized [0, 1] float RAM observation (128 floats). */
static inline CALE_HD void cale_get_ram_f32(const CAleState *s, float *out_128) {
    const float inv = 1.0f / 255.0f;
    for (int i = 0; i < CALE_RAM_SIZE; i++) {
        out_128[i] = (float)s->pia.ram[i] * inv;
    }
}

/* Host-side ROM loading (from memory or .bin file) with Stella PAL/NTSC auto-detect. */
static inline int cale_load_rom_mem(CAleRom *rom, const uint8_t *data, size_t size, const char *fallback_name) {
    if (!rom || !data || size == 0 || size > CALE_MAX_ROM_SIZE) return -1;
    cale_tia_init_tables();
    memset(rom, 0, sizeof(*rom));
    memcpy(rom->data, data, size);
    rom->size = (uint32_t)size;
    if (fallback_name) {
        strncpy(rom->name, fallback_name, sizeof(rom->name) - 1);
    }
    cale_md5_hex(data, size, rom->md5);
    rom->cart_type = cale_autodetect_cart(rom->data, rom->size, rom->md5);
    cale_apply_rom_metadata(rom);

    /* Stella Console auto-detect NTSC vs PAL (only when not forced PAL) */
    if (!rom->is_pal) {
        CAleState tmp;
        memset(&tmp, 0, sizeof(tmp));
        cale_rng_seed(&tmp, 12345u);
        tmp.input.switches = rom->init_switches;
        cale_pia_init_ram(&tmp);
        cale_cart_init(&tmp, rom);
        cale_system_reset(&tmp, rom);
        int pal_count = 0;
        for (int i = 0; i < 60; i++) {
            cale_tia_update(&tmp, rom, NULL);
            if (i >= 30 && tmp.tia.current_scanline > 285) pal_count++;
        }
        if (pal_count >= 15) {
            rom->is_pal = 1;
            if (rom->height == 210) rom->height = 250;
        }
    }
    return 0;
}

static inline int cale_load_rom_file(CAleRom *rom, const char *path) {
    if (!rom || !path) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return -1; }
    long sz = ftell(f);
    if (sz <= 0 || sz > CALE_MAX_ROM_SIZE) { fclose(f); return -1; }
    rewind(f);
    uint8_t buf[CALE_MAX_ROM_SIZE];
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { fclose(f); return -1; }
    fclose(f);
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    return cale_load_rom_mem(rom, buf, (size_t)sz, base);
}

/* Resolve a ROM name like "breakout" or explicit path using ALE_ROM_DIR and standard search dirs. */
static inline int cale_resolve_and_load_rom(CAleRom *rom, const char *rom_spec) {
    if (!rom || !rom_spec || !rom_spec[0]) return -1;
    /* Try direct path first */
    if (cale_load_rom_file(rom, rom_spec) == 0) return 0;

    char buf[1024];
    const char *env_dir = getenv("ALE_ROM_DIR");
    const char *dirs[] = {
        env_dir,
        "/mnt/storage/c_ale/roms",
        "/mnt/storage/PufferLib-5.0-clean/resources/atari_roms",
        "/mnt/storage/Max/resources/atari_roms",
        "./roms",
        "resources/atari_roms"
    };
    for (int i = 0; i < (int)(sizeof(dirs) / sizeof(dirs[0])); i++) {
        if (!dirs[i] || !dirs[i][0]) continue;
        snprintf(buf, sizeof(buf), "%s/%s.bin", dirs[i], rom_spec);
        if (cale_load_rom_file(rom, buf) == 0) return 0;
        snprintf(buf, sizeof(buf), "%s/%s", dirs[i], rom_spec);
        if (cale_load_rom_file(rom, buf) == 0) return 0;
    }
    return -1;
}

#endif /* CALE_H */
