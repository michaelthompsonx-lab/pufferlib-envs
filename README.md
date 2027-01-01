# PufferLib C/CUDA Environments

High-performance pure-C / CUDA / PTX / CUTLASS rewrites of Python-bottlenecked RL environments for **PufferLib 5.0**, running thousands to tens of thousands of environments directly on CPU or GPU with zero Python overhead.

## Included Environments

| Suite | Tasks | Parity | Raw GPU Kernel SPS | PufferLib End-to-End PPO GPU SPS |
|---|---:|---|---:|---:|
| **[Atari 2600 / ALE](ocean/ale/)** | **104/104** official games (incl. Atari-57) | 104/104 byte-exact vs official ALE (CPU & GPU) | — | **909.6K** (3.64M Atari FPS, `N=16384`) |
| **[MiniGrid + BabyAI](ocean/minigrid/)** | **36** procedural tasks + `"all"` multi-task | 36/36 GPU vs CPU bit-exact + ASan/UBSan clean | **233M–296M** | **10.4M steady / 14.0M peak** (`N=16384`) |
| **[ControlGym PDE & Fluid Control](ocean/pde/)** | **8** nonlinear 1D/2D spectral PDEs (incl. 2D Navier-Stokes) | 8/8 FP64 DFT (`<6.2e-6`) + CUTLASS 3.9.2 / 3xTF32 (`<5e-4`) | **43.5M–73.0M** | **7.8M–8.4M** (`N=16384`, 8-dim continuous) |
| **[OpenSpiel / RLCard Cards](ocean/cards/)** | **4** games (`kuhn`, `leduc`, `nlhe`, `hanabi`) | 4/4 GPU vs CPU bit-exact + 200K/200K 7-card eval exact | **86.1M–134.0M** | **9.6M–10.3M steady / 14.4M peak** (`N=16384`) |
| **[Baba Is You / Sokoban](ocean/baba/)** | **12** rule-rewriting puzzles + `"all"` multi-task | 13/13 GPU vs CPU bit-exact + rule unit tests | **50.2M–65.0M** | **10.1M–10.3M steady / 14.6M peak** (`N=16384`) |
| **[SMACv2 (SC2 Micro)](ocean/smac/)** | **6** scenarios (`terran/protoss/zerg_5v5`, `mmm`, `8m_vs_9m`, `terran_10v10`) + `"all"` | 7/7 GPU vs CPU parity (`max_rew=0`, `max_obs<4e-6`) | **101.2M–109.6M** | **10.2M–10.4M steady / 14.2M peak** (`N=16384`) |
| **[Flatland (Railways)](ocean/flatland/)** | **4** scenarios (`small_5`, `medium_8`, `dense_12`, `malfunction_8`) + `"all"` | 5/5 GPU vs CPU bit-exact (`errors=0`) | **84.7M–98.3M** | **10.1M–10.6M** (`N=16384`) |
| **[Overcooked-AI](ocean/overcooked/)** | **5** classic NeurIPS layouts + `"all"` multi-task | 6/6 GPU vs CPU bit-exact (`errors=0`) | **188.0M–201.3M** | **11.2M–11.9M** (`N=16384`) |
| **[DeepCubeA / Cayley Puzzles](ocean/deepcube/)** | **4** tasks (`cube3`, `cube3_hard`, `puzzle15`, `lightsout`) + `"all"` | 5/5 GPU vs CPU bit-exact + exact Rubik's group-theory proofs | **112.3M–191.3M** | **10.7M–10.8M** (`N=16384`) |
| **[DeepMind Melting Pot](ocean/meltingpot/)** | **4** social dilemmas (`cleanup`, `harvest`, `commons`, `territory`) + `"all"` | 5/5 GPU vs CPU bit-exact (`errors=0`) | **62.6M–75.6M** | **10.3M–10.5M** (`N=16384`) |
| **[Dota 2 1v1 Solo Mid](ocean/dota1v1/)** | **4** Shadow Fiend scenarios (`sf_easy`, `sf_standard`, `sf_hard`, `sf_lasthit`) + `"all"` | 5/5 GPU vs CPU bit-exact (`errors=0`) | **70.1M–76.7M** | **10.1M** (`N=16384`) |
| **[DeckBuilders (Balatro & Slay the Spire)](ocean/deckbuilder/)** | **4** roguelike modes (`balatro`, `balatro_hard`, `sts_ironclad`, `sts_boss`) + `"all"` | 5/5 GPU vs CPU bit-exact (`errors=0`) | **69.6M–78.8M** | **9.7M–9.9M** (`N=16384`) |
| **[Highway-Env / MetaDrive](ocean/highway/)** | **5** driving scenarios (`highway`, `merge`, `roundabout`, `intersection`, `racetrack`) + `"all"` | 6/6 GPU vs CPU FP32 parity (`max_rew<2e-8`, `max_obs<2e-5`) | **78.5M–89.5M** | **10.5M–10.6M** (`N=16384`, 2D continuous) |
| **[ARC-AGI / ARCLE](ocean/arc/)** | **6** interactive grid synthesis families + `"all"` | 7/7 GPU vs CPU bit-exact (`errors=0`) | **65.4M–79.1M** | **10.5M–11.1M** (`N=16384`) |
| **[MicroRTS / Lux AI](ocean/rts/)** | **4** full RTS scenarios (`bases_workers`, `combat_rush`, `fog_skirmish`, `lux_harvest`) + `"all"` | 5/5 GPU vs CPU bit-exact (`errors=0`) | **41.5M–55.2M** | **10.0M–11.8M** (`N=16384`) |
| **[Procgen-16](ocean/procgen/)** | **16** procedural games (`coinrun`..`bossfight`) + `"all"` | 17/17 GPU vs CPU bit-exact (`errors=0`) | **46.2M–56.5M** | **10.7M–11.3M** (`N=16384`) |
| **[NES & Game Boy Retro (Native)](ocean/retro/)** | **4** zero-ROM classics (`mario`, `tetris`, `zelda`, `pokemon`) + `"all"` | 5/5 GPU vs CPU bit-exact (`errors=0`) | **73.1M–88.6M** | **11.0M–11.2M** (`N=16384`) |
| **[Hardware NES Emulator (6502 + 2C02)](ocean/nes/)** | Real `.nes` ROMs (Mappers 0–4) + built-in 6502 ROM (`smb`, `zelda`, `tetris`, `generic`) | 6502 ALU/JMP/Mapper unit tests + GPU vs CPU byte-exact (`errors=0`) | **2.99M** (11.97M NES FPS) | **4.1M** (16.4M NES FPS, `N=16384`) |
| **[Hardware Game Boy Emulator (SM83)](ocean/gb/)** | Real `.gb` ROMs (MBC0/1/2/3/5) + built-in SM83 ROM (`pokemon_red`, `gb_tetris`, `mario_land`, `generic`) | SM83 DAA/0xCB/Timer/MBC3 unit tests + GPU vs CPU byte-exact (`errors=0`) | **4.71M** (18.84M GB FPS) | **2.9M steady / 3.2M peak** (11.6M–12.8M GB FPS, `N=8192`) |
| **[Factorio Logistics (FLE)](ocean/factory/)** | **4** automation scenarios (`iron_smelting`, `gear_automation`, `green_science`, `rocket_part`) + `"all"` | 5/5 GPU vs CPU byte-exact (`errors=0`) + automated chain test | **42.4M–44.9M** (180M sim ticks/s) | **4.1M–6.4M steady / 9.4M peak** (`N=16384`, 87.6% win rate in 3.8s!) |

> **Hardware Emulators vs Native C/CUDA Suites:** `ale`, `nes`, and `gb` execute genuine console machine code (6507, Ricoh 2A03 6502, Sharp SM83) from real user-supplied `.bin`/`.nes`/`.gb` ROMs (with built-in original assembled test ROMs for `nes` and `gb` so CI and quickstart work out-of-the-box without copyrighted ROMs). The other 16 suites are native zero-Python C/CUDA/PTX/CUTLASS RL environments.

Benchmarks measured on a single **NVIDIA GeForce RTX 3080 Ti (12 GB, `sm_86`)** + AMD Ryzen 5 5500 (6C/12T).

---

## 1. Atari 2600 / ALE (`ocean/ale/`)

Pure-C / CUDA 6507 + TIA + PIA + bank-switching Atari 2600 emulator supporting all 104 official ALE ROMs (warp-cooperative 76-cycle scanline lockstep, compact 2-step 6507 decoder, zero-table SWAR TIA, flat 752-byte `CAleState`, O(1) GPU reset pool).

```bash
cp -r ocean/ale /path/to/PufferLib/ocean/ && cp config/ale.ini /path/to/PufferLib/config/
cd /path/to/PufferLib && git apply /path/to/pufferlib-envs/patches/pufferl_gpu_action_mask.patch
bash build.sh ale puffer_ale_gpu --cu
ALE_ROM_DIR=/path/to/roms ./puffer_ale_gpu.gpu train --env.rom=breakout --vec.total_agents=16384 --train.horizon=16
```
*(Atari 2600 `.bin` ROMs are not included; provide them via `ALE_ROM_DIR` or `resources/atari_roms/`.)*

---

## 2. MiniGrid + BabyAI (`ocean/minigrid/`)

Pure-C / CUDA procedural gridworld suite matching Farama MiniGrid + BabyAI object/color/state IDs, single-register 64-bit 7×7 egocentric line-of-sight occlusion (`Grid.process_vis`), 16-bit packed cells, and 160-float `bf16x2` observations across **36 procedural tasks + `"all"` multi-task mode**.

```bash
cp -r ocean/minigrid /path/to/PufferLib/ocean/ && cp config/minigrid.ini /path/to/PufferLib/config/
bash build.sh minigrid puffer_minigrid_gpu --cu
./puffer_minigrid_gpu.gpu train --env.task=doorkey_8x8 --vec.total_agents=16384 --train.horizon=32
```

---

## 3. ControlGym PDE & Fluid Control (`ocean/pde/`)

Pure-C / CUDA **Ampere Tensor Core (`3xTF32` PTX `mma.sync.aligned.m16n8k8`)** implicit-explicit (IMEX) spectral PDE control suite with 8 continuous Gaussian control actuators and 72-float observations across **8 nonlinear PDEs** (`burgers`, `ks`, `allen_cahn`, `conv_diff`, `wave`, `fisher_kpp`, `ginzburg_landau`, `ns2d` 2D incompressible Kolmogorov Navier-Stokes). Matches CUTLASS 3.9.2 `OpMultiplyAddFastF32` & CPU FP32 to `< 5e-4` and independent FP64 DFT to `< 6.2e-6`.

```bash
cp -r ocean/pde /path/to/PufferLib/ocean/ && cp config/pde.ini /path/to/PufferLib/config/
bash build.sh pde puffer_pde_gpu --cu
./puffer_pde_gpu.gpu train --env.task=ns2d --vec.total_agents=16384 --train.horizon=32
```

---

## 4. OpenSpiel / RLCard Imperfect-Information Card Suite (`ocean/cards/`)

Pure-C / CUDA card game suite (`sizeof(CCardsState) = 176 bytes`) with exact GPU legal action masking (`PUF_ENV_ACTION_MASK`), zero-local-memory vectorized `uint4` BF16 obs writes, and a **zero-table PTX bitmask 7-card Texas Hold'em hand evaluator** (200K/200K bit-exact): `kuhn`, `leduc`, `nlhe` (100 BB Heads-Up NLHE), and `hanabi` (2-player cooperative HLE rules).

```bash
cp -r ocean/cards /path/to/PufferLib/ocean/ && cp config/cards.ini /path/to/PufferLib/config/
bash build.sh cards puffer_cards_gpu --cu
./puffer_cards_gpu.gpu train --env.game=nlhe --vec.total_agents=16384 --train.horizon=32
```

---

## 5. Baba Is You & Sokoban Rule-Grid Suite (`ocean/baba/`)

Pure-C / CUDA **64-bit bitboard** Baba Is You & Sokoban engine (`sizeof(CBabaState) = 192 bytes`, 19 overlapping `uint64_t` bitboards) with PTX bitwise `NOUN IS PROP` / `NOUN1 IS NOUN2` rule parsing, simultaneous push-chains, `SINK` bridge-building, and 256-float obs including an explicit `6×6` active-rule matrix across **12 tasks + `"all"`**.

```bash
cp -r ocean/baba /path/to/PufferLib/ocean/ && cp config/baba.ini /path/to/PufferLib/config/
bash build.sh baba puffer_baba_gpu --cu
./puffer_baba_gpu.gpu train --env.task=break_stop --vec.total_agents=16384 --train.horizon=32
```

---

## 6. SMACv2 — StarCraft II Tactical Micro (`ocean/smac/`)

Pure-C / CUDA decentralized CTDE parameter-sharing StarCraft II micro engine (`sizeof(CSmacState) = 544 bytes`) with exact Terran/Protoss/Zerg unit archetypes (Marine, Marauder, Medivac healing, Stalker/Zealot/Colossus shields + regen + splash, Zergling/Baneling AoE/Hydralisk), procedural SMACv2 `reflect` + `surround` spawns, built-in SC2 enemy AI, and exact GPU legal action masking (`PUF_ENV_ACTION_MASK`):
- **6 Scenarios + `"all"`**: `terran_5v5`, `protoss_5v5`, `zerg_5v5`, `mmm` (10v10), `8m_vs_9m`, `terran_10v10`.

```bash
cp -r ocean/smac /path/to/PufferLib/ocean/ && cp config/smac.ini /path/to/PufferLib/config/
bash build.sh smac puffer_smac_gpu --cu
./puffer_smac_gpu.gpu train --env.scenario=mmm --vec.total_agents=16384 --train.horizon=32
```

---

## 7. Flatland — Multi-Train Railway Routing (`ocean/flatland/`)

Pure-C / CUDA Flatland railway routing engine (`sizeof(CFlatlandState) = 736 bytes`) implementing exact 16-bit Flatland directional rail transition matrices per cell, procedural multi-corridor connected railway networks with switches & passing sidings, collision-free simultaneous tick resolution, stochastic malfunctions, 3-branch 12-cell Flatland `TreeObs` lookahead (`128` floats), and exact GPU legal action masking (`PUF_ENV_ACTION_MASK`):
- **4 Scenarios + `"all"`**: `small_5`, `medium_8`, `dense_12`, `malfunction_8`.

```bash
cp -r ocean/flatland /path/to/PufferLib/ocean/ && cp config/flatland.ini /path/to/PufferLib/config/
bash build.sh flatland puffer_flatland_gpu --cu
./puffer_flatland_gpu.gpu train --env.scenario=malfunction_8 --vec.total_agents=16384 --train.horizon=32
```

---

## 8. Overcooked-AI — 2-Chef Cooperative Kitchen (`ocean/overcooked/`)

Pure-C / CUDA Overcooked-AI engine (`sizeof(COvercookedState) = 144 bytes`) implementing decentralized 2-chef CTDE parameter-sharing coordination, counter item hand-offs, 3-onion 20-tick soup pots, dish plating, and delivery across all **5 classic NeurIPS layouts + `"all"`**: `cramped_room`, `asymmetric_advantages`, `coordination_ring`, `forced_coordination`, `counter_circuit`.

```bash
cp -r ocean/overcooked /path/to/PufferLib/ocean/ && cp config/overcooked.ini /path/to/PufferLib/config/
bash build.sh overcooked puffer_overcooked_gpu --cu
./puffer_overcooked_gpu.gpu train --env.layout=cramped_room --vec.total_agents=16384 --train.horizon=32
```

---

## 9. DeepCubeA / Cayley Group Puzzles (`ocean/deepcube/`)

Pure-C / CUDA Cayley group combinatorial puzzle suite (`sizeof(CDeepCubeState) = 112 bytes`) featuring exact Kociemba/Singmaster 3×3×3 Rubik's Cube half-turn metric algebra (verified $M^4=I$, $(RUR'U')^6=I$, $(RU)^{105}=I$, $(FL)^{105}=I$, $(DB)^{105}=I$), auto-curriculum reverse-walk scrambles (100% guaranteed solvable), exact GPU legal action masking (`PUF_ENV_ACTION_MASK`), 15-Puzzle, and 4×4 LightsOut GF(2):
- **4 Tasks + `"all"`**: `cube3`, `cube3_hard` (26-move deep scrambles), `puzzle15`, `lightsout`.

```bash
cp -r ocean/deepcube /path/to/PufferLib/ocean/ && cp config/deepcube.ini /path/to/PufferLib/config/
bash build.sh deepcube puffer_deepcube_gpu --cu
./puffer_deepcube_gpu.gpu train --env.task=cube3 --vec.total_agents=16384 --train.horizon=32
```

---

## 10. DeepMind Melting Pot Social Dilemmas (`ocean/meltingpot/`)

Pure-C / CUDA Melting Pot engine (`sizeof(CMeltingPotState) = 288 bytes`) with 4 mixed-motive substrates (`cleanup`, `harvest`, `commons`, `territory` + `"all"`), heterogeneous background populations (Cooperators, Free-Riders, Reciprocators), density-dependent apple regrowth, river pollution dynamics, and clean/claim/zap beams.

```bash
cp -r ocean/meltingpot /path/to/PufferLib/ocean/ && cp config/meltingpot.ini /path/to/PufferLib/config/
bash build.sh meltingpot puffer_meltingpot_gpu --cu
./puffer_meltingpot_gpu.gpu train --env.scenario=cleanup --vec.total_agents=16384 --train.horizon=32
```

---

## 11. Dota 2 1v1 Solo Mid — OpenAI Five Shadow Fiend Mirror (`ocean/dota1v1/`)

Pure-C / CUDA integer fixed-point Shadow Fiend 1v1 Solo Mid engine (`sizeof(CDota1v1State) = 400 bytes`) featuring Necromastery souls (0..20, +2 dmg/soul), Shadowraze Q/W/E (200/450/700 range, 250 AoE, +50 stacking bonus dmg), Requiem of Souls, 3-melee + 1-ranged creep waves with last-hitting & denying, Tier-1 tower aggro, river high-ground 25% miss chance, power runes, and exact GPU legal action masking: `sf_easy`, `sf_standard`, `sf_hard`, `sf_lasthit` + `"all"`.

```bash
cp -r ocean/dota1v1 /path/to/PufferLib/ocean/ && cp config/dota1v1.ini /path/to/PufferLib/config/
bash build.sh dota1v1 puffer_dota1v1_gpu --cu
./puffer_dota1v1_gpu.gpu train --env.scenario=sf_standard --vec.total_agents=16384 --train.horizon=32
```

---

## 12. Balatro & Slay the Spire Deckbuilding Roguelikes (`ocean/deckbuilder/`)

Pure-C / CUDA deckbuilding roguelike suite (`sizeof(CDeckBuilderState) = 240 bytes`) with exact GPU legal action masking (`PUF_ENV_ACTION_MASK`):
- **Balatro (`balatro`, `balatro_hard`)**: PTX bitmask 1..5-card poker evaluator, Chips × Mult scoring, 16 Balatro Jokers (flat mult, suit mult, chips, scaling Green, multiplicative `x1.5`/`x2`/`x3`), Planet hand levels, and Shop economy across Antes 1..8.
- **Slay the Spire (`sts_ironclad`, `sts_boss`)**: Ironclad draw/hand/discard/exhaust loop, 16 authentic cards, Block/Strength/Vulnerable/Weak/Metallicize/Demon Form, telegraphed enemy intents, post-combat 3-card drafts, and Rest Sites.

```bash
cp -r ocean/deckbuilder /path/to/PufferLib/ocean/ && cp config/deckbuilder.ini /path/to/PufferLib/config/
bash build.sh deckbuilder puffer_deckbuilder_gpu --cu
./puffer_deckbuilder_gpu.gpu train --env.task=sts_ironclad --vec.total_agents=16384 --train.horizon=32
```

---

## 13. Highway-Env / MetaDrive Autonomous Driving (`ocean/highway/`)

Pure-C / CUDA 2D continuous kinematic bicycle driving suite (`sizeof(CHighwayState) = 352 bytes`, 2-dim continuous steering + throttle/brake) with Treiber IDM car-following NPC traffic, exact 2-disc oriented collision detection, 32-ray 360° analytical lidar, 8 nearest NPC kinematics, and 5 route waypoints across **5 scenarios + `"all"`**: `highway`, `merge`, `roundabout`, `intersection`, `racetrack`.

```bash
cp -r ocean/highway /path/to/PufferLib/ocean/ && cp config/highway.ini /path/to/PufferLib/config/
bash build.sh highway puffer_highway_gpu --cu
./puffer_highway_gpu.gpu train --env.scenario=highway --vec.total_agents=16384 --train.horizon=32
```

---

## 14. ARC-AGI / ARCLE Interactive Grid Synthesis (`ocean/arc/`)

Pure-C / CUDA interactive ARC-AGI engine (`sizeof(CArcState) = 288 bytes`) generating procedural in-context `(demo_in -> demo_out)` pairs and an editable 8×8 canvas with 16 ARCLE actions (cursor move, 6-color paint, 64-bit bitboard flood-fill, FlipH/FlipV, Rot90, Gravity, Submit) across **6 reasoning families + `"all"`**: `symmetry`, `gravity`, `flood`, `pattern`, `denoise`, `recolor`.

```bash
cp -r ocean/arc /path/to/PufferLib/ocean/ && cp config/arc.ini /path/to/PufferLib/config/
bash build.sh arc puffer_arc_gpu --cu
./puffer_arc_gpu.gpu train --env.task=symmetry --vec.total_agents=16384 --train.horizon=32
```

---

## 15. MicroRTS & Lux AI Full RTS Suite (`ocean/rts/`)

Pure-C / CUDA full real-time strategy engine (`sizeof(CRtsState) = 304 bytes`) with resource harvesting, Worker/Base/Barracks production trees, Light/Heavy/Ranged combat units, 64-bit Fog of War bitboard visibility, scripted rush AI, and exact GPU legal action masking (`PUF_ENV_ACTION_MASK`): `bases_workers`, `combat_rush`, `fog_skirmish`, `lux_harvest` + `"all"`.

```bash
cp -r ocean/rts /path/to/PufferLib/ocean/ && cp config/rts.ini /path/to/PufferLib/config/
bash build.sh rts puffer_rts_gpu --cu
./puffer_rts_gpu.gpu train --env.scenario=bases_workers --vec.total_agents=16384 --train.horizon=32
```

---

## 16. Procgen-16 Procedural Generalization Suite (`ocean/procgen/`)

Pure-C / CUDA fixed-point Procgen suite (`sizeof(CProcgenState) = 384 bytes`) implementing **all 16 OpenAI Procgen games + `"all"` generalist mode** (`coinrun`, `starpilot`, `caveflyer`, `dodgeball`, `fruitbot`, `chaser`, `miner`, `jumper`, `leaper`, `maze`, `bigfish`, `heist`, `climber`, `plunder`, `ninja`, `bossfight`) with procedural DFS mazes, 2D platformer/shmup/bullet-hell physics, and the official 15-action Procgen interface.

```bash
cp -r ocean/procgen /path/to/PufferLib/ocean/ && cp config/procgen.ini /path/to/PufferLib/config/
bash build.sh procgen puffer_procgen_gpu --cu
./puffer_procgen_gpu.gpu train --env.game=coinrun --vec.total_agents=16384 --train.horizon=32
```

---

## 17. NES & Game Boy Retro Classics — Zero-ROM Native (`ocean/retro/`)

Zero-ROM-required pure-C / CUDA retro console suite (`sizeof(CRetroState) = 336 bytes`) implementing authentic mechanics for **4 iconic NES/Game Boy RL benchmarks + `"all"`**: `mario` (128-tile scrolling platformer with pipes, stomps, fireballs, Flagpole), `tetris` (10×20 bitboard 7-bag SRS Guideline Tetris with Hold & Hard Drop), `zelda` (3×3-room dungeon crawler with Sword/Beam, keys, Triforce boss), and `pokemon` (16×16 Kanto exploration + Gen-1 Type-Chart Gym Battles).

```bash
cp -r ocean/retro /path/to/PufferLib/ocean/ && cp config/retro.ini /path/to/PufferLib/config/
bash build.sh retro puffer_retro_gpu --cu
./puffer_retro_gpu.gpu train --env.game=mario --vec.total_agents=16384 --train.horizon=32
```

---

## 18. Hardware NES Emulator — Ricoh 2A03 6502 + 2C02 PPU (`ocean/nes/`)

True hardware-accurate pure-C / CUDA NES emulator (`sizeof(CNesState) = 6,704 bytes`, shared read-only `CNesRom` uploaded once to GPU global memory across all parallel consoles) executing genuine 6502 machine code:
- **CPU**: Ricoh 2A03 (6502 binary-only ADC/SBC, exact `$6C` indirect JMP page-wrap bug, NMI/IRQ/RESET, idle-wait fast-forward).
- **PPU & Bus**: 2C02 register I/O (`$2000–$2007` with exact delayed read buffer & latch), nametable H/V mirroring, 262-scanline NTSC timing with Sprite-0-Hit & VBlank NMI, `$4014` OAM DMA, `$4016` serial joypad shift register.
- **Mappers**: iNES Mappers **0 (NROM)**, **1 (MMC1)**, **2 (UxROM)**, **3 (CNROM)**, and **4 (MMC3 incl. scanline IRQ)** — covers Super Mario Bros., Legend of Zelda, NES Tetris, Contra, Metroid, Super Mario Bros. 3, etc.
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled 6502 NES ROM when no external `.nes` path is given, plus RAM-watch reward/done profiles (`smb`, `zelda`, `tetris`, `generic`) when loading external ROMs via `--env.rom=/path/to/game.nes` or `NES_ROM_PATH`.

```bash
cp -r ocean/nes /path/to/PufferLib/ocean/ && cp config/nes.ini /path/to/PufferLib/config/
bash build.sh nes puffer_nes_gpu --cu
# Built-in assembled 6502 ROM:
./puffer_nes_gpu.gpu train --vec.total_agents=16384 --train.horizon=32
# Or any real external .nes ROM (not included):
NES_ROM_PATH=/path/to/smb.nes ./puffer_nes_gpu.gpu train --env.profile=smb --vec.total_agents=16384
```

---

## 19. Hardware Game Boy Emulator — Sharp SM83 (`ocean/gb/`)

True hardware-accurate pure-C / CUDA Game Boy (DMG-01) emulator (`sizeof(CGbState) = 49,904 bytes`, shared read-only up to 2 MB `CGbRom` uploaded once to GPU global memory across all parallel consoles) executing genuine Sharp SM83 machine code:
- **CPU**: Complete Sharp SM83 (all 256 base opcodes + all 256 `0xCB` bit/shift/rotate opcodes, exact `DAA`, `HALT` + HALT bug, `EI` 1-instruction delay, VBlank/STAT/Timer/Serial/Joypad interrupts, cycle-exact `HALT` fast-forward).
- **Hardware & Bus**: 8 KB WRAM, 8 KB VRAM, 32 KB cartridge SRAM (4 × 8 KB banks), OAM + `$FF46` OAM DMA, HRAM, `$FF00` active-low joypad matrix, DIV/TIMA/TMA/TAC timer with overflow IRQ, 154-scanline × 456-dot PPU timing (LY/LYC/STAT/VBlank).
- **Cartridge MBCs**: **ROM-only**, **MBC1**, **MBC2**, **MBC3 (incl. RTC)**, and **MBC5** — covers Pokemon Red/Blue/Yellow/Gold/Silver, Game Boy Tetris, Super Mario Land, Zelda: Link's Awakening, etc.
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled SM83 `.gb` ROM when no external `.gb` path is given, plus exact WRAM reward/exploration profiles (`pokemon_red` with `$D35E` map / `$D361-$D362` coords / `$D356` badges / `$D163` party + 2048-bit coordinate novelty bitset, `gb_tetris`, `mario_land`, `generic`) via `--env.rom=/path/to/pokemon_red.gb` or `GB_ROM_PATH`.

```bash
cp -r ocean/gb /path/to/PufferLib/ocean/ && cp config/gb.ini /path/to/PufferLib/config/
bash build.sh gb puffer_gb_gpu --cu
# Built-in assembled SM83 ROM:
./puffer_gb_gpu.gpu train --vec.total_agents=8192 --train.horizon=32
# Or any real external .gb ROM (not included):
GB_ROM_PATH=/path/to/pokemon_red.gb ./puffer_gb_gpu.gpu train --env.profile=pokemon_red --vec.total_agents=8192
```

---

## 20. Factorio Logistics Automation — FLE (`ocean/factory/`)

Pure-C / CUDA Factorio grid automation engine (`sizeof(CFactState) = 512 bytes`, 100-bit occupied-entity bitboard with PTX `ctz64`) simulating electric/burner mining drills, furnaces (iron/copper/steel), assembling machines (gears, copper cables, electronic circuits, Red & Green Science packs), behind-to-front inserters, collision-free transport belts, coal-fueled power networks, and exact GPU legal action masking (`PUF_ENV_ACTION_MASK`):
- **4 Scenarios + `"all"`**: `iron_smelting`, `gear_automation`, `green_science`, `rocket_part`.

```bash
cp -r ocean/factory /path/to/PufferLib/ocean/ && cp config/factory.ini /path/to/PufferLib/config/
bash build.sh factory puffer_factory_gpu --cu
./puffer_factory_gpu.gpu train --env.scenario=green_science --vec.total_agents=16384 --train.horizon=32
```
