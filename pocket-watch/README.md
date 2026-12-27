# Mechanical Pocket Watch 3D

A mechanical hunter-case pocket watch demo rendered using **standard ShapoGFX 3D features only** (`SHAPOGFX3D_SHADER=0`, `DEPTH_MAP=0`, `DEPTH_OUTPUT=0`, `TEXTURE=1`). The same C++ code in `app/` runs on M5Stack Core2 / CoreS3 / CoreP4X, PC (SDL2 / PNG preview), and WebAssembly.

**ShapoGFX の標準 3D 機能のみ**（カスタムシェーダ・深度マップ・深度出力なし）で描く、ハンターケース式・手巻き懐中時計の 3D デモです。同じ `app/` コードが M5Stack Core2 / CoreS3 / CoreP4X・PC (SDL2 / PNG プレビュー)・WebAssembly で動作します。

- **Live Demo (WebAssembly)**: https://ainyan03.github.io/shapogfx-demos/pocket-watch/ (`64×64` to `960×720`, including `160×80`, `320×240`, `480×480`, `640×480`)

## Features / 主な特徴

- **Real gear-train ratios / 歯数どおりの輪列**: Barrel 56 → center 8/48 → third 6/45 → fourth 6/48 → escape 8 (`static_assert` verified in `app/movement.hpp`: 1 rev/min on fourth wheel, 1 rev/hr on center wheel).
- **Swiss lever escapement / スイスレバー脱進機**: 2 Hz balance wheel (4 beats/sec), breathing hairspring, pallet fork with ruby stones, and 20-tooth escape wheel advancing half a tooth per unlock.
- **Working winding train & mainspring / 巻き上げ機構と主ぜんまい**: Crown → stem pinion 12 → crown wheel 28 → ratchet wheel 36 + click. The mainspring coils from the barrel wall toward the arbor according to actual barrel-arbor vs barrel turns while keeping both ends hooked.
- **Visual design / 外観・視認性**:
  - Two-tone high-contrast hour/minute hands (ivory + deep navy sloped facets) and sculpted blued-steel small seconds hand at 6 o'clock.
  - Enlarged inner lid medallion surrounded by a seamless inner dish connecting the 12-edge medallion ring directly to the 24-edge lid rim (zero gap, fewer triangles than a full lathe dish).
  - Mirrored `ShapoGFX` wordmark engraved inside the lid (derived from `shapo-gfx/docs/image/ogp.png`, packed 4-bit coverage mask rendered via `Graphics2D::fillRect`, format-independent and zero `Pool` overhead) under `Powered by`.
  - Far-LOD retains winding/barrel teeth, hooks, click screw, stem pinion, and metallic environment maps.
- **Standard ShapoGFX pipeline & memory / 標準機能・省メモリ設計**:
  - Only three standard surface styles: pre-baked equirectangular environment maps (`TEXTURE | ENV_MAP`), pre-rendered dial/perlage textures (`TEXTURE`), and vertex-color directional lighting.
  - `ARENA3D_BYTES = 80 KiB × 2` (two drawing cores with double-buffered scene via `app::hooks.present`; the single-threaded WebAssembly build uses `DRAW_CORES = 1` to leave extra triangle budget inside the same 80 KiB arena for larger canvases), `COMPACT_RECORDS=2`, `CORRECT_PERSPECTIVE=0`, `STACK_DEPTH=4`, `VCACHE_SIZE=32`.
  - Zero `operator new` calls during frame rendering (verified in the PC `watch_bench` test suite).
  - Automatic 4-step LOD fallback (`DETAIL_NEAR`, `DETAIL_MID`, `DETAIL_FAR`, and `LEVEL_BARE` without crystal glass) on triangle budget pressure before rendering, and on the following frame after a crowded scanline-span frame.

## Hardware Measurements / 実機計測値

Measured on M5Stack hardware built with ESP-IDF 5.5.4 and standard 3D configuration (`SHADER=0`, `DEPTH_MAP=0`, `DEPTH_OUTPUT=0`, `TEXTURE=1`) prior to the minor review fixes (click-settle clamp, `cam` validation, narrow-screen HUD, and `Powered by` lid engraving; latest rebuild sizes with ShapoGFX v1.34.0: Core2 627,648 B, CoreS3 663,984 B, CoreP4X 726,672 B):

- **Average FPS**: 60 s unthrottled full 5-view auto-tour (`N=11` steady-state 5 s log windows; the initial partial window is excluded).
- **Zero-drop check**: Separate 18 s per-frame UART `stats` runs (covering the first two views; throttled to ~half speed by serial logging) recorded `0` dropped triangles and `0` dropped spans across all **984 / 984** drawn frames.

| Board | MCU / Panel | Avg FPS (60 s) | Min–Max Window FPS | 18 s Stats Frames (Drops) | App Binary Size |
|---|---|---|---|---|---|
| M5Stack Core2 | ESP32 / 320×240 SPI | **23.3 fps** | 20.4–25.9 fps | 215 / 215 drawn (`0` drop) | 612 KiB (626,992 B) |
| M5Stack CoreS3 | ESP32-S3 / 320×240 SPI | **30.1 fps** | 28.6–31.9 fps | 278 / 278 drawn (`0` drop) | 648 KiB (663,248 B) |
| M5Stack CoreP4X | ESP32-P4 / 480×480 MIPI-DSI | **58.8 fps** | 48.3–81.4 fps | 491 / 491 drawn (`0` drop) | 709 KiB (725,984 B) |

## Build & Run / ビルドと実行

Prerequisite: clone [shapoco/shapo-gfx](https://github.com/shapoco/shapo-gfx) (keeping directory name `shapo-gfx` for ESP-IDF) and set `SHAPOGFX_PATH`. Relative to `pocket-watch/`, PC scripts (`build.sh`, `test/mutations.py`) also auto-detect `../shapo-gfx` or `../../shapo-gfx`. Web and ESP-IDF builds require `SHAPOGFX_PATH` to be set explicitly.

### PC (SDL2 window / headless PNG preview)

Requires CMake 3.16+, a C++17 compiler, and SDL2 (for the window front end).

```sh
./run.sh                                # SDL2 window (320x240 scaled 3x; --size 480x480 etc.)
./preview.sh -z 480x480 -t 6 -x 'lid 1' out.png   # Headless single frame PNG
./shots.sh                              # Generate verification PNG set in shots/
./check.sh --bench                      # Unit tests, escapement sweep, input tests, 20-view bench
./check.sh --mutations                  # Mutation test suite
```

### WebAssembly (Browser)

Requires [Emscripten](https://emscripten.org/) (`emcc`). Outputs `docs/pocket-watch/pocket-watch.wasm`.

```sh
make -C web all                         # Build WASM into ../docs/pocket-watch/
make -C web check                       # Smoke-test frames in Node.js
make -C web serve                       # Serve ../docs at http://localhost:8000/pocket-watch/
```

Any screen size from `64×64` to `960×720` can be selected via preset links, the page's width/height form, or `?screen=WxH` (e.g. `?screen=160x80`).

### M5Stack Boards (ESP-IDF 5.5.4)

Built and tested with ESP-IDF **5.5.4** (set `IDF_PATH` to an ESP-IDF 5.5.4 installation; on ESP32-P4 / CoreP4X, ESP-IDF 5.5.1 has known SIMD assembler issues and chip revisions below v3 will not boot on CoreP4X).

```sh
cd boards/m5core2    # or m5cores3, m5corep4x
./build.sh           # Build firmware
./run.sh [PORT]      # Build and flash
./monitor.sh [PORT]  # Serial monitor (prints FPS every 5 s)
```

Board-level support code lives in `../../boards/<board>/` so future demos in this repository can reuse it.

## Controls / 操作

The three supported M5Stack boards are **touch-only** (no hardware buttons are mapped in `boards/`). On narrow screens (`width < 260`), the four bottom buttons shrink automatically and shorten to `W / L / V / A` when needed.

| Action | Screen / Mouse | PC Keys (SDL2) | Web Keys |
|---|---|---|---|
| Rotate camera | Drag | Arrow keys | Arrow keys |
| Zoom | Wheel (PC SDL2 only; Web follows view presets) | `+` / `-` | — |
| Wind crown (hold) | `WIND` button | `Space` | `Z` |
| Open / close lid | `LID` button | `L` | `X` |
| Next view | `VIEW` button | `V` (`1`–`5` direct) | `S` |
| Toggle auto-tour | `AUTO` button | `A` | `A` |
| Set hands to current time | — | `T` | — |
| Save PNG screenshot | — | `P` | — |

On-screen controls and readouts (time, power reserve, view name, and `WIND` / `LID` / `VIEW` / `AUTO` buttons) appear for 6 seconds after touching the screen or pressing a button.

### Runtime Commands (`app::hooks.command`)

Pass via `preview -x`, `pocket_watch -x`, URL `?x=` on the web build, or serial console on hardware:

| Command | Description |
|---|---|
| `view N` | Select view preset `N` (`0`–`4`; disables auto-tour) |
| `cam YAW PITCH SPAN X Y Z` | Fix camera angle (deg), finite vertical span (`0.05`–`50.0`), and target point (`-100.0`–`100.0`) |
| `auto 0` / `auto 1` | Disable / enable auto-tour |
| `lid 0` / `lid 1` | Close / open hunter lid |
| `lidat DEG` | Set lid angle explicitly (for inspection) |
| `wound F` | Set mainspring reserve (`0.0`–`1.0`) |
| `letdown RAD` | Unwind mainspring by `RAD` radians at the ratchet wheel |
| `time H:M:S` | Set watch hands explicitly |
| `set` | Set hour/minute hands to the nearest minute of the current clock (shortest direction; seconds hand preserved) |
| `zoom F` | Scale visible span by `F` (`< 1` zooms in) |
| `detail N` | Lock LOD (`0` far, `1` mid, `2` near; negative returns to auto, no retry fallback while locked) |
| `budget` | Print per-part triangle counts and arena bytes |
| `stats` | Print renderer statistics per frame |
| `report` | Print peak values and total drops recorded so far (via serial console or SDL exit; start-up `-x report` / `?x=report` runs before frame 0, so use `stats` there) |

## License & Credits / ライセンス・出典

- Original demo code and modifications are licensed under the [MIT License](../LICENSE) (`Copyright (c) 2026 ainyan03`).
- Graphics library: [shapoco/shapo-gfx](https://github.com/shapoco/shapo-gfx) (MIT License, `Copyright (c) 2026 Shapoco`), including the mirrored lid wordmark derived from `shapo-gfx/docs/image/ogp.png`.
- Starter/host/web/board glue adapted from [shapoco/sgfx-examples](https://github.com/shapoco/sgfx-examples) (MIT License, `Copyright (c) 2026 Shapoco`).
- Full third-party license texts (including libraries/fonts linked into the WebAssembly build) are in [THIRD-PARTY-NOTICES.txt](../THIRD-PARTY-NOTICES.txt).
