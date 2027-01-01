# PufferLib C/CUDA Atari 2600 (ALE) Environment

A pure-C / CUDA rewrite of the Atari 2600 Learning Environment (ALE) for **PufferLib 5.0**, running thousands of byte-exact 6507/TIA/PIA emulators directly on CPU or GPU with zero Python overhead.

## Highlights

- **104/104 Official ALE Games — 100% Byte-Exact Parity**: Verified byte-for-byte against official ALE C++ on 128-byte Atari RAM, rewards, lives, terminal flags, and minimal action masks on both CPU and CUDA GPU (full Atari-57 + all 47 additional ALE-supported ROMs).
- **Up to 909K+ End-to-End PPO SPS (3.64M Atari FPS)** on a single RTX 3080 Ti (frameskip=4, 128-byte RAM observations in `bf16`):
  - **Warp-Cooperative Scanline Lockstep** (`cale_cpu.h`): aligns active warp lanes at every 76-cycle Atari scanline boundary (`STA WSYNC`), eliminating SIMT opcode divergence during display kernels.
  - **Compact 2-Step 6507 Decoder + `__launch_bounds__(128, 8)`**: caps registers at 64/thread for 1,024 resident threads/SM.
  - **Zero-Table SWAR TIA & Headless Fast Paths** (`cale_tia.h`): pure register bitmath collision detection, 32-bit integer paddle timing, and O(1) VBLANK/empty-scanline skipping.
  - **Flat 752-byte `CAleState` & O(1) GPU Reset Pool**: instant `memcpy` snapshots and zero-stall episode resets on GPU.

## Benchmarks (RTX 3080 Ti, Frameskip=4, Full PPO Training)

| Game | Backend | Envs (`total_agents`) | End-to-End SPS | Atari FPS |
|---|---|---:|---:|---:|
| Breakout | CPU (`ale.h`, 12T) | 512 | 22.7K | 90.8K |
| Breakout | GPU (`ale.cu`) | 8,192 | **556.2K** | 2.22M |
| Breakout | GPU (`ale.cu`) | 16,384 | **909.6K** | **3.64M** |
| Space Invaders | GPU (`ale.cu`) | 16,384 | **284K–400K** | 1.14M–1.60M |

## Installation into PufferLib 5.0

1. Copy `ocean/ale/` and `config/ale.ini` into your PufferLib 5.0 checkout:
   ```bash
   cp -r ocean/ale /path/to/PufferLib/ocean/
   cp config/ale.ini /path/to/PufferLib/config/
   ```
2. Apply the 3-line GPU action-mask hook to `src/pufferl.cu` (optional, enables exact per-ROM minimal action masking on `--cu` builds):
   ```bash
   cd /path/to/PufferLib
   git apply /path/to/pufferlib-envs/patches/pufferl_gpu_action_mask.patch
   ```
3. Provide Atari 2600 `.bin` ROMs (not included in this repository) via `ALE_ROM_DIR=/path/to/roms` or place them in `resources/atari_roms/`.

## Building & Training

### CUDA GPU Build (Recommended)
```bash
bash build.sh ale puffer_ale_gpu --cu
ALE_ROM_DIR=/path/to/roms ./puffer_ale_gpu.gpu train \
    --env.rom=breakout \
    --vec.total_agents=16384 \
    --train.horizon=16 \
    --train.minibatch_size=131072
```

### Multi-Threaded CPU Build
```bash
bash build.sh ale puffer_ale
ALE_ROM_DIR=/path/to/roms ./puffer_ale.gpu train --env.rom=breakout
```

Switch games at runtime with `--env.rom=<name>` (e.g., `breakout`, `pong`, `space_invaders`, `seaquest`, `montezuma_revenge`, `ms_pacman`, `pitfall2`, `klax`, `mario_bros`, etc. — all 104 ALE ROMs supported).
