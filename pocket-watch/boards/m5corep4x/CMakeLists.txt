# Mechanical Pocket Watch 3D for the M5Stack CoreP4X (ESP32-P4, 480x480 MIPI-DSI,
# touch). ESP-IDF 5.5.
#
#   ./build.sh          # or: source $IDF_PATH/export.sh; idf.py build
#   ./run.sh [PORT]     # build and flash
#   ./monitor.sh [PORT] # serial log (frame rate and timings)

cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{SHAPOGFX_PATH})
    message(FATAL_ERROR
        "SHAPOGFX_PATH is not set: clone https://github.com/shapoco/shapo-gfx and point SHAPOGFX_PATH at it")
endif()
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/../../../boards/m5corep4x/components
    $ENV{SHAPOGFX_PATH})

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(pocket_watch)
