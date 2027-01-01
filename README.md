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

Benchmarks measured on a single **NVIDIA GeForce RTX 3080 Ti (12 GB, `sm_86`)** + AMD Ryzen 5 5500 (6C/12T).

---

## 1. Atari 2600 / ALE (`ocean/ale/`)

Pure-C / CUDA 6507 + TIA + PIA + bank-switching Atari 2600 emulator supporting all 104 official ALE ROMs:
- **Warp-Cooperative Scanline Lockstep** (`cale_cpu.h`): aligns active warp lanes at every 76-cycle Atari scanline boundary (`STA WSYNC`), eliminating SIMT opcode divergence during display kernels.
- **Compact 2-Step 6507 Decoder + `__launch_bounds__(128, 8)`**: caps registers at 64/thread for 1,024 resident threads/SM.
- **Zero-Table SWAR TIA & Headless Fast Paths** (`cale_tia.h`): register bitmath collision detection, 32-bit integer paddle timing, and O(1) VBLANK/empty-scanline skipping.
- **Flat 752-byte `CAleState` & O(1) GPU Reset Pool**: instant `memcpy` snapshots and zero-stall episode resets on GPU.

```bash
cp -r ocean/ale /path/to/PufferLib/ocean/ && cp config/ale.ini /path/to/PufferLib/config/
cd /path/to/PufferLib && git apply /path/to/pufferlib-envs/patches/pufferl_gpu_action_mask.patch
bash build.sh ale puffer_ale_gpu --cu
ALE_ROM_DIR=/path/to/roms ./puffer_ale_gpu.gpu train --env.rom=breakout --vec.total_agents=16384 --train.horizon=16
```
*(Atari 2600 `.bin` ROMs are not included; provide them via `ALE_ROM_DIR` or `resources/atari_roms/`.)*

---

## 2. MiniGrid + BabyAI (`ocean/minigrid/`)

Pure-C / CUDA procedural gridworld suite matching Farama MiniGrid + BabyAI object/color/state IDs, single-register 64-bit 7×7 egocentric line-of-sight occlusion (`Grid.process_vis`), 16-bit packed grid cells (`sizeof(CMgState) = 1,296 bytes`), and 160-float `bf16x2` observations across **36 procedural tasks + `"all"` multi-task mode** (`empty_*`, `four_rooms`, `doorkey_*`, `unlock*`, `lava_gap_*`, `lava_crossing_*`, `simple_crossing_*`, `dynamic_obstacles_*`, `memory_*`, `multiroom_*`, `keycorridor_*`, `babyai_*`).

```bash
cp -r ocean/minigrid /path/to/PufferLib/ocean/ && cp config/minigrid.ini /path/to/PufferLib/config/
bash build.sh minigrid puffer_minigrid_gpu --cu
./puffer_minigrid_gpu.gpu train --env.task=doorkey_8x8 --vec.total_agents=16384 --train.horizon=32
```

---

## 3. ControlGym PDE & Fluid Control (`ocean/pde/`)

Pure-C / CUDA **Ampere Tensor Core (`3xTF32` PTX `mma.sync.aligned.m16n8k8`)** implicit-explicit (IMEX) spectral PDE control suite with 8 continuous Gaussian control actuators and 72-float observations across **8 nonlinear PDEs**:
- `burgers`, `ks` (Kuramoto-Sivashinsky chaos), `allen_cahn`, `conv_diff`, `wave` (Sine-Gordon), `fisher_kpp`, `ginzburg_landau`, and `ns2d` (2D incompressible Kolmogorov Navier-Stokes vorticity-streamfunction with exact spectral Poisson inverse + implicit viscous solve on Tensor Cores).
- Zero external library dependencies; matches CUTLASS 3.9.2 `OpMultiplyAddFastF32` & CPU FP32 to `< 5e-4` and independent FP64 DFT to `< 6.2e-6`.

```bash
cp -r ocean/pde /path/to/PufferLib/ocean/ && cp config/pde.ini /path/to/PufferLib/config/
bash build.sh pde puffer_pde_gpu --cu
./puffer_pde_gpu.gpu train --env.task=ns2d --vec.total_agents=16384 --train.horizon=32
```

---

## 4. OpenSpiel / RLCard Imperfect-Information Card Suite (`ocean/cards/`)

Pure-C / CUDA card game suite (`sizeof(CCardsState) = 176 bytes`) with exact per-step GPU legal action masking (`PUF_ENV_ACTION_MASK`), zero-local-memory vectorized `uint4` BF16 observation writes, and a **zero-table PTX bitmask 7-card Texas Hold'em hand evaluator** (`__popc`/`__clz`, 200K/200K verified bit-exact):
- **4 Games**: `kuhn`, `leduc`, `nlhe` (Heads-Up No-Limit Hold'em, 100 BB deep), and `hanabi` (2-player cooperative, exact HLE/OpenSpiel rules + Bayesian knowledge bitmasks).

```bash
cp -r ocean/cards /path/to/PufferLib/ocean/ && cp config/cards.ini /path/to/PufferLib/config/
bash build.sh cards puffer_cards_gpu --cu
./puffer_cards_gpu.gpu train --env.game=nlhe --vec.total_agents=16384 --train.horizon=32
```

---

## 5. Baba Is You & Sokoban Rule-Grid Suite (`ocean/baba/`)

Pure-C / CUDA **64-bit bitboard** Baba Is You & Sokoban engine (`sizeof(CBabaState) = 192 bytes`, 19 overlapping `uint64_t` entity/word bitboards):
- **PTX Bitwise Rule Parser**: parses all horizontal & vertical `NOUN IS PROP` and `NOUN1 IS NOUN2` object transformations across the entire 8×8 board via pure 64-bit bit-shifts/ANDs (zero cell scanning).
- **Simultaneous Push-Chain, `SINK` Bridge, `DEFEAT`, & `WIN` Resolution**: includes 256-float observations with an explicit `6×6` active-rule matrix so MLPs learn real rule-rewriting reasoning (`break_stop` solved to `perf = 1.000` in **2.13 seconds**!).
- **12 Tasks + `"all"` Multi-Task**: `make_win`, `break_stop`, `push_rock`, `make_bridge`, `swap_you`, `transform_win`, `self_win`, `defeat_dodge`, `sokoban`, `double_rule`, `wall_is_you`, `corridor_rewrite`.

```bash
cp -r ocean/baba /path/to/PufferLib/ocean/ && cp config/baba.ini /path/to/PufferLib/config/
bash build.sh baba puffer_baba_gpu --cu
./puffer_baba_gpu.gpu train --env.task=break_stop --vec.total_agents=16384 --train.horizon=32
```
