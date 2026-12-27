#!/usr/bin/env python3
"""Do the tests notice when the movement is wrong, or an input is dead?

Each mutation below breaks one rule of the watch in a copy of the sources
(build/mutations/); the test built from that copy has to fail: watch_test
(test/main.cpp) for the movement, watch_input (test/input/main.cpp) for what
the application does with the pointer and the buttons. The copy without a
mutation has to pass first, or the rest says nothing. (A wrong count of
teeth in the train does not get as far as a test: it is refused where it is
compiled, and that is what is expected of it.)

  ./build.sh && python3 test/mutations.py

Needs the library built by build.sh (build/shapo-gfx/) and SHAPOGFX_PATH, or
the clone of shapo-gfx next to this project. The copies are compiled with the
library's options as build.sh configured them (no shaders, no depth map: read
from build/), since the library in build/ was built with those. Exits 0 when
every mutation that changes what the watch does is caught.
"""
import glob
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(HERE, 'build', 'mutations')
def find_gfx():
    if os.environ.get('SHAPOGFX_PATH'):
        return os.environ['SHAPOGFX_PATH']
    for rel in ('../shapo-gfx', '../../shapo-gfx'):
        cand = os.path.normpath(os.path.join(HERE, rel))
        if os.path.isfile(os.path.join(cand, 'CMakeLists.txt')):
            return cand
    return os.path.normpath(os.path.join(HERE, '..', 'shapo-gfx'))


GFX = find_gfx()
LIBS = glob.glob(os.path.join(HERE, 'build', 'shapo-gfx', '**', '*.a'), recursive=True)


def library_options():
    """-DSHAPOGFX... as the build in build/ passes them to the compiler"""
    found = set()
    files = [os.path.join(HERE, 'build', 'build.ninja')]
    files += glob.glob(os.path.join(HERE, 'build', 'CMakeFiles', '*.dir', 'flags.make'))
    for name in files:
        if os.path.exists(name):
            found.update(re.findall(r'-DSHAPOGFX\w*=\w+', open(name).read()))
    return sorted(found)


M = 'app/movement.cpp'
H = 'app/movement.hpp'
D = 'app/dial.cpp'
P = 'app/parts.cpp'
A = 'app/app.cpp'  # (mutations of this file are for watch_input)
# (name, file, [(old, new), ...], changes what the watch does). 'compile' for
# the last: the mutation is refused where it is compiled, by a static_assert,
# before any test runs.
MUTATIONS = [
    ('none', None, [], False),
    ('third wheel of 44 teeth', H,
     [('constexpr int THIRD = 45, FOURTH_PINION = 6;', 'constexpr int THIRD = 44, FOURTH_PINION = 6;')], 'compile'),
    ('escape pinion of 7 leaves', H,
     [('constexpr int FOURTH = 48, ESCAPE_PINION = 8;', 'constexpr int FOURTH = 48, ESCAPE_PINION = 7;')], 'compile'),
    ('third wheel turns the wrong way', M, [('const double third = -fourth /', 'const double third = fourth /')], True),
    ('teeth on teeth', M, [('(0.5f - uDriver)', '(0.0f - uDriver)')], True),
    ('escapement lets go on the wrong swing', M,
     [('((half_ & 1) == (steps_ & 1))', '((half_ & 1) != (steps_ & 1))')], True),
    ('spring never runs down', M,
     [('const double t = (barrelAt((double)steps_ + (double)within_) - ratchet_) / (double)TAU;',
       'const double t = (barrelAt(0) - ratchet_) / (double)TAU;')], True),
    ('watch runs without power', M,
     [('return tension() > 0 && amplitude_', 'return amplitude_'),
      ('      const bool power = w > 0;', '      const bool power = true;')], True),
    ('tooth not on the stone', M,
     [('escapePhase = AXIS_ANGLE + lockAngle(1);', 'escapePhase = AXIS_ANGLE + lockAngle(1) + STONE_WIDTH * 2.0f;')],
     True),
    # The escapement's stretches (testPalletIntervals) and the stones that are
    # drawn (testPalletStoneMesh), each broken alone: the movement lets the
    # tooth go a degree of the fork early, with the stones as they are; a
    # stone is drawn with its heel beside where the movement has it
    ('the tooth leaves the stone before its heel', M,
     [('  if (travel >= IMPULSE_END) {', '  if (travel >= IMPULSE_END - 1 * DEG) {')], True),
    ('a stone is drawn beside where the escapement has it', P,
     [('  out[n++] = p.heel;', '  out[n++] = {p.heel.x + 0.002f, p.heel.z};')], True),
    ('fork turns with the balance', M, [('  return -forkTurn(balance);', '  return forkTurn(balance);')], True),
    ('crown does not stop when the spring is full', M, [('    if (turn >= room) {', '    if (false) {')], True),
    ('click does not hold the ratchet', M,
     [('    if (sinceWinding_ > 0.05f && sinceLetDown_ > 0.05f) {', '    if (false) {')], True),
    ('a crown held at 15 frames a second falls back', M,
     [('    if (sinceWinding_ > 0.05f && sinceLetDown_ > 0.05f) {',
       '    if (sinceWinding_ + dt > 0.05f && sinceLetDown_ > 0.05f) {')], True),
    ('the crown winds the arbor the other way round', M,
     [('    ratchet_ -= turn;  // counter-clockwise', '    ratchet_ += turn;  // counter-clockwise')], True),
    ('the spring is let down below what is to be kept', M,
     [('  const double end = barrel - (double)(clamp01(keep) * mainspring::windingTurns() * TAU);',
       '  const double end = barrel;')], True),
    ('letting the spring down leaves the crown alone', M,
     [('  crown_ -= (double)(radians / perCrown);  // the crown wheel turns the stem back', '  ;')], True),
    # The picture of the spring: what the first watch got wrong (its coils
    # did not follow the arbor and the barrel)
    ('the spring is drawn coiled the other way round', M,
     [('    out[i] = polar(radiusAt(at), innerAngle + TAU * at);',
       '    out[i] = polar(radiusAt(at), innerAngle - TAU * at);')], True),
    ('the hook in the barrel is not where the spring ends', M,
     [('  const float turns = turnsRunDown() + CROSSING_TURNS;\n  return (turns',
       '  const float turns = turnsRunDown();\n  return (turns')], True),
    ('the spring is drawn with the turns of a run-down one', M,
     [('  const float want = turnsRunDown() + clampf(tension, 0.0f, windingTurns());',
       '  const float want = turnsRunDown();')], True),
    ('hands are set to the second', M, [('  handPending_ = std::round(d / 60.0) * 60.0;', '  handPending_ = d;')], True),
    # (turnCrown() asks once whether the crown goes forwards)
    ('crown winds backwards', M,
     [('  if (radians > 0) {\n    windInput_ = true;', '  if (radians != 0) {\n    windInput_ = true;')], True),
    ('lid has no stop', M, [('        if (lid_ > LID_OPEN_ANGLE) {', '        if (false) {')], True),
    ('hands are set the long way round', M, [('  if (d > 21600.0) d -= 43200.0;', '  ;')], True),
    ('hairspring not pinned to its stud', M,
     [('STUD_ANGLE - (1 - s) * (TURNS * TAU - balance)', 'STUD_ANGLE - (TURNS * TAU - balance)')], True),
    ('every numeral is XII', D,
     [('for (const char *p = NUMERALS[i]; *p; p++) width +=', 'for (const char *p = NUMERALS[0]; *p; p++) width +='),
      ('for (const char *p = NUMERALS[i]; *p; p++) {', 'for (const char *p = NUMERALS[0]; *p; p++) {')], True),
    ('the dial has marks every 5 degrees', D,
     [('const float a = base + TAU * (float)m / 60;', 'const float a = base + TAU * (float)m / 72;')], True),
    ('the marks of the five minutes are no wider', D,
     [('bar(a, m % 5 == 0 ? FIVE_MARK_WIDTH : MARK_WIDTH,', 'bar(a, MARK_WIDTH,')], True),
    ('the picture of the ring ends at 12 o\'clock', D,
     [('  for (int turn = -1; turn <= 1; turn++) {', '  for (int turn = 0; turn <= 0; turn++) {')], True),
    # The colors (testDialColors): in green alone the red is the ink
    ('XII is not red', D,
     [('constexpr g2::Color CRIMSON = 0xFFB0121E;', 'constexpr g2::Color CRIMSON = 0xFF17161C;')], True),
    ('XII is red on one side of 12 o\'clock only', D,
     [('        color = !inked ? INK_EDGE : i == 0 ? CRIMSON : INK;',
       '        color = !inked ? INK_EDGE : i == 0 && turn == 0 ? CRIMSON : INK;')], True),
    ('logo is not mirrored', D,
     [('        const uint8_t v = logoAlpha(LOGO_W - 1 - col, row);',
       '        const uint8_t v = logoAlpha(col, row);')], True),
    ('hands are monochrome', P,
     [('    b.setColor(side < 0 ? HAND_LIGHT : HAND_DARK);',
       '    b.setColor(BLUED);')], True),
    ('none (inputs)', A, [], False),
    ('a drag does not turn the watch', A, [('      if (dragging) {', '      if (false) {')], True),
    ('taps on the controls do nothing', A, [('      if (pressed >= 0) act(pressed);', '      ;')], True),
    ('a finger on WIND does not wind', A, [('  if (pressed == CONTROL_WIND) windNow = true;', '  ;')], True),
    ('button A does not wind', A,
     [('  bool windNow = (frame.buttons & BUTTON_A) != 0;', '  bool windNow = false;')], True),
    ('button B does nothing', A, [('  if (went & BUTTON_B) act(CONTROL_LID);', '  ;')], True),
    ('button Y does nothing', A, [('  if (went & BUTTON_Y) act(CONTROL_VIEW);', '  ;')], True),
    ('button X does nothing', A, [('  if (went & BUTTON_X) act(CONTROL_AUTO);', '  ;')], True),
    ('a touch on a hidden control acts', A, [('      pressed = controlsShown ? at : -1;', '      pressed = at;')], True),
    ('the controls never go away', A, [('  s.hud = hudAge < HUD_SECONDS;', '  s.hud = true;')], True),
    ('the direction buttons do not turn', A,
     [('  if (frame.buttons & BUTTON_RIGHT) userYaw += turn;', '  ;'),
      ('  if (frame.buttons & BUTTON_UP) userPitch += turn;', '  ;')], True),
]


def build_and_run(inputs):
    exe = os.path.join(WORK, 'watch_input' if inputs else 'watch_test')
    cmd = ['c++', '-std=c++17', '-O1', '-DSCREEN_W=320', '-DSCREEN_H=240'] + library_options()
    cmd += ['-I', os.path.join(GFX, 'include'), '-I', os.path.join(WORK, 'host'), '-I', os.path.join(WORK, 'app')]
    if inputs:
        cmd += sorted(glob.glob(os.path.join(WORK, 'app', '*.cpp'))) + [os.path.join(WORK, 'test', 'input', 'main.cpp')]
    else:
        cmd += [os.path.join(WORK, 'app', f)
                for f in ('movement.cpp', 'dial.cpp', 'geom.cpp', 'parts.cpp', 'materials.cpp')]
        cmd += [os.path.join(WORK, 'test', 'main.cpp')]
    r = subprocess.run(cmd + LIBS + ['-o', exe], capture_output=True, text=True)
    if r.returncode != 0:
        said = [line for line in r.stderr.splitlines() if 'static assertion' in line or 'static_assert' in line]
        if said:
            return 'refused', ' '.join(said[0].split())[-70:]
        return 'error', r.stderr.strip().splitlines()[-1] if r.stderr.strip() else 'does not compile'
    r = subprocess.run([exe, WORK], capture_output=True, text=True, timeout=300)
    lines = r.stdout.strip().splitlines()
    failed = [line for line in lines if 'FAILED' in line[:14]]
    detail = lines[-1] if lines else ''
    if failed:
        # (watch_test names the file of a check with its path: drop that)
        first = failed[0] if inputs else failed[0].split('/')[-1]
        detail += ' | ' + ' '.join(first.split())[:70]
    return ('pass' if r.returncode == 0 else 'fail'), detail


def main():
    if not LIBS or not library_options():
        print('build/ has no library, or not its options: run ./build.sh first')
        return 2
    bad = 0
    for name, path, pairs, changes in MUTATIONS:
        shutil.rmtree(WORK, ignore_errors=True)
        os.makedirs(WORK)
        for d in ('app', 'test', 'host', 'board_config'):
            shutil.copytree(os.path.join(HERE, d), os.path.join(WORK, d))
        if path:
            file = os.path.join(WORK, path)
            text = open(file).read()
            if any(text.count(old) != 1 for old, _ in pairs):
                print('BAD  %-44s the mutation does not apply any more' % name)
                bad += 1
                continue
            for old, new in pairs:
                text = text.replace(old, new)
            open(file, 'w').write(text)
        result, detail = build_and_run(path == A)
        expected = 'refused' if changes == 'compile' else ('fail' if changes else 'pass')
        ok = result == expected
        bad += 0 if ok else 1
        print('%-4s %-44s tests %-5s (%s)' % ('ok' if ok else 'BAD', name, result, detail))
        if not pairs and not ok:
            print('the copy without a mutation does not pass: nothing else can be told')
            return 2
    print('%d mutations, %d not as expected' % (len([m for m in MUTATIONS if m[2]]), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
