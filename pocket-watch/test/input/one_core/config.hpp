#ifndef APP_CONFIG_HPP
#define APP_CONFIG_HPP

// The application's choices as a board with one drawing core and tall strips
// would make them, for test/input/main.cpp: the screens have to be those of
// the boards' config.hpp (board_config/), drawn by two cores in small strips.

#include <cstddef>

namespace app {

constexpr int DRAW_CORES = 1;
constexpr int STRIP_ROWS = 48;
constexpr size_t ARENA3D_BYTES = 80 * 1024;

}  // namespace app

#endif
