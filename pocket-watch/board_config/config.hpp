#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// The pocket watch's choices for the boards it runs on: one file for the
// 320x240 SPI boards and the 480x480 one, and for the PC, whose front ends
// take the same numbers so that what is checked there is what the boards run.

#include <cstddef>

#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

namespace app {

// On boards and desktop builds both cores draw and the application keeps its
// scene in two copies (app::hooks.present). The WebAssembly build runs on a
// single thread, so one render context saves scanline buckets and span pool
// space inside the same 80 KiB arena for larger canvas sizes.
#if defined(__EMSCRIPTEN__)
constexpr int DRAW_CORES = 1;
#else
constexpr int DRAW_CORES = 2;
#endif

// Rows per strip. On the 320x240 boards a strip goes out over SPI from
// internal RAM, and four of them (two per core) have to lie there beside
// the renderers' arenas: 16 rows are 10 KB each.
#if defined(CONFIG_IDF_TARGET_ESP32P4)
constexpr int STRIP_ROWS = 24;
#else
constexpr int STRIP_ROWS = 16;
#endif

// Working memory of EACH of the two 3D renderers: the triangles of a frame
// and the spans of a scanline. Two blocks of this size fit the internal RAM
// of the boards where one block of twice the size may not.
constexpr size_t ARENA3D_BYTES = 80 * 1024;

}  // namespace app

// To the board: do not wait a tick after each frame (the strips going out
// leave the other tasks their time), and set the two arenas aside in
// internal RAM before the strip buffers break it up. Where internal RAM is
// what there is least of (the 320x240 boards), the scratch memory of the 2D
// contexts goes to the PSRAM: only the text of the controls uses it.
#define APP_CONFIG_NO_FRAME_YIELD 1
#if !defined(CONFIG_IDF_TARGET_ESP32P4)
#define APP_CONFIG_RESERVED_BYTES (80 * 1024)
#define APP_CONFIG_RESERVED_BLOCKS 2
#define APP_CONFIG_CONTEXT_ARENAS_IN_PSRAM 1
#endif

#endif
