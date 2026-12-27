# ShapoGFX Demos

Demos built with [ShapoGFX](https://github.com/shapoco/shapo-gfx) (2D/3D software graphics library for embedded systems).
Each demo lives in its own subdirectory and compiles the same C++ `app/` code for PC (SDL2 / headless PNG preview), WebAssembly (GitHub Pages), and M5Stack boards.

[ShapoGFX](https://github.com/shapoco/shapo-gfx) を用いたデモ集です。各作例はサブフォルダ単位で独立しており、同じ C++ の `app/` コードを PC (SDL2 / PNG プレビュー)・WebAssembly (GitHub Pages)・M5Stack 実機向けにビルドできます。

## Demos / 作例一覧

| Demo | Live Demo | Source | Target Boards | 60 s Avg FPS (full auto-tour) |
|---|---|---|---|---|
| **Mechanical Pocket Watch 3D** | [Open in browser](https://ainyan03.github.io/shapogfx-demos/pocket-watch/) | [pocket-watch/](pocket-watch/) | M5Stack Core2, CoreS3, CoreP4X | Core2: `23.3` / CoreS3: `30.1` / CoreP4X: `58.8` |

## Repository Layout / ディレクトリ構成

- `boards/` — Shared ESP-IDF board support layers (`m5core2`, `m5cores3`, `m5corep4x`) reused by demos.
- `docs/` — Static GitHub Pages site, compiled `.wasm` builds, and `THIRD-PARTY-NOTICES.txt`.
- `pocket-watch/` — Mechanical Pocket Watch 3D demo (`app/`, `host/`, `sdl/`, `test/`, `web/`, `boards/`).

## Quick Start / クイックスタート

Clone `shapo-gfx` (keep the directory name `shapo-gfx`, as ESP-IDF matches component names by directory name) and set `SHAPOGFX_PATH`:

```sh
git clone https://github.com/shapoco/shapo-gfx.git
export SHAPOGFX_PATH="$(pwd)/shapo-gfx"
```

PC scripts inside `pocket-watch/` also auto-detect `../shapo-gfx` (repository root) or `../../shapo-gfx` (next to the repository) relative to `pocket-watch/`. Web and ESP-IDF builds require `SHAPOGFX_PATH` to be set explicitly.

Then see each demo's README, e.g. [pocket-watch/README.md](pocket-watch/README.md).

## License & Credits / ライセンス・出典

- Original demo code and modifications in this repository are licensed under the [MIT License](LICENSE) (`Copyright (c) 2026 ainyan03`).
- Graphics library: [shapoco/shapo-gfx](https://github.com/shapoco/shapo-gfx) (MIT License, `Copyright (c) 2026 Shapoco`).
  - The mirrored `ShapoGFX` wordmark engraved on the inner lid medallion in `pocket-watch/app/dial.cpp` is derived from `shapo-gfx/docs/image/ogp.png` (MIT License).
- Starter/board integration files (`boards/`, `pocket-watch/app/app.hpp`, `pocket-watch/app/pointer_events.hpp`, `pocket-watch/host/main.cpp`, `pocket-watch/web/`, `docs/viewer.js`) are copied or adapted from [shapoco/sgfx-examples](https://github.com/shapoco/sgfx-examples) (MIT License, `Copyright (c) 2026 Shapoco`).
- Full third-party license texts (including fonts and code linked into `docs/pocket-watch/pocket-watch.wasm`) are provided in [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) (and mirrored at `docs/THIRD-PARTY-NOTICES.txt`).
