# Pocket watch demo on the PC: the application of app/ behind three front ends
#
#   preview       frames as PNG files, no window (host/main.cpp, ./preview.sh)
#   pocket_watch  an SDL2 window, scaled up, with mouse and keys (sdl/main.cpp,
#                 ./run.sh); built when SDL2 is installed
#   watch_test    checks of the movement's arithmetic (test/, ./check.sh)
#   watch_escapement  every tooth against both pallet stones (test/, ./check.sh)
#   watch_input   the application under a board's pointer and buttons
#                 (test/input/, ./check.sh)
#
# app/ uses ShapoGFX and the C++ standard library only: a board project
# compiles the same directory with its own main and config.hpp.
cmake_minimum_required(VERSION 3.16)
project(pocket_watch CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# The library: -DSHAPOGFX_PATH=..., or the environment variable of that name
if(NOT SHAPOGFX_PATH AND DEFINED ENV{SHAPOGFX_PATH})
  set(SHAPOGFX_PATH $ENV{SHAPOGFX_PATH})
endif()
if(NOT SHAPOGFX_PATH OR NOT EXISTS ${SHAPOGFX_PATH}/CMakeLists.txt)
  message(FATAL_ERROR
      "SHAPOGFX_PATH is not set: clone https://github.com/shapoco/shapo-gfx and point SHAPOGFX_PATH at it")
endif()

set(SCREEN_W 320 CACHE STRING "Width of the drawing surface")
set(SCREEN_H 240 CACHE STRING "Height of the drawing surface")

# Everything is drawn by the renderer's standard features: no custom shader,
# no depth map, no depth output (the builds for the boards force the same).
# The metals are environment maps and the dial is a picture, drawn once at
# start-up (app/materials.cpp), so texturing is on.
set(SHAPOGFX3D_SHADER 0 CACHE STRING "" FORCE)
set(SHAPOGFX3D_DEPTH_MAP 0 CACHE STRING "" FORCE)
set(SHAPOGFX3D_DEPTH_OUTPUT 0 CACHE STRING "" FORCE)
set(SHAPOGFX3D_TEXTURE 1 CACHE STRING "" FORCE)
# The smallest records of the triangle buffer: a fifth less of the arena for
# the same triangles (16-bit gradients and slopes; the picture is the same
# to within a pixel where two surfaces meet at nearly the same depth)
set(SHAPOGFX3D_COMPACT_RECORDS 2 CACHE STRING "" FORCE)
# Pictures are mapped straight across each triangle (no perspective
# correction): the watch is seen from seven times its radius away, where
# that is a pixel's difference at most, and the records of the triangles
# that carry a picture are smaller and faster to draw without it.
# (-DWATCH_PERSPECTIVE=1 builds with it, to compare.)
set(WATCH_PERSPECTIVE 0 CACHE STRING "Perspective correction level of the renderer (0..2)")
set(SHAPOGFX3D_CORRECT_PERSPECTIVE ${WATCH_PERSPECTIVE} CACHE STRING "" FORCE)
# The matrix stack is two levels deep here; what it does not take of the
# renderer's memory is room for triangles
set(SHAPOGFX3D_STACK_DEPTH 4 CACHE STRING "" FORCE)
# Likewise the cache of transformed vertices: the meshes go around their
# vertices in order, the widest of them 25 to a row (the case), so half of
# the default 64 entries serves them as well
set(SHAPOGFX3D_VCACHE_SIZE 32 CACHE STRING "" FORCE)
set(SHAPOGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SHAPOGFX_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${SHAPOGFX_PATH} shapo-gfx)

# The application, with the boards' config.hpp (host/config.hpp includes
# board_config/config.hpp)
file(GLOB APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)
add_library(watch_app STATIC ${APP_SOURCES})
target_include_directories(watch_app PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/host ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_compile_options(watch_app PRIVATE -Wall -Wextra)
target_link_libraries(watch_app PUBLIC shapoco::gfx)

add_executable(preview host/main.cpp)
target_compile_definitions(preview PRIVATE SCREEN_W=${SCREEN_W} SCREEN_H=${SCREEN_H})
target_compile_options(preview PRIVATE -Wall -Wextra)
target_link_libraries(preview PRIVATE watch_app)
# Smaller PNG files when zlib is installed (the preview works without it)
find_package(ZLIB QUIET)
if(ZLIB_FOUND)
  target_link_libraries(preview PRIVATE ZLIB::ZLIB)
  target_compile_definitions(preview PRIVATE PREVIEW_ZLIB)
endif()

find_package(SDL2 QUIET)
if(SDL2_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sdl/main.cpp)
  add_executable(pocket_watch sdl/main.cpp)
  target_compile_definitions(pocket_watch PRIVATE SCREEN_W=${SCREEN_W} SCREEN_H=${SCREEN_H})
  target_compile_options(pocket_watch PRIVATE -Wall -Wextra)
  target_link_libraries(pocket_watch PRIVATE watch_app SDL2::SDL2)
  # SDL2 installed as a macOS framework is loaded through @rpath: point that
  # at the directory the framework is in
  if(APPLE AND SDL2_DIR MATCHES "^(.*)/SDL2\\.framework/")
    set_target_properties(pocket_watch PROPERTIES BUILD_RPATH "${CMAKE_MATCH_1}")
  endif()
  if(ZLIB_FOUND)
    target_link_libraries(pocket_watch PRIVATE ZLIB::ZLIB)
    target_compile_definitions(pocket_watch PRIVATE PREVIEW_ZLIB)
  endif()
else()
  message(STATUS "SDL2 not found: the window front end (pocket_watch) is not built")
endif()

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp)
if(TEST_SOURCES)
  add_executable(watch_test ${TEST_SOURCES})
  target_compile_options(watch_test PRIVATE -Wall -Wextra)
  target_link_libraries(watch_test PRIVATE watch_app)
endif()

# The escapement's own sweep of every tooth against both stones, and of the
# stop work (test/test_escapement.cpp is empty in watch_test: it has a main)
add_executable(watch_escapement test/test_escapement.cpp)
target_compile_definitions(watch_escapement PRIVATE WATCH_TEST_ESCAPEMENT)
target_compile_options(watch_escapement PRIVATE -Wall -Wextra)
target_link_libraries(watch_escapement PRIVATE watch_app)

# The same application as a board feeds and draws it, with the boards'
# config.hpp (two drawing cores) and with one for a single drawing core and
# tall strips (test/input/one_core/): the screens have to be the same
add_executable(watch_input test/input/main.cpp)
target_compile_definitions(watch_input PRIVATE SCREEN_W=${SCREEN_W} SCREEN_H=${SCREEN_H})
target_compile_options(watch_input PRIVATE -Wall -Wextra)
target_link_libraries(watch_input PRIVATE watch_app)

add_executable(watch_input_1 test/input/main.cpp ${APP_SOURCES})
target_include_directories(watch_input_1 PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/test/input/one_core ${CMAKE_CURRENT_SOURCE_DIR}/app)
target_compile_definitions(watch_input_1 PRIVATE SCREEN_W=${SCREEN_W} SCREEN_H=${SCREEN_H})
target_compile_options(watch_input_1 PRIVATE -Wall -Wextra)
target_link_libraries(watch_input_1 PRIVATE shapoco::gfx)

add_executable(watch_bench test/bench/main.cpp)
target_compile_definitions(watch_bench PRIVATE SCREEN_W=${SCREEN_W} SCREEN_H=${SCREEN_H})
target_compile_options(watch_bench PRIVATE -Wall -Wextra)
target_link_libraries(watch_bench PRIVATE watch_app)
