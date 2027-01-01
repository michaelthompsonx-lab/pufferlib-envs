# PufferLib C/CUDA Environments

High-performance pure-C / CUDA / PTX / CUTLASS rewrites of Python-bottlenecked RL environments for **PufferLib 5.0**, running thousands to tens of thousands of environments directly on CPU or GPU with zero Python overhead.

## Included Environments

| Suite | Tasks | Parity | Raw GPU Kernel SPS | PufferLib End-to-End PPO GPU SPS |
|---|---:|---|---:|---:|
| **[Atari 2600 / ALE](ocean/ale/)** | **104/104** official games (incl. Atari-57) | 104/104 byte-exact vs official ALE (CPU & GPU) | — | **909.6K** (3.64M Atari FPS, `N=16384`) |
| **[MiniGrid + BabyAI](ocean/minigrid/)** | **36** procedural tasks + `"all"` multi-task | 36/36 GPU vs CPU bit-exact + ASan/UBSan clean | **233M–296M** | **10.4M steady / 14.0M peak** (`N=16384`) |

Benchmarks measured on a single **NVIDIA GeForce RTX 3080 Ti (12 GB, `sm_86`)** + AMD Ryzen 5 5500 (6C/12T).

---

## 1. Atari 2600 / ALE (`ocean/ale/`)

Pure-C / CUDA 6507 + TIA + PIA + bank-switching Atari 2600 emulator supporting all 104 official ALE ROMs:
- **Warp-Cooperative Scanline Lockstep** (`cale_cpu.h`): aligns active warp lanes at every 76-cycle scanline boundary (`STA WSYNC`), eliminating SIMT opcode divergence during display kernels.
- **Compact 2-Step 6507 Decoder + `__launch_bounds__(128, 8)`**: caps registers at 64/thread for 1,024 resident threads/SM.
- **Zero-Table SWAR TIA & Headless Fast Paths** (`cale_tia.h`): register bitmath collision detection, 32-bit integer paddle timing, and O(1) VBLANK/empty-scanline skipping.
- **Flat 752-byte `CAleState` & O(1) GPU Reset Pool**: instant `memcpy` snapshots and zero-stall episode resets on GPU.

### Benchmarks (Frameskip=4, 128-byte RAM `bf16` obs, Full PPO Training)

| Game | Backend | Envs (`total_agents`) | End-to-End SPS | Atari FPS |
|---|---|---:|---:|---:|
| Breakout | CPU (`ale.h`, 12T) | 512 | 22.7K | 90.8K |
| Breakout | GPU (`ale.cu`) | 8,192 | **556.2K** | 2.22M |
| Breakout | GPU (`ale.cu`) | 16,384 | **909.6K** | **3.64M** |
| Space Invaders | GPU (`ale.cu`) | 16,384 | **284K–400K** | 1.14M–1.60M |

### Building & Training (ALE)
```bash
cp -r ocean/ale /path/to/PufferLib/ocean/
cp config/ale.ini /path/to/PufferLib/config/
# Optional: exact per-ROM minimal action masking on --cu builds
cd /path/to/PufferLib && git apply /path/to/pufferlib-envs/patches/pufferl_gpu_action_mask.patch

# CUDA GPU Build (Recommended)
bash build.sh ale puffer_ale_gpu --cu
ALE_ROM_DIR=/path/to/roms ./puffer_ale_gpu.gpu train \
    --env.rom=breakout \
    --vec.total_agents=16384 \
    --train.horizon=16 \
    --train.minibatch_size=131072

# Multi-Threaded CPU Build
bash build.sh ale puffer_ale
ALE_ROM_DIR=/path/to/roms ./puffer_ale.gpu train --env.rom=breakout
```
*(Atari 2600 `.bin` ROMs are not included in this repository; provide them via `ALE_ROM_DIR` or `resources/atari_roms/`.)*

---

## 2. MiniGrid + BabyAI (`ocean/minigrid/`)

Pure-C / CUDA procedural gridworld suite matching Farama MiniGrid + BabyAI object/color/state IDs, 7×7 egocentric line-of-sight occlusion (`Grid.process_vis`), and 160-float observations (`7×7×3` egocentric view + 4 direction one-hot + 9 mission/carry/step features):
- **36 Procedural Tasks + `"all"` Multi-Task Mode**:
  - `empty_5x5`, `empty_8x8`, `empty_16x16`, `empty_random_5x5`, `empty_random_6x6`, `four_rooms`
  - `doorkey_5x5`, `doorkey_6x6`, `doorkey_8x8`, `doorkey_16x16`, `unlock`, `unlock_pickup`, `blocked_unlock_pickup`
  - `lava_gap_s5`, `lava_gap_s7`, `lava_crossing_s9n1`, `lava_crossing_s9n2`, `lava_crossing_s9n3`, `simple_crossing_s9n1`, `simple_crossing_s9n2`
  - `dynamic_obstacles_5x5`, `dynamic_obstacles_8x8`, `memory_s7`, `memory_s11`, `memory_s17`
  - `multiroom_n2_s4`, `multiroom_n4_s5`, `multiroom_n6`, `keycorridor_s3r1`, `keycorridor_s3r2`, `keycorridor_s3r3`
  - `babyai_goto_red_ball`, `babyai_goto_obj`, `babyai_goto_local`, `babyai_pickup`, `babyai_open_door`, `babyai_putnext_local`
- **Single-Register 64-Bit LOS Visibility Mask**: Exact Farama `Grid.process_vis` occlusion computed in one `uint64_t` register with zero stack allocation.
- **16-Bit Packed Cells & Zero-Stack Procedural Generators**: `sizeof(CMgState) = 1,296 bytes`, vectorized `bf16x2` observation writes, zero host-device transfers.

### Benchmarks (RTX 3080 Ti)

| Task | Raw CUDA Kernel SPS (`N=16384..32768`) | PufferLib GPU PPO SPS (`N=16384`) |
|---|---:|---:|
| `empty_8x8` | — | **10.4M steady / 14.0M peak** (solved in 2.1s) |
| `doorkey_8x8` | **296.2M** | **10.3M steady / 13.7M peak** |
| `memory_s11` | **289.8M** | — |
| `babyai_putnext_local` | **282.1M** | — |
| `lava_crossing_s9n2` | **276.4M** | — |
| `all` (36-task multi-task) | **267.7M** | — |
| `multiroom_n6` | **232.7M** | — |

### Building & Training (MiniGrid + BabyAI)
```bash
cp -r ocean/minigrid /path/to/PufferLib/ocean/
cp config/minigrid.ini /path/to/PufferLib/config/

# CUDA GPU Build (Recommended)
bash build.sh minigrid puffer_minigrid_gpu --cu
./puffer_minigrid_gpu.gpu train \
    --env.task=doorkey_8x8 \
    --vec.total_agents=16384 \
    --train.horizon=32 \
    --train.minibatch_size=131072

# Multi-Threaded CPU Build
bash build.sh minigrid puffer_minigrid
./puffer_minigrid.gpu train --env.task=empty_8x8
```
Switch tasks at runtime with `--env.task=<name>` or `--env.task=all` for uniform 36-task multi-task training.
