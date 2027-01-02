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
| **[Hardware Game Boy / GBC Emulator (SM83)](ocean/gb/)** | Real `.gb`/`.gbc` ROMs (DMG + CGB-001, MBC0/1/2/3/5) + built-in SM83 ROM (`pokemon_red`, `pokemon_crystal`, `gb_tetris`, `mario_land`, `generic`) | SM83 DAA/0xCB/Timer/MBC3/CGB SVBK+VBK+GDMA+2x unit tests + GPU vs CPU byte-exact (`errors=0`) | **4.30M** (17.18M GB/GBC FPS) | **3.2M** (12.8M GB/GBC FPS, `N=8192`) |
| **[Factorio Logistics (FLE)](ocean/factory/)** | **4** automation scenarios (`iron_smelting`, `gear_automation`, `green_science`, `rocket_part`) + `"all"` | 5/5 GPU vs CPU byte-exact (`errors=0`) + automated chain test | **42.4M–44.9M** (180M sim ticks/s) | **4.1M–6.4M steady / 9.4M peak** (`N=16384`, 87.6% win rate in 3.8s!) |
| **[Pokemon Showdown 6v6 / VGC](ocean/showdown/)** | **4** formats (`ou_6v6`, `vgc_4v4`, `random_battle`, `qwilfish_cup`) + `"all"` | 5/5 GPU vs CPU byte-exact (`errors=0`) + 18×18 type chart | **59.0M–70.3M** | **10.3M** (`N=16384`) |
| **[Grid2Op IEEE-14 Power Grid](ocean/grid2op/)** | **4** L2RPN grids (`ieee14_base`, `ieee14_n1`, `ieee14_renewable`, `ieee14_cascade`) + `"all"` | KCL `<1.4e-5 MW` + 5/5 FP32 parity (`max_rew=0`, `max_obs<1.2e-6`) | **34.4M–39.5M** | **8.8M** (`N=16384`) |
| **[AlphaChip VLSI Placement](ocean/chip/)** | **4** netlists (`tpu_small`, `soc_dense`, `memory_ring`, `clock_tree`) + `"all"` | 5/5 GPU vs CPU byte-exact (`errors=0`) | **63.7M–78.6M** | **8.6M** (`N=16384`, 36-action masked) |
| **[CybORG / CAGE-2 Cyber Defense](ocean/cyber/)** | **4** scenarios (`bline`, `meander`, `enterprise_hard`, `zero_day`) + `"all"` | 5/5 GPU vs CPU byte-exact (`errors=0`) | **116.8M–128.3M** | **4.8M** (`N=16384`, 28-action masked) |
| **[Limit Order Book / ABIDES Trading](ocean/lob/)** | **4** market regimes (`market_making`, `optimal_exec`, `flash_crash`, `multi_regime`) + `"all"` | 5/5 GPU vs CPU FP32 parity (`max_rew<1.6e-4`, `max_obs<2.3e-5`) | **112.0M–116.9M** | **11.8M** (`N=16384`) |
| **[Surface-Code QEC (`d=5`/`d=6`)](ocean/qec/)** | **4** decoders (`surface_d5`, `surface_d6`, `biased_noise`, `multi_round`) + `"all"` | Stabilizer/homology proof + 5/5 byte-exact (`errors=0`) | **115.2M–137.4M** | **8.8M** (`N=16384`, 37-action masked) |
| **[Settlers of Catan (Catanatron)](ocean/catan/)** | **4** modes (`standard_2p`, `standard_4p`, `fast_cities`, `rich_ports`) + `"all"` | 5/5 GPU vs CPU byte-exact (`errors=0`) | **62.5M–80.7M** | **9.8M** (`N=16384`, 36-action masked) |
| **[Bio Folding & Eterna RNA Design](ocean/bio/)** | **4** bio tasks (`hp2d_fold`, `hp3d_fold`, `rna_hairpin`, `rna_multi`) + `"all"` | 5/5 GPU vs CPU byte-exact (`errors=0`) | **76.7M–97.7M** | **9.6M** (`N=16384`, 6-action masked) |
| **[Hardware GBA Emulator (ARM7TDMI)](ocean/gba/)** | Real `.gba` ROMs (up to 32 MB) + built-in ARM+Thumb ROM (`pokemon_emerald`, `pokemon_firered`, `advance_wars`, `generic`) | ARM/Thumb BX/UMULL/DMA3/Timer0/HLE BIOS SWI tests + GPU vs CPU byte-exact (`errors=0`) | **3.23M** (12.93M GBA FPS) | **3.2M** (12.8M GBA FPS, `N=4096`) |
| **[Hardware SNES Emulator (65C816)](ocean/snes/)** | Real `.sfc`/`.smc` LoROM/HiROM ROMs (up to 6 MB) + built-in 65C816 ROM (`smw`, `alttp`, `super_metroid`, `generic`) | 65C816 Native 16-bit/XBA/HW Mul-Div/DMA tests + GPU vs CPU byte-exact (`errors=0`) | **2.19M** (8.78M SNES FPS) | **2.9M** (11.6M SNES FPS, `N=4096`) |
| **[Diplomacy (No-Press 7-Power)](ocean/diplomacy/)** | **4** maps (`europe_7p`, `france_duel`, `italy_med`, `russia_east`) + `"all"` | 1v1 bounce & 2v1 Support-Move adjudicator tests + 5/5 byte-exact (`errors=0`) | **39.7M–47.5M** | **8.3M** (`N=16384`, 32-action masked) |
| **[Job-Shop Scheduling & 2D Bin Packing](ocean/jssp/)** | **4** benchmarks (`taillard_8x8`, `fjsp_routing`, `breakdown_shop`, `bin_pack_2d`) + `"all"` | Taillard 8×8 Gantt `C_max >= LB` invariant + 5/5 byte-exact (`errors=0`) | **89.5M–103.7M** | **9.4M** (`N=16384`, 24-action masked) |
| **[CompilerGym (LLVM / MLIR Auto-Tuning)](ocean/compiler/)** | **4** workloads (`matmul_kernel`, `branch_heavy`, `mem_bound`, `code_size`) + `"all"` | MatMul LLVM pipeline `4.93x` speedup proof + 5/5 byte-exact (`errors=0`) | **108.9M–135.0M** | **10.2M** (`N=16384`, 20-action masked) |
| **[Vehicle Routing (CVRP / VRPTW / PDP)](ocean/routing/)** | **4** problems (`cvrp_32`, `vrptw_32`, `pdp_16`, `dynamic_vrp`) + `"all"` | Fixed-point `isqrt` exact NN check (`32/32`) + 5/5 byte-exact (`errors=0`) | **71.5M–83.9M** | **9.7M** (`N=16384`, 33-action masked) |
| **[CDCL SAT / MaxSAT / Coloring](ocean/sat/)** | **4** benchmarks (`sat_3sat`, `sat_unsat`, `sat_coloring`, `sat_maxsat`) + `"all"` | Bitmask BCP chain + planted 3-SAT + PHP(4,3) UNSAT proof + 5/5 byte-exact (`errors=0`) | **18.6M–51.0M** | **8.7M** (`N=16384`, 32-action masked, 100% solve) |
| **[K8s GPU DAG & Datacenter Thermal](ocean/k8s/)** | **4** workloads (`gpu_dag`, `thermal_dc`, `slo_burst`, `carbon_aware`) + `"all"` | DAG precedence mask + ECO/TURBO thermal/PUE physics + 5/5 byte-exact (`errors=0`) | **67.2M–69.0M** | **10.1M** (`N=16384`, 36-action masked, 100% win) |
| **[De Novo Molecular Graph (Chem)](ocean/chem/)** | **4** drug tasks (`qed_drug`, `logp_opt`, `tpsa_target`, `scaffold_match`) + `"all"` | Fluorobenzene 6-ring/aromatic + 50-ep valency invariant + 5/5 byte-exact (`errors=0`) | **63.7M–64.1M** | **7.4M** (`N=16384`, 32-action masked) |
| **[Hardware Sega Genesis Emulator (68000)](ocean/genesis/)** | Real `.md`/`.bin`/`.gen` ROMs (up to 4 MB) + built-in 68K ROM (`sonic1`, `sonic2`, `streets_of_rage`, `generic`) | MC68000 MULU/DIVU/DBRA/MOVEM + VDP VRAM + Level-6 VBlank IRQ + byte-exact (`errors=0`) | **3.30M** (13.21M Genesis FPS) | **3.5M** (14.0M Genesis FPS, `N=4096`, 96.6% win) |
| **[Riichi Mahjong (4-Player / MJX)](ocean/mahjong/)** | **4** modes (`riichi_4p`, `chinitsu_flush`, `speed_tenpai`, `defense_riichi`) + `"all"` | Exact 34-tile Shanten/Agari + Yaku/Dora/Furiten unit tests + 5/5 byte-exact (`errors=0`) | **0.68M–4.78M** | **3.9M** (`N=16384`, 42-action masked) |
| **[Multi-Echelon Supply Chain (OR-Gym)](ocean/supply/)** | **4** chains (`beer_game`, `perishable_cold`, `disruption_net`, `seasonal_surge`) + `"all"` | Beer Game base-stock 100% fill (`$3356.58`) + FIFO spoilage + 5/5 byte-exact (`errors=0`) | **116.4M–137.8M** | **8.9M** (`N=16384`, 28-action masked, 57.7% win) |
| **[Tokamak Fusion Plasma Control](ocean/tokamak/)** | **4** plasmas (`vde_stabilize`, `shape_track`, `droplet_divertor`, `elm_mitigate`) + `"all"` | Open-loop VDE disruption + PD 200/200 win + 5/5 FP32 parity (`max_rew<=6e-8`) | **159.8M–173.6M** | **10.9M** (`N=16384`, 8D continuous) |
| **[Hardware Sega Master System / GG (Z80)](ocean/sms/)** | Real `.sms`/`.gg` ROMs (up to 1 MB, Sega Mapper) + built-in Z80 ROM (`alex_kidd`, `sonic_sms`, `phantasy_star`, `generic`) | Z80 `DJNZ`/`EXX`/`LDIR` + 315-5124 VDP + IRQ + 64-console byte-exact (`errors=0`) | **5.13M** (20.54M SMS FPS) | **5.8M** (23.2M SMS FPS, `N=8192`, 94.3% win) |
| **[Urban Traffic Signal Control (SUMO)](ocean/traffic/)** | **4** grids (`grid_4x4`, `rush_hour`, `spillback_jam`, `ev_preempt`) + `"all"` | Max-Pressure vs idle (`2145` vs `779`) + EV green-wave + 5/5 byte-exact (`errors=0`) | **88.6M–100.5M** | **10.9M** (`N=16384`, 25-action masked) |
| **[Wildfire Spread & Aerial Dispatch](ocean/wildfire/)** | **4** fronts (`forest_front`, `wind_shift`, `crown_ember`, `dual_ignition`) + `"all"` | Rothermel wind spread vs aerial tanker 12/12 save + 5/5 byte-exact (`errors=0`) | **48.3M–53.2M** | **8.4M** (`N=16384`, 34-action masked, 76.5%–80.2% win) |
| **[6-DOF Orbital Rendezvous & Docking](ocean/orbital/)** | **4** missions (`cw_dock`, `debris_dodge`, `tumble_capture`, `fuel_optimal`) + `"all"` | Clohessy–Wiltshire PD dock (`47t`, `93.6%` fuel) + 5/5 FP32 parity (`max_rew<=2.7e-6`) | **272.2M–329.1M** | **12.7M** (`N=16384`, 6D continuous) |
| **[Hardware PC Engine / TG-16 (HuC6280)](ocean/pce/)** | Real `.pce` HuCard ROMs (up to 1 MB) + built-in HuC6280 ROM (`bonk`, `rygar`, `bomberman`, `generic`) | HuC6280 `TAM`/`TMA`/`TII`/`SXY`/`ST0-2` + VDC VRAM + IRQ1 + 64-console byte-exact (`errors=0`) | **1.38M–1.90M** (5.52M–7.59M PCE FPS) | **1.9M** (7.6M PCE FPS, `N=4096`, 99.8% win) |
| **[5G/6G MIMO OpenRAN Wireless](ocean/wireless/)** | **4** modes (`embb_throughput`, `urllc_latency`, `interference_jam`, `green_ran`) + `"all"` | Shannon SINR + URLLC 0-drop Max-C/I win (`535` pkts) + 5/5 byte-exact (`errors=0`) | **130.9M–136.1M** | **10.2M** (`N=16384`, 33-action masked) |
| **[Smart Building HVAC & Microgrid](ocean/hvac/)** | **4** climates (`summer_peak`, `solar_microgrid`, `heatwave_dr`, `multi_season`) + `"all"` | 4-zone RC thermal + ToU BESS 96/96 comfort (`$14.66`) + 5/5 FP32 parity (`max_rew<=1.9e-6`) | **119.8M–132.6M** | **12.6M** (`N=16384`, 6D continuous) |
| **[Combinatorial Spectrum & RTB Auction](ocean/auction/)** | **4** markets (`first_price_rtb`, `spectrum_combo`, `vickrey_budget`, `adversarial_sniper`) + `"all"` | Winner's curse (`-$266`) vs 80%-shade+synergy (`+$194`) + 5/5 byte-exact (`errors=0`) | **69.0M–71.0M** | **10.5M** (`N=16384`, 25-action masked) |
| **[Hardware Bandai WonderSwan (V30MZ x86)](ocean/wonderswan/)** | Real `.ws`/`.wsc` ROMs (up to 1 MB) + built-in 16-bit x86 ROM (`gunpey`, `ff1_ws`, `klonoa`, `generic`) | NEC V30MZ 16-bit x86 `LOOP`/`MUL`/`SHL`/`REP MOVSW` + `$B5` keypad + `INT 0x0E` + byte-exact (`errors=0`) | **1.83M** (7.31M WS FPS) | **1.2M** (4.8M WS FPS, `N=4096`, 100.0% win) |

> **Live Raylib Visuals (50 / 50 Suites):** Every single environment — all 9 hardware console emulators (authentic PPU/VDP framebuffers + CPU telemetry) and all 41 native C/CUDA suites (bespoke domain dashboards, boards, grids, arenas, and physics cross-sections) — ships with live `puf_render` Raylib 5.5 visuals in **both** CPU (`./build.sh <env> --cpu && ./<env> eval`) and GPU (`./build.sh <env> --cu && ./puffer.gpu eval`) modes, with **zero overhead** during headless GPU training.

> **Hardware Emulators vs Native C/CUDA Suites:** `ale`, `nes`, `gb`, `gba`, `snes`, `genesis`, `sms`, `pce`, and `wonderswan` execute genuine console machine code (6507, Ricoh 2A03 6502, Sharp SM83 DMG/CGB, ARM7TDMI ARM+Thumb, WDC 65C816, Motorola 68000, Zilog Z80, Hudson HuC6280, NEC V30MZ 16-bit x86) from real user-supplied `.bin`/`.nes`/`.gb`/`.gbc`/`.gba`/`.sfc`/`.smc`/`.md`/`.gen`/`.sms`/`.gg`/`.pce`/`.ws`/`.wsc` ROMs (with built-in original assembled test ROMs for `nes`, `gb`, `gba`, `snes`, `genesis`, `sms`, `pce`, and `wonderswan` so CI and quickstart work out-of-the-box without copyrighted ROMs). The other 41 suites are native zero-Python C/CUDA/PTX/CUTLASS RL environments.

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

## 19. Hardware Game Boy & Game Boy Color Emulator — Sharp SM83 (`ocean/gb/`)

True hardware-accurate pure-C / CUDA Game Boy & Game Boy Color (DMG-01 + CGB-001) emulator (`sizeof(CGbState) = 82,816 bytes`, shared read-only up to 2 MB `CGbRom` uploaded once to GPU global memory across all parallel consoles) executing genuine Sharp SM83 machine code:
- **CPU**: Complete Sharp SM83 (all 256 base opcodes + all 256 `0xCB` bit/shift/rotate opcodes, exact `DAA`, `HALT` + HALT bug, `EI` 1-instruction delay, VBlank/STAT/Timer/Serial/Joypad interrupts, cycle-exact `HALT` fast-forward, **CGB double-speed `KEY1` + `STOP` 8.388 MHz mode**).
- **Hardware & Bus**: **32 KB banked CGB WRAM** (`$FF70` SVBK, 8 × 4 KB banks), **16 KB banked CGB VRAM** (`$FF4F` VBK, 2 × 8 KB banks), 32 KB cartridge SRAM (4 × 8 KB banks), **CGB GDMA/HDMA** (`$FF51-$FF55`), **CGB BG/OBJ Palette RAM** (`$FF68-$FF6B`), OAM + `$FF46` OAM DMA, HRAM, `$FF00` active-low joypad matrix, DIV/TIMA/TMA/TAC timer with overflow IRQ, 154-scanline × 456-dot PPU timing (LY/LYC/STAT/VBlank), authentic DMG (`A=0x01`) & CGB (`A=0x11`) post-boot-ROM state.
- **Cartridge MBCs**: **ROM-only**, **MBC1**, **MBC2**, **MBC3 (incl. RTC)**, and **MBC5** — covers Pokémon Red/Blue/Yellow/Gold/Silver/**Crystal**, Game Boy Tetris, Super Mario Land, Zelda: Link's Awakening DX, etc.
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled SM83 `.gb` ROM when no external `.gb`/`.gbc` path is given, plus exact WRAM reward/exploration profiles (`pokemon_red`, **`pokemon_crystal`** with Johto+Kanto 16-badge & natural Qwilfish `#211`/`0xD3` solo-run tracker, `gb_tetris`, `mario_land`, `generic`) via `--env.rom=/path/to/game.gbc` or `GB_ROM_PATH`.

```bash
cp -r ocean/gb /path/to/PufferLib/ocean/ && cp config/gb.ini /path/to/PufferLib/config/
bash build.sh gb puffer_gb_gpu --cu
# Built-in assembled SM83 ROM:
./puffer_gb_gpu.gpu train --vec.total_agents=8192 --train.horizon=32
# Or any real external .gb/.gbc ROM (not included):
GB_ROM_PATH=/path/to/pokemon_crystal.gbc ./puffer_gb_gpu.gpu train --env.profile=pokemon_crystal --vec.total_agents=8192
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

---

## 21. Pokemon Showdown Competitive 6v6 / VGC (`ocean/showdown/`)

Pure-C / CUDA competitive Pokemon Showdown battle engine (`sizeof(CSdState) = 288 bytes`) implementing the exact Lv. 100 damage formula, full 18×18 type chart, STAB & Terastallization, Stealth Rock & Spikes hazards, weather, Burn/Paralysis/Toxic status, stat stages, switching/pivots (U-turn/Volt Switch), abilities (Intimidate, Flash Fire, Regenerator, Drizzle, Sand Stream), items (Leftovers, Life Orb, Focus Sash, Heavy-Duty Boots, Choice Scarf), competitive opponent AI, and exact GPU legal action masking (`PUF_ENV_ACTION_MASK`): `ou_6v6`, `vgc_4v4`, `random_battle`, `qwilfish_cup` + `"all"`.

```bash
cp -r ocean/showdown /path/to/PufferLib/ocean/ && cp config/showdown.ini /path/to/PufferLib/config/
bash build.sh showdown puffer_showdown_gpu --cu
./puffer_showdown_gpu.gpu train --env.scenario=ou_6v6 --vec.total_agents=16384 --train.horizon=32
```

---

## 22. Grid2Op IEEE-14 Power Grid Control — NeurIPS L2RPN (`ocean/grid2op/`)

Pure-C / CUDA IEEE 14-bus, 20-line transmission grid simulator (`sizeof(CG2oState) = 336 bytes`) solving exact 13×13 DC Power Flow (`B * theta = P_inj`, Kirchhoff KCL residual `< 1.4e-5 MW`) on every topology change, with 3-tick thermal overload timers, cascading line trips, blackout/islanding detection, line reconnection cooldowns, generator redispatch, substation bus-splitting, and exact GPU legal action masking: `ieee14_base`, `ieee14_n1`, `ieee14_renewable`, `ieee14_cascade` + `"all"`.

```bash
cp -r ocean/grid2op /path/to/PufferLib/ocean/ && cp config/grid2op.ini /path/to/PufferLib/config/
bash build.sh grid2op puffer_grid2op_gpu --cu
./puffer_grid2op_gpu.gpu train --env.scenario=ieee14_n1 --vec.total_agents=16384 --train.horizon=32
```

---

## 23. AlphaChip VLSI Macro Placement (`ocean/chip/`)

Pure-C / CUDA sequential VLSI macro placement engine (`sizeof(CChipState) = 336 bytes`) on a 6×6 die bitboard (`36` actions with exact zero-overlap GPU legal action masking `PUF_ENV_ACTION_MASK`), incremental Half-Perimeter Wirelength (HPWL) across multi-cell hard macros and boundary I/O pads, RUDY routing congestion proxy, and wirelength-affinity heatmap observations: `tpu_small`, `soc_dense`, `memory_ring`, `clock_tree` + `"all"`.

```bash
cp -r ocean/chip /path/to/PufferLib/ocean/ && cp config/chip.ini /path/to/PufferLib/config/
bash build.sh chip puffer_chip_gpu --cu
./puffer_chip_gpu.gpu train --env.scenario=tpu_small --vec.total_agents=16384 --train.horizon=32
```

---

## 24. CybORG / CAGE Challenge 2 Cyber Defense (`ocean/cyber/`)

Pure-C / CUDA TTCP CAGE-2 enterprise cyber defense simulator (`sizeof(CCybState) = 144 bytes`) with 13 hosts across User/Enterprise/Operational subnets, B-line/Meander/Hard/Zero-Day Red Team exploit/lateral-movement/privesc FSMs, Green false-positive noise, partial-observability IDS alerts, decoys, patching, and remove/restore actions with exact GPU legal action masking: `bline`, `meander`, `enterprise_hard`, `zero_day` + `"all"`.

```bash
cp -r ocean/cyber /path/to/PufferLib/ocean/ && cp config/cyber.ini /path/to/PufferLib/config/
bash build.sh cyber puffer_cyber_gpu --cu
./puffer_cyber_gpu.gpu train --env.scenario=bline --vec.total_agents=16384 --train.horizon=32
```

---

## 25. Limit Order Book / ABIDES Market Making & Execution (`ocean/lob/`)

Pure-C / CUDA financial limit order book engine (`sizeof(CLobState) = 256 bytes`) with 10-level bid/ask depth queues, price-time queue priority, self-exciting Hawkes buy/sell order flow, latent fundamental fair-value adverse selection, maker rebates / taker fees, market impact, and quadratic inventory risk across **4 regimes + `"all"`**: `market_making`, `optimal_exec` (Almgren-Chriss block liquidation), `flash_crash`, `multi_regime`.

```bash
cp -r ocean/lob /path/to/PufferLib/ocean/ && cp config/lob.ini /path/to/PufferLib/config/
bash build.sh lob puffer_lob_gpu --cu
./puffer_lob_gpu.gpu train --env.scenario=market_making --vec.total_agents=16384 --train.horizon=32
```

---

## 26. Rotated Surface-Code Quantum Error Correction (`ocean/qec/`)

Pure-C / CUDA topological surface-code QEC decoder (`sizeof(CQecState) = 96 bytes`) using 64-bit bitboards and PTX `__popcll` for exact Z-stabilizer plaquette syndrome extraction (weight-4 interior + weight-2 boundary stabilizers), exact homological logical-X error verification (anticommutation with vertical logical-Z), multi-round fault-tolerant noise streams, and exact GPU legal action masking (`37` actions): `surface_d5`, `surface_d6`, `biased_noise`, `multi_round` + `"all"`.

```bash
cp -r ocean/qec /path/to/PufferLib/ocean/ && cp config/qec.ini /path/to/PufferLib/config/
bash build.sh qec puffer_qec_gpu --cu
./puffer_qec_gpu.gpu train --env.scenario=surface_d5 --vec.total_agents=16384 --train.horizon=32
```

---

## 27. Settlers of Catan — Catanatron-Inspired Board Strategy (`ocean/catan/`)

Pure-C / CUDA Settlers of Catan engine (`sizeof(CCatState) = 272 bytes`) with an authentic 19-hex island, 24 buildable 3-hex intersections, 2..12 dice production, 7-Robber discard, Settlements/Cities/Roads/Dev Cards, Longest Road (+2 VP), Largest Army (+2 VP), bank & 2:1 port trading, competitive opponent AIs, and exact 36-action GPU legal action masking: `standard_2p`, `standard_4p`, `fast_cities`, `rich_ports` + `"all"`.

```bash
cp -r ocean/catan /path/to/PufferLib/ocean/ && cp config/catan.ini /path/to/PufferLib/config/
bash build.sh catan puffer_catan_gpu --cu
./puffer_catan_gpu.gpu train --env.scenario=standard_2p --vec.total_agents=16384 --train.horizon=32
```

---

## 28. Bio Folding & Eterna RNA Secondary-Structure Design (`ocean/bio/`)

Pure-C / CUDA molecular design suite (`sizeof(CBioState) = 208 bytes`) with exact GPU legal action masking (`6` actions):
- **2D/3D HP Protein Folding (`hp2d_fold`, `hp3d_fold`)**: Dill's Hydrophobic-Polar self-avoiding lattice walk (2D 4-dir / 3D 6-dir) maximizing non-sequential H-H topological contacts.
- **Eterna RNA Design (`rna_hairpin`, `rna_multi`)**: 20/24-nt base assignment (`A/U/G/C`) matching target dot-bracket hairpin and multi-stem secondary structures with Watson-Crick (`GC`, `AU`) and wobble (`GU`) nearest-neighbor stacking energies.

```bash
cp -r ocean/bio /path/to/PufferLib/ocean/ && cp config/bio.ini /path/to/PufferLib/config/
bash build.sh bio puffer_bio_gpu --cu
./puffer_bio_gpu.gpu train --env.scenario=hp2d_fold --vec.total_agents=16384 --train.horizon=32
```

---

## 29. Hardware Game Boy Advance Emulator — ARM7TDMI (`ocean/gba/`)

True hardware-accurate pure-C / CUDA Game Boy Advance emulator (`sizeof(CGbaState) = 462,336 bytes`, shared read-only up to **32 MB** `CGbaRom` uploaded once to GPU global memory across all parallel consoles) executing genuine 32-bit ARMv4T + 16-bit Thumb machine code:
- **CPU**: Complete **ARM7TDMI** (all 32-bit ARM Data Processing, barrel shifter, `MUL`/`MLA`/`UMULL`/`SMULL`, `LDR`/`STR`/`LDRH`/`LDRSB`/`LDRSH`, `LDM`/`STM`, `SWP`, `MRS`/`MSR`, `B`/`BL`/`BX` ARM↔Thumb mode switching, banked IRQ/SVC/ABT/UND registers + all 19 16-bit Thumb instruction formats).
- **Hardware & HLE BIOS**: 256 KB EWRAM, 32 KB IWRAM, 96 KB VRAM, 1 KB Palette RAM, 1 KB OAM, 64 KB Flash/SRAM, 4 DMA channels (immediate/VBlank/HBlank), 4 prescaled/cascaded Timers with IRQ, 228-scanline PPU timing, active-low `KEYINPUT`, built-in HLE BIOS SWIs (`Halt`, `VBlankIntrWait` fast-forward, `Div`, `Sqrt`, `CpuSet`, `CpuFastSet`, `LZ77UnCompWram/Vram` — zero copyrighted BIOS needed!).
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled ARM+Thumb GBA ROM (with real ARM VBlank IRQ + DMA3 OAM copy + Thumb gameplay loop), plus external `.gba` ROM loader (`--env.rom=/path/to/game.gba` or `GBA_ROM_PATH`) and RAM-watch profiles (`pokemon_emerald`, `pokemon_firered`, `advance_wars`, `generic`).

```bash
cp -r ocean/gba /path/to/PufferLib/ocean/ && cp config/gba.ini /path/to/PufferLib/config/
bash build.sh gba puffer_gba_gpu --cu
./puffer_gba_gpu.gpu train --vec.total_agents=4096 --train.horizon=32
```

---

## 30. Hardware SNES Emulator — WDC 65C816 (`ocean/snes/`)

True hardware-accurate pure-C / CUDA Super Nintendo emulator (`sizeof(CSnesState) = 231,072 bytes`, shared read-only up to **6 MB** `CSnesRom` uploaded once to GPU global memory across all parallel consoles) executing genuine WDC 65C816 machine code:
- **CPU**: Complete **WDC 65C816** (Emulation 6502 + Native 16-bit modes via `XCE`/`REP`/`SEP`, dynamic 8/16-bit `M`/`X` register widths, 24-bit Program/Data Bank + Direct Page + Stack-Relative + Long/Indirect addressing, `MVN`/`MVP` block moves, binary & BCD `ADC`/`SBC`, `WAI` cycle-exact VBlank fast-forward).
- **Hardware & Bus**: 128 KB WRAM, 64 KB VRAM, 32 KB Battery SRAM, 512 B CGRAM, 544 B OAM, 8-channel General-Purpose DMA (`$420B`/`$4300-$437F`), hardware 8×8 multiply & 16÷8 divide (`$4202-$4206`), Auto-Joypad 12-button SNES controller (`$4218-$4219`), 262-scanline NTSC NMI/IRQ timing, auto-stripping of 512-byte `.smc` headers & automatic **LoROM / HiROM** detection.
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled 65C816 Native 16-bit LoROM cartridge (with VBlank NMI + DMA Ch-0 OAM + `WAI`), plus external `.sfc`/`.smc` loader (`--env.rom=/path/to/smw.sfc` or `SNES_ROM_PATH`) and profiles (`smw`, `alttp`, `super_metroid`, `generic`).

```bash
cp -r ocean/snes /path/to/PufferLib/ocean/ && cp config/snes.ini /path/to/PufferLib/config/
bash build.sh snes puffer_snes_gpu --cu
./puffer_snes_gpu.gpu train --vec.total_agents=4096 --train.horizon=32
```

---

## 31. Diplomacy — No-Press 7-Power Simultaneous Adjudicator (`ocean/diplomacy/`)

Pure-C / CUDA No-Press Diplomacy engine (`sizeof(CDipState) = 256 bytes`) with a 22-province / 15-supply-center European graph, 7 powers, authentic simultaneous **Hold / Move / Support-Hold / Support-Move** conflict resolution (including support-cutting by incoming attacks, head-to-head bounces, 2v1 dislodgements, and Winter supply-center builds/disbands), heuristic AI opponents, and exact 32-action GPU legal action masking (`PUF_ENV_ACTION_MASK`): `europe_7p`, `france_duel`, `italy_med`, `russia_east` + `"all"`.

```bash
cp -r ocean/diplomacy /path/to/PufferLib/ocean/ && cp config/diplomacy.ini /path/to/PufferLib/config/
bash build.sh diplomacy puffer_diplomacy_gpu --cu
./puffer_diplomacy_gpu.gpu train --env.scenario=europe_7p --vec.total_agents=16384 --train.horizon=32
```

---

## 32. Job-Shop Scheduling (JSSP / FJSP) & 2D Bin Packing (`ocean/jssp/`)

Pure-C / CUDA combinatorial scheduling & packing suite (`sizeof(CJsspState) = 336 bytes`) with exact precedence/machine-earliest-start Gantt constraints, dynamic machine breakdowns, 2D guillotine/skyline packing, and exact 24-action GPU legal action masking:
- **4 Scenarios + `"all"`**: `taillard_8x8` (8×8 Taillard JSSP makespan minimization), `fjsp_routing` (Flexible JSSP with machine selection), `breakdown_shop` (stochastic machine breakdowns & repair delays), `bin_pack_2d` (16×16 2D online bin packing).

```bash
cp -r ocean/jssp /path/to/PufferLib/ocean/ && cp config/jssp.ini /path/to/PufferLib/config/
bash build.sh jssp puffer_jssp_gpu --cu
./puffer_jssp_gpu.gpu train --env.scenario=taillard_8x8 --vec.total_agents=16384 --train.horizon=32
```

---

## 33. CompilerGym — LLVM / MLIR Phase-Ordering & Loop Auto-Tuning (`ocean/compiler/`)

Pure-C / CUDA compiler optimization environment (`sizeof(CCompState) = 192 bytes`) modeling an IR feature DAG (instruction mix, loop nest depth, register pressure, memory stride/L1/L2 cache hit rate, vectorization width, branch misprediction, code size) with 20 real LLVM/MLIR passes (`mem2reg`, `instcombine`, `gvn`, `licm`, `loop-unroll`, `loop-tile`, `loop-vectorize`, `inline`, `sroa`, `dce`, `simplifycfg`, `slp-vec`, etc.), authentic pass-ordering synergies & register-spill penalties, and exact 20-action GPU legal action masking: `matmul_kernel`, `branch_heavy`, `mem_bound`, `code_size` + `"all"`.

```bash
cp -r ocean/compiler /path/to/PufferLib/ocean/ && cp config/compiler.ini /path/to/PufferLib/config/
bash build.sh compiler puffer_compiler_gpu --cu
./puffer_compiler_gpu.gpu train --env.scenario=matmul_kernel --vec.total_agents=16384 --train.horizon=32
```

---

## 34. Vehicle Routing — CVRP, VRPTW, Pickup-Delivery & Dynamic VRP (`ocean/routing/`)

Pure-C / CUDA combinatorial vehicle routing engine (`sizeof(CRoutState) = 400 bytes`) using deterministic fixed-point integer `isqrt` Euclidean distances (0.000 FP drift between CPU and GPU!), capacity/time-window/precedence feasibility masks (`uint64_t` 33-action mask: depot + 32 customers), and exact GPU legal action masking: `cvrp_32` (32-node Capacitated VRP), `vrptw_32` (Time Windows), `pdp_16` (16 Pickup-and-Delivery pairs), `dynamic_vrp` (online stochastic customer arrivals) + `"all"`.

```bash
cp -r ocean/routing /path/to/PufferLib/ocean/ && cp config/routing.ini /path/to/PufferLib/config/
bash build.sh routing puffer_routing_gpu --cu
./puffer_routing_gpu.gpu train --env.scenario=cvrp_32 --vec.total_agents=16384 --train.horizon=32
```

---

## 35. CDCL SAT / MaxSAT / Graph-Coloring Branching RL (`ocean/sat/`)

Pure-C / CUDA bitmask **Conflict-Driven Clause Learning (CDCL)** solver (`sizeof(CSatState) = 528 bytes`) running exact Boolean Constraint Propagation (BCP), conflict-clause learning into a 16-clause ring buffer, VSIDS activity bumping, chronological backtracking, and exact 32-action GPU legal action masking (`PUF_ENV_ACTION_MASK`):
- **4 Benchmarks + `"all"`**: `sat_3sat` (15-var / 60-clause planted phase-transition 3-SAT), `sat_unsat` (permuted Pigeonhole `PHP(4,3)` + distractor UNSAT refutation), `sat_coloring` (3-Coloring CNF), `sat_maxsat` (weighted 64-clause MaxSAT).

```bash
cp -r ocean/sat /path/to/PufferLib/ocean/ && cp config/sat.ini /path/to/PufferLib/config/
bash build.sh sat puffer_sat_gpu --cu
./puffer_sat_gpu.gpu train --env.scenario=sat_3sat --vec.total_agents=16384 --train.horizon=32
```

---

## 36. Cluster / GPU DAG Scheduling & Datacenter Thermal Control (`ocean/k8s/`)

Pure-C / CUDA cluster & datacenter simulator (`sizeof(CK8sState) = 192 bytes`, Decima / SustaiNDC inspired) modeling 4 heterogeneous GPU racks (CPU/GPU/VRAM capacity), an 8-job dependency DAG with exact bitmask precedence enforcement, fixed-point rack thermal dynamics with 85°C thermal throttling, 3 CRAC chiller modes (`ECO` / `NORMAL` / `TURBO`) tracking live PUE, time-varying renewable carbon intensity, and exact 36-action GPU legal action masking: `gpu_dag`, `thermal_dc`, `slo_burst`, `carbon_aware` + `"all"`.

```bash
cp -r ocean/k8s /path/to/PufferLib/ocean/ && cp config/k8s.ini /path/to/PufferLib/config/
bash build.sh k8s puffer_k8s_gpu --cu
./puffer_k8s_gpu.gpu train --env.scenario=gpu_dag --vec.total_agents=16384 --train.horizon=32
```

---

## 37. De Novo Molecular Graph Design — MolDQN / ChemGymRL (`ocean/chem/`)

Pure-C / CUDA valency-exact molecular graph design engine (`sizeof(CChemState) = 240 bytes`) over up to 14 heavy atoms (`C, N, O, F, S, Cl`) with exact single/double/triple bond orders, connectivity-preserving leaf deletion, ring closure, element mutation, exact BFS 5/6-membered ring & aromatic conjugation detection, deterministic fixed-point MW / Wildman-Crippen LogP / TPSA / HBD / HBA / QED scoring, and exact 32-action GPU legal action masking: `qed_drug`, `logp_opt`, `tpsa_target`, `scaffold_match` + `"all"`.

```bash
cp -r ocean/chem /path/to/PufferLib/ocean/ && cp config/chem.ini /path/to/PufferLib/config/
bash build.sh chem puffer_chem_gpu --cu
./puffer_chem_gpu.gpu train --env.scenario=qed_drug --vec.total_agents=16384 --train.horizon=32
```

---

## 38. Hardware Sega Genesis / Mega Drive Emulator — Motorola 68000 (`ocean/genesis/`)

True hardware-accurate pure-C / CUDA Sega Genesis / Mega Drive emulator (`sizeof(CGenState) = 135,552 bytes`, shared read-only up to **4 MB** `CGenRom` uploaded once to GPU global memory across all parallel consoles) executing genuine big-endian Motorola 68000 machine code:
- **CPU**: Complete practical **MC68000** (`D0-D7`, `A0-A7`, `USP`/`SSP`, all 12 Effective Addressing modes, `MOVE`/`MOVEA`/`MOVEQ`/`MOVEM`/`LEA`/`PEA`/`ADD`/`SUB`/`CMP`/`MULU`/`MULS`/`DIVU`/`DIVS`/`AND`/`OR`/`EOR`/shifts/bit-ops/`Bcc`/`DBcc`/`JSR`/`RTS`/`RTE`/`STOP` VBlank fast-forward).
- **Hardware & VDP**: 64 KB 68K Main WRAM, 64 KB VDP VRAM, 128 B CRAM, 80 B VSRAM, 4 KB battery SRAM, 24 VDP registers with 68K→VDP DMA / VRAM Fill / VRAM Copy, 262-scanline NTSC timing with Level-6 VBlank IRQ (vector 30), authentic TH-mux 3-button Genesis controller (`$A10003`), and Z80 bus-request handshaking (`$A11100`).
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled 68000 cartridge (real 68K vector table + Level-6 VBlank IRQ + VDP VRAM tile updates + Genesis controller speedrun loop), plus external `.md`/`.bin`/`.gen` loader (`--env.rom=/path/to/sonic.md` or `GENESIS_ROM_PATH`, auto-stripping 512-byte SMD headers) and RAM-watch profiles (`sonic1`, `sonic2`, `streets_of_rage`, `generic`).

```bash
cp -r ocean/genesis /path/to/PufferLib/ocean/ && cp config/genesis.ini /path/to/PufferLib/config/
bash build.sh genesis puffer_genesis_gpu --cu
./puffer_genesis_gpu.gpu train --vec.total_agents=4096 --train.horizon=32
```

---

## 39. 4-Player Japanese Riichi Mahjong — MJX-Style (`ocean/mahjong/`)

Pure-C / CUDA 4-player Japanese Riichi Mahjong engine (`sizeof(CMjState) = 416 bytes`) over the full 136-tile / 34-type deck (`Manzu/Pinzu/Souzu/Winds/Dragons`, 14-tile dead wall, Dora indicator) featuring an exact non-recursive iterative Shanten/Agari evaluator (Standard 4-Mentsu + 1-Pair, Chiitoitsu 7-Pairs, and Kokushi Musou 13-Orphans Yakuman), authentic Yaku & Dora han scoring (`Riichi`, `Menzen Tsumo`, `Pinfu`, `Tanyao`, `Yakuhai`, `Toitoi`, `Honitsu`, `Chinitsu`, `Chiitoitsu`, `Kokushi`), Furiten tracking, Pon/Chi/Riichi/Tsumo/Ron calls, and exact 42-action GPU legal action masking (`PUF_ENV_ACTION_MASK`): `riichi_4p`, `chinitsu_flush`, `speed_tenpai`, `defense_riichi` + `"all"`.

```bash
cp -r ocean/mahjong /path/to/PufferLib/ocean/ && cp config/mahjong.ini /path/to/PufferLib/config/
bash build.sh mahjong puffer_mahjong_gpu --cu
./puffer_mahjong_gpu.gpu train --env.scenario=riichi_4p --vec.total_agents=16384 --train.horizon=32
```

---

## 40. Multi-Echelon Supply Chain — OR-Gym / MIT Beer Game (`ocean/supply/`)

Pure-C / CUDA 4-echelon supply chain simulator (`sizeof(CSupState) = 144 bytes`: Retailer → Wholesaler → Distributor → Factory) with stochastic multi-period lead-time pipelines, FIFO 3-bucket perishable inventory aging & spoilage, port/supplier disruptions, bullwhip variance penalties, dynamic pricing, expedited air freight, lateral transshipment, and exact 28-action GPU legal action masking: `beer_game`, `perishable_cold`, `disruption_net`, `seasonal_surge` + `"all"`.

```bash
cp -r ocean/supply /path/to/PufferLib/ocean/ && cp config/supply.ini /path/to/PufferLib/config/
bash build.sh supply puffer_supply_gpu --cu
./puffer_supply_gpu.gpu train --env.scenario=beer_game --vec.total_agents=16384 --train.horizon=32
```

---

## 41. Tokamak Magnetic Confinement Fusion Plasma Control (`ocean/tokamak/`)

Pure-C / CUDA continuous 8-actuator magnetic plasma confinement simulator (`sizeof(CTokState) = 160 bytes`, inspired by DeepMind's TCV plasma control) coupling 8 poloidal-field (PF) coil circuits (`L/R` inductive dynamics) to a destabilizing Vertical Displacement Event (VDE) unstable mode, radial position, elongation $\kappa$, triangularity $\delta$, plasma current $I_p$, edge-localized mode (ELM) pedestal pressure buildup, and first-wall disruption boundaries (`96` obs, `8D` continuous actions): `vde_stabilize`, `shape_track`, `droplet_divertor`, `elm_mitigate` + `"all"`.

```bash
cp -r ocean/tokamak /path/to/PufferLib/ocean/ && cp config/tokamak.ini /path/to/PufferLib/config/
bash build.sh tokamak puffer_tokamak_gpu --cu
./puffer_tokamak_gpu.gpu train --env.scenario=vde_stabilize --vec.total_agents=16384 --train.horizon=32
```

---

## 42. Hardware Sega Master System / Game Gear Emulator — Zilog Z80 (`ocean/sms/`)

True hardware-accurate pure-C / CUDA Sega Master System & Game Gear emulator (`sizeof(CSmsState) = 24,704 bytes`, shared read-only up to **1 MB** `CSmsRom` uploaded once to GPU global memory across all parallel consoles) executing genuine Zilog Z80 machine code:
- **CPU**: Complete **Zilog Z80** (`AF/BC/DE/HL`, shadow `AF'/BC'/DE'/HL'`, `IX`/`IY` indexed `DD`/`FD`/`DD CB`/`FD CB`, `CB` bit/rotate ops, `ED` block ops `LDIR`/`LDDR`/`CPIR`/`INIR`/`OTIR`, `DJNZ`, `EXX`, `IM 0/1/2`, `HALT` fast-forward to next frame/line IRQ).
- **Hardware & VDP**: 8 KB Main RAM, 16 KB VDP VRAM, 32 B CRAM (64 B Game Gear), 315-5124 VDP registers & status/line-counter IRQs, Sega Mapper 3-slot 16 KB ROM bank switching (`$FFFD-$FFFF`) + 16 KB Cart SRAM, active-low 2-player I/O ports (`$DC`/`$DD`) & Game Gear Start port (`$00`).
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled Z80 cartridge (real Z80 boot + `$0038` IM 1 VBlank ISR + VDP VRAM tile updates + speedrun loop), plus external `.sms`/`.gg` ROM loader (`--env.rom=/path/to/game.sms` or `SMS_ROM_PATH`) and RAM-watch profiles (`alex_kidd`, `sonic_sms`, `phantasy_star`, `generic`).

```bash
cp -r ocean/sms /path/to/PufferLib/ocean/ && cp config/sms.ini /path/to/PufferLib/config/
bash build.sh sms puffer_sms_gpu --cu
./puffer_sms_gpu.gpu train --vec.total_agents=8192 --train.horizon=32
```

---

## 43. Urban Arterial Traffic Signal Control — SUMO / CityFlow (`ocean/traffic/`)

Pure-C / CUDA 8-intersection (2×4 arterial grid) urban traffic signal simulator (`sizeof(CTrafState) = 112 bytes`) with 32 directional approach queues, saturation discharge rates, downstream queue spillback blocking, 1-tick yellow/all-red phase clearance penalties, synchronized corridor green-waves, emergency-vehicle preemption, and exact 25-action GPU legal action masking (`PUF_ENV_ACTION_MASK`): `grid_4x4`, `rush_hour`, `spillback_jam`, `ev_preempt` + `"all"`.

```bash
cp -r ocean/traffic /path/to/PufferLib/ocean/ && cp config/traffic.ini /path/to/PufferLib/config/
bash build.sh traffic puffer_traffic_gpu --cu
./puffer_traffic_gpu.gpu train --env.scenario=grid_4x4 --vec.total_agents=16384 --train.horizon=32
```

---

## 44. 2D Stochastic Wildfire Spread & Aerial Tanker Dispatch (`ocean/wildfire/`)

Pure-C / CUDA 12×12 Rothermel-inspired stochastic wildfire simulator (`sizeof(CWldState) = 336 bytes`) with wind-biased directional ignition, dynamic wind shifts, crown spotting embers jumping firebreaks, retardant wetness decay, bulldozer firebreak trenching, air-tanker reservoir refilling, protected town clusters, and exact 34-action GPU legal action masking: `forest_front`, `wind_shift`, `crown_ember`, `dual_ignition` + `"all"`.

```bash
cp -r ocean/wildfire /path/to/PufferLib/ocean/ && cp config/wildfire.ini /path/to/PufferLib/config/
bash build.sh wildfire puffer_wildfire_gpu --cu
./puffer_wildfire_gpu.gpu train --env.scenario=forest_front --vec.total_agents=16384 --train.horizon=32
```

---

## 45. 6-DOF Clohessy–Wiltshire Orbital Rendezvous & Docking (`ocean/orbital/`)

Pure-C / CUDA continuous 6-DOF spacecraft proximity operations simulator (`sizeof(COrbState) = 176 bytes`) integrating linearized **Clohessy–Wiltshire / Hill** LVLH relative orbital dynamics (tidal gravity gradient + Coriolis coupling) and 3-axis rigid-body attitude kinematics with variable propellant mass, keep-out approach cones, moving orbital debris spheres, and tumbling target docking ports (`80` obs, `6D` continuous RCS thrust + reaction-wheel torque): `cw_dock`, `debris_dodge`, `tumble_capture`, `fuel_optimal` + `"all"`.

```bash
cp -r ocean/orbital /path/to/PufferLib/ocean/ && cp config/orbital.ini /path/to/PufferLib/config/
bash build.sh orbital puffer_orbital_gpu --cu
./puffer_orbital_gpu.gpu train --env.scenario=cw_dock --vec.total_agents=16384 --train.horizon=32
```

---

## 46. Hardware PC Engine / TurboGrafx-16 Emulator — Hudson HuC6280 (`ocean/pce/`)

True hardware-accurate pure-C / CUDA PC Engine / TurboGrafx-16 emulator (`sizeof(CPceState) = 75,392 bytes`, shared read-only up to **1 MB** `CPceRom` uploaded once to GPU global memory across all parallel consoles) executing genuine Hudson Soft HuC6280 machine code:
- **CPU & MMU**: Complete **HuC6280** (enhanced 65C02 superset: 8-slot 8 KB `MPR0-MPR7` 21-bit MMU via `TAM`/`TMA`, block transfer instructions `TII`/`TDD`/`TIN`/`TIA`/`TAI`, direct VDC I/O `ST0`/`ST1`/`ST2`, bit-branch/modify `BBR`/`BBS`/`RMB`/`SMB`, `SXY`/`SAX`/`SAY`/`CLA`/`CLX`/`CLY`/`BSR`/`SET` T-flag memory ALU, `CSL`/`CSH`, and `WAI` VBlank fast-forward).
- **Hardware & VDC**: 8 KB Main WRAM (`MPR=$F8`, authentic `$2000` ZP + `$2100` Stack), 64 KB **HuC6270 VDC** VRAM (`MAWR`/`MARR`/`VWR`/`RCR`/`BXR`/`BYR` + VRAM→SATB DMA), 1 KB **HuC6260 VCE** 9-bit palette, 512 B SATB, 10-bit Hardware Timer (`$0C00`), IRQ Controller (`$1402-$1403` IRQ1/IRQ2/TIQ), and muxed active-low `$1000` joypad.
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled HuC6280 HuCard ROM (real `$FFFE` Reset + `TAM` MMU init + `TII` table copy + `ST0/ST1/ST2` VDC setup + `$FFF8` IRQ1 VBlank ISR + speedrun loop), plus external `.pce` ROM loader (`--env.rom=/path/to/game.pce` or `PCE_ROM_PATH`, auto-stripping 512-byte copier headers) and profiles (`bonk`, `rygar`, `bomberman`, `generic`).

```bash
cp -r ocean/pce /path/to/PufferLib/ocean/ && cp config/pce.ini /path/to/PufferLib/config/
bash build.sh pce puffer_pce_gpu --cu
./puffer_pce_gpu.gpu train --vec.total_agents=4096 --train.horizon=32
```

---

## 47. 5G/6G MIMO OpenRAN Wireless Spectrum & Beamforming Scheduler (`ocean/wireless/`)

Pure-C / CUDA 5G NR / OpenRAN radio resource management simulator (`sizeof(CWirState) = 112 bytes`) scheduling 8 Mobile UEs (2 strict-deadline URLLC + 6 eMBB) across 4 orthogonal Physical Resource Blocks (PRBs) with time-correlated Markov Rayleigh fading, co-channel interference bursts, integer Shannon SINR throughput tables, 4 transmit power / beamforming-nulling modes, PRB sleep mode, and exact 33-action GPU legal action masking (`PUF_ENV_ACTION_MASK`): `embb_throughput`, `urllc_latency`, `interference_jam`, `green_ran` + `"all"`.

```bash
cp -r ocean/wireless /path/to/PufferLib/ocean/ && cp config/wireless.ini /path/to/PufferLib/config/
bash build.sh wireless puffer_wireless_gpu --cu
./puffer_wireless_gpu.gpu train --env.scenario=embb_throughput --vec.total_agents=16384 --train.horizon=32
```

---

## 48. Smart Building HVAC & Battery Microgrid Thermal Control (`ocean/hvac/`)

Pure-C / CUDA continuous 4-zone building thermal & energy-management simulator (`sizeof(CHvcState) = 112 bytes`, CityLearn / EnergyPlus inspired) coupling RC-network inter-zone conduction, outdoor diurnal weather, solar PV cloud transients, Time-of-Use (ToU) electricity tariffs, peak demand ratchets, 40 kWh battery storage (BESS) dispatch, and indoor $\text{CO}_2$ economizer ventilation (`80` obs, `6D` continuous actions): `summer_peak`, `solar_microgrid`, `heatwave_dr`, `multi_season` + `"all"`.

```bash
cp -r ocean/hvac /path/to/PufferLib/ocean/ && cp config/hvac.ini /path/to/PufferLib/config/
bash build.sh hvac puffer_hvac_gpu --cu
./puffer_hvac_gpu.gpu train --env.scenario=summer_peak --vec.total_agents=16384 --train.horizon=32
```

---

## 49. Multi-Round Combinatorial Spectrum & RTB Ad-Auction Bidding (`ocean/auction/`)

Pure-C / CUDA strategic multi-round auction engine (`sizeof(CAucState) = 96 bytes`) over 6 complementary spectrum / ad-slot bands with noisy common+private valuations (winner's curse), complementary pair synergies, 3 budget-constrained strategic rival bidders, dynamic reserve prices, jump-bidding intimidation, first-price vs Vickrey second-price clearing, and exact 25-action GPU legal action masking: `first_price_rtb`, `spectrum_combo`, `vickrey_budget`, `adversarial_sniper` + `"all"`.

```bash
cp -r ocean/auction /path/to/PufferLib/ocean/ && cp config/auction.ini /path/to/PufferLib/config/
bash build.sh auction puffer_auction_gpu --cu
./puffer_auction_gpu.gpu train --env.scenario=first_price_rtb --vec.total_agents=16384 --train.horizon=32
```

---

## 50. Hardware Bandai WonderSwan / WSC Emulator — NEC V30MZ 16-bit x86 (`ocean/wonderswan/`)

True hardware-accurate pure-C / CUDA Bandai WonderSwan & WonderSwan Color emulator (`sizeof(CWsState) = 69,968 bytes`, shared read-only up to **1 MB** `CWsRom` uploaded once to GPU global memory across all parallel consoles) executing genuine 16-bit x86 / 80186 machine code:
- **CPU**: Complete practical **NEC V30MZ (16-bit x86 / 80186)** (`AX/BX/CX/DX/SP/BP/SI/DI`, `CS/DS/ES/SS`, `IP`, `FLAGS`, full 16-bit `ModR/M` EA decoder + segment overrides, full 8/16-bit ALU, `MUL`/`IMUL`/`DIV`/`IDIV`, shifts/rotates, `PUSHA`/`POPA`, `LOOP`/`Jcc`/`CALL`/`RET`/`IRET`/`INT`, `REP MOVSB/MOVSW/STOSB/STOSW`, `IN`/`OUT`, and `HLT` VBlank fast-forward).
- **Hardware & Bus**: 64 KB Internal RAM (IVT, WRAM, Tile VRAM `$2000-$3FFF`, Screen Maps, Sprite Table), 4 KB Cart SRAM, ROM bank ports (`$C0/$C2/$C3`), Hardware GDMA (`$40-$48`), Interrupt Controller (`$B0/$B2/$B4/$B6` VBlank + Line Compare), and active-high `$B5` keypad matrix (`X1-X4`, `Y1-Y4`, `A`, `B`, `Start`).
- **Zero-ROM Out-of-the-Box**: Ships an original built-in assembled 16-bit x86 WonderSwan cartridge (`FFFF:0000` reset vector + `REP STOSW`/`REP MOVSW` + IVT `INT 0x0E` VBlank ISR + `$B5` keypad speedrun loop), plus external `.ws`/`.wsc` ROM loader (`--env.rom=/path/to/game.wsc` or `WS_ROM_PATH`) and profiles (`gunpey`, `ff1_ws`, `klonoa`, `generic`).

```bash
cp -r ocean/wonderswan /path/to/PufferLib/ocean/ && cp config/wonderswan.ini /path/to/PufferLib/config/
bash build.sh wonderswan puffer_wonderswan_gpu --cu
./puffer_wonderswan_gpu.gpu train --vec.total_agents=4096 --train.horizon=32
```
