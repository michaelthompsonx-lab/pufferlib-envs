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
