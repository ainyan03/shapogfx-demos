#!/bin/bash
# Build the application for the PC and open it in a window (SDL2), three
# window pixels per pixel of the 320x240 screen. The arguments go to
# sdl/main.cpp:
#
#   ./run.sh                    # the demo: it opens the lid and looks around
#   ./run.sh --scale 4          # a larger window
#   ./run.sh --strip 240        # the whole screen as one strip
#   ./run.sh -x 'view 2' -x 'lid 1'   # commands of the demo (README.md)
#
# Mouse: drag turns the watch, the wheel zooms, the buttons on the screen work.
# Keys:  arrows turn, +/- zoom, Space winds, L lid, V view, 1..5 a view,
#        A demo on/off, T set the hands, P write a PNG, Esc quits.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
"$HERE/build.sh"
if [ ! -x "$HERE/build/pocket_watch" ]; then
  echo "SDL2 was not found when the project was configured: install SDL2 and run again" >&2
  echo "(the pictures without a window: ./preview.sh)" >&2
  exit 1
fi
exec "$HERE/build/pocket_watch" "$@"
