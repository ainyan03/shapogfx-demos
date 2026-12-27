#!/bin/bash
# Build the application for the PC and write frames as PNG files, without a
# window. The arguments go to host/main.cpp:
#
#   ./preview.sh                       # preview.png, the frame at 1 second
#   ./preview.sh -t 12.5 shot.png      # the frame at 12.5 seconds
#   ./preview.sh -n 8 -i 0.1 -g 4 sheet.png  # 8 frames in one picture, 4 per row
#   ./preview.sh -x 'view 2' -x 'lid 1' shot.png  # commands of the demo (README.md)
#   ./preview.sh -s 240 shot.png       # the whole screen as one strip
#   ./preview.sh -c 2026-12-19T10:08   # with the clock at 10:08 at time 0
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
"$HERE/build.sh"
exec "$HERE/build/preview" "$@"
