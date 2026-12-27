# Mechanical Pocket Watch 3D as a web page:
#   make        writes ../../docs/pocket-watch/pocket-watch.wasm (needs Emscripten)
#   make check  runs a few frames in Node.js (no browser)
#   make serve  serves ../../docs at http://localhost:8000/pocket-watch/
# See web.mk for options.
WEB_SCREEN := 480x480
WEB_NAME := pocket-watch
WEB_OUT_DIR := ../../docs/pocket-watch
WEB_CONFIG_DIR := ../host
WEB_APP_DIR := ../app
WEB_FLAGS := -DSHAPOGFX3D_SHADER=0 -DSHAPOGFX3D_DEPTH_MAP=0 -DSHAPOGFX3D_DEPTH_OUTPUT=0 \
             -DSHAPOGFX3D_TEXTURE=1 -DSHAPOGFX3D_COMPACT_RECORDS=2 \
             -DSHAPOGFX3D_CORRECT_PERSPECTIVE=0 -DSHAPOGFX3D_STACK_DEPTH=4 \
             -DSHAPOGFX3D_VCACHE_SIZE=32 \
             -DWEB_MIN_W=64 -DWEB_MIN_H=64 -DWEB_MAX_W=960 -DWEB_MAX_H=720
WEB_PAGE := no
include web.mk

# host/config.hpp includes ../board_config/config.hpp, outside web.mk's DEPS
$(WEB_OUT_DIR)/$(WEB_NAME).wasm: ../board_config/config.hpp

# Override web.mk's serve target: docs/pocket-watch/index.html references
# ../style.css and ../viewer.js, so serve the docs/ root directory.
serve: all
	python3 -m http.server -d ../../docs 8000
