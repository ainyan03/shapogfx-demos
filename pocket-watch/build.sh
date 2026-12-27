#!/bin/bash
# Configure and build everything for the PC into build/. Used by preview.sh,
# run.sh and check.sh; the output of the build goes to build.log.
#
# SHAPOGFX_PATH points at a clone of https://github.com/shapoco/shapo-gfx;
# without it the clone next to this directory is used.
set -eu
cd "$(dirname "$0")"
if [ -z "${SHAPOGFX_PATH:-}" ] && [ -f ../shapo-gfx/CMakeLists.txt ]; then
  SHAPOGFX_PATH="$(cd ../shapo-gfx && pwd)"
elif [ -z "${SHAPOGFX_PATH:-}" ] && [ -f ../../shapo-gfx/CMakeLists.txt ]; then
  SHAPOGFX_PATH="$(cd ../../shapo-gfx && pwd)"
fi
: "${SHAPOGFX_PATH:?set SHAPOGFX_PATH to a clone of https://github.com/shapoco/shapo-gfx}"
export SHAPOGFX_PATH
GENERATOR=()
if command -v ninja > /dev/null 2>&1 && [ ! -f build/Makefile ]; then GENERATOR=(-G Ninja); fi
cmake -S . -B build "${GENERATOR[@]}" -DCMAKE_BUILD_TYPE=Release -DSHAPOGFX_PATH="$SHAPOGFX_PATH" > build.log 2>&1 \
  && cmake --build build -j >> build.log 2>&1 \
  || { cat build.log >&2; exit 1; }
