#!/bin/bash
# Build, then write the frames to look at into shots/: the views of the
# demo, the lid on its way, the escapement and the winding work in motion,
# and the same watch on the square screen. Each is the screen as a board
# shows it, pixel for pixel (320x240, or 480x480 for the names with
# "square"; nothing is drawn larger and scaled down); the sheets hold
# several such frames side by side.
#
#   ./shots.sh
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
"$HERE/build.sh"
P="$HERE/build/preview"
OUT="$HERE/shots"
mkdir -p "$OUT"
# (the clock at time 0, so that the hands are where they are in every run)
C="-c 2026-01-01T10:08"
SQUARE="-z 480x480"

$P $C -t 6 -x "view 0" -x "lid 1" "$OUT/01_full_open.png"
$P $C -t 6 -x "view 2" -x "lid 1" "$OUT/02_escapement.png"
$P $C -t 6 -x "view 1" -x "lid 1" "$OUT/03_movement.png"
$P $C -t 6 -x "view 4" -x "lid 1" "$OUT/04_profile_lid_inside.png"

$P $C -t 6 -x "view 3" -x "lid 1" "$OUT/05_winding.png"
$P $C -t 0.4 -x "auto 0" "$OUT/06_closed.png"
$P $C -t 0.7 -n 8 -i 0.15 -g 4 "$OUT/07_lid_opening_sheet.png"
# The balance, the fork and the escape wheel through one swing
$P $C -t 3 -n 8 -i 0.0667 -g 4 -x "lid 1" -x "cam -10 -16 0.50 -0.24 0.10 0.25" "$OUT/08_escapement_sheet.png"
# The crown held (button A): the crown, the wheels of the winding work, the
# click, and top left the reserve, which shows while the crown winds
$P $C -t 3 -n 8 -i 0.1 -g 4 -b A -x "lid 1" -x "wound 0.1" -x "view 3" "$OUT/09_winding_sheet.png"
# The spring nearly run down, half wound and fully wound: its coils lie
# against the barrel's wall, then around the arbor; its outer end stays on
# the hook in the wall, its inner end on the arbor
# (at twenty past seven, when the hands are not over the barrel)
$P $C -t 4 -x "lid 1" -x "time 7:22:00" -x "wound 0.03" -x "cam 6 20 0.62 0.20 0.10 -0.25" "$OUT/10_spring_run_down.png"
$P $C -t 4 -x "lid 1" -x "time 7:22:00" -x "wound 0.5" -x "cam 6 20 0.62 0.20 0.10 -0.25" "$OUT/11_spring_half_wound.png"
$P $C -t 4 -x "lid 1" -x "time 7:22:00" -x "wound 1" -x "cam 6 20 0.62 0.20 0.10 -0.25" "$OUT/12_spring_wound.png"
# The dial from very close: the finest of its three pictures
$P $C -t 4 -x "lid 1" -x "cam -8 6 0.34 0.02 0.18 -0.74" "$OUT/13_dial_close.png"
# The limits of the camera, and the lid half open
$P $C -t 4 -x "lid 1" -x "cam 62 50 3.2 -0.70 0.10 -0.16" "$OUT/14_camera_right_above.png"
$P $C -t 4 -x "lid 1" -x "cam -62 -50 3.2 -0.70 0.10 -0.16" "$OUT/15_camera_left_below.png"
$P $C -t 0.3 -x "auto 0" -x "lidat 55" -x "cam 30 20 3.0 -0.40 0.10 -0.18" "$OUT/16_lid_half_open.png"
# The demo by itself: a frame of each of its views, and on through the
# letting down and the winding of the spring
$P $C -t 4 -n 10 -i 9.5 -g 5 "$OUT/17_demo_sheet.png"
# A button held (A, which winds): the controls and the time show for a while
$P $C -t 3 -b A -x "lid 1" -x "auto 0" -x "wound 0.1" "$OUT/18_controls.png"

# The square screen: the views frame themselves by its shape
$P $SQUARE $C -t 6 -x "view 0" -x "lid 1" "$OUT/19_square_full_open.png"
$P $SQUARE $C -t 6 -x "view 1" -x "lid 1" "$OUT/20_square_movement.png"
$P $SQUARE $C -t 6 -x "view 2" -x "lid 1" "$OUT/21_square_escapement.png"
$P $SQUARE $C -t 6 -x "view 3" -x "lid 1" "$OUT/22_square_winding.png"
$P $SQUARE $C -t 6 -x "view 4" -x "lid 1" "$OUT/23_square_profile.png"
$P $SQUARE $C -t 0.4 -x "auto 0" "$OUT/24_square_closed.png"
