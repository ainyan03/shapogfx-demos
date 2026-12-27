#!/bin/bash
# Build, then check what can be checked without looking at the picture:
#
#   0. the library is built as the boards build it for this watch: without
#      shaders, depth map and depth output, with textures
#   1. the arithmetic of the movement, the dial's picture, the meshes and
#      the materials (build/watch_test), and every tooth of the escape wheel
#      against both pallet stones through a beat (build/watch_escapement)
#   2. two minutes of the demo through the window's path, without a desktop,
#      on both screens (320x240 and 480x480): no triangle or span dropped in
#      any frame, and the window's renderer shows the frame buffer
#      (build/pocket_watch --smoke)
#   3. the views with the lid open and on its way, and the limits of the
#      camera, on both screens: nothing dropped
#   4. the picture does not depend on the height of the strips
#   5. a board's pointer and buttons do their work (build/watch_input, two
#      drawing cores and small strips as on the boards; build/watch_input_1,
#      one drawing core and tall strips), and the two draw the same screens
#
#   ./check.sh               # prints "check: ok" and exits 0, or says what failed
#   ./check.sh --sweep       # also: 2625 views of each screen, every corner the
#                            # camera can be turned to at every zoom and with
#                            # the lid at every angle (some minutes)
#   ./check.sh --mutations   # also: do the tests notice a broken movement?
#                            # (test/mutations.py, a few minutes)
#   ./check.sh --window      # also: the same in a window on the desktop, which
#                            # opens for a few seconds (step 2 has none)
#   ./check.sh --bench       # also: deterministic fixed-input benchmark table
#                            # across representative views on 320x240 and 480x480
#   ./check.sh --bench-only  # build and run only the benchmark table
#
# What the picture looks like is for eyes: ./shots.sh writes the frames to
# look at.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
mutations=0
window=0
sweep=0
bench=0
bench_only=0
for arg in "$@"; do
  case "$arg" in
    --mutations) mutations=1 ;;
    --window) window=1 ;;
    --sweep) sweep=1 ;;
    --bench) bench=1 ;;
    --bench-only) bench=1; bench_only=1 ;;
    *) echo "usage: check.sh [--sweep] [--mutations] [--window] [--bench] [--bench-only]" >&2; exit 1 ;;
  esac
done
"$HERE/build.sh" || exit 1
OUT="$HERE/build/check"
mkdir -p "$OUT"
failed=0
fail() {
  echo "check: FAILED: $1"
  failed=1
}
NO_DROPS='triDropped=0 spanDropped=0'
SCREENS="320x240 480x480"

run_bench() {
  local scenes="watch movement escapement winding profile lid_half corner_nw corner_ne corner_sw corner_se"
  printf "%-8s %-11s %6s %13s %9s %7s %10s %11s %12s %6s\n" \
    "screen" "scene" "tris" "triBytes" "spanPeak" "rebuilt" "triDropped" "spanDropped" "otherDropped" "allocs"
  for screen in $SCREENS; do
    for scene in $scenes; do
      local out="$OUT/bench_${screen}_${scene}.txt"
      "$HERE/build/watch_bench" "$screen" "$scene" > "$out" 2>&1 || fail "watch_bench $screen $scene (see $out)"
      local rline bline
      rline="$(grep '^report:' "$out" | tail -n 1)"
      bline="$(grep '^bench:' "$out" | tail -n 1)"
      if [ -z "$rline" ] || [ -z "$bline" ]; then
        fail "watch_bench $screen $scene produced no report"
        continue
      fi
      local tris triBytes spanPeak rebuilt triDrop spanDrop otherDrop allocs
      tris="$(printf '%s\n' "$rline" | sed -n 's/.*triCountMax=\([0-9]*\).*/\1/p')"
      triBytes="$(printf '%s\n' "$rline" | sed -n 's/.*triBytesMax=\([0-9]*\/[0-9]*\).*/\1/p')"
      spanPeak="$(printf '%s\n' "$rline" | sed -n 's/.*spanPeakMax=\([0-9]*\/[0-9]*\).*/\1/p')"
      rebuilt="$(printf '%s\n' "$rline" | sed -n 's/.*rebuilt=\([0-9]*\).*/\1/p')"
      triDrop="$(printf '%s\n' "$rline" | sed -n 's/.*triDropped=\([0-9]*\).*/\1/p')"
      spanDrop="$(printf '%s\n' "$rline" | sed -n 's/.*spanDropped=\([0-9]*\).*/\1/p')"
      otherDrop="$(printf '%s\n' "$rline" | sed -n 's/.*otherDropped=\([0-9]*\).*/\1/p')"
      allocs="$(printf '%s\n' "$bline" | sed -n 's/.*allocs=\([0-9]*\).*/\1/p')"
      printf "%-8s %-11s %6s %13s %9s %7s %10s %11s %12s %6s\n" \
        "$screen" "$scene" "$tris" "$triBytes" "$spanPeak" "$rebuilt" "$triDrop" "$spanDrop" "$otherDrop" "$allocs"
      if [ "$triDrop" != "0" ] || [ "$spanDrop" != "0" ] || [ "$otherDrop" != "0" ] || [ "$allocs" != "0" ]; then
        fail "watch_bench $screen $scene dropped or allocated ($rline; $bline)"
      fi
    done
  done
}

if [ $bench_only -eq 1 ]; then
  run_bench
  if [ $failed -eq 0 ]; then echo "check: ok"; fi
  exit $failed
fi

# 0
for option in SHAPOGFX3D_SHADER:STRING=0 SHAPOGFX3D_DEPTH_MAP:STRING=0 SHAPOGFX3D_DEPTH_OUTPUT:STRING=0 \
              SHAPOGFX3D_TEXTURE:STRING=1; do
  grep -q "^$option\$" "$HERE/build/CMakeCache.txt" || fail "the library is not built with $option"
done

# 1
"$HERE/build/watch_test" > "$OUT/test.txt" 2>&1 || fail "watch_test (see build/check/test.txt)"
tail -n 1 "$OUT/test.txt"
"$HERE/build/watch_escapement" > "$OUT/escapement.txt" 2>&1 \
  || fail "watch_escapement (see build/check/escapement.txt)"
grep -c "monotonic=ok" "$OUT/escapement.txt" | grep -qx 2 || fail "watch_escapement did not sweep both stones"
grep "^side=" "$OUT/escapement.txt"

# 2
if [ -x "$HERE/build/pocket_watch" ]; then
  for screen in $SCREENS; do
    "$HERE/build/pocket_watch" --size $screen --smoke 3600 --shot "$OUT/smoke_$screen.png" \
      > "$OUT/smoke_$screen.txt" 2>&1 || fail "pocket_watch --smoke (see build/check/smoke_$screen.txt)"
    grep -q "report: .*$NO_DROPS otherDropped=0" "$OUT/smoke_$screen.txt" \
      || fail "the demo dropped triangles or spans ($screen)"
    grep -q "^window: 0 of" "$OUT/smoke_$screen.txt" || fail "the window does not show the frame buffer ($screen)"
    echo "$screen $(grep "^report:" "$OUT/smoke_$screen.txt")"
    grep "^window:" "$OUT/smoke_$screen.txt"
  done
else
  echo "check: no SDL2, the window was not built: step 2 skipped"
fi

# 3 (the preview prints a line of "stats:" for each frame it draws)
CLOCK=2026-01-01T10:08
states=0
no_drops() {  # the arguments of the preview for a state
  "$HERE/build/preview" -c $CLOCK -x stats "$@" "$OUT/state.png" > "$OUT/state.txt" 2>&1 || fail "preview $*"
  line="$(grep '^stats:' "$OUT/state.txt" | tail -n 1)"
  states=$((states + 1))
  case "$line" in
    *"triDropped=0 "*"spanDropped=0 "*) ;;
    *) fail "preview $*: $line" ;;
  esac
}
for screen in $SCREENS; do
  for view in 0 1 2 3 4; do no_drops -z $screen -t 6 -x "lid 1" -x "view $view"; done
  # (the lid on its way shows its outside and the movement at once)
  for angle in 0 20 45 75 100; do
    no_drops -z $screen -t 0 -x "auto 0" -x "lidat $angle" -x "cam 10 8 3.2 -0.70 0.10 -0.16"
  done
  # (from the side a row of the screen crosses the most of the movement)
  for yaw in -62 62; do
    for pitch in -50 50; do
      for span in 0.45 0.95 2.2 5.0; do no_drops -z $screen -t 3 -x "lid 1" -x "cam $yaw $pitch $span 0 0 0"; done
    done
  done
done
if [ $sweep -eq 1 ]; then
  for screen in $SCREENS; do
    for lid in "lid 1" "lidat 0" "lidat 35" "lidat 70" "lidat 110"; do
      for span in 0.45 0.7 0.95 1.4 2.2 3.2 5.0; do
        for yaw in -62 -30 0 30 62; do
          for pitch in -50 -25 0 25 50; do
            for focus in "0 0 0" "0.6 0.5 0" "-1.2 0 0"; do
              if [ "$lid" = "lid 1" ]; then t=3; else t=0; fi
              no_drops -z $screen -t $t -x "$lid" -x "cam $yaw $pitch $span $focus"
            done
          done
        done
      done
    done
  done
fi
echo "check: $states states of the watch drawn"

# 4 (the demo by itself, and a close view in which the pictures of the dial
# and of the plate and the stripes of the bridges fill the screen)
for rows in 240 40 16 7 1; do
  "$HERE/build/preview" -c $CLOCK -t 6 -s $rows "$OUT/strip_$rows.png" > /dev/null 2>&1 || fail "preview -s $rows"
  cmp -s "$OUT/strip_240.png" "$OUT/strip_$rows.png" || fail "the picture differs with strips of $rows rows"
  "$HERE/build/preview" -c $CLOCK -t 4 -s $rows -x "lid 1" -x "view 2" "$OUT/close_$rows.png" > /dev/null 2>&1 \
    || fail "preview -s $rows (close)"
  cmp -s "$OUT/close_240.png" "$OUT/close_$rows.png" || fail "the close view differs with strips of $rows rows"
done
for rows in 480 24 5; do
  "$HERE/build/preview" -z 480x480 -c $CLOCK -t 6 -s $rows -x "lid 1" -x "view 1" "$OUT/square_$rows.png" \
    > /dev/null 2>&1 || fail "preview -z 480x480 -s $rows"
  cmp -s "$OUT/square_480.png" "$OUT/square_$rows.png" || fail "the 480x480 picture differs with strips of $rows rows"
done

# 5 (the screens of the two are compared at a given level of detail: see
# test/input/main.cpp)
for n in 2 1; do
  exe="$HERE/build/watch_input"
  if [ $n -eq 1 ]; then exe="$HERE/build/watch_input_1"; fi
  for detail in "" 0; do
    run="input$n${detail:+_detail$detail}"
    mkdir -p "$OUT/$run"
    "$exe" "$OUT/$run" $detail > "$OUT/$run.txt" 2>&1 || fail "$(basename "$exe") $detail (see build/check/$run.txt)"
    grep -q "report: .*$NO_DROPS otherDropped=0" "$OUT/$run.txt" \
      || fail "$(basename "$exe") $detail dropped triangles or spans"
    tail -n 1 "$OUT/$run.txt"
  done
done
screens=0
for f in "$OUT"/input2_detail0/*.bmp; do
  cmp -s "$f" "$OUT/input1_detail0/$(basename "$f")" || fail "one drawing core draws another screen: $(basename "$f")"
  screens=$((screens + 1))
done
[ $screens -ge 10 ] || fail "watch_input wrote $screens screens to compare"

if [ $bench -eq 1 ]; then
  run_bench
fi

if [ $mutations -eq 1 ]; then
  python3 "$HERE/test/mutations.py" || fail "test/mutations.py"
fi

if [ $window -eq 1 ]; then
  "$HERE/build/pocket_watch" --frames 400 -x "lid 1" > "$OUT/window.txt" 2>&1 \
    || fail "pocket_watch --frames (see build/check/window.txt)"
  grep -q "report: .*$NO_DROPS otherDropped=0" "$OUT/window.txt" || fail "the window dropped triangles or spans"
  grep "^window:" "$OUT/window.txt"
fi

if [ $failed -eq 0 ]; then echo "check: ok"; fi
exit $failed
