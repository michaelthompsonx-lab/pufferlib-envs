#ifndef CALE_GAMES_H
#define CALE_GAMES_H

#include "cale_types.h"

/* Forward declarations from cale.h needed by game setMode(0) hooks */
static inline CALE_HD void cale_press_select(CAleState *s, const CAleRom *rom, int num_steps);
static inline CALE_HD void cale_soft_reset(CAleState *s, const CAleRom *rom);
static inline CALE_HD void cale_emulate(CAleState *s, const CAleRom *rom, int act_a, int num_steps, uint8_t *fb);

static inline CALE_HD int32_t cale_imax(int32_t a, int32_t b) { return a > b ? a : b; }
static inline CALE_HD int32_t cale_imin(int32_t a, int32_t b) { return a < b ? a : b; }
static inline CALE_HD int32_t cale_iabs(int32_t a) { return a < 0 ? -a : a; }

static inline CALE_HD int32_t cale_ram(const CAleState *s, int offset) {
    return (int32_t)s->pia.ram[offset & 0x7F];
}

static inline CALE_HD int32_t cale_dec1(const CAleState *s, int idx) {
    int32_t v = cale_ram(s, idx);
    return 10 * (v >> 4) + (v & 0xF);
}

static inline CALE_HD int32_t cale_dec2(const CAleState *s, int lo, int hi) {
    int32_t lv = cale_ram(s, lo);
    int32_t score = 10 * (lv >> 4) + (lv & 0xF);
    if (hi < 0) return score;
    int32_t hv = cale_ram(s, hi);
    score += 1000 * (hv >> 4) + 100 * (hv & 0xF);
    return score;
}

static inline CALE_HD int32_t cale_dec3(const CAleState *s, int lo, int mid, int hi) {
    int32_t score = cale_dec2(s, lo, mid);
    int32_t hv = cale_ram(s, hi);
    score += 100000 * (hv >> 4) + 10000 * (hv & 0xF);
    return score;
}

static inline CALE_HD int32_t cale_rr_digit(int32_t v) {
    return (v >= 0 && v <= 72 && (v & 7) == 0) ? (v >> 3) : 0;
}

static inline CALE_HD int32_t cale_rr_lives(int32_t b) {
    return b == 0x58 ? 4 : (b == 0x59 ? 1 : (b / 8 + 1));
}

static inline CALE_HD int32_t cale_alien_digit(const CAleState *s, int addr) {
    int32_t b = cale_ram(s, addr);
    return b == 0x80 ? 0 : (b >> 3);
}

static inline CALE_HD void cale_dd_down(CAleState *s, const CAleRom *rom) {
    int32_t prev = cale_ram(s, 0xB0);
    for (int guard = 0; guard < 128 && prev == cale_ram(s, 0xB0); guard++) {
        cale_emulate(s, rom, CALE_ACT_DOWN, 4, NULL);
        cale_emulate(s, rom, CALE_ACT_NOOP, 4, NULL);
    }
}

static inline CALE_HD void cale_dd_deact(CAleState *s, const CAleRom *rom, unsigned int bit) {
    for (int guard = 0; guard < 128 && (cale_ram(s, 0x80) & (int32_t)bit) == (int32_t)bit; guard++) {
        cale_emulate(s, rom, CALE_ACT_LEFT, 4, NULL);
        cale_emulate(s, rom, CALE_ACT_NOOP, 4, NULL);
    }
}

typedef struct CAleHwOverride {
    const char *md5;
    uint8_t left_ctrl, right_ctrl, swap_ports, swap_paddles;
    uint8_t is_pal, ystart, allow_hmove_blanks, init_switches;
    uint16_t height;
} CAleHwOverride;

static const CAleHwOverride CALE_HW_OVERRIDES[] = {
    {"4b27f5397c442d25f0c418ccdacf1926", 0, 0, 0, 0, 0, 34, 1, 0x3F, 210}, /* adventure.bin */
    {"acb7750b4d0c4bd34969802a7deb2990", 0, 0, 0, 0, 0, 34, 1, 0xFF, 210}, /* amidar.bin */
    {"ccbd36746ed4525821a8083b0d6d2c2c", 0, 0, 0, 0, 0, 34, 0, 0x3F, 210}, /* asteroids.bin */
    {"8556b42aa05f94bc29ff39c39b11bff4", 1, 0, 0, 0, 0, 34, 1, 0x3F, 210}, /* backgammon.bin */
    {"41f252a66c6301f1e8ab3612c19bc5d4", 0, 0, 0, 0, 0, 34, 0, 0x3F, 210}, /* battle_zone.bin */
    {"0a981c03204ac2b278ba392674682560", 1, 0, 0, 0, 0, 34, 1, 0x3F, 210}, /* blackjack.bin */
    {"f34f08e5eb96e500e851a80be3277a56", 1, 0, 0, 0, 0, 34, 1, 0x3F, 210}, /* breakout.bin */
    {"028024fb8e5e5f18ea586652f9799c96", 0, 0, 0, 0, 0, 26, 1, 0x3F, 214}, /* carnival.bin */
    {"b816296311019ab69a21cb9e9e235d12", 1, 0, 0, 0, 0, 34, 1, 0x3F, 210}, /* casino.bin */
    {"0ef64cdbecccb7049752a3de0b7ade14", 0, 0, 0, 0, 0, 39, 1, 0x3F, 256}, /* combat.bin */
    {"106855474c69d08c8ffa308d47337269", 0, 0, 0, 0, 0, 34, 0, 0x3F, 210}, /* darkchambers.bin */
    {"718ae62c70af4e5fd8e932fee216948a", 0, 0, 0, 0, 0, 34, 1, 0x3F, 230}, /* journey_escape.bin */
    {"5428cdfada281c569c74c7308c7f2c26", 1, 0, 0, 0, 0, 34, 1, 0x3F, 210}, /* kaboom.bin */
    {"ed2218b3075d15eaa34e3356025ccca3", 0, 0, 0, 0, 1, 34, 1, 0x3F, 250}, /* maze_craze.bin */
    {"87e79cd41ce136fd4f72cc6e2c161bee", 0, 0, 0, 0, 0, 34, 0, 0x3F, 210}, /* ms_pacman.bin */
    {"60e0ea3cbe0913d39803477945e9e5ec", 1, 1, 0, 1, 0, 34, 1, 0x3F, 210}, /* pong.bin */
    {"4799a40b6e889370b7ee55c17ba65141", 0, 0, 0, 0, 0, 26, 1, 0x3F, 220}, /* pooyan.bin */
    {"484b0076816a104875e00467d431c2d2", 0, 0, 0, 0, 0, 40, 1, 0x3F, 210}, /* qbert.bin */
    {"4d7517ae69f95cfbc053be01312b7dba", 0, 0, 1, 0, 0, 34, 1, 0x3F, 210}, /* surround.bin */
    {"a499d720e7ee35c62424de882a3351b6", 0, 0, 0, 0, 0, 30, 1, 0x3F, 210}, /* up_n_down.bin */
    {"cbe5a166550a8129a5e6d374901dffad", 1, 1, 0, 0, 0, 34, 1, 0x3F, 210}, /* warlords.bin */
    {"7e8aa18bc9502eb57daaf5e7c1e94da7", 0, 0, 1, 0, 0, 34, 1, 0x3F, 210}, /* wizard_of_wor.bin */
    {NULL, 0, 0, 0, 0, 0, 34, 1, 0x3F, 210}
};

typedef struct CAleGameMeta {
    uint16_t    game_id;
    const char *rom_name;
    const char *md5;
    uint32_t    minimal_mask;
    uint8_t     num_start_acts;
    uint8_t     start_acts[24];
    uint16_t    start_noop_prefix;
    int32_t     default_paddle_max;
} CAleGameMeta;

static const CAleGameMeta CALE_GAME_META[] = {
    {0, "generic", "", 0x3FFFFu, 0, {0}},
    {1, "breakout", "f34f08e5eb96e500e851a80be3277a56", 0x0001Bu, 0, {0}},
    {2, "pong", "60e0ea3cbe0913d39803477945e9e5ec", 0x0181Bu, 0, {0}},
    {3, "space_invaders", "72ffbef6504b75e69ee1045af9075f66", 0x0181Bu, 0, {0}},
    {4, "seaquest", "240bfbac5163af4df5ae713985386f92", 0x3FFFFu, 0, {0}},
    {5, "montezuma_revenge", "3347a6dd59049b15a38394aa2dafa585", 0x3FFFFu, 0, {0}},
    {6, "ms_pacman", "87e79cd41ce136fd4f72cc6e2c161bee", 0x003FDu, 0, {0}},
    {7, "freeway", "8e0ab801b1705a740b476b7f588c6d16", 0x00025u, 0, {0}},
    {8, "enduro", "94b92a882f6dbaa6993a46e2dcc58402", 0x01B3Bu, 1, {1}},
    {9, "qbert", "484b0076816a104875e00467d431c2d2", 0x0003Fu, 0, {0}},
    {10, "beam_rider", "79ab4123a83dc11d468fb2108ea09e2e", 0x018DFu, 1, {3}},
    {11, "asterix", "89a68746eff7f266bbf08de2483abe55", 0x003FDu, 1, {1}},
    {12, "asteroids", "ccbd36746ed4525821a8083b0d6d2c2c", 0x0FCFFu, 0, {0}},
    {13, "atlantis", "9ad36e699ef6f45d9eb6c4cf90475c9f", 0x01803u, 0, {0}},
    {14, "alien", "f1a0a23e6464d954e3a9579c4ccd01c8", 0x3FFFFu, 0, {0}},
    {15, "amidar", "acb7750b4d0c4bd34969802a7deb2990", 0x03C3Fu, 0, {0}},
    {16, "assault", "de78b3a064d374390ac0710f95edde92", 0x0181Fu, 0, {0}},
    {17, "bank_heist", "00ce0bdd43aed84a983bef38fe7f5ee3", 0x3FFFFu, 0, {0}},
    {18, "battle_zone", "41f252a66c6301f1e8ab3612c19bc5d4", 0x3FFFFu, 0, {0}},
    {19, "berzerk", "136f75c4dd02c29283752b7e5799f978", 0x3FFFFu, 0, {0}},
    {20, "bowling", "c9b7afad3bfd922e006a6bfc1d4f3fe7", 0x02427u, 0, {0}},
    {21, "boxing", "c3ef5c4653212088eda54dc91d787870", 0x3FFFFu, 0, {0}},
    {22, "centipede", "91c2098e88a6b13f977af8c003e0bca5", 0x3FFFFu, 0, {0}},
    {23, "chopper_command", "c1cb228470a87beb5f36e90ac745da26", 0x3FFFFu, 0, {0}},
    {24, "crazy_climber", "55ef7b65066428367844342ed59f956c", 0x003FDu, 0, {0}},
    {25, "defender", "0f643c34e40e3f1daafd9c524d3ffe64", 0x3FFFFu, 0, {0}},
    {26, "demon_attack", "f0e0addc07971561ab80d9abe1b8d333", 0x0181Bu, 0, {0}},
    {27, "double_dunk", "368d88a6c071caba60b4f778615aae94", 0x3FFFFu, 1, {10}},
    {28, "fishing_derby", "b8865f05676e64f3bec72b9defdacfa7", 0x3FFFFu, 0, {0}},
    {29, "frostbite", "4ca73eb959299471788f0b685c3ba0b5", 0x3FFFFu, 0, {0}},
    {30, "gopher", "c16c79aad6272baffb8aae9a7fff0864", 0x01C1Fu, 1, {1}},
    {31, "gravitar", "8ac18076d01a6b63acf6e2cab4968940", 0x3FFFFu, 16, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}},
    {32, "hero", "fca4a5be1251927027f2c24774a02160", 0x3FFFFu, 0, {0}},
    {33, "ice_hockey", "a4c08c4994eb9d24fb78be1793e82e26", 0x3FFFFu, 0, {0}},
    {34, "jamesbond", "e51030251e440cffaab1ac63438b44ae", 0x3FFFFu, 0, {0}},
    {35, "kangaroo", "4326edb70ff20d0ee5ba58fa5cb09d60", 0x3FFFFu, 0, {0}},
    {36, "krull", "4baada22435320d185c95b7dd2bcdb24", 0x3FFFFu, 0, {0}},
    {37, "kung_fu_master", "5b92a93b23523ff16e2789b820e2a4c5", 0x3FB3Du, 0, {0}},
    {38, "name_this_game", "36306070f0c90a72461551a7a4f3a209", 0x0181Bu, 0, {0}},
    {39, "phoenix", "7e52a95074a66640fcfde124fffd491a", 0x0383Bu, 0, {0}},
    {40, "pitfall", "3e90cf23106f2e08b2781e41299de556", 0x3FFFFu, 1, {2}},
    {41, "private_eye", "ef3a4f64b6494ba770862768caf04b86", 0x3FFFFu, 1, {2}},
    {42, "riverraid", "393948436d1f4cc3192410bb918f9724", 0x3FFFFu, 0, {0}},
    {43, "road_runner", "ce5cc62608be2cd3ed8abd844efb8919", 0x3FFFFu, 0, {0}},
    {44, "robotank", "4f618c2429138e0280969193ed6c107e", 0x3FFFFu, 0, {0}},
    {45, "skiing", "b76fbadc8ffb1f83e2ca08b6fb4d6c9f", 0x00019u, 16, {5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5}},
    {46, "solaris", "e72eb8d4410152bdcb69e7fba327b420", 0x3FFFFu, 0, {0}},
    {47, "star_gunner", "a3c1c70024d7aabb41381adbfb6d3b25", 0x3FFFFu, 0, {0}},
    {48, "surround", "4d7517ae69f95cfbc053be01312b7dba", 0x0003Du, 0, {0}},
    {49, "tennis", "42cdd6a9e42a3639e190722b8ea3fc51", 0x3FFFFu, 0, {0}},
    {50, "time_pilot", "fc2104dd2dadf9a6176c1c1c8f87ced9", 0x03C3Fu, 0, {0}},
    {51, "tutankham", "085322bae40d904f53bdcc56df0593fc", 0x01C3Du, 0, {0}},
    {52, "up_n_down", "a499d720e7ee35c62424de882a3351b6", 0x02427u, 1, {1}},
    {53, "venture", "3e899eba0ca8cd2972da1ae5479b4f0d", 0x3FFFFu, 0, {0}},
    {54, "video_pinball", "107cc025334211e6d29da0b6be46aec7", 0x01C3Fu, 0, {0}},
    {55, "wizard_of_wor", "7e8aa18bc9502eb57daaf5e7c1e94da7", 0x03C3Fu, 0, {0}},
    {56, "yars_revenge", "c5930d0e8cdae3e037349bfa08e871be", 0x3FFFFu, 1, {1}},
    {57, "zaxxon", "eea0da9b987d661264cce69a7c13c3bd", 0x3FFFFu, 0, {0}},
    {58, "tetris", "b0e1ee07fbc73493eac5651a52f90f00", 0x0003Bu, 0, {0}},
    {59, "kaboom", "5428cdfada281c569c74c7308c7f2c26", 0x0001Bu, 1, {1}},
    {60, "frogger", "081e2c114c9c20b61acf25fc95c71bf4", 0x0003Du, 0, {0}},
    {61, "pacman", "fc2233fc116faef0d3c31541717ca2db", 0x0003Du, 0, {0}},
    {62, "donkey_kong", "36b20c427975760cb9cf4a47e41369e4", 0x3FFFFu, 0, {0}},
    {63, "pitfall2", "6d842c96d5a01967be9680080dd5be54", 0x3FFFFu, 1, {2}},
    {64, "adventure", "4b27f5397c442d25f0c418ccdacf1926", 0x3FFFFu, 0, {0}},
    {65, "air_raid", "35be55426c1fec32dfb503b4f0651572", 0x0181Bu, 1, {1}},
    {66, "atlantis2", "826481f6fc53ea47c9f272f7050eedf7", 0x01803u, 0, {0}},
    {67, "backgammon", "8556b42aa05f94bc29ff39c39b11bff4", 0x0001Au, 0, {0}, 0, 1000000},
    {68, "basic_math", "819aeeb9a2e11deb54e6de334f843894", 0x0003Fu, 0, {0}},
    {69, "blackjack", "0a981c03204ac2b278ba392674682560", 0x00027u, 0, {0}, 0, 795000},
    {70, "carnival", "028024fb8e5e5f18ea586652f9799c96", 0x0181Bu, 0, {0}},
    {71, "casino", "b816296311019ab69a21cb9e9e235d12", 0x00027u, 2, {1, 1}, 60, 0},
    {72, "crossbow", "8cd26dcf249456fe4aeb8db42d49df74", 0x3FFFFu, 0, {0}},
    {73, "darkchambers", "106855474c69d08c8ffa308d47337269", 0x3FFFFu, 0, {0}, 486, 0},
    {74, "earthworld", "5aea9974b975a6a844e6df10d2b861c4", 0x3FFFFu, 0, {0}},
    {75, "elevator_action", "71f8bacfbdca019113f3f0801849057e", 0x3FFFFu, 16, {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1}},
    {76, "entombed", "6b683be69f92958abe0e2a9945157ad5", 0x3FFFFu, 6, {1, 0, 0, 0, 0, 0}},
    {77, "et", "615a3bf251a38eb6638cdc7ffbde5480", 0x3FFFFu, 0, {0}},
    {78, "flag_capture", "30512e0e83903fc05541d2f6a6a62654", 0x3FFFFu, 0, {0}},
    {79, "galaxian", "211774f4c5739042618be8ff67351177", 0x0181Bu, 0, {0}},
    {80, "hangman", "f16c709df0a6c52f47ff52b9d95b7d8d", 0x3FFFFu, 0, {0}},
    {81, "haunted_house", "f0a6e99f5875891246c3dbecbf2d2cea", 0x3FFFFu, 0, {0}},
    {82, "human_cannonball", "7972e5101fa548b952d852db24ad6060", 0x3FFFFu, 0, {0}},
    {83, "journey_escape", "718ae62c70af4e5fd8e932fee216948a", 0x3FBFDu, 1, {1}},
    {84, "keystone_kapers", "6c1f3f2e359dbf55df462ccbcdd2f6bf", 0x03FFFu, 1, {40}},
    {85, "king_kong", "0dd4c69b5f9a7ae96a7a08329496779a", 0x0003Fu, 0, {0}},
    {86, "klax", "eed9eaf1a0b6a2b9bc4c8032cb43e3fb", 0x3FFFFu, 2, {1, 0}},
    {87, "koolaid", "534e23210dd1993c828d944c6ac4d9fb", 0x003FDu, 0, {0}},
    {88, "laser_gates", "8e4cd60d93fcde8065c1a2b972a26377", 0x3FFFFu, 1, {40}},
    {89, "lost_luggage", "2d76c5d1aad506442b9e9fb67765e051", 0x003FDu, 1, {1}},
    {90, "mario_bros", "e908611d99890733be31733a979c62d8", 0x3FFFFu, 7, {1, 1, 1, 1, 1, 1, 1}, 10, 0},
    {91, "miniature_golf", "df62a658496ac98a3aa4a6ee5719c251", 0x3FFFFu, 0, {0}},
    {92, "mr_do", "aa7bb54d2c189a31bb1fa20099e42859", 0x03C3Fu, 1, {1}},
    {93, "othello", "113cd09c9771ac278544b7e90efe7df2", 0x003FFu, 0, {0}},
    {94, "pooyan", "4799a40b6e889370b7ee55c17ba65141", 0x02427u, 0, {0}},
    {95, "sir_lancelot", "dd0cbe5351551a538414fb9e37fc56e8", 0x0181Bu, 2, {40, 4}},
    {96, "space_war", "b702641d698c60bcdc922dbd8c9dd49c", 0x3FFFFu, 0, {0}},
    {97, "superman", "a9531c763077464307086ec9a1fd057d", 0x3FFFFu, 0, {0}},
    {98, "tic_tac_toe_3d", "0db4f4150fecf77e4ce72ca4d04c052f", 0x003FFu, 0, {0}},
    {99, "trondead", "fb27afe896e7c928089307b32e5642ee", 0x3FFFFu, 0, {0}},
    {100, "turmoil", "7a5463545dfb2dcfdafa6074b2f2c15e", 0x01BFFu, 1, {1}},
    {101, "video_checkers", "539d26b6e9df0da8e7465f0f5ad863b7", 0x003C2u, 0, {0}},
    {102, "video_chess", "f0b7db930ca0e548c41a97160b9f6275", 0x003FFu, 0, {0}},
    {103, "video_cube", "3f540a30fdee0b20aed7288e4a5ea528", 0x3FFFFu, 3, {1, 0, 0}, 61, 0},
    {104, "word_zapper", "ec3beb6d8b5689e867bafb5d5f507491", 0x3FFFFu, 3, {1, 0, 0}, 486, 0},
};
#define CALE_NUM_GAMES ((int)(sizeof(CALE_GAME_META) / sizeof(CALE_GAME_META[0])))

static inline void cale_apply_rom_metadata(CAleRom *rom) {
    rom->left_ctrl = CALE_CTRL_JOYSTICK;
    rom->right_ctrl = CALE_CTRL_JOYSTICK;
    rom->swap_ports = 0;
    rom->swap_paddles = 0;
    rom->is_pal = 0;
    rom->ystart = 34;
    rom->height = 210;
    rom->allow_hmove_blanks = 1;
    rom->init_switches = 0x3Fu;

    for (int i = 0; CALE_HW_OVERRIDES[i].md5 != NULL; i++) {
        if (strcmp(rom->md5, CALE_HW_OVERRIDES[i].md5) == 0) {
            rom->left_ctrl          = CALE_HW_OVERRIDES[i].left_ctrl;
            rom->right_ctrl         = CALE_HW_OVERRIDES[i].right_ctrl;
            rom->swap_ports         = CALE_HW_OVERRIDES[i].swap_ports;
            rom->swap_paddles       = CALE_HW_OVERRIDES[i].swap_paddles;
            rom->is_pal             = CALE_HW_OVERRIDES[i].is_pal;
            rom->ystart             = CALE_HW_OVERRIDES[i].ystart;
            rom->height             = CALE_HW_OVERRIDES[i].height;
            rom->allow_hmove_blanks = CALE_HW_OVERRIDES[i].allow_hmove_blanks;
            rom->init_switches      = CALE_HW_OVERRIDES[i].init_switches;
            break;
        }
    }
    rom->use_paddles = (rom->left_ctrl == CALE_CTRL_PADDLES || rom->right_ctrl == CALE_CTRL_PADDLES) ? 1 : 0;

    rom->game_id = 0;
    rom->minimal_act_mask = 0x3FFFFu;
    for (int i = 1; i < CALE_NUM_GAMES; i++) {
        if (strcmp(rom->md5, CALE_GAME_META[i].md5) == 0) {
            rom->game_id = CALE_GAME_META[i].game_id;
            rom->minimal_act_mask = CALE_GAME_META[i].minimal_mask;
            rom->num_start_acts = CALE_GAME_META[i].num_start_acts;
            rom->start_noop_prefix = CALE_GAME_META[i].start_noop_prefix;
            rom->default_paddle_max = CALE_GAME_META[i].default_paddle_max;
            memcpy(rom->start_acts, CALE_GAME_META[i].start_acts, sizeof(rom->start_acts));
            strncpy(rom->name, CALE_GAME_META[i].rom_name, sizeof(rom->name) - 1);
            rom->name[sizeof(rom->name) - 1] = '\0';
            break;
        }
    }
    rom->num_minimal_acts = 0;
    for (uint8_t a = 0; a < CALE_NUM_ACTIONS; a++) {
        if (rom->minimal_act_mask & (1u << a)) {
            rom->minimal_acts[rom->num_minimal_acts++] = a;
        }
    }
}

static inline CALE_HD void cale_game_reset(CAleState *s, const CAleRom *rom) {
    CAleGameState *g = &s->game;
    memset(g, 0, sizeof(*g));
    switch (rom->game_id) {
        case 1: { /* Breakout */
            g->reward = 0;
            g->score = 0;
            g->lives = 5;
            g->terminal = 0;
            g->started = 0;
            break;
        }
        case 2: { /* Pong */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 3: { /* SpaceInvaders */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 4: { /* Seaquest */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 5: { /* MontezumaRevenge */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 6;
            break;
        }
        case 6: { /* MsPacman */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 7: { /* Freeway */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 8: { /* Enduro */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 9: { /* QBert */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->aux[0] = 2;
            g->lives = 4;
            break;
        }
        case 10: { /* BeamRider */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 11: { /* Asterix */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 12: { /* Asteroids */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 13: { /* Atlantis */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 6;
            break;
        }
        case 14: { /* Alien */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 15: { /* Amidar */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 16: { /* Assault */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 17: { /* BankHeist */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            break;
        }
        case 18: { /* BattleZone */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            break;
        }
        case 19: { /* Berzerk */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 20: { /* Bowling */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 21: { /* Boxing */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 22: { /* Centipede */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 23: { /* ChopperCommand */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            g->started = 0;
            break;
        }
        case 24: { /* CrazyClimber */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            break;
        }
        case 25: { /* Defender */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 26: { /* DemonAttack */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            g->aux[0] = 0;
            break;
        }
        case 27: { /* DoubleDunk */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 28: { /* FishingDerby */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 29: { /* Frostbite */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 30: { /* Gopher */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 31: { /* Gravitar */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 6;
            break;
        }
        case 32: { /* Hero */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 33: { /* IceHockey */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 34: { /* JamesBond */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 6;
            break;
        }
        case 35: { /* Kangaroo */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 36: { /* Krull */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 37: { /* KungFuMaster */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 38: { /* NameThisGame */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 39: { /* Phoenix */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            break;
        }
        case 40: { /* Pitfall */
            g->reward = 0;
            g->score = 2000;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 41: { /* PrivateEye */
            g->reward = 0;
            g->score = 1000;
            g->terminal = 0;
            break;
        }
        case 42: { /* RiverRaid */
            g->lives = 0;
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->aux[0] = 0x58;
            break;
        }
        case 43: { /* RoadRunner */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 44: { /* RoboTank */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 45: { /* Skiing */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 46: { /* Solaris */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 47: { /* StarGunner */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            g->started = 0;
            break;
        }
        case 48: { /* Surround */
            g->reward   = 0;
            g->score    = 0;
            g->terminal = 0;
            break;
        }
        case 49: { /* Tennis */
            g->reward = 0;
            g->aux[0] = 0;
            g->aux[1] = 0;
            g->terminal = 0;
            break;
        }
        case 50: { /* TimePilot */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            break;
        }
        case 51: { /* Tutankham */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 52: { /* UpNDown */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            break;
        }
        case 53: { /* Venture */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 54: { /* VideoPinball */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 55: { /* WizardOfWor */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 3;
            break;
        }
        case 56: { /* YarsRevenge */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 57: { /* Zaxxon */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 5;
            break;
        }
        case 58: { /* Tetris */
            g->reward = 0;
            g->score = 0;
            g->lives = 0;
            g->terminal = 0;
            g->started = 0;
            break;
        }
        case 59: { /* Kaboom */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            break;
        }
        case 60: { /* Frogger */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 4;
            break;
        }
        case 61: { /* Pacman */
            g->reward   = 0;
            g->score    = 0;
            g->terminal = 0;
            g->lives    = 4;
            break;
        }
        case 62: { /* DonkeyKong */
            g->reward = 0;
            g->score = 0;
            g->terminal = 0;
            g->lives = 2;
            break;
        }
        case 63: { /* Pitfall2 */
            g->reward = 0;
            g->score = 4000;
            g->terminal = 0;
            g->lives = 1;
            break;
        }
        case 75: /* ElevatorAction */
        case 92: /* MrDo */
        case 100: /* Turmoil */
            g->lives = 4;
            break;
        case 79: /* Galaxian */
        case 84: /* KeystoneKapers */
        case 85: /* KingKong */
        case 89: /* LostLuggage */
        case 94: /* Pooyan */
        case 95: /* SirLancelot */
            g->lives = 3;
            break;
        case 80: /* Hangman */
            g->aux[0] = -1;
            g->aux[1] = -1;
            break;
        case 81: /* HauntedHouse */
            g->lives = 9;
            break;
        case 99: /* Trondead */
            g->lives = 5;
            break;
        case 102: /* VideoChess */
            g->lives = 1;
            break;
        case 103: /* VideoCube */
            g->aux[0] = 1; /* m_cubeNumber */
            break;
        default:
            break;
    }
}

static CALE_NOINLINE CALE_HD void cale_game_set_default_mode(CAleState *s, const CAleRom *rom) {
    switch (rom->game_id) {
        case 1: { /* Breakout */
            int m = 0; (void)m;
            if (m < 16 * 4 && m % 4 == 0) {
            unsigned char mode = cale_ram(s, 0xB2);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xB2);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 2: { /* Pong */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x96);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x96);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 3: { /* SpaceInvaders */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0xDC);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xDC);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 6: { /* MsPacman */
            int m = 0; (void)m;
            if (m < 16) {
            if (m == 0) {
            unsigned char mode = cale_ram(s, 0x99);
            unsigned char var = cale_ram(s, 0xA1);
            while (mode != 1 || var != 1) {
            cale_press_select(s, rom, 10);
            mode = cale_ram(s, 0x99);
            var = cale_ram(s, 0xA1);
            }
            } else {
            unsigned char mode = cale_ram(s, 0x99);
            unsigned char var = cale_ram(s, 0xA1);
            while (mode != m || var != 0) {
            cale_press_select(s, rom, 10);
            mode = cale_ram(s, 0x99);
            var = cale_ram(s, 0xA1);
            }
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 7: { /* Freeway */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 12: { /* Asteroids */
            int m = 0; (void)m;
            if (m < 32 || m == 0x80) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 13: { /* Atlantis */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x8D);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x8D);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 14: { /* Alien */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x81);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x81);
            }
            int byte = cale_ram(s, 0xC0);
            byte = byte & 15;
            s->game.lives = byte;
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 17: { /* BankHeist */
            int m = 0; (void)m;
            if (m <= 28 && m % 4 == 0) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 18: { /* BattleZone */
            int m = 1; (void)m;
            if (m >= 1 && m <= 3) {
            unsigned char mode = cale_ram(s, 0xA1);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xA1);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 19: { /* Berzerk */
            int m = 1; (void)m;
            if (m >= 1 && (m <= 9 || m == 0x10 || m == 0x11 || m == 0x12)) {
            for (unsigned int i = 0; i < 20; i++) {
            cale_emulate(s, rom, 0, 4, NULL);
            }
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 20: { /* Bowling */
            int m = 0; (void)m;
            if (m == 0 || m == 2 || m == 4) {
            unsigned char mode = cale_ram(s, 2);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 2);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 22: { /* Centipede */
            int m = 0x16; (void)m;
            if (m == 0x16 || m == 0x56) {
            unsigned char mode = cale_ram(s, 0xA7);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xA7);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 23: { /* ChopperCommand */
            int m = 0; (void)m;
            if (m == 0 || m == 2) {
            unsigned char mode = cale_ram(s, 0xE0);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xE0);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 24: { /* CrazyClimber */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 25: { /* Defender */
            int m = 1; (void)m;
            if (m >= 1 && (m <= 9 || m == 16)) {
            unsigned char mode = cale_ram(s, 0x9B);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x9B);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 26: { /* DemonAttack */
            int m = 1; (void)m;
            if (m == 1 || m == 3 || m == 5 || m == 7) {
            unsigned char mode = cale_ram(s, 0xEA);
            while (mode != m) {
            cale_press_select(s, rom, 1);
            mode = cale_ram(s, 0xEA);
            }
            s->game.aux[0] = 1;
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 27: { /* DoubleDunk */
            cale_press_select(s, rom, 1);
            cale_dd_down(s, rom);
            cale_dd_down(s, rom);
            cale_dd_deact(s, rom, 0x08);
            cale_dd_down(s, rom);
            cale_dd_deact(s, rom, 0x10);
            cale_dd_down(s, rom);
            cale_dd_deact(s, rom, 0x04);
            cale_dd_down(s, rom);
            cale_dd_deact(s, rom, 0x20);
            cale_soft_reset(s, rom);
            cale_emulate(s, rom, CALE_ACT_UPFIRE, 4, NULL);
            cale_emulate(s, rom, CALE_ACT_NOOP, 4, NULL);
            break;
        }
        case 29: { /* Frostbite */
            int m = 0; (void)m;
            if (m == 0 || m == 2) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 1);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 30: { /* Gopher */
            int m = 0; (void)m;
            if (m == 0 || m == 2) {
            cale_soft_reset(s, rom);
            unsigned char mode = cale_ram(s, 0xD3);
            while (mode != m) {
            cale_press_select(s, rom, 5);
            mode = cale_ram(s, 0xD3);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 31: { /* Gravitar */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 10);
            mode = cale_ram(s, 0x80);
            }
            switch (m) {
            case 0:
            case 2:
            s->game.lives = 6;
            break;
            case 1:
            s->game.lives = 15;
            break;
            case 3:
            s->game.lives = 100;
            break;
            case 4:
            s->game.lives = 25;
            break;
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 32: { /* Hero */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 33: { /* IceHockey */
            int m = 0; (void)m;
            if (m == 0 || m == 2) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 34: { /* JamesBond */
            int m = 0; (void)m;
            if (m == 0 || m == 1) {
            unsigned char mode = cale_ram(s, 0x8C);
            while (mode != m && mode != m + 0x48) {
            cale_press_select(s, rom, 20);
            mode = cale_ram(s, 0x8C);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 35: { /* Kangaroo */
            int m = 0; (void)m;
            if (m == 0 || m == 1) {
            unsigned char mode = cale_ram(s, 0xBA);
            while (mode != m && mode != m + 0x80) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xBA);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 38: { /* NameThisGame */
            int m = 0x08; (void)m;
            if (m == 0x08 || m == 0x18 || m == 0x28) {
            unsigned char mode = cale_ram(s, 0xDE);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xDE);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 41: { /* PrivateEye */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 47: { /* StarGunner */
            int m = 0; (void)m;
            if (m < 16) {
            unsigned char mode = cale_ram(s, 0xF4);
            while (mode != m) {
            cale_press_select(s, rom, 15);
            mode = cale_ram(s, 0xF4);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 48: { /* Surround */
            int m = 0; (void)m;
            if (m == 0 || m == 2) {
            unsigned char mode = cale_ram(s, 0xf9);
            int desired_mode = m + 1;
            while (mode != desired_mode) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xf9);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 49: { /* Tennis */
            int m = 0; (void)m;
            if (m == 0 || m == 2) {
            unsigned char mode = cale_ram(s, 0x80);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0x80);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 51: { /* Tutankham */
            int m = 0; (void)m;
            if (m == 0 || m == 4 || m == 8 || m == 12) {
            unsigned char mode = cale_ram(s, 0xAB);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xAB);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 54: { /* VideoPinball */
            int m = 0; (void)m;
            if (m == 0 || m == 2) {
            unsigned char mode = cale_ram(s, 0xC1);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xC1);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 56: { /* YarsRevenge */
            int m = 0; (void)m;
            if (m == 0 || m == 0x20 || m == 0x40 || m == 0x60) {
            cale_press_select(s, rom, 2);
            unsigned char mode = cale_ram(s, 0xE3);
            while (mode != m) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xE3);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 57: { /* Zaxxon */
            int m = 0; (void)m;
            unsigned char mode = cale_ram(s, 0x82);
            while (mode != m) {
            cale_press_select(s, rom, 10);
            mode = cale_ram(s, 0x82);
            }
            cale_soft_reset(s, rom);
            break;
        }
        case 60: { /* Frogger */
            int m = 0; (void)m;
            if (m < 3) {
            int mode = cale_ram(s, 0xdd);
            int desired_mode = 1 + m * 2;
            while (mode != desired_mode) {
            cale_press_select(s, rom, 2);
            mode = cale_ram(s, 0xdd);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 61: { /* Pacman */
            int m = 0; (void)m;
            if (m < 8) {
            while (1) {
            unsigned char mode = cale_ram(s, 0xcc) - 1;
            int one_player = cale_ram(s, 0xe6) == 0;
            if (mode == m && one_player) {
            break;
            }
            cale_press_select(s, rom, 2);
            }
            cale_soft_reset(s, rom);
            }
            break;
        }
        case 64: { /* Adventure (default mode 0) */
            unsigned char mode = (unsigned char)((cale_ram(s, 0xDD) >> 1) & 0x03);
            while (mode != 0) {
                cale_press_select(s, rom, 2 + (int)(cale_rng_next(s) % 256u));
                cale_emulate(s, rom, CALE_ACT_NOOP, 4, NULL);
                mode = (unsigned char)((cale_ram(s, 0xDD) >> 1) & 0x03);
            }
            cale_soft_reset(s, rom);
            break;
        }
        case 65: { /* AirRaid (default mode 1) */
            cale_press_select(s, rom, 20);
            while (cale_ram(s, 0xAA) != 1) cale_press_select(s, rom, 10);
            cale_soft_reset(s, rom);
            break;
        }
        case 67: { /* Backgammon (default mode 0 -> RAM 0xDC == 3) */
            while (cale_ram(s, 0xDC) != 3) cale_press_select(s, rom, 1);
            cale_soft_reset(s, rom);
            break;
        }
        case 68: { /* BasicMath (default mode 5) */
            while (cale_ram(s, 0xC5) != 5) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 71: { /* Casino (default mode 0) */
            while (cale_ram(s, 0xD4) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 72: { /* Crossbow (default mode 0) */
            while ((unsigned char)(cale_ram(s, 0x8D) - 1) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 77: { /* Et (default mode 0) */
            int attempts = 0;
            while ((unsigned char)(cale_ram(s, 0xEA) - 1) != 0 && attempts < 100) {
                cale_press_select(s, rom, 25);
                attempts++;
            }
            cale_soft_reset(s, rom);
            break;
        }
        case 78: { /* FlagCapture (default mode 8) */
            while (cale_ram(s, 0xD6) != 8) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 79: { /* Galaxian (default mode 1) */
            while (cale_ram(s, 0xB3) != 1) cale_press_select(s, rom, 1);
            cale_soft_reset(s, rom);
            break;
        }
        case 80: { /* Hangman (default mode 0) */
            while (cale_ram(s, 0xEE) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 81: { /* HauntedHouse (default mode 0) */
            while (cale_ram(s, 0xCC) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 82: { /* HumanCannonball (default mode 0, players 1) */
            while ((unsigned char)(cale_ram(s, 0xB6) - 1) != 0 || cale_ram(s, 0xB7) != 1) {
                cale_press_select(s, rom, 2);
            }
            cale_soft_reset(s, rom);
            break;
        }
        case 85: { /* KingKong (default mode 0) */
            while (cale_ram(s, 0xEC) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 86: { /* Klax (default mode 0) */
            while (cale_sys_peek(s, rom, 0xF0EAu, NULL) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 89: { /* LostLuggage (default mode 0 -> RAM 0x94 == 1) */
            while (cale_ram(s, 0x94) != 1) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 90: { /* MarioBros (default mode 0) */
            while (cale_ram(s, 0x80) != 0) cale_press_select(s, rom, 5);
            cale_soft_reset(s, rom);
            break;
        }
        case 92: { /* MrDo (default mode 0) */
            while (cale_ram(s, 0x80) != 0) cale_press_select(s, rom, 5);
            cale_soft_reset(s, rom);
            break;
        }
        case 93: { /* Othello (default mode 0) */
            while ((unsigned char)(cale_ram(s, 0xDE) - 1) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 94: { /* Pooyan (default mode 0x0A) */
            cale_press_select(s, rom, 2);
            while (cale_ram(s, 0xBD) != 0x0A) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 96: { /* SpaceWar (default mode 6) */
            while (cale_dec1(s, 0xA7) != 6) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 98: { /* TicTacToe3d (default mode 0) */
            while (cale_ram(s, 0x88) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 100: { /* Turmoil (default mode 0) */
            while (cale_ram(s, 0xEA) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        case 101: { /* VideoCheckers (default mode 1) */
            s->game.flags[0] = 0; /* m_reverse_checkers = false */
            while (cale_ram(s, 0xF6) != 1) cale_press_select(s, rom, 1);
            cale_soft_reset(s, rom);
            break;
        }
        case 102: { /* VideoChess (default mode 0) */
            while (cale_ram(s, 0xEA) != 0) cale_press_select(s, rom, 1);
            cale_soft_reset(s, rom);
            break;
        }
        case 103: { /* VideoCube (default mode 0, cubeNumber 1) */
            while ((cale_ram(s, 0xFB) & 0x1F) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            while (cale_dec1(s, 0x9F) != s->game.aux[0]) {
                cale_emulate(s, rom, CALE_ACT_RIGHT, 4, NULL);
            }
            break;
        }
        case 104: { /* WordZapper (default mode 0) */
            while (cale_ram(s, 0xDB) != 0) cale_press_select(s, rom, 2);
            cale_soft_reset(s, rom);
            break;
        }
        default:
            break;
    }
}

static CALE_NOINLINE CALE_HD void cale_game_step(CAleState *s, const CAleRom *rom) {
    CAleGameState *g = &s->game;
    switch (rom->game_id) {
        case 1: { /* Breakout */
            int x = cale_ram(s, 77);
            int y = cale_ram(s, 76);
            int32_t score =
            1 * (x & 0x000F) + 10 * ((x & 0x00F0) >> 4) + 100 * (y & 0x000F);
            g->reward = score - g->score;
            g->score = score;
            int byte_val = cale_ram(s, 57);
            if (!g->started && byte_val == 5)
            g->started = 1;
            g->terminal = g->started && byte_val == 0;
            g->lives = byte_val;
            break;
        }
        case 2: { /* Pong */
            int x = cale_ram(s, 13);
            int y = cale_ram(s, 14);
            int32_t score = y - x;
            g->reward = score - g->score;
            g->score = score;
            g->terminal = x == 21 || y == 21;
            break;
        }
        case 3: { /* SpaceInvaders */
            int score = cale_dec2(s, 0xE8, 0xE6);
            g->reward = score - g->score;
            if (g->reward < 0) {
            const int maximumScore = 10000;
            g->reward = (maximumScore - g->score) + score;
            }
            g->score = score;
            g->lives = cale_ram(s, 0xC9);
            int some_byte = cale_ram(s, 0x98);
            g->terminal = (some_byte & 0x80) || g->lives == 0;
            break;
        }
        case 4: { /* Seaquest */
            int32_t score = cale_dec3(s, 0xBA, 0xB9, 0xB8);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = cale_ram(s, 0xA3) != 0;
            g->lives = cale_ram(s, 0xBB) + 1;
            break;
        }
        case 5: { /* MontezumaRevenge */
            int score = cale_dec3(s, 0x95, 0x94, 0x93);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int new_lives = cale_ram(s, 0xBA);
            int some_byte = cale_ram(s, 0xFE);
            g->terminal = new_lives == 0 && some_byte == 0x60;
            g->lives = (new_lives & 0x7) + 1;
            break;
        }
        case 6: { /* MsPacman */
            int score = cale_dec3(s, 0xF8, 0xF9, 0xFA);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0xFB) & 0xF;
            int death_timer = cale_ram(s, 0xA7);
            g->terminal = (lives_byte == 0 && death_timer == 0x53);
            g->lives = (lives_byte & 0x7) + 1;
            break;
        }
        case 7: { /* Freeway */
            int score = cale_dec2(s, 103, -1);
            int reward = score - g->score;
            if (reward < 0)
            reward = 0;
            if (reward > 1)
            reward = 1;
            g->reward = reward;
            g->score = score;
            g->terminal = cale_ram(s, 22) == 1;
            break;
        }
        case 8: { /* Enduro */
            int score = 0;
            int level = cale_ram(s, 0xAD);
            if (level != 0) {
            int cars_passed = cale_dec2(s, 0xAB, 0xAC);
            if (level == 1)
            cars_passed = 200 - cars_passed;
            else if (level >= 2)
            cars_passed = 300 - cars_passed;
            else
            
            if (level >= 2) {
            score = 200;
            score += (level - 2) * 300;
            }
            score += cars_passed;
            }
            g->reward = score - g->score;
            g->score = score;
            int deathFlag = cale_ram(s, 0xAF);
            g->terminal = deathFlag == 0xFF;
            break;
        }
        case 9: { /* QBert */
            int lives_value = cale_ram(s, 0x88);
            g->terminal =
            (lives_value == 0xFE) || (lives_value == 0x02 && g->aux[0] == -1);
            int livesAsChar = (int8_t)(lives_value);
            if (g->aux[0] - 1 == livesAsChar)
            g->lives--;
            g->aux[0] = livesAsChar;
            if (!g->terminal) {
            int score = cale_dec3(s, 0xDB, 0xDA, 0xD9);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            } else {
            g->reward = 0;
            }
            break;
        }
        case 10: { /* BeamRider */
            int score = cale_dec3(s, 9, 10, 11);
            g->reward = score - g->score;
            g->score = score;
            int new_lives = cale_ram(s, 0x85) + 1;
            if (new_lives == g->lives - 1) {
            if (cale_ram(s, 0x8C) == 0x01)
            g->lives = new_lives;
            } else
            g->lives = new_lives;
            int byte_val = cale_ram(s, 5);
            g->terminal = byte_val == 255;
            byte_val = byte_val & 15;
            g->terminal = g->terminal || byte_val < 0;
            break;
        }
        case 11: { /* Asterix */
            int32_t score = cale_dec3(s, 0xE0, 0xDF, 0xDE);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xD3) & 0xF;
            int death_counter = cale_ram(s, 0xC7);
            g->terminal = (death_counter == 0x01 && g->lives == 1);
            break;
        }
        case 12: { /* Asteroids */
            int32_t score = cale_dec2(s, 0xBE, 0xBD);
            score *= 10;
            g->reward = score - g->score;
            if (g->reward < 0) {
            const int WRAP_SCORE = 100000;
            g->reward += WRAP_SCORE;
            }
            g->score = score;
            int byte = cale_ram(s, 0xBC);
            g->lives = (byte - (byte & 15)) >> 4;
            g->terminal = (g->lives == 0);
            break;
        }
        case 13: { /* Atlantis */
            int32_t score = cale_dec3(s, 0xA2, 0xA3, 0xA1);
            score *= 100;
            g->reward = score - g->score;
            int32_t old_score = g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xF1);
            g->terminal = (g->lives == 0xFF);
            if (g->terminal) {
            g->reward = 0;
            g->score = old_score;
            }
            break;
        }
        case 14: { /* Alien */
            int b1 = cale_alien_digit(s, 0x8B);
            int b2 = cale_alien_digit(s, 0x89);
            int b3 = cale_alien_digit(s, 0x87);
            int b4 = cale_alien_digit(s, 0x85);
            int b5 = cale_alien_digit(s, 0x83);
            int32_t score = b1 + b2 * 10 + b3 * 100 + b4 * 1000 + b5 * 10000;
            score *= 10;
            g->reward = score - g->score;
            g->score = score;
            int byte = cale_ram(s, 0xC0);
            byte = byte & 15;
            g->terminal = byte <= 0;
            g->lives = byte;
            break;
        }
        case 15: { /* Amidar */
            int32_t score = cale_dec3(s, 0xD9, 0xDA, 0xDB);
            g->reward = score - g->score;
            g->score = score;
            int livesByte = cale_ram(s, 0xD6);
            g->terminal = (livesByte == 0x80);
            g->lives = (livesByte & 0xF);
            break;
        }
        case 16: { /* Assault */
            int32_t score = cale_dec3(s, 0x82, 0x81, 0x80);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xE5);
            g->terminal = (g->lives == 0);
            break;
        }
        case 17: { /* BankHeist */
            int32_t score = cale_dec3(s, 0xDA, 0xD9, 0xD8);
            g->reward = score - g->score;
            g->score = score;
            int death_timer = cale_ram(s, 0xCE);
            g->lives = cale_ram(s, 0xD5);
            g->terminal = (death_timer == 0x01 && g->lives == 0x00);
            break;
        }
        case 18: { /* BattleZone */
            int first_val = cale_ram(s, 0x9D);
            int first_right_digit = first_val & 15;
            int first_left_digit = (first_val - first_right_digit) >> 4;
            if (first_left_digit == 10)
            first_left_digit = 0;
            int second_val = cale_ram(s, 0x9E);
            int second_right_digit = second_val & 15;
            int second_left_digit = (second_val - second_right_digit) >> 4;
            if (second_right_digit == 10)
            second_right_digit = 0;
            if (second_left_digit == 10)
            second_left_digit = 0;
            int32_t score = 0;
            score += first_left_digit;
            score += 10 * second_right_digit;
            score += 100 * second_left_digit;
            score *= 1000;
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xBA) & 0xF;
            g->terminal = (g->lives == 0);
            break;
        }
        case 19: { /* Berzerk */
            int32_t score = cale_dec3(s, 95, 94, 93);
            g->reward = score - g->score;
            g->score = score;
            int livesByte = cale_ram(s, 0xDA);
            g->terminal = (livesByte == 0xFF);
            g->lives = livesByte + 1;
            break;
        }
        case 20: { /* Bowling */
            int32_t score = cale_dec2(s, 0xA1, 0xA6);
            g->reward = score - g->score;
            g->score = score;
            int round = cale_ram(s, 0xA4);
            g->terminal = round > 0x10;
            break;
        }
        case 21: { /* Boxing */
            int my_score = cale_dec1(s, 0x92);
            int oppt_score = cale_dec1(s, 0x93);
            if (cale_ram(s, 0x92) == 0xC0)
            my_score = 100;
            if (cale_ram(s, 0x93) == 0xC0)
            oppt_score = 100;
            int32_t score = my_score - oppt_score;
            g->reward = score - g->score;
            g->score = score;
            if (my_score == 100 || oppt_score == 100) {
            g->terminal = 1;
            } else {
            int minutes = cale_ram(s, 0x90) >> 4;
            int seconds =
            (cale_ram(s, 0x91) & 0xF) + (cale_ram(s, 0x91) >> 4) * 10;
            g->terminal = minutes == 0 && seconds == 0;
            }
            break;
        }
        case 22: { /* Centipede */
            int32_t score = cale_dec3(s, 118, 117, 116);
            g->reward = score - g->score;
            g->score = score;
            if (g->reward < 0)
            g->reward = 0.0;
            g->lives = ((cale_ram(s, 0xED) >> 4) & 0x7) + 1;
            int some_bit = cale_ram(s, 0xA6) & 0x40;
            g->terminal = some_bit != 0;
            break;
        }
        case 23: { /* ChopperCommand */
            int32_t score = cale_dec2(s, 0xEE, 0xEC);
            score *= 100;
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xE4) & 0xF;
            g->terminal = (g->lives == 0);
            /*
            * Memory address 0xC2 indicates whether the Chopper is pointed
            * left or right on the screen.
            *  - If the value is 0x00 we're looking left.
            *  - If the value ix 0x01 we are looking right.
            * At the beginning of the game when we're selecting the game mode
            * we are always facing left, therefore, 0xC2 == 0x00.
            * When the game starts the chopper is initialized facing
            * right, i.e., 0xC2 == 0x01. We know if the game has started
            * if at any point 0xC2 == 0x01 so we can just OR the LSB of 0xC2
            * to keep track of whether the game has started or not.
            *
            * */
            g->started |= cale_ram(s, 0xC2) & 0x1;
            break;
        }
        case 24: { /* CrazyClimber */
            int32_t score = 0;
            int digit = cale_ram(s, 0x82);
            score += digit;
            digit = cale_ram(s, 0x83);
            score += 10 * digit;
            digit = cale_ram(s, 0x84);
            score += 100 * digit;
            digit = cale_ram(s, 0x85);
            score += 1000 * digit;
            score *= 100;
            g->reward = score - g->score;
            if (g->reward < 0)
            g->reward = 0;
            g->score = score;
            g->lives = cale_ram(s, 0xAA);
            g->terminal = (g->lives == 0);
            break;
        }
        case 25: { /* Defender */
            int mult = 1, score = 0;
            for (int digit = 0; digit < 6; digit++) {
            int v = cale_ram(s, 0x9C + digit) & 0xF;
            if (v == 0xA)
            v = 0;
            score += v * mult;
            mult *= 10;
            }
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xC2);
            g->terminal = (g->lives == 0);
            break;
        }
        case 26: { /* DemonAttack */
            int score = cale_dec3(s, 0x85, 0x83, 0x81);
            if (cale_ram(s, 0x81) == 0xAB && cale_ram(s, 0x83) == 0xCD &&
            cale_ram(s, 0x85) == 0xEA)
            score = 0;
            g->reward = score - g->score;
            g->score = score;
            int lives_displayed = cale_ram(s, 0xF2);
            int display_flag = cale_ram(s, 0xF1);
            g->terminal =
            (lives_displayed == 0) && display_flag == 0xBD && !g->aux[0];
            g->lives = lives_displayed +
            1;
            g->aux[0] = 0;
            break;
        }
        case 27: { /* DoubleDunk */
            int my_score = cale_dec1(s, 0xF6);
            int oppt_score = cale_dec1(s, 0xF7);
            int score = my_score - oppt_score;
            g->reward = score - g->score;
            g->score = score;
            int some_value = cale_ram(s, 0xFE);
            g->terminal = (my_score >= 24 || oppt_score >= 24) && some_value == 0xE7;
            break;
        }
        case 28: { /* FishingDerby */
            int my_score = cale_imax(cale_dec1(s, 0xBD), 0);
            int oppt_score = cale_imax(cale_dec1(s, 0xBE), 0);
            int score = my_score - oppt_score;
            g->reward = score - g->score;
            g->score = score;
            int my_score_byte = cale_ram(s, 0xBD);
            int my_oppt_score_byte = cale_ram(s, 0xBE);
            g->terminal = my_score_byte == 0x99 || my_oppt_score_byte == 0x99;
            break;
        }
        case 29: { /* Frostbite */
            int score = cale_dec3(s, 0xCA, 0xC9, 0xC8);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = (cale_ram(s, 0xCC) & 0xF);
            int flag = cale_ram(s, 0xF1) & 0x80;
            g->terminal = (lives_byte == 0 && flag != 0);
            g->lives = lives_byte + 1;
            break;
        }
        case 30: { /* Gopher */
            int score = cale_dec3(s, 0xB2, 0xB1, 0xB0);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int carrot_bits = cale_ram(s, 0xB4) & 0x7;
            g->terminal = carrot_bits == 0;
            static int livesFromCarrots[] = {0, 1, 1, 2, 1, 2, 2, 3};
            g->lives = livesFromCarrots[carrot_bits];
            break;
        }
        case 31: { /* Gravitar */
            int score = cale_dec3(s, 9, 8, 7);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int screen_byte = cale_ram(s, 0x81);
            g->terminal = screen_byte == 0x01;
            g->lives = screen_byte == 0x0 ? 6 : (cale_ram(s, 0x84) + 1);
            break;
        }
        case 32: { /* Hero */
            int score = cale_dec3(s, 0xB9, 0xB8, 0xB7);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            g->lives = cale_ram(s, 0xB3);
            g->terminal = (g->lives == 0);
            break;
        }
        case 33: { /* IceHockey */
            int my_score = cale_imax(cale_dec1(s, 0x8A), 0);
            int oppt_score = cale_imax(cale_dec1(s, 0x8B), 0);
            int score = my_score - oppt_score;
            int reward = cale_imin(score - g->score, 1);
            g->reward = reward;
            g->score = score;
            int minutes = cale_ram(s, 0x87);
            int seconds = cale_ram(s, 0x86);
            g->terminal = minutes == 0 && seconds == 0;
            break;
        }
        case 34: { /* JamesBond */
            int score = cale_dec3(s, 0xDC, 0xDD, 0xDE);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x86) & 0xF;
            int screen_byte = cale_ram(s, 0x8C);
            g->terminal = (lives_byte == 0 && screen_byte == 0x68);
            g->lives = lives_byte + 1;
            break;
        }
        case 35: { /* Kangaroo */
            int score = cale_dec2(s, 0xA8, 0xA7);
            score *= 100;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0xAD);
            g->terminal = (lives_byte == 0xFF);
            g->lives = (lives_byte & 0x7) + 1;
            break;
        }
        case 36: { /* Krull */
            int score = cale_dec3(s, 0x9E, 0x9D, 0x9C);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives = cale_ram(s, 0x9F);
            int byte1 = cale_ram(s, 0xA2);
            int byte2 = cale_ram(s, 0x80);
            g->terminal = lives == 0 && byte1 == 0x03 && byte2 == 0x80;
            g->lives = (lives & 0x7) + 1;
            break;
        }
        case 37: { /* KungFuMaster */
            int score = cale_dec3(s, 0x9A, 0x99, 0x98);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x9D);
            g->terminal = lives_byte == 0xFF;
            g->lives = (lives_byte & 0x7) + 1;
            break;
        }
        case 38: { /* NameThisGame */
            int score = cale_dec3(s, 0xC6, 0xC5, 0xC4);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            g->lives = (cale_ram(s, 0xC7) & 0x7);
            g->terminal = (g->lives == 0);
            break;
        }
        case 39: { /* Phoenix */
            int score = cale_dec2(s, 0xC8, 0xC9) * 10;
            score += cale_ram(s, 0xC7) >> 4;
            score *= 10;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int state_byte = cale_ram(s, 0xCC);
            g->terminal = state_byte == 0x80;
            g->lives = cale_ram(s, 0xCB) & 0x7;
            break;
        }
        case 40: { /* Pitfall */
            int score = cale_dec3(s, 0xD7, 0xD6, 0xD5);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x80) >> 4;
            int logo_timer = cale_ram(s, 0x9E);
            g->terminal = lives_byte == 0 && logo_timer != 0;
            g->lives = (lives_byte == 0xA) ? 3 : ((lives_byte == 0x8) ? 2 : 1);
            break;
        }
        case 41: { /* PrivateEye */
            int score = cale_dec3(s, 0xCA, 0xC9, 0xC8);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int copyright_timer = cale_ram(s, 0xC2);
            g->terminal = copyright_timer != 0x00 && copyright_timer != 0x01;
            break;
        }
        case 42: { /* RiverRaid */
            int score = 0;
            int digit = cale_rr_digit(cale_ram(s, 87));
            score += digit;
            digit = cale_rr_digit(cale_ram(s, 85));
            score += 10 * digit;
            digit = cale_rr_digit(cale_ram(s, 83));
            score += 100 * digit;
            digit = cale_rr_digit(cale_ram(s, 81));
            score += 1000 * digit;
            digit = cale_rr_digit(cale_ram(s, 79));
            score += 10000 * digit;
            digit = cale_rr_digit(cale_ram(s, 77));
            score += 100000 * digit;
            g->reward = score - g->score;
            g->score = score;
            int byte_val = cale_ram(s, 0xC0);
            g->terminal = (byte_val == 0x58 && g->aux[0] == 0x59);
            g->aux[0] = byte_val;
            break;
        }
        case 43: { /* RoadRunner */
            int score = 0, mult = 1;
            for (int digit = 0; digit < 4; digit++) {
            int value = cale_ram(s, 0xC9 + digit) & 0xF;
            if (value == 0xA)
            value = 0;
            score += mult * value;
            mult *= 10;
            }
            score *= 100;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0xC4) & 0x7;
            int y_vel = cale_ram(s, 0xB9);
            int x_vel_death = cale_ram(s, 0xBD);
            g->terminal = (lives_byte == 0 && (y_vel != 0 || x_vel_death != 0));
            g->lives = lives_byte + 1;
            break;
        }
        case 44: { /* RoboTank */
            int dead_squadrons = cale_ram(s, 0xB6);
            int dead_tanks = cale_ram(s, 0xB5);
            int score = dead_squadrons * 12 + dead_tanks;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int termination_flag = cale_ram(s, 0xB4);
            int lives = cale_ram(s, 0xA8);
            g->terminal = lives == 0 && termination_flag == 0xFF;
            g->lives = (lives & 0xF) + 1;
            break;
        }
        case 45: { /* Skiing */
            int centiseconds = cale_dec2(s, 0xEA, 0xE9);
            int minutes = cale_ram(s, 0xE8);
            int score = minutes * 6000 + centiseconds;
            int reward = g->score - score;
            g->reward = reward;
            g->score = score;
            int end_flag = cale_ram(s, 0x91);
            g->terminal = end_flag == 0xFF;
            break;
        }
        case 46: { /* Solaris */
            int score = cale_dec3(s, 0xDC, 0xDD, 0xDE);
            score *= 10;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0xD9);
            g->terminal = lives_byte == 0;
            g->lives = lives_byte & 0xF;
            break;
        }
        case 47: { /* StarGunner */
            int lower_digit = cale_ram(s, 0x83) & 0x0F;
            if (lower_digit == 10)
            lower_digit = 0;
            int middle_digit = cale_ram(s, 0x84) & 0x0F;
            if (middle_digit == 10)
            middle_digit = 0;
            int higher_digit = cale_ram(s, 0x85) & 0x0F;
            if (higher_digit == 10)
            higher_digit = 0;
            int digit_4 = cale_ram(s, 0x86) & 0x0F;
            if (digit_4 == 10)
            digit_4 = 0;
            int score =
            lower_digit + 10 * middle_digit + 100 * higher_digit + 1000 * digit_4;
            score *= 100;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x87);
            g->terminal = lives_byte == 0;
            g->started |= lives_byte == 0x05;
            g->lives = g->started ? (lives_byte & 0xF) : 5;
            break;
        }
        case 48: { /* Surround */
            int theirScore = cale_dec1(s, 0xF6);
            int myScore = cale_dec1(s, 0xF7);
            int newScore = myScore - theirScore;
            g->reward = newScore - g->score;
            g->score = newScore;
            g->terminal = (theirScore == 10 || myScore == 10);
            break;
        }
        case 49: { /* Tennis */
            int my_score = cale_ram(s, 0xC5);
            int oppt_score = cale_ram(s, 0xC6);
            int my_points = cale_ram(s, 0xC7);
            int oppt_points = cale_ram(s, 0xC8);
            int delta_score = my_score - oppt_score;
            int delta_points = my_points - oppt_points;
            if (g->aux[0] != delta_points)
            g->reward = delta_points - g->aux[0];
            else if (g->aux[1] != delta_score)
            g->reward = delta_score - g->aux[1];
            else
            g->reward = 0;
            g->aux[0] = delta_points;
            g->aux[1] = delta_score;
            g->terminal = (my_points >= 6 && delta_points >= 2) ||
            (oppt_points >= 6 && -delta_points >= 2) ||
            (my_points == 7 || oppt_points == 7);
            break;
        }
        case 50: { /* TimePilot */
            int score = cale_dec2(s, 0x8D, 0x8F);
            score *= 100;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x8B) & 0x7;
            int screen_byte = cale_ram(s, 0x80) & 0xF;
            g->terminal = cale_ram(s, 0xA0);
            g->lives = (screen_byte == 2) ? (lives_byte + 1) : g->lives;
            break;
        }
        case 51: { /* Tutankham */
            int score = cale_dec2(s, 0x9C, 0x9A);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x9E);
            int some_byte = cale_ram(s, 0x81);
            g->terminal = lives_byte == 0 && some_byte != 0x84;
            g->lives = (lives_byte & 0x3);
            break;
        }
        case 52: { /* UpNDown */
            int score = cale_dec3(s, 0x82, 0x81, 0x80);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x86) & 0xF;
            int death_timer = cale_ram(s, 0x94);
            g->terminal = death_timer > 0x40 && lives_byte == 0;
            g->lives = lives_byte + 1;
            break;
        }
        case 53: { /* Venture */
            int score = cale_dec2(s, 0xC8, 0xC7);
            score *= 100;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0xC6);
            int audio_byte = cale_ram(s, 0xCD);
            int death_byte = cale_ram(s, 0xBF);
            g->terminal = (lives_byte == 0 && audio_byte == 0xFF && death_byte & 0x80);
            g->lives = (lives_byte & 0x7) + 1;
            break;
        }
        case 54: { /* VideoPinball */
            int score = cale_dec3(s, 0xB0, 0xB2, 0xB4);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int flag = cale_ram(s, 0xAF) & 0x1;
            g->terminal = flag != 0;
            int lives_byte = cale_ram(s, 0x99) & 0x7;
            int extra_ball = cale_ram(s, 0xA8) & 0x1;
            g->lives = 4 + extra_ball - lives_byte;
            break;
        }
        case 55: { /* WizardOfWor */
            int32_t score = cale_dec2(s, 0x86, 0x88);
            if (score >= 8000)
            score -= 8000;
            score *= 100;
            g->reward = score - g->score;
            g->score = score;
            int newLives = cale_ram(s, 0x8D) & 15;
            int byte1 = cale_ram(s, 0xF4);
            int isWaiting = (cale_ram(s, 0xD7) & 0x1) == 0;
            g->terminal = newLives == 0 && byte1 == 0xF8;
            g->lives = isWaiting ? newLives : g->lives;
            break;
        }
        case 56: { /* YarsRevenge */
            int score = cale_dec3(s, 0xE2, 0xE1, 0xE0);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0x9E) >> 4;
            g->terminal = (lives_byte == 0);
            g->lives = lives_byte;
            break;
        }
        case 57: { /* Zaxxon */
            int score = cale_dec2(s, 0xE9, 0xE8);
            score *= 100;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            int lives_byte = cale_ram(s, 0xEA) & 0x7;
            g->terminal = (lives_byte == 0);
            g->lives = lives_byte;
            break;
        }
        case 58: { /* Tetris */
            int32_t score = cale_dec2(s, 0x71, 0x72);
            if (score > g->score) {
            g->reward = score - g->score;
            } else {
            g->reward = 0;
            }
            g->score = score;
            if (!g->started) {
            g->started = 1;
            }
            int byte_val = cale_ram(s, 0x73);
            g->terminal = g->started && (byte_val & 0x80);
            if (g->terminal) {
            g->score = 0;
            g->started = 0;
            }
            break;
        }
        case 59: { /* Kaboom */
            int32_t score = cale_dec3(s, 0xA5, 0xA4, 0xA3);
            g->reward = score - g->score;
            g->score = score;
            int lives = cale_ram(s, 0xA1);
            g->terminal = lives == 0x0 || g->score == 999999;
            break;
        }
        case 60: { /* Frogger */
            int score = cale_dec2(s, 0xCE, 0xCC);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            g->lives = cale_ram(s, 0xD0);
            g->terminal = cale_ram(s, 0xD0) == 0xFF;
            break;
        }
        case 61: { /* Pacman */
            int32_t score = cale_dec3(s, 0xCC, 0xCE, 0xD0);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0x98) + 1;
            int animationCounter = cale_ram(s, 0xE4);
            g->terminal = g->lives == 1 && animationCounter == 0x3F;
            break;
        }
        case 62: { /* DonkeyKong */
            int score = cale_dec2(s, 0x88, 0x87);
            score *= 100;
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            g->lives = cale_ram(s, 0xA3);
            g->terminal = (g->lives == 0) && cale_ram(s, 0x8F) == 0x03 &&
            cale_ram(s, 0x8B) == 0x1F;
            break;
        }
        case 63: { /* Pitfall2 */
            int score = cale_dec3(s, 0xC9, 0xC8, 0xC7);
            int reward = score - g->score;
            g->reward = reward;
            g->score = score;
            g->lives = 1;
            g->terminal = g->score == 199000;
            break;
        }
        case 64: { /* Adventure */
            int chalice = (cale_ram(s, 0xB9) == 0x12);
            if (chalice) g->reward = 1;
            int eaten = (cale_ram(s, 0xE0) == 2);
            g->terminal = (uint8_t)(eaten || chalice);
            break;
        }
        case 65: { /* AirRaid */
            int32_t score = cale_dec3(s, 0xAA, 0xA9, 0xA8);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(cale_ram(s, 0xA7) == 0xFF);
            break;
        }
        case 66: { /* Atlantis2 */
            g->lives = cale_ram(s, 0xF1);
            g->terminal = (uint8_t)(g->lives == 0xFF);
            if (g->terminal) {
                g->reward = 0;
            } else {
                int32_t score = cale_dec3(s, 0xA1, 0xA2, 0xA3);
                g->reward = score - g->score;
                g->score = score;
            }
            break;
        }
        case 67: { /* Backgammon */
            int8_t p_out = (int8_t)(-(int8_t)cale_ram(s, 0x80));
            int8_t c_out = (int8_t)cale_ram(s, 0x8E);
            int32_t p_in = 0, c_in = 0;
            for (int a = 0x81; a <= 0x8D; a++) {
                int8_t v = (int8_t)cale_ram(s, a);
                if (v > 0) c_in += v; else if (v < 0) p_in += -v;
            }
            for (int a = 0x8F; a <= 0x9B; a++) {
                int8_t v = (int8_t)cale_ram(s, a);
                if (v > 0) c_in += v; else if (v < 0) p_in += -v;
            }
            if ((c_in + c_out == 15) && (p_in + p_out == 15)) {
                if (p_out == 15) { g->terminal = 1; g->reward = 1; }
                else if (c_out == 15) { g->terminal = 1; g->reward = -1; }
            }
            break;
        }
        case 68: { /* BasicMath */
            int32_t score = cale_dec1(s, 0x84);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(cale_dec1(s, 0x86) != 0);
            break;
        }
        case 69: { /* Blackjack */
            int bust = (cale_ram(s, 0x86) == 0x0B && cale_ram(s, 0x89) == 0xBB);
            int32_t score = bust ? 0 : cale_dec2(s, 0x89, 0x86);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(bust || score >= 1000);
            break;
        }
        case 70: { /* Carnival */
            int32_t score = cale_dec2(s, 0xAE, 0xAD) * 10;
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(cale_ram(s, 0x83) < 1);
            break;
        }
        case 71: { /* Casino */
            int32_t score = cale_dec2(s, 0x95, 0x8C);
            int gm = cale_ram(s, 0xD4);
            if (gm == 3) {
                int done = (cale_ram(s, 0x9E) == 0xAA);
                g->reward = score - g->score;
                g->terminal = (uint8_t)(score > 0 && done);
            } else {
                int dis = (cale_ram(s, 0xD3) & 0x80) != 0;
                if (!dis) g->reward = score - g->score;
                int bet = cale_dec1(s, 0x9E);
                g->terminal = (uint8_t)(score == 0 || (bet > 0 && dis));
            }
            g->score = score;
            break;
        }
        case 72: { /* Crossbow */
            int32_t score = cale_dec3(s, 0x8D, 0x8C, 0x8B);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(cale_ram(s, 0xE7) == 0x82);
            break;
        }
        case 73: { /* DarkChambers */
            g->reward = 0;
            int nl = cale_ram(s, 0xD5);
            if (nl < g->aux[0]) {
                g->terminal = 1;
            } else {
                g->aux[0] = nl;
                int32_t ns = cale_dec2(s, 0xCC, 0xCF) * 10;
                if (ns < g->score) {
                    g->terminal = 1;
                } else {
                    g->reward = ns - g->score;
                    g->score = ns;
                }
                int health = cale_ram(s, 0xCA) & 0x1F;
                if (health == 0) g->terminal = 1;
            }
            break;
        }
        case 74: { /* Earthworld */
            int32_t score = cale_dec1(s, 0xA7);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(score == 10);
            break;
        }
        case 75: { /* ElevatorAction */
            int32_t score = cale_dec3(s, 0x89, 0x88, 0x87);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0x83);
            int start_scr = (cale_ram(s, 0x81) == 0x00);
            g->terminal = (uint8_t)((g->lives == 0) && !start_scr);
            break;
        }
        case 76: { /* Entombed */
            int32_t score = cale_ram(s, 0xE3);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)((cale_ram(s, 0xC7) & 0x03) == 0);
            break;
        }
        case 77: { /* Et */
            int32_t score = cale_dec3(s, 0xE1, 0xE0, 0xDF);
            g->reward = score - g->score;
            g->score = score;
            g->lives = (int8_t)(cale_ram(s, 0xE5) + 1);
            g->terminal = (uint8_t)(g->lives == 0 && cale_ram(s, 0x80) == 8);
            break;
        }
        case 78: { /* FlagCapture */
            int32_t score = cale_dec1(s, 0xEA);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(cale_dec1(s, 0xEB) == 0);
            break;
        }
        case 79: { /* Galaxian */
            int32_t score = cale_dec3(s, 0xAE, 0xAD, 0xAC);
            g->reward = score - g->score;
            if (g->reward < 0) g->reward = (1000000 - g->score) + score;
            g->score = score;
            g->terminal = (uint8_t)((cale_ram(s, 0xBF) & 0x80) != 0);
            g->lives = g->terminal ? 0 : (cale_ram(s, 0xB9) + 1);
            break;
        }
        case 80: { /* Hangman */
            int32_t cs = cale_dec1(s, 0xEC);
            int32_t ps = cale_dec1(s, 0xEB);
            g->reward = (ps - g->aux[3]) - (cs - g->aux[2]);
            g->aux[2] = cs;
            g->aux[3] = ps;
            g->aux[1] = g->aux[0];
            g->aux[0] = cale_ram(s, 0xF1);
            int tout = (g->aux[0] == 0 && g->aux[1] == 255);
            g->terminal = (uint8_t)(g->reward != 0 || tout);
            break;
        }
        case 81: { /* HauntedHouse */
            g->reward = 0;
            int32_t matches = cale_dec1(s, 0x82);
            if (matches != g->aux[0]) {
                g->reward--;
                g->aux[0] = matches;
            }
            g->lives = cale_ram(s, 0x96);
            int escaped = (cale_ram(s, 0x99) == 0x44);
            if (escaped) g->reward += 100;
            g->terminal = (uint8_t)(g->lives == 0 || escaped);
            break;
        }
        case 82: { /* HumanCannonball */
            int32_t score = cale_dec1(s, 0xB6);
            g->reward = score - g->score;
            g->score = score;
            int32_t misses = cale_dec1(s, 0xB7);
            g->terminal = (uint8_t)(score == 7 || misses == 7);
            break;
        }
        case 83: { /* JourneyEscape */
            int32_t score = cale_dec3(s, 0x92, 0x91, 0x90);
            int32_t reward = score - g->score;
            if (reward == 50000) reward = 0;
            g->reward = reward;
            g->score = score;
            g->terminal = (uint8_t)(cale_ram(s, 0x95) == 0 && cale_ram(s, 0x96) == 0);
            break;
        }
        case 84: { /* KeystoneKapers */
            int32_t score = cale_dec2(s, 0x9C, 0x9B);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0x96);
            g->terminal = (uint8_t)((g->lives == 0) && cale_ram(s, 0x88) == 0x00);
            break;
        }
        case 85: { /* KingKong */
            int32_t score = cale_dec2(s, 0x83, 0x82);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xEE);
            g->terminal = (uint8_t)(g->lives == 0);
            break;
        }
        case 86: { /* Klax */
            int32_t d0 = cale_sys_peek(s, rom, 0xF0B4u, NULL);
            int32_t d1 = cale_sys_peek(s, rom, 0xF0B5u, NULL);
            int32_t d2 = cale_sys_peek(s, rom, 0xF0B6u, NULL);
            int32_t score = (10 * (d0 >> 4) + (d0 & 0xF))
                          + (1000 * (d1 >> 4) + 100 * (d1 & 0xF))
                          + (100000 * (d2 >> 4) + 10000 * (d2 & 0xF));
            g->reward = score - g->score;
            g->score = score;
            int32_t misses = cale_sys_peek(s, rom, 0xF0EEu, NULL);
            int32_t max_misses = cale_sys_peek(s, rom, 0xF0E9u, NULL);
            int active = (cale_ram(s, 0xA8) == 4);
            int nblocks = 0;
            for (int i = 0; i < 25; i++) {
                int bt = cale_ram(s, 0xB3 + i);
                if (bt != 0 && bt != 2 && bt != 6 && bt != 10 && bt != 14) nblocks++;
            }
            int32_t level = cale_sys_peek(s, rom, 0xF09Du, NULL);
            g->terminal = (uint8_t)((max_misses > 0 && misses == max_misses)
                                    || (active && nblocks == 25) || level == 0x99);
            break;
        }
        case 87: { /* Koolaid */
            int32_t score = cale_dec2(s, 0x81, 0x80) * 100;
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(cale_ram(s, 0xD1) == 0x80);
            break;
        }
        case 88: { /* LaserGates */
            int32_t score = cale_dec3(s, 0x82, 0x81, 0x80);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(cale_ram(s, 0x83) == 0x00);
            break;
        }
        case 89: { /* LostLuggage */
            int32_t score = cale_dec3(s, 0x96, 0x95, 0x94);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xCA);
            g->terminal = (uint8_t)((g->lives == 0) && cale_ram(s, 0xC8) == 0x0A &&
                                    cale_ram(s, 0xA5) == 0x00 && cale_ram(s, 0xA9) == 0x00);
            break;
        }
        case 90: { /* MarioBros */
            int32_t score = cale_dec2(s, 0x8A, 0x89) * 100;
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0x87);
            g->terminal = (uint8_t)(g->lives == 0);
            break;
        }
        case 91: { /* MiniatureGolf */
            g->reward = 0;
            int32_t ls = cale_dec1(s, 0x87);
            int32_t rs = cale_dec1(s, 0x88);
            int32_t ln = cale_dec1(s, 0xAF);
            if (ln != g->aux[0]) {
                int32_t total_hits = g->aux[3] + g->aux[2];
                int32_t prev_hits = total_hits - g->aux[4];
                if (prev_hits > 0) g->reward = g->aux[1] - prev_hits;
                if (ln == 0) g->terminal = 1;
                g->aux[0] = ln;
                g->aux[2] = 0;
                g->aux[4] = g->aux[3];
            }
            if (rs != 0) {
                g->aux[1] = rs;
            } else {
                if (ls < g->aux[3]) g->aux[2] += g->aux[3];
                g->aux[3] = ls;
            }
            break;
        }
        case 92: { /* MrDo */
            int32_t score = cale_dec2(s, 0x82, 0x83) * 10;
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xDB);
            g->terminal = (uint8_t)(cale_ram(s, 0xDA) == 0x40);
            break;
        }
        case 93: { /* Othello */
            int32_t score = cale_dec1(s, 0xCE) - cale_dec1(s, 0xD0);
            g->reward = score - g->score;
            g->score = score;
            if (cale_ram(s, 0xC0) == 0) g->aux[0]++; else g->aux[0] = 0;
            g->terminal = (uint8_t)(g->aux[0] > 50);
            break;
        }
        case 94: { /* Pooyan */
            int32_t score = cale_dec3(s, 0x8A, 0x89, 0x88);
            g->reward = score - g->score;
            g->score = score;
            int lb = cale_ram(s, 0x96);
            int sb = cale_ram(s, 0x98);
            g->terminal = (uint8_t)(lb == 0x00 && sb == 0x05);
            g->lives = (lb & 7) + 1;
            break;
        }
        case 95: { /* SirLancelot */
            int32_t score = cale_dec3(s, 0xA0, 0x9F, 0x9E);
            g->reward = score - g->score;
            g->score = score;
            g->lives = cale_ram(s, 0xA9);
            g->terminal = (uint8_t)((g->lives == 0) && cale_ram(s, 0xA7) == 0xA0);
            break;
        }
        case 96: { /* SpaceWar */
            int32_t score = cale_dec1(s, 0xA7);
            g->reward = score - g->score;
            g->score = score;
            g->terminal = (uint8_t)(score == 10 || cale_ram(s, 0x80) == 0);
            break;
        }
        case 97: { /* Superman */
            int32_t secs = cale_dec1(s, 0xE2);
            int32_t mins = cale_dec1(s, 0xE3);
            int32_t tsec = mins * 60 + secs;
            int32_t room = cale_ram(s, 0x80) + (cale_ram(s, 0x81) << 8);
            int clark = (cale_ram(s, 0x9F) & 0x40) != 0;
            g->terminal = (uint8_t)(clark && room == 0xF2AC);
            g->reward = g->terminal ? (99 * 60 + 59 - tsec) : 0;
            break;
        }
        case 98: { /* TicTacToe3d */
            g->reward = 0;
            if (cale_ram(s, 0xFF) == 0xF3 && cale_ram(s, 0xFE) == 0x10) {
                g->reward = (cale_ram(s, 0xE1) == 0x08) ? 1 : -1;
                g->terminal = 1;
            }
            int has_zero = 0;
            for (int a = 0x9A; a <= 0xD9; a++) {
                if (cale_ram(s, a) == 0) { has_zero = 1; break; }
            }
            if (!has_zero) g->terminal = 1;
            break;
        }
        case 99: { /* Trondead */
            int32_t score = cale_dec3(s, 0xBF, 0xBE, 0xBD);
            g->reward = score - g->score;
            g->score = score;
            int hits = cale_ram(s, 0xC8);
            g->terminal = (uint8_t)(hits == 5);
            g->lives = 5 - hits;
            break;
        }
        case 100: { /* Turmoil */
            int32_t score = (cale_dec2(s, 0x89, 0x8A) + cale_ram(s, 0xD3)) * 10;
            g->reward = score - g->score;
            g->score = score;
            int lb = cale_ram(s, 0xB9);
            g->terminal = (uint8_t)(lb == 0 && cale_ram(s, 0xC5) == 0x01);
            g->lives = lb;
            break;
        }
        case 101: { /* VideoCheckers */
            int nb = 0, nw = 0;
            const int starts[4] = {0x80, 0x89, 0x92, 0x9B};
            for (int r = 0; r < 4; r++) {
                for (int a = starts[r]; a < starts[r] + 8; a++) {
                    int v = cale_ram(s, a);
                    if (v == 0x10 || v == 0x20) nb++;
                    else if (v == 0x90 || v == 0xA0) nw++;
                }
            }
            if (nb == 0) { g->reward = g->flags[0] ? 1 : -1; g->terminal = 1; }
            else if (nw == 0) { g->reward = g->flags[0] ? -1 : 1; g->terminal = 1; }
            break;
        }
        case 102: { /* VideoChess */
            g->reward = 0;
            if (cale_ram(s, 0xE1) == 0x82) {
                int cm = cale_ram(s, 0xEE);
                if (cm == 0x00) { g->reward = 1; g->terminal = 1; }
                else if (cm == 0x01) { g->reward = -1; g->terminal = 1; }
            }
            break;
        }
        case 103: { /* VideoCube */
            int complete = 0;
            int addr = 0xA0;
            for (int f = 0; f < 6; f++, addr += 9) {
                int c0 = cale_ram(s, addr);
                int ok = 1;
                for (int k = 1; k < 9; k++) {
                    if (cale_ram(s, addr + k) != c0) { ok = 0; break; }
                }
                if (ok) complete++;
            }
            g->aux[3] = g->aux[2];
            g->aux[2] = cale_ram(s, 0xDB);
            int tout = (g->aux[2] == 0 && g->aux[3] == 255);
            g->reward = tout ? -1 : (complete - g->aux[1]);
            g->aux[1] = complete;
            g->terminal = (uint8_t)(tout || complete == 6);
            break;
        }
        case 104: { /* WordZapper */
            if (cale_dec1(s, 0xCF) > 0) {
                int32_t score = 2 - (int8_t)cale_ram(s, 0xDC);
                g->reward = score - g->score;
                g->score = score;
                g->terminal = (uint8_t)(score == 3 || cale_dec1(s, 0xDE) == 0);
            }
            break;
        }
        default:
            g->reward = 0;
            g->terminal = 0;
            break;
    }
}

static inline CALE_HD int32_t cale_game_lives(const CAleState *s, const CAleRom *rom) {
    const CAleGameState *g = &s->game;
    switch (rom->game_id) {
        case 1: { /* Breakout */ return (g->terminal != 0) ? 0 : g->lives; }
        case 2: { /* Pong */ return 0; }
        case 3: { /* SpaceInvaders */ return (g->terminal != 0) ? 0 : g->lives; }
        case 4: { /* Seaquest */ return (g->terminal != 0) ? 0 : g->lives; }
        case 5: { /* MontezumaRevenge */ return (g->terminal != 0) ? 0 : g->lives; }
        case 6: { /* MsPacman */ return (g->terminal != 0) ? 0 : g->lives; }
        case 7: { /* Freeway */ return 0; }
        case 8: { /* Enduro */ return 0; }
        case 9: { /* QBert */ return (g->terminal != 0) ? 0 : g->lives; }
        case 10: { /* BeamRider */ return (g->terminal != 0) ? 0 : g->lives; }
        case 11: { /* Asterix */ return (g->terminal != 0) ? 0 : g->lives; }
        case 12: { /* Asteroids */ return (g->terminal != 0) ? 0 : g->lives; }
        case 13: { /* Atlantis */ return (g->terminal != 0) ? 0 : g->lives; }
        case 14: { /* Alien */ return g->lives; }
        case 15: { /* Amidar */ return (g->terminal != 0) ? 0 : g->lives; }
        case 16: { /* Assault */ return (g->terminal != 0) ? 0 : g->lives; }
        case 17: { /* BankHeist */ return (g->terminal != 0) ? 0 : g->lives; }
        case 18: { /* BattleZone */ return (g->terminal != 0) ? 0 : g->lives; }
        case 19: { /* Berzerk */ return (g->terminal != 0) ? 0 : g->lives; }
        case 20: { /* Bowling */ return 0; }
        case 21: { /* Boxing */ return 0; }
        case 22: { /* Centipede */ return (g->terminal != 0) ? 0 : g->lives; }
        case 23: { /* ChopperCommand */ return g->lives; }
        case 24: { /* CrazyClimber */ return (g->terminal != 0) ? 0 : g->lives; }
        case 25: { /* Defender */ return (g->terminal != 0) ? 0 : g->lives; }
        case 26: { /* DemonAttack */ return (g->terminal != 0) ? 0 : g->lives; }
        case 27: { /* DoubleDunk */ return 0; }
        case 28: { /* FishingDerby */ return 0; }
        case 29: { /* Frostbite */ return (g->terminal != 0) ? 0 : g->lives; }
        case 30: { /* Gopher */ return (g->terminal != 0) ? 0 : g->lives; }
        case 31: { /* Gravitar */ return (g->terminal != 0) ? 0 : g->lives; }
        case 32: { /* Hero */ return (g->terminal != 0) ? 0 : g->lives; }
        case 33: { /* IceHockey */ return 0; }
        case 34: { /* JamesBond */ return (g->terminal != 0) ? 0 : g->lives; }
        case 35: { /* Kangaroo */ return (g->terminal != 0) ? 0 : g->lives; }
        case 36: { /* Krull */ return (g->terminal != 0) ? 0 : g->lives; }
        case 37: { /* KungFuMaster */ return (g->terminal != 0) ? 0 : g->lives; }
        case 38: { /* NameThisGame */ return (g->terminal != 0) ? 0 : g->lives; }
        case 39: { /* Phoenix */ return (g->terminal != 0) ? 0 : g->lives; }
        case 40: { /* Pitfall */ return (g->terminal != 0) ? 0 : g->lives; }
        case 41: { /* PrivateEye */ return 0; }
        case 42: { /* RiverRaid */ return (g->terminal != 0) ? 0 : cale_rr_lives(g->aux[0]); }
        case 43: { /* RoadRunner */ return (g->terminal != 0) ? 0 : g->lives; }
        case 44: { /* RoboTank */ return (g->terminal != 0) ? 0 : g->lives; }
        case 45: { /* Skiing */ return 0; }
        case 46: { /* Solaris */ return (g->terminal != 0) ? 0 : g->lives; }
        case 47: { /* StarGunner */ return (g->terminal != 0) ? 0 : g->lives; }
        case 48: { /* Surround */ return g->terminal ? 0 : 1; }
        case 49: { /* Tennis */ return 0; }
        case 50: { /* TimePilot */ return (g->terminal != 0) ? 0 : g->lives; }
        case 51: { /* Tutankham */ return (g->terminal != 0) ? 0 : g->lives; }
        case 52: { /* UpNDown */ return (g->terminal != 0) ? 0 : g->lives; }
        case 53: { /* Venture */ return (g->terminal != 0) ? 0 : g->lives; }
        case 54: { /* VideoPinball */ return (g->terminal != 0) ? 0 : g->lives; }
        case 55: { /* WizardOfWor */ return (g->terminal != 0) ? 0 : g->lives; }
        case 56: { /* YarsRevenge */ return (g->terminal != 0) ? 0 : g->lives; }
        case 57: { /* Zaxxon */ return (g->terminal != 0) ? 0 : g->lives; }
        case 58: { /* Tetris */ return (g->terminal != 0) ? 0 : g->lives; }
        case 59: { /* Kaboom */ return g->terminal ? 0 : 1; }
        case 60: { /* Frogger */ return (g->terminal != 0) ? 0 : g->lives; }
        case 61: { /* Pacman */ return (g->terminal != 0) ? 0 : g->lives; }
        case 62: { /* DonkeyKong */ return (g->terminal != 0) ? 0 : g->lives; }
        case 63: { /* Pitfall2 */ return (g->terminal != 0) ? 0 : g->lives; }
        case 64: { /* Adventure */ return 1; }
        case 70: /* Carnival */
        case 83: /* JourneyEscape */
        case 87: /* Koolaid */
        case 88: /* LaserGates */
            return 0;
        case 66: /* Atlantis2 */
        case 75: /* ElevatorAction */
        case 77: /* Et */
        case 79: /* Galaxian */
        case 81: /* HauntedHouse */
        case 84: /* KeystoneKapers */
        case 85: /* KingKong */
        case 89: /* LostLuggage */
        case 90: /* MarioBros */
        case 92: /* MrDo */
        case 94: /* Pooyan */
        case 95: /* SirLancelot */
        case 99: /* Trondead */
        case 100: /* Turmoil */
        case 102: /* VideoChess */
            return (g->terminal != 0) ? 0 : g->lives;
        default:
            return g->terminal ? 0 : 1;
    }
}

#endif /* CALE_GAMES_H */
