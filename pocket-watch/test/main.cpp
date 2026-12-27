// Checks of the watch's arithmetic, without a screen: that the train turns
// by its teeth, that the teeth of meshing gears stay in each other's gaps,
// that the escapement locks a tooth on the stone the fork holds in its way,
// that the spring is what the arbor is ahead of the barrel by, wound up, let
// down and run down, and stays hooked at both ends; that the dial's picture
// has its ink where its marks and numerals are; that the meshes are whole,
// with a tooth for every tooth; and that the materials are the renderer's
// own.
//
//   watch_test      prints one line per failed check and "N checks, M failed";
//                   exits 0 only if none failed

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <new>

#include "dial.hpp"
#include "materials.hpp"
#include "movement.hpp"
#include "parts.hpp"
#include "pool.hpp"

// Count dynamic allocations during runtime checks (not during test setup).
static bool g_allocCounting = false;
static int g_allocCount = 0;

void *operator new(size_t bytes) {
  if (g_allocCounting) g_allocCount++;
  if (void *p = std::malloc(bytes ? bytes : 1)) return p;
  throw std::bad_alloc();
}
void *operator new[](size_t bytes) {
  if (g_allocCounting) g_allocCount++;
  if (void *p = std::malloc(bytes ? bytes : 1)) return p;
  throw std::bad_alloc();
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, size_t) noexcept { std::free(p); }
void operator delete[](void *p, size_t) noexcept { std::free(p); }

using namespace watch;

namespace {

int checks = 0, failures = 0;

void check(bool ok, const char *what, const char *file, int line) {
  checks++;
  if (ok) return;
  failures++;
  std::printf("FAILED %s:%d: %s\n", file, line, what);
}
#define CHECK(x) check((x), #x, __FILE__, __LINE__)

// The difference of two angles, -PI..PI
double apart(double a, double b) {
  double d = std::fmod(a - b, (double)TAU);
  if (d > PI) d -= TAU;
  if (d < -PI) d += TAU;
  return d;
}
bool near(double a, double b, double eps) { return std::fabs(a - b) <= eps; }
bool nearAngle(double a, double b, double eps) { return std::fabs(apart(a, b)) <= eps; }

void run(Mechanism &m, double seconds, float dt = 1.0f / 30) {
  // (whole frames: the watch is asked for the same steps as by the screen)
  const int frames = (int)std::lround(seconds / dt);
  for (int i = 0; i < frames; i++) m.update(dt);
}

// The angle of the arbor that carries a gear
float arborAngle(const MechState &s, GearId g) {
  switch (g) {
    case GEAR_BARREL: return s.barrel;
    case GEAR_CENTER_PINION:
    case GEAR_CENTER: return s.center;
    case GEAR_THIRD_PINION:
    case GEAR_THIRD: return s.third;
    case GEAR_FOURTH_PINION:
    case GEAR_FOURTH: return s.fourth;
    case GEAR_ESCAPE_PINION: return s.escape;
    case GEAR_RATCHET: return s.ratchet;
    case GEAR_CROWN_WHEEL: return s.crownWheel;
    default: return 0;
  }
}

// How far the teeth of a pair of gears are from meshing, in teeth (0: a
// tooth of each lies in the middle of a gap of the other; 0.5: tooth on
// tooth). u is where the line between the arbors crosses a gear, in teeth
// from the middle of a tooth.
double meshError(const MechState &s, const Mesh2 &m) {
  const Layout &l = layout();
  const Gear &a = l.gear[m.driver], &b = l.gear[m.driven];
  const double towards = angleOf(l.axis[b.axis], l.axis[a.axis]);
  const double uDriver = (towards - (l.phase[m.driver] + arborAngle(s, m.driver))) / a.pitchAngle();
  const double uDriven = (towards + PI - (l.phase[m.driven] + arborAngle(s, m.driven))) / b.pitchAngle();
  const double sum = uDriver + uDriven - 0.5;
  return std::fabs(sum - std::round(sum));
}

// --- The train ---------------------------------------------------------------

void testTrain() {
  const Layout &l = layout();
  // The wheels are spaced by their teeth
  for (const Mesh2 &m : MESHES) {
    const Gear &a = l.gear[m.driver], &b = l.gear[m.driven];
    CHECK(near(a.pitchRadius + b.pitchRadius, distance(l.axis[a.axis], l.axis[b.axis]), 1e-5));
    CHECK(near(a.module(), b.module(), 1e-6));
    // (and their teeth clear the other's arbor)
    CHECK(a.tipRadius() < distance(l.axis[a.axis], l.axis[b.axis]) - 0.004f);
  }
  // The center wheel turns once while the fourth turns sixty times
  CHECK(l.gear[GEAR_CENTER].teeth * l.gear[GEAR_THIRD].teeth ==
        60 * l.gear[GEAR_THIRD_PINION].teeth * l.gear[GEAR_FOURTH_PINION].teeth);
  // The fourth wheel turns once a minute: beats per minute, half a tooth of
  // the escape wheel each
  const double beatsPerMinute = 60.0 / STEP_SECONDS;
  CHECK(near(beatsPerMinute / (2 * escapement::TEETH) * l.gear[GEAR_ESCAPE_PINION].teeth / l.gear[GEAR_FOURTH].teeth,
             1.0, 1e-9));

  Mechanism m;
  m.reset(0, 1.0f);
  CHECK(m.steps() == 0);
  for (const Mesh2 &mesh : MESHES) CHECK(meshError(m.state(), mesh) < 0.02);

  // A quarter of a minute: 60 beats, the fourth wheel a quarter turn
  // clockwise, its neighbors the other way
  const MechState before = m.state();
  run(m, 15.0);
  const MechState &s = m.state();
  CHECK(m.steps() >= 59 && m.steps() <= 60);
  const double beats = (double)m.steps();
  CHECK(nearAngle(s.fourth, beats / 240.0 * TAU, 0.03));
  CHECK(apart(s.fourth, before.fourth) > 0);
  CHECK(nearAngle(s.escape, -beats * TAU / 40.0, 1e-3));  // (counter-clockwise: see testEscapement())
  CHECK(apart(s.third, before.third) < 0);
  CHECK(apart(s.center, before.center) > 0);
  CHECK(apart(s.barrel, before.barrel) < 0);
  CHECK(nearAngle(s.third, -(double)s.fourth * 6 / 45, 1e-3));
  CHECK(nearAngle(s.center, (double)s.fourth * 6 / 45 * 6 / 48, 1e-4));
  CHECK(nearAngle(s.barrel, -(double)s.center * 8 / 56, 1e-4));
  // The hands go with their wheels
  CHECK(nearAngle(apart(s.secondsHand, before.secondsHand), apart(s.fourth, before.fourth), 1e-4));
  CHECK(nearAngle(apart(s.minuteHand, before.minuteHand), apart(s.center, before.center), 1e-4));
  CHECK(near(apart(s.hourHand, before.hourHand) * 12, apart(s.minuteHand, before.minuteHand), 1e-3));
  CHECK(near(m.shownSeconds(), beats * STEP_SECONDS, 0.26));

  // The teeth stay in mesh, whenever one looks
  double worst = 0;
  for (int i = 0; i < 400; i++) {
    m.update(0.0173f);
    for (const Mesh2 &mesh : MESHES) worst = std::fmax(worst, meshError(m.state(), mesh));
  }
  CHECK(worst < 0.02);

  // An hour by the count of beats (the wheels follow from it)
  m.reset(0, 1.0f);
  for (int i = 0; i < 20 * 5; i++) run(m, 1.0);  // 100 s
  CHECK(m.steps() >= 399 && m.steps() <= 400);
}

// --- The escapement ----------------------------------------------------------

// The tip of a pallet stone (side +1: the entry stone) with the fork at
// `fork`: its distance from the escape wheel's arbor and its angle around it
void stoneTip(int side, float fork, float &radius, float &angle) {
  using namespace escapement;
  const Layout &l = layout();
  // In the fork's own frame the wheel is straight down from its arbor
  const Pt inFork = polar(WHEEL_RADIUS, (float)side * PALLET_SPAN, {0, forkDistance()});
  const Pt p = polar(std::hypot(inFork.x, inFork.z), angleOf(inFork) + AXIS_ANGLE + fork, l.axis[AXIS_PALLET]);
  radius = distance(p, l.axis[AXIS_ESCAPE]);
  angle = angleOf(p, l.axis[AXIS_ESCAPE]);
}

// How far the nearest tooth of the escape wheel is from angle `at`, radians
double toothFrom(const MechState &s, double at) {
  const double pitch = (double)TAU / escapement::TEETH;
  const double d = (at - (layout().escapePhase + s.escape)) / pitch;
  return std::fabs(d - std::round(d)) * pitch;
}

void testEscapement() {
  using namespace escapement;
  const Layout &l = layout();
  // The fork follows the jewel between the banking pins, against the balance
  CHECK(forkAngle(0) == 0);
  CHECK(forkAngle(l.liftAngle * 0.5f) < 0 && forkAngle(-l.liftAngle * 0.5f) > 0);
  CHECK(near(forkAngle(l.liftAngle - 1e-4f), -FORK_SWING, 1e-3));
  CHECK(forkAngle(1.0f) == -FORK_SWING && forkAngle(-1.0f) == FORK_SWING);
  for (float b = -l.liftAngle; b < l.liftAngle; b += 0.01f) CHECK(forkAngle(b + 0.01f) <= forkAngle(b));
  CHECK(l.liftAngle > 5 * DEG && l.liftAngle < AMPLITUDE_TO_UNLOCK);
  // The fork is where the tangents at the stones meet, between the wheel and
  // the balance
  CHECK(near(distance(l.axis[AXIS_PALLET], l.axis[AXIS_ESCAPE]) + distance(l.axis[AXIS_PALLET], l.axis[AXIS_BALANCE]),
             BALANCE_DISTANCE, 1e-5));

  // Against one banking pin the entry stone stands in the way of the teeth
  // and the exit stone clear of them; against the other, the other way round
  float rIn, aIn, rOut, aOut;
  stoneTip(+1, FORK_SWING, rIn, aIn);
  stoneTip(-1, FORK_SWING, rOut, aOut);
  CHECK(rIn < WHEEL_RADIUS - 0.006f && rOut > WHEEL_RADIUS + 0.006f);
  CHECK(nearAngle(aIn, AXIS_ANGLE + PALLET_SPAN, 3 * DEG) && nearAngle(aOut, AXIS_ANGLE - PALLET_SPAN, 3 * DEG));
  stoneTip(+1, -FORK_SWING, rIn, aIn);
  stoneTip(-1, -FORK_SWING, rOut, aOut);
  CHECK(rIn > WHEEL_RADIUS + 0.006f && rOut < WHEEL_RADIUS - 0.006f);

  // At rest a tooth lies against the stone that is in its way: on the side
  // the teeth come from (the wheel turns counter-clockwise)
  Mechanism m;
  m.reset(0, 1.0f);
  for (int beat = 0; beat < 6; beat++) {
    const MechState &s = m.state();
    CHECK(m.steps() == beat);
    CHECK(std::fabs(s.balance) > l.liftAngle);
    const int side = (beat & 1) ? -1 : +1;
    CHECK(s.pallet == (float)side * FORK_SWING);
    float r, a;
    stoneTip(side, s.pallet, r, a);
    CHECK(r < WHEEL_RADIUS);
    CHECK(toothFrom(s, a + STONE_WIDTH * 0.5f) < 1.5 * DEG);
    // (and none is inside the other stone)
    stoneTip(-side, s.pallet, r, a);
    CHECK(r > WHEEL_RADIUS);
    m.update(STEP_SECONDS);
  }
  // A beat is half a tooth, and the wheel moves only while the fork crosses
  m.reset(0, 1.0f);
  const float locked = m.state().escape;
  m.update(STEP_SECONDS * 0.2f);  // the balance is still on its way to the fork
  CHECK(std::fabs(m.state().balance) > l.liftAngle && m.state().escape == locked);
  m.update(STEP_SECONDS * 0.8f);
  CHECK(nearAngle(m.state().escape, locked - TAU / (2 * TEETH), 1e-4));
}

// --- The spring and the winding work ------------------------------------------

void testPower() {
  const Layout &l = layout();
  const float teeth = (float)l.gear[GEAR_RATCHET].teeth;
  const float pitch = l.gear[GEAR_RATCHET].pitchAngle();
  const float full = mainspring::windingTurns();  // turns of the arbor from run down to wound
  Mechanism m;

  // The spring holds the turns its arbor is ahead of the barrel. Running,
  // the barrel follows the arbor (counter-clockwise, as the arbor is wound)
  // and the spring loses what the barrel turns: nothing else runs it down.
  m.reset(0, 1.0f);
  const float t0 = m.state().tension;
  CHECK(near(t0, full, 0.5 / teeth + 1e-4));  // (the arbor rests on a whole tooth)
  run(m, 24.0);
  CHECK(apart(m.state().barrel, 0) < 0);
  CHECK(near(t0 - m.state().tension, -apart(m.state().barrel, 0) / TAU, 1e-5));
  CHECK(near(m.state().wound, m.state().tension / full, 1e-5));
  CHECK(m.state().running || m.state().amplitude > AMPLITUDE_TO_UNLOCK);
  // (a barrel that turns once in seven hours: a day and more of it)
  const double barrelTurnsPerSecond = -apart(m.state().barrel, 0) / TAU / (m.steps() * (double)STEP_SECONDS);
  CHECK(near(1.0 / barrelTurnsPerSecond, 7 * 3600.0, 60.0));
  CHECK(full / barrelTurnsPerSecond > 24 * 3600.0);

  // One tooth of the ratchet wound: run down after the twelve minutes that
  // takes, the watch stops. Without power no tooth is let go, beyond the one
  // that was on its way. Wound, it starts by itself.
  m.reset(0, 0.0f);
  CHECK(m.state().tension == 0 && m.state().wound == 0 && !m.state().running);
  m.turnCrown(pitch * teeth / WINDING_PINION_TEETH);
  CHECK(near(m.state().tension, 1.0 / teeth, 1e-5));
  int64_t atEmpty = -1;
  for (int i = 0; i < 4000; i++) {
    m.update(0.25f);
    if (atEmpty < 0 && m.state().wound == 0) atEmpty = m.steps();
  }
  CHECK(m.state().wound == 0 && m.state().tension == 0);
  const int64_t stopped = m.steps();
  CHECK(atEmpty > 0 && stopped <= atEmpty + 1);
  CHECK(near((double)stopped * STEP_SECONDS, 7 * 3600.0 / teeth, 2.0));
  run(m, 10.0);
  CHECK(m.steps() == stopped);
  CHECK(m.state().amplitude < AMPLITUDE_TO_UNLOCK && !m.state().running);
  const double shown = m.shownSeconds();
  run(m, 5.0);
  CHECK(m.shownSeconds() == shown);
  CHECK(m.turnCrown(TAU * 3) == TAU * 3);
  CHECK(near(m.state().tension, 3.0 * WINDING_PINION_TEETH / teeth, 1e-3));
  run(m, 6.0);
  CHECK(m.steps() > stopped + 8);

  // The crown turns the ratchet by the teeth of its pinion, counter-clockwise
  // (the way the barrel turns), through the crown wheel, which turns the
  // other way
  m.reset(0, 0.2f);
  const float w0 = m.state().wound;
  CHECK(near(w0, 0.2, 0.5 / teeth / full + 1e-4));
  const float r0 = m.state().ratchet, c0 = m.state().crownWheel;
  CHECK(m.turnCrown(0.3f) == 0.3f);
  CHECK(near(apart(m.state().ratchet, r0), -0.3 * WINDING_PINION_TEETH / teeth, 1e-5));
  CHECK(near(apart(m.state().crownWheel, c0),
             -apart(m.state().ratchet, r0) * teeth / l.gear[GEAR_CROWN_WHEEL].teeth, 1e-5));
  CHECK(meshError(m.state(), MESHES[4]) < 0.02);
  CHECK(m.state().click > 0 && m.state().click <= CLICK_LIFT);
  CHECK(m.state().wound > w0);
  // Let go between two teeth, the ratchet falls back onto the click
  run(m, 0.5);
  CHECK(nearAngle(m.state().ratchet, r0, 1e-3));
  CHECK(near(m.state().wound, w0, 2e-3));
  // One tooth and a half hold one tooth
  m.turnCrown(1.5f * pitch * teeth / WINDING_PINION_TEETH);
  run(m, 0.5);
  CHECK(nearAngle(m.state().ratchet, r0 - pitch, 1e-3));
  CHECK(m.state().click < 0.02f);

  // Held, the crown winds the same however long a frame is: the click does
  // not fall back between two frames of a held crown. Two seconds of it are
  // 22.9 teeth of the ratchet, of which the click holds 22.
  for (float fps : {15.0f, 30.0f, 60.0f}) {
    m.reset(0, 0.2f);
    const int frames = (int)std::lround(2.0f * fps);
    for (int i = 0; i < frames; i++) {
      m.turnCrown(6.0f / fps);
      m.update(1.0f / fps);
    }
    CHECK(nearAngle(m.state().ratchet, r0 - 12.0 * WINDING_PINION_TEETH / teeth, 2e-3));
    run(m, 0.5, 1.0f / fps);
    CHECK(nearAngle(m.state().ratchet, r0 - 22 * pitch, 2e-3));
    CHECK(near(m.state().wound, w0 + 22 * pitch / (full * TAU), 2e-3));
  }

  // Backwards the crown turns alone
  m.reset(0, 0.2f);
  m.turnCrown(0.3f);
  const float wound = m.state().wound, crown = m.state().crown, ratchet = m.state().ratchet;
  CHECK(m.turnCrown(-1.0f) == -1.0f);
  CHECK(m.state().wound == wound && m.state().ratchet == ratchet);
  CHECK(nearAngle(m.state().crown, crown - 1.0f, 1e-5));

  // Fully wound, the crown stops
  m.reset(0, 1.0f);
  m.turnCrown(10.0f);  // (what the whole tooth it rests on left)
  CHECK(m.turnCrown(1.0f) == 0);
  CHECK(near(m.state().wound, 1.0, 1e-5) && near(m.state().tension, full, 1e-4));
  m.reset(0, 0.0f);
  float turned = 0;
  for (int i = 0; i < 2000; i++) turned += m.turnCrown(0.2f);
  CHECK(near(m.state().wound, 1.0, 1e-5));
  CHECK(near(turned, full * TAU * teeth / WINDING_PINION_TEETH, 0.05));

  // Let down: with the click held off, the arbor turns back (clockwise) and
  // takes the crown with it; the train does not care
  m.reset(0, 0.8f);
  const float w1 = m.state().wound, r1 = m.state().ratchet, k1 = m.state().crown, b1 = m.state().barrel;
  CHECK(m.letDown(1.0f) == 1.0f);
  CHECK(near(apart(m.state().ratchet, r1), 1.0, 1e-5));
  CHECK(near(m.state().wound, w1 - 1.0 / (full * TAU), 1e-5));
  CHECK(near(apart(m.state().crown, k1), apart(-1.0 * teeth / WINDING_PINION_TEETH, 0), 1e-4));
  CHECK(m.state().click > CLICK_LIFT);  // held clear of the teeth
  CHECK(m.state().barrel == b1);
  // (not below what is to be kept, and then no further)
  const float rest = m.letDown(1000.0f, 0.12f);
  CHECK(near(rest, (w1 - 0.12) * full * TAU - 1.0, 1e-3));
  CHECK(near(m.state().wound, 0.12, 1e-4));
  CHECK(m.letDown(1.0f, 0.12f) == 0);
  // Let go, the click catches the next tooth: at most one is lost
  run(m, 0.5);
  CHECK(m.state().click < 0.02f);
  CHECK(m.state().wound <= 0.12f + 1e-4f && m.state().wound > 0.12f - 1.0f / (teeth * full) - 1e-3f);
  CHECK(near(m.state().ratchet / pitch, std::round(m.state().ratchet / pitch), 2e-3));
  // All of it: run down, and the crown still winds it again
  m.letDown(1000.0f);
  CHECK(m.state().tension == 0 && m.state().wound == 0);
  CHECK(m.letDown(1.0f) == 0);
  CHECK(m.turnCrown(1.0f) == 1.0f && m.state().wound > 0);
}

// --- The lid and the hands ---------------------------------------------------

void testLidAndHands() {
  Mechanism m;
  m.reset(0, 0.5f);
  CHECK(m.state().lid == 0 && !m.lidOpen());
  m.setLidOpen(true);
  CHECK(m.state().crownPush == 0);  // (shown from the next update on)
  float most = 0, push = 0;
  for (int i = 0; i < 90; i++) {
    m.update(1.0f / 30);
    most = std::fmax(most, m.state().lid);
    push = std::fmax(push, m.state().crownPush);
    CHECK(m.state().lid >= 0 && m.state().lid <= LID_OPEN_ANGLE);
  }
  CHECK(most == LID_OPEN_ANGLE);  // it reaches its stop
  CHECK(push > 0.5f && m.state().crownPush == 0);
  CHECK(near(m.state().lid, LID_OPEN_ANGLE, 0.01));
  m.setLidOpen(false);
  run(m, 3.0);
  CHECK(m.state().lid == 0);
  m.placeLid(40 * DEG);
  CHECK(near(m.state().lid, 40 * DEG, 1e-6) && !m.lidOpen());

  // Eight minutes and forty-two seconds past ten
  const double t = 10 * 3600 + 8 * 60 + 42;
  m.reset(t, 0.5f);
  CHECK(near(m.shownSeconds(), t, 1e-6));
  CHECK(nearAngle(m.state().hourHand, t / 43200 * TAU, 1e-4));
  CHECK(nearAngle(m.state().minuteHand, (8 * 60 + 42) / 3600.0 * TAU, 1e-4));
  CHECK(nearAngle(m.state().secondsHand, 42 / 60.0 * TAU, 1e-4));
  // Set forward ten minutes: the hands run there, the seconds hand does not
  const float seconds = m.state().secondsHand;
  m.setHands(t + 600);
  m.update(0.1f);
  CHECK(m.shownSeconds() > t + 100 && m.shownSeconds() < t + 600);
  run(m, 0.9);
  CHECK(near(m.shownSeconds(), t + 601, 0.3));
  CHECK(nearAngle(m.state().secondsHand, seconds + TAU / 60, 0.03));
  // (the shorter way round: back over 12 o'clock)
  m.reset(100, 0.5f);
  m.setHands(43200 - 100);
  m.update(0.05f);
  CHECK(m.shownSeconds() > 43000);
  // Only the hour and minute hands are set, by whole minutes: the seconds
  // that the dial shows stay those of the seconds hand, whatever is asked
  for (double ask : {t + 617.0, t - 3000.0 - 31.0, t + 29.0}) {
    m.reset(t, 0.5f);
    m.setHands(ask);
    run(m, 3.0);
    CHECK(nearAngle(m.state().secondsHand, std::fmod(m.shownSeconds(), 60.0) / 60.0 * TAU, 2e-3));
    CHECK(std::fabs(m.shownSeconds() - (ask + 3.0)) <= 30.3);
  }
}

// --- The springs' curves --------------------------------------------------------

// Turns of a curve around the middle, from its first point to its last
double turnsOf(const Pt *pts, int count) {
  double sum = 0;
  for (int i = 1; i < count; i++) sum += apart(angleOf(pts[i]), angleOf(pts[i - 1]));
  return sum / TAU;
}

void testSprings() {
  using namespace mainspring;
  constexpr int N = 240;
  static Pt pts[N];
  const float full = windingTurns();
  CHECK(full > 2 && full < 8);
  CHECK(turnsRunDown() > 2 && turnsWound() > turnsRunDown());

  double meanBefore = 1e9;
  for (float tension : {0.0f, full * 0.25f, full * 0.6f, full}) {
    mainspringCurve(tension, 1.0f, pts, N);
    // Hooked to the arbor at one end, to the wall at the other
    CHECK(near(distance(pts[0], {0, 0}), ARBOR_RADIUS, 1e-5));
    CHECK(nearAngle(angleOf(pts[0]), 1.0f, 1e-4));
    CHECK(near(distance(pts[N - 1], {0, 0}), WALL_RADIUS, 1e-4));
    // Outwards all the way, and around the same way all the way
    bool outwards = true, around = true;
    double mean = 0;
    for (int i = 1; i < N; i++) {
      outwards = outwards && distance(pts[i], {0, 0}) >= distance(pts[i - 1], {0, 0}) - 1e-6f;
      around = around && apart(angleOf(pts[i]), angleOf(pts[i - 1])) > 0;
      mean += distance(pts[i], {0, 0}) / (N - 1);
    }
    CHECK(outwards);
    CHECK(around);
    // Its turns are those of the spring run down and those the arbor is ahead by
    CHECK(near(turnsOf(pts, N), turnsRunDown() + CROSSING_TURNS + tension, 0.01));
    // The more it is wound, the more of it lies around the arbor
    CHECK(mean < meanBefore);
    meanBefore = mean;
    // The coils do not touch: neighbouring turns are a pitch apart
    bool apartEnough = true;
    for (int i = 0; i < N; i++) {
      for (int k = i + 1; k < N; k++) {
        if (std::fabs(apart(angleOf(pts[i]), angleOf(pts[k]))) > 0.02) continue;
        const double d = std::fabs(distance(pts[i], {0, 0}) - distance(pts[k], {0, 0}));
        apartEnough = apartEnough && (d < 1e-4 || d > PITCH * 0.6f);
      }
    }
    CHECK(apartEnough);
  }

  // Whatever the watch has done (wound, run, let down), the spring the
  // picture draws from its state ends on the hook in the barrel's wall
  Mechanism m;
  m.reset(0, 0.3f);
  auto onHooks = [&]() {
    const MechState &s = m.state();
    mainspringCurve(s.tension, s.ratchet, pts, N);
    return nearAngle(angleOf(pts[0]), s.ratchet, 1e-3) &&
           nearAngle(angleOf(pts[N - 1]), (double)s.barrel + outerHookAngle(), 3e-3) &&
           near(turnsOf(pts, N), turnsRunDown() + CROSSING_TURNS + s.tension, 0.01);
  };
  CHECK(onHooks());
  for (int i = 0; i < 40; i++) {
    m.turnCrown(0.7f);
    m.update(1.0f / 30);
    CHECK(onHooks());
  }
  run(m, 90.0);
  CHECK(onHooks());
  for (int i = 0; i < 20; i++) {
    m.letDown(0.31f, 0.1f);
    m.update(1.0f / 30);
    CHECK(onHooks());
  }
  m.letDown(1000.0f);
  CHECK(onHooks());
  // After letting completely down from a run watch, click settle must not
  // push the ratchet past the barrel and pull the outer end off its hook.
  m.reset(0, 0.3f);
  run(m, 350.0);
  m.letDown(1000.0f);
  CHECK(onHooks());
  for (int i = 0; i < 60; i++) {
    m.update(1.0f / 30);
    CHECK(onHooks());
  }
  m.reset(0, 1.0f);
  m.turnCrown(10.0f);
  CHECK(onHooks());

  for (float balance : {-4.0f, 0.0f, 4.0f}) {
    hairspringCurve(balance, pts, 80);
    // The outer end is pinned to the stud; the inner end turns with the balance
    CHECK(near(distance(pts[79], {0, 0}), hairspring::OUTER_RADIUS, 1e-5));
    CHECK(nearAngle(angleOf(pts[79]), hairspring::STUD_ANGLE, 1e-4));
    CHECK(near(distance(pts[0], {0, 0}), hairspring::INNER_RADIUS, 1e-5));
    CHECK(nearAngle(angleOf(pts[0]), hairspring::STUD_ANGLE - hairspring::TURNS * TAU + balance, 1e-3));
  }
}

// --- The dial -----------------------------------------------------------------

// A picture of the chapter ring as the watch draws it (dial::paintRing), and
// how much ink it has at a place on the dial: 0 the bare enamel, 1 all ink
struct RingPicture {
  int w, h;
  float from, to;
  uint16_t *pixels;
  g2::Surface surface;

  RingPicture(int width, int height, float a0, float a1) : w(width), h(height), from(a0), to(a1) {
    pixels = (uint16_t *)std::aligned_alloc(16, (size_t)w * (size_t)h * 2);
    surface = g2::makeSurface(g2::PixelFormat::RGB565_SWAPPED, w, h, pixels);
    dial::paintRing(surface, from, to);
  }
  // (the green of a pixel, between the ink's and the darkest of the enamel,
  // which is a shade darker towards the ring's edges)
  float inkOfPixel(int x, int y) const {
    const uint16_t p = pixels[y * w + x];
    const int green = (((p >> 8) | (p << 8)) & 0xFFFF) >> 5 & 63;
    return clamp01((49.0f - (float)green) / (49.0f - 5.0f));
  }
  // How dark a pixel is, from the lightest of the enamel to the ink: the
  // measure that adds up the same however fine the picture is
  float darkOfPixel(int x, int y) const {
    const uint16_t p = pixels[y * w + x];
    const int green = (((p >> 8) | (p << 8)) & 0xFFFF) >> 5 & 63;
    return clamp01((59.0f - (float)green) / (59.0f - 5.0f));
  }
  float inkAt(float angle, float radius) const {
    int x = (int)std::floor(dial::columnOf(angle, from, to, w));
    int y = (int)std::floor(dial::rowOf(radius, h));
    if (to - from > TAU - 0.01f) x = ((x % w) + w) % w;
    if (x < 0 || x >= w || y < 0 || y >= h) return 0;
    return inkOfPixel(x, y);
  }
  // The ink between two radii at an angle, in pixels of the picture
  float inkAlong(float angle, float r0, float r1) const {
    float sum = 0;
    for (int y = (int)std::ceil(dial::rowOf(r1, h)); y < (int)std::floor(dial::rowOf(r0, h)); y++) {
      sum += inkAt(angle, dial::OUTER - ((float)y + 0.5f) / (float)h * (dial::OUTER - dial::INNER));
    }
    return sum;
  }
};

void testDial() {
  using namespace dial;
  // The three sizes the watch keeps: far, middle, and the first half of near
  const RingPicture far(512, 16, 0, TAU), mid(1024, 32, 0, TAU), near0(1024, 64, 0, PI), near1(1024, 64, PI, TAU);
  const float track = (TRACK_FROM + TRACK_TO) * 0.5f;

  // Where a place on the dial is in the picture, and back
  CHECK(near(columnOf(TAU * 0.25f, 0, TAU, 1024), 256, 1e-3) && near(columnOf(PI * 1.5f, PI, TAU, 1024), 512, 1e-3));
  CHECK(near(rowOf(OUTER, 64), 0, 1e-4) && near(rowOf(INNER, 64), 64, 1e-3));

  // Sixty marks, one to the minute; none between them
  for (const RingPicture *p : {&mid, &near0, &near1}) {
    int marks = 0, gaps = 0, minutes = 0;
    for (int m = 0; m < 60; m++) {
      const float a = TAU * (float)m / 60;
      if (a < p->from - 1e-4f || a + TAU / 120 > p->to) continue;
      minutes++;
      // (a mark is a pixel and a half wide in the middle picture: most of
      // its ink is in the pixel its middle is in or in the next one; and the
      // mark at the left edge of a picture is half outside it)
      const float next = a + 0.5f * (p->to - p->from) / (float)p->w;
      auto inked = [&](float radius) { return std::fmax(p->inkAt(a, radius), p->inkAt(next, radius)) > 0.55f; };
      marks += inked(track) && inked(TRACK_FROM + 0.006f) && inked(TRACK_TO - 0.006f);
      gaps += p->inkAt(a + TAU / 120, track) < 0.05f;
    }
    CHECK(minutes == (p == &mid ? 60 : 30));
    CHECK(marks == minutes);
    CHECK(gaps == minutes);
  }
  // (those of the five minutes are wider: ink a little beside their middle,
  // where an ordinary mark has none)
  const float beside = 0.0065f / track;
  CHECK(near0.inkAt(TAU * 5 / 60 + beside, track) > 0.5f && near0.inkAt(TAU * 6 / 60 + beside, track) < 0.1f);
  CHECK(near1.inkAt(TAU * 35 / 60 - beside, track) > 0.5f && near1.inkAt(TAU * 36 / 60 - beside, track) < 0.1f);

  // From far a mark is finer than a pixel: a grey line and not a broken one,
  // every one of the sixty with its share of ink
  float least = 1e9f, most = 0;
  for (int m = 0; m < 60; m++) {
    float sum = 0;
    for (int i = -1; i <= 1; i++) sum += far.inkAt(TAU * (float)m / 60 + (float)i * TAU / 512 + TAU / 1024, track);
    if (m % 5) least = std::fmin(least, sum), most = std::fmax(most, sum);
  }
  CHECK(least > 0.3f && most < least * 2.2f);

  // The circles go all the way round
  for (const RingPicture *p : {&far, &mid, &near0, &near1}) {
    for (float radius : CIRCLES) {
      int on = 0;
      for (int x = 0; x < p->w; x++) {
        const float a = p->from + ((float)x + 0.5f) / (float)p->w * (p->to - p->from);
        on += std::fmax(p->inkAt(a, radius - CIRCLE_WIDTH * 0.25f), p->inkAt(a, radius + CIRCLE_WIDTH * 0.25f)) > 0.2f;
      }
      CHECK(on == p->w);
    }
  }
  // (and between the circle at the foot of the numerals and the edge there
  // is bare enamel)
  CHECK(near0.inkAt(1.0f, (CIRCLES[2] + INNER) * 0.5f - 0.002f) == 0);

  // The numerals: the ink of an hour's sector between the circles. More
  // strokes are more ink, and there is none between two numerals.
  auto numeral = [&](int hour) {
    const RingPicture &p = hour >= 1 && hour <= 5 ? near0 : near1;
    float sum = 0;
    for (float a = -14.0f; a <= 14.0f; a += 0.125f) {
      float at = TAU * (float)hour / 12 + a * DEG;
      if (hour == 12 && at >= TAU) at -= TAU;  // (XII lies across the pictures' ends)
      const RingPicture &q = hour == 12 ? (at < PI ? near0 : near1) : (hour == 6 ? (at < PI ? near0 : near1) : p);
      sum += q.inkAlong(at, 0.690f, 0.812f);
    }
    return sum;
  };
  const float one = numeral(1), two = numeral(2), three = numeral(3), four = numeral(4);
  const float six = numeral(6), ten = numeral(10), twelve = numeral(12);
  CHECK(one > 150);
  CHECK(near(two / one, 2.0, 0.3) && near(three / one, 3.0, 0.45) && near(four / one, 4.0, 0.7));
  CHECK(ten > one && twelve > ten && twelve > two && six > one);
  for (int s = 0; s < 12; s++) {
    const float a = TAU * ((float)s + 0.5f) / 12;
    CHECK((a < PI ? near0 : near1).inkAlong(a, 0.690f, 0.812f) == 0);
  }
  // (I stands on its hour's line, from its top to its foot)
  CHECK(near0.inkAt(TAU / 12, NUMERAL_TOP - 0.012f) > 0.9f && near0.inkAt(TAU / 12, NUMERAL_TOP - NUMERAL_HEIGHT + 0.012f) > 0.9f);
  CHECK(near0.inkAt(TAU / 12, NUMERAL_TOP + 0.010f) == 0 && near0.inkAt(TAU / 12, NUMERAL_TOP - NUMERAL_HEIGHT - 0.010f) == 0);
  // XII and VI lie across the ends of the pictures: there is ink of them on
  // both sides of each end, and the whole ring's picture goes on at its end
  CHECK(near0.inkAlong(0.03f, 0.690f, 0.812f) + near0.inkAlong(0.08f, 0.690f, 0.812f) > 2);
  CHECK(near1.inkAlong(TAU - 0.03f, 0.690f, 0.812f) + near1.inkAlong(TAU - 0.08f, 0.690f, 0.812f) > 2);
  CHECK(near0.inkAlong(PI - 0.03f, 0.690f, 0.812f) + near0.inkAlong(PI - 0.07f, 0.690f, 0.812f) > 2);
  CHECK(near1.inkAlong(PI + 0.03f, 0.690f, 0.812f) + near1.inkAlong(PI + 0.07f, 0.690f, 0.812f) > 2);
  CHECK(mid.inkAlong(0.03f, 0.690f, 0.812f) + mid.inkAlong(0.08f, 0.690f, 0.812f) > 1);
  CHECK(mid.inkAlong(-0.03f, 0.690f, 0.812f) + mid.inkAlong(-0.08f, 0.690f, 0.812f) > 1);

  // The three sizes are the same dial: each hour's sector is as dark in all
  // of them
  for (int hour = 1; hour <= 12; hour++) {
    auto share = [&](const RingPicture &p) {
      float sum = 0;
      int count = 0;
      for (int x = 0; x < p.w; x++) {
        const float a = p.from + ((float)x + 0.5f) / (float)p.w * (p.to - p.from);
        if (std::fabs(apart(a, TAU * (float)hour / 12)) > 14 * DEG) continue;
        for (int y = 0; y < p.h; y++) sum += p.darkOfPixel(x, y), count++;
      }
      return count ? sum / (float)count : 0.0f;
    };
    const float inMid = share(mid), inFar = share(far);
    const float inNear = hour == 12 || hour == 6 ? (share(near0) + share(near1)) * 0.5f
                                                 : share(hour < 6 ? near0 : near1);
    CHECK(near(inFar / inMid, 1.0, 0.12) && near(inNear / inMid, 1.0, 0.12));
  }
}

// The colors of the dial: XII and the mark of 12 o'clock are red and nothing
// else is, and the ring is one picture in all three colors where its
// pictures end, at 12 and at 6 o'clock. (testDial() reads the green of the
// pixels only, in which the red is as dark as the ink.)
struct Rgb {
  int r, g, b;  // 5, 6 and 5 bits
};
Rgb rgbOf(const RingPicture &p, int x, int y) {
  const uint16_t raw = p.pixels[y * p.w + x];
  const uint16_t c = (uint16_t)((raw >> 8) | (raw << 8));
  return {c >> 11 & 31, c >> 5 & 63, c & 31};
}
// Red: more of it than of green. (The enamel, the ink and the light on the
// ink's edge are all nearly grey, and so is every mix of them.)
bool isRed(const Rgb &c) { return c.r - c.g / 2 >= 8; }
bool isInk(const Rgb &c) { return c.g <= 12 && !isRed(c); }

void testDialColors() {
  using namespace dial;
  const float track = (TRACK_FROM + TRACK_TO) * 0.5f;
  // The same ring, begun a quarter or half a turn earlier: where a picture
  // of the watch ends, this one goes on
  struct Pair {
    int w, h;
    float from, to, shift;
  };
  for (const Pair &q : {Pair{1024, 64, 0, PI, -PI * 0.5f}, Pair{1024, 64, PI, TAU, -PI * 0.5f},
                        Pair{1024, 64, 0, PI, PI * 0.5f}, Pair{1024, 64, PI, TAU, PI * 0.5f},
                        Pair{1024, 32, 0, TAU, -PI}, Pair{512, 16, 0, TAU, -PI}}) {
    const RingPicture own(q.w, q.h, q.from, q.to), moved(q.w, q.h, q.from + q.shift, q.to + q.shift);
    const bool whole = q.to - q.from > TAU - 0.01f;
    // (the columns the two share: the same pixels, in all three colors)
    const int by = q.w / 2;
    int differ = 0, compared = 0;
    for (int y = 0; y < q.h; y++) {
      for (int x = 0; x < q.w; x++) {
        int there = q.shift < 0 ? x + by : x - by;  // the column of `moved` that shows what `own` has at x
        if (whole) there = (there + q.w) % q.w;
        if (there < 0 || there >= q.w) continue;
        compared++;
        // (the edge of a sloping stroke falls on other fractions of a pixel
        // in the picture that begins elsewhere: a few shades of one pixel)
        const Rgb a = rgbOf(own, x, y), b = rgbOf(moved, there, y);
        differ += std::abs(a.r - b.r) > 2 || std::abs(a.g - b.g) > 4 || std::abs(a.b - b.b) > 2;
      }
    }
    CHECK(compared == q.w * q.h / (whole ? 1 : 2));
    CHECK(differ == 0);
  }

  const RingPicture far(512, 16, 0, TAU), mid(1024, 32, 0, TAU), near0(1024, 64, 0, PI), near1(1024, 64, PI, TAU);
  // Red and ink, in the sector of XII and in the rest of a picture
  struct Count {
    int redAtTwelve, inkAtTwelve, redElsewhere, redBefore, redAfter;
  };
  auto count = [&](const RingPicture &p) {
    Count c = {};
    for (int x = 0; x < p.w; x++) {
      const float a = p.from + ((float)x + 0.5f) / (float)p.w * (p.to - p.from);
      const float off = (float)apart(a, 0);
      const bool twelve = std::fabs(off) < 14 * DEG;
      for (int y = 0; y < p.h; y++) {
        const Rgb px = rgbOf(p, x, y);
        // (the numeral, between the circles: not the circles themselves)
        const float radius = OUTER - ((float)y + 0.5f) / (float)p.h * (OUTER - INNER);
        const bool numeral = radius < NUMERAL_TOP + 0.008f && radius > NUMERAL_TOP - NUMERAL_HEIGHT - 0.008f;
        if (isRed(px)) {
          (twelve ? c.redAtTwelve : c.redElsewhere)++;
          if (twelve) (off < 0 ? c.redBefore : c.redAfter)++;
        }
        if (twelve && numeral && isInk(px)) c.inkAtTwelve++;
      }
    }
    return c;
  };
  for (const RingPicture *p : {&far, &mid, &near0, &near1}) {
    const Count c = count(*p);
    CHECK(c.redAtTwelve > p->h);
    CHECK(c.inkAtTwelve == 0);
    CHECK(c.redElsewhere == 0);
    // (on both sides of 12 o'clock in a picture of the whole ring, and in
    // each of the two that end there on its own side)
    if (p == &near0) CHECK(c.redAfter > p->h && c.redBefore == 0);
    else if (p == &near1) CHECK(c.redBefore > p->h && c.redAfter == 0);
    else CHECK(c.redBefore > p->h / 2 && c.redAfter > p->h / 2);
  }
  // The mark of 12 o'clock lies across the end of the near pictures: the
  // last column of the one and the first of the other are the same red
  int markRows = 0, unlike = 0;
  for (int y = (int)std::ceil(rowOf(TRACK_TO - 0.004f, near0.h)); y < (int)std::floor(rowOf(TRACK_FROM + 0.004f, near0.h));
       y++) {
    const Rgb a = rgbOf(near1, near1.w - 1, y), b = rgbOf(near0, 0, y);
    markRows++;
    if (!isRed(a) || !isRed(b) || std::abs(a.r - b.r) > 1 || std::abs(a.g - b.g) > 1 || std::abs(a.b - b.b) > 1) unlike++;
  }
  CHECK(markRows >= 4 && unlike == 0);
  // (and the next mark, of the first minute, is ink)
  const int x1 = (int)std::floor(columnOf(TAU / 60, near0.from, near0.to, near0.w));
  CHECK(isInk(rgbOf(near0, x1, (int)rowOf(track, near0.h))) || isInk(rgbOf(near0, x1 + 1, (int)rowOf(track, near0.h))));
}

// --- The meshes ---------------------------------------------------------------

void checkMesh(const Mesh &mesh, const char *name, bool mayBeEmpty = false) {
  bool whole = (mayBeEmpty || !mesh.empty()) && mesh.prim.indexCount % 3 == 0;
  for (int i = 0; whole && i < (int)mesh.prim.indexCount; i++) whole = mesh.prim.indices[i] < mesh.vb.vertexCount;
  checks++;
  if (!whole) {
    failures++;
    std::printf("FAILED mesh %s: empty, or an index beyond its vertices\n", name);
  }
}

void testParts() {
  constexpr size_t BYTES = 640 * 1024;
  static Pool pool;
  pool.init(std::aligned_alloc(16, BYTES), BYTES);
  static Parts parts;
  CHECK(parts.build(pool));
  CHECK(!pool.failed());
#define MESH(m) checkMesh(parts.m, #m)
  MESH(caseBand), MESH(fittings), MESH(bow), MESH(lid), MESH(lidInside), MESH(medallion), MESH(crystal);
  MESH(dialFar), MESH(dialMid), MESH(dialNear[0]), MESH(dialNear[1]), MESH(dialNearCoarse[0]), MESH(dialNearCoarse[1]);
  MESH(plate), MESH(crown), MESH(hourHand), MESH(minuteHand), MESH(secondsHand);
#undef MESH
  const Layout &l = layout();
  for (int d = 0; d < DETAIL_COUNT; d++) {
    const Works &w = parts.works[d];
    // What every level has, and what only the finer ones have (a part that a
    // level leaves out is an empty mesh)
#define MESH(m) checkMesh(w.m, #m)
#define FINER(m) checkMesh(w.m, #m, true)
    MESH(barrelUnder), MESH(barrel), MESH(arbor), MESH(escape), MESH(fork), MESH(third), MESH(center), MESH(fourth);
    MESH(balance), MESH(bridges), MESH(bridgeFittings), MESH(collet), MESH(stem), MESH(ratchetUnder), MESH(ratchet);
    MESH(ratchetOver), MESH(crownWheelUnder), MESH(crownWheel), MESH(crownWheelOver), MESH(click), MESH(cock);
    MESH(cockFittings);
    FINER(centerPinion), FINER(escapeUnder), FINER(escapeOver), FINER(roller), FINER(thirdUnder), FINER(thirdOver);
    FINER(fourthPinion), FINER(centerUnder), FINER(centerOver), FINER(fourthUnder), FINER(fourthOver);
    FINER(thirdPinion), FINER(escapePinion), FINER(balanceUnder), FINER(bridgeSides), FINER(cockSides);
#undef MESH
#undef FINER
    // The barrel and winding work keep their teeth at every level of detail
    CHECK(w.ratchetUnder.triangles() == l.gear[GEAR_RATCHET].teeth);
    CHECK(w.crownWheelUnder.triangles() == l.gear[GEAR_CROWN_WHEEL].teeth);
    CHECK(w.barrelUnder.triangles() >= l.gear[GEAR_BARREL].teeth);
    if (d == DETAIL_FAR) continue;
    // From the middle level on the remaining wheels have their teeth too
    CHECK(w.centerUnder.triangles() == l.gear[GEAR_CENTER].teeth);
    CHECK(w.thirdUnder.triangles() == l.gear[GEAR_THIRD].teeth);
    CHECK(w.fourthUnder.triangles() == l.gear[GEAR_FOURTH].teeth);
    CHECK(w.escapeUnder.triangles() == escapement::TEETH * (d == DETAIL_NEAR ? 2 : 1));
  }
  // The levels: each finer than the one before, and the finest still a
  // small model
  CHECK(parts.triangles(DETAIL_FAR) < parts.triangles(DETAIL_MID));
  CHECK(parts.triangles(DETAIL_MID) < parts.triangles(DETAIL_NEAR));
  CHECK(parts.triangles(DETAIL_FAR) > 600 && parts.triangles(DETAIL_NEAR) < 2400);
  // The click rests on a tooth of the ratchet, and a tooth that passes lifts
  // it one way
  CHECK(parts.clickLift == 1.0f || parts.clickLift == -1.0f);
  // Hour and minute hands carry both bright ivory and dark navy facets for
  // contrast across light and dark backgrounds; seconds hand stays blued steel.
  auto checkTwoTone = [&](const Mesh &m) {
    const auto *pv = m.vb.packed;
    bool hasLight = false, hasDark = false;
    for (int i = 0; i < m.vb.vertexCount; i++) {
      const float lum = 0.2126f * pv[i].color[0] + 0.7152f * pv[i].color[1] + 0.0722f * pv[i].color[2];
      if (lum > 210.0f) hasLight = true;
      if (lum < 50.0f) hasDark = true;
    }
    CHECK(hasLight && hasDark);
  };
  checkTwoTone(parts.hourHand);
  checkTwoTone(parts.minuteHand);
  {
    const auto *pv = parts.secondsHand.vb.packed;
    bool hasBlue = false;
    for (int i = 0; i < parts.secondsHand.vb.vertexCount; i++) {
      if ((int)pv[i].color[2] > (int)pv[i].color[0] + 80) hasBlue = true;
    }
    CHECK(hasBlue);
  }
  // A pool too small is refused, not overrun
  static Pool small;
  small.init(std::aligned_alloc(16, 4096), 4096);
  static Parts none;
  CHECK(!none.build(small));
}

// --- The materials ------------------------------------------------------------

// Every material is one of the renderer's own kinds: a picture copied as it
// is (white, opaque, in the screen's format, its sides powers of two), the
// same as a mirror of the studio, or paint in the vertices' colors. None has
// a shader.
void testMaterials() {
  constexpr size_t BYTES = 640 * 1024;
  static Pool pool;
  pool.init(std::aligned_alloc(16, BYTES), BYTES);
  static Materials mat;
  const bool made = mat.init(pool);
  CHECK(made && !pool.failed());
  if (!made) return;  // (nothing to look at)
  // A pool too small is refused, not overrun
  static Pool small;
  small.init(std::aligned_alloc(16, 65536), 65536);
  static Materials none;
  CHECK(!none.init(small));
  auto powerOfTwo = [](int n) { return n > 0 && (n & (n - 1)) == 0; };
  auto picture = [&](const g3::Material &m, bool mirror) {
    const bool flags = m.flags == (g3::MaterialFlags::TEXTURE | (mirror ? g3::MaterialFlags::ENV_MAP : 0u));
    return flags && m.shader == nullptr && m.texture && m.texture->pixels &&
           m.texture->format == g2::PixelFormat::RGB565_SWAPPED && powerOfTwo(m.texture->width) &&
           powerOfTwo(m.texture->height) && m.ambient.r == 1 && m.ambient.g == 1 && m.ambient.b == 1 &&
           m.diffuse.r == 0 && m.diffuse.g == 0 && m.diffuse.b == 0;
  };
  for (const g3::Material *m : {&mat.gold, &mat.satin, &mat.brass, &mat.steel, &mat.nickel}) {
    CHECK(picture(*m, true) && m->blendMode == g3::BlendMode::NONE);
  }
  for (const g3::Material *m : {&mat.dialFar, &mat.dialMid, &mat.dialNear[0], &mat.dialNear[1], &mat.plate[0],
                                &mat.plate[1], &mat.plate[2], &mat.medallion}) {
    CHECK(picture(*m, false) && m->blendMode == g3::BlendMode::NONE);
  }
  CHECK(picture(mat.glass, true) && mat.glass.blendMode == g3::BlendMode::ADD);
  CHECK(mat.paint.shader == nullptr && mat.paint.texture == nullptr &&
        mat.paint.flags == g3::MaterialFlags::VERTEX_COLOR);
  CHECK(mat.line.shader == nullptr && mat.line.texture == nullptr && mat.line.flags == g3::MaterialFlags::VERTEX_COLOR);
  // The mirrors are pictures of a studio: light above, dark below, and
  // nowhere a hard edge (the renderer looks them up at the vertices)
  const g2::Texture &gold = *mat.gold.texture;
  auto green = [&](const g2::Texture &t, int x, int y) {
    const uint16_t p = ((const uint16_t *)t.pixels)[y * t.width + x];
    return (int)((((p >> 8) | (p << 8)) & 0xFFFF) >> 5 & 63);
  };
  long top = 0, bottom = 0;
  int steepest = 0;
  for (int x = 0; x < gold.width; x++) {
    for (int y = 0; y < gold.height; y++) {
      (y < gold.height / 2 ? top : bottom) += green(gold, x, y);
      steepest = std::max(steepest, std::abs(green(gold, x, y) - green(gold, (x + 1) % gold.width, y)));
      if (y + 1 < gold.height) steepest = std::max(steepest, std::abs(green(gold, x, y) - green(gold, x, y + 1)));
    }
  }
  CHECK(top > bottom * 3 / 2);
  CHECK(steepest <= 12);
}

// --- Extended verification --------------------------------------------------

// Maximum center-distance error across all gear meshes and the escapement
// line (escape -> pallet -> balance).
double computeLayoutError() {
  const Layout &l = layout();
  double worst = 0.0;
  for (const Mesh2 &m : MESHES) {
    const Gear &a = l.gear[m.driver], &b = l.gear[m.driven];
    const double d = distance(l.axis[a.axis], l.axis[b.axis]);
    const double want = (double)a.pitchRadius + (double)b.pitchRadius;
    worst = std::fmax(worst, std::fabs(d - want));
  }
  const double dEP = distance(l.axis[AXIS_ESCAPE], l.axis[AXIS_PALLET]);
  const double dPB = distance(l.axis[AXIS_PALLET], l.axis[AXIS_BALANCE]);
  const double dEB = distance(l.axis[AXIS_ESCAPE], l.axis[AXIS_BALANCE]);
  worst = std::fmax(worst, std::fabs(dEP - (double)escapement::forkDistance()));
  worst = std::fmax(worst, std::fabs(dPB - (double)escapement::forkToBalance()));
  worst = std::fmax(worst, std::fabs(dEB - (double)escapement::BALANCE_DISTANCE));
  worst = std::fmax(worst, std::fabs((dEP + dPB) - dEB));
  return worst;
}

void testLayoutError() {
  const double err = computeLayoutError();
  CHECK(err < 1e-5);
  // (and the movement's own account of its meshes agrees with it)
  CHECK(watch::layoutError() < 1e-5f);
  CHECK((double)watch::layoutError() <= err + 1e-9);
}

// --- The pallet stones: the escapement's and the ones that are drawn ---------

// The distance of a point from the stretch between two others
float fromStretch(Pt p, Pt a, Pt b) {
  const Pt v = {b.x - a.x, b.z - a.z};
  const float t = clamp01(((p.x - a.x) * v.x + (p.z - a.z) * v.z) / (v.x * v.x + v.z * v.z));
  return distance(p, {a.x + t * v.x, a.z + t * v.z});
}

// A beat of the escapement, stretch by stretch, for both stones. `travel` is
// how far the fork has come from the banking pin of the stone that lets the
// tooth go:
//
//   up to LOCK              the tooth rests on the lock, an arc around the
//                           fork's arbor: the wheel stands still
//   LOCK to IMPULSE_END     its tip slides along the impulse face, corner to
//                           heel, and the wheel turns by THROW
//   from IMPULSE_END        the tooth has left the stone, which is clear of
//                           all the tips; the wheel falls on, never back, and
//                           comes to rest half a tooth from where it began,
//                           with another tooth on the lock of the other stone
//
// (That no tip is ever inside either stone, whichever tooth, is swept in
// test/test_escapement.cpp, which check.sh runs as watch_escapement.)
void testPalletIntervals() {
  using namespace escapement;
  constexpr float TOUCH = 1e-6f;       // a tip on a face: within this of it
  constexpr float STEP = 0.005f * DEG;  // of the fork from one look to the next
  const int atLock = (int)std::lround(LOCK / STEP), atRelease = (int)std::lround(IMPULSE_END / STEP);
  const int atEnd = (int)std::lround(2 * FORK_SWING / STEP);
  CHECK(atLock > 0 && atLock < atRelease && atRelease < atEnd);
  for (int side = 1; side >= -1; side -= 2) {
    const Pallet &p = pallet(side);
    // The lock is an arc around the fork's arbor that ends in the corner
    const float lockRadius = distance(p.corner, {0, 0});
    CHECK(near(distance(lockPoint(side, 0), {0, 0}), lockRadius, TOUCH));
    CHECK(distance(lockPoint(side, LOCK), p.corner) < TOUCH);
    float offLock = 0, offArc = 0, movedLocked = 0, offFace = 0, clearance = 1, stoneInside = 0;
    float before = 0, atCorner = -1, atHeel = -1;
    bool forwards = true, within = true, sliding = true;
    Pt tipAtRelease = {0, 0}, tipAtEnd = {0, 0};
    for (int i = 0; i <= atEnd; i++) {
      const float travel = (float)i * STEP, fork = (float)side * (FORK_SWING - travel);
      const float f = advance(side, fork);
      forwards = forwards && f >= before;
      within = within && f >= 0 && f <= 1;
      before = f;
      // The wheel's arbor and the tip of the tooth, as the fork sees them
      const Pt wheel = polar(forkDistance(), PI - fork);
      const float at = layout().escapePhase - AXIS_ANGLE - (side < 0 ? 7 * HALF_PITCH : 0) - fork - f * HALF_PITCH;
      const Pt tip = polar(WHEEL_RADIUS, at, wheel);
      if (i <= atLock) {
        movedLocked = std::fmax(movedLocked, f);
        offLock = std::fmax(offLock, distance(tip, lockPoint(side, travel)));
        offArc = std::fmax(offArc, std::fabs(distance(tip, {0, 0}) - lockRadius));
        if (i == atLock) atCorner = distance(tip, p.corner);
      } else if (i < atRelease) {
        offFace = std::fmax(offFace, fromStretch(tip, p.corner, p.heel));
        sliding = sliding && f > 0 && f * HALF_PITCH < THROW + 1e-6f;
      } else {
        if (i == atRelease) atHeel = distance(tip, p.heel), tipAtRelease = tip;
        else {
          // (the stone that let go: its faces and what is behind them)
          clearance = std::fmin(clearance, fromStretch(wheel, p.corner, p.heel) - WHEEL_RADIUS);
          for (const Pt &q : {lockPoint(side, 0), p.corner, p.heel}) {
            stoneInside = std::fmax(stoneInside, WHEEL_RADIUS - distance(q, wheel));
          }
        }
        if (i == atEnd) tipAtEnd = polar(WHEEL_RADIUS, at + (side > 0 ? -3 : 4) * 2 * HALF_PITCH, wheel);
      }
    }
    // Locked: on the arc, and the wheel does not move
    CHECK(movedLocked * HALF_PITCH < 1e-6f);
    CHECK(offLock < TOUCH && offArc < TOUCH);
    CHECK(atCorner >= 0 && atCorner < TOUCH);
    // The impulse: on the face all the way, and let go at its heel after THROW
    CHECK(offFace < TOUCH);
    CHECK(sliding);
    CHECK(atHeel >= 0 && atHeel < TOUCH);
    CHECK(near(distance(tipAtRelease, polar(forkDistance(), PI - (float)side * (FORK_SWING - IMPULSE_END))), WHEEL_RADIUS,
               TOUCH));
    CHECK(near(advance(side, (float)side * (FORK_SWING - IMPULSE_END)) * HALF_PITCH, THROW, 1e-6));
    // Let go: the stone is out of the way of the tips, the wheel goes on
    CHECK(clearance > 0 && stoneInside <= 0);
    CHECK(forwards && within);
    // Half a tooth, exactly, and the next tooth for the other stone on its lock
    CHECK(before == 1.0f);
    CHECK(distance(tipAtEnd, lockPoint(-side, 0)) < TOUCH);
    CHECK(advance(-side, (float)-side * FORK_SWING) == 0);
  }
}

// The vertices of the pallet stones in a fork's mesh, in the fork's own
// coordinates: those in the ruby's color, without the jewel of the arbor.
// `step` is how far a packed vertex may be from where it was put.
int stoneVertices(const Mesh &fork, Pt *out, int most, float &step) {
  int count = 0;
  step = 1e-6f;
  for (int v = 0; v < (int)fork.vb.vertexCount; v++) {
    Pt at = {0, 0};
    uint32_t cr = 0, cg = 0, cb = 0;
    if (fork.vb.packed) {
      // (geom.cpp: a position is its 16 bits times the step, from the middle)
      const g3::PackedVertex &p = fork.vb.packed[v];
      at = {(float)p.position[0] * fork.vb.scale.x + fork.vb.bias.x,
            (float)p.position[2] * fork.vb.scale.z + fork.vb.bias.z};
      cr = p.color[0], cg = p.color[1], cb = p.color[2];
      step = std::hypot(fork.vb.scale.x, fork.vb.scale.z) + 1e-6f;
    } else if (fork.vb.vertices) {
      const g3::Vertex &vert = fork.vb.vertices[v];
      at = {vert.position.x, vert.position.z};
      cr = g2::colorR(vert.color), cg = g2::colorG(vert.color), cb = g2::colorB(vert.color);
    }
    const bool ruby = cr > 128u && cg < 64u && cb < 96u;
    if (!ruby || std::hypot(at.x, at.z) < 0.025f) continue;
    if (count < most) out[count] = at;
    count++;
  }
  return count;
}

// The stones that are drawn are the stones the escapement works on: the
// corners of their working faces are vertices of the fork's mesh, at every
// level of detail, and from near the lock is its arc. And no vertex of a
// stone, working face or not, comes near the feet of the escape wheel's
// teeth, wherever the fork stands.
void testPalletStoneMesh() {
  using namespace escapement;
  const Layout &l = layout();
  constexpr float ESCAPE_ROOT = 0.074f;  // (as in app/parts.cpp)
  constexpr size_t BYTES = 640 * 1024;
  static Pool pool;
  pool.init(std::aligned_alloc(16, BYTES), BYTES);
  static Parts parts;
  CHECK(parts.build(pool));
  constexpr int MOST = 160;
  static Pt found[MOST];
  for (int d = 0; d < DETAIL_COUNT; d++) {
    const Mesh &fork = parts.works[d].fork;
    CHECK(fork.vb.packed != nullptr || fork.vb.vertices != nullptr);
    float step = 0;
    const int count = stoneVertices(fork, found, MOST, step);
    CHECK(count >= 8 && count <= MOST);
    CHECK(step < 2e-5f);
    auto drawn = [&](Pt want) {
      for (int i = 0; i < count && i < MOST; i++) {
        if (distance(found[i], want) <= step) return true;
      }
      return false;
    };
    for (int side = 1; side >= -1; side -= 2) {
      const Pallet &p = pallet(side);
      CHECK(drawn(p.corner));
      CHECK(drawn(p.heel));
      if (d != DETAIL_NEAR) continue;
      // The lock: its ends and its middle, all as far from the fork's arbor
      const float lockRadius = distance(p.corner, {0, 0});
      CHECK(drawn(lockPoint(side, 0)));
      CHECK(drawn(lockPoint(side, LOCK * 0.5f)));
      int onArc = 0;
      for (int i = 0; i < count && i < MOST; i++) {
        const float along = angleOf(found[i]), from = angleOf(lockPoint(side, 0)), to = angleOf(p.corner);
        const bool between = (along - from) * (along - to) <= 0 || distance(found[i], lockPoint(side, 0)) <= step ||
                             distance(found[i], p.corner) <= step;
        if (between && near(distance(found[i], {0, 0}), lockRadius, step)) onArc++;
      }
      CHECK(onArc >= 3);
    }
    // The feet of the teeth, with the fork anywhere between its banking pins
    float least = 1e9f;
    for (int i = 0; i < count && i < MOST; i++) {
      for (int k = 0; k <= 200; k++) {
        const float turn = -FORK_SWING + 2 * FORK_SWING * (float)k / 200;
        const Pt inWatch = polar(std::hypot(found[i].x, found[i].z), angleOf(found[i]) + AXIS_ANGLE + turn,
                                 l.axis[AXIS_PALLET]);
        least = std::fmin(least, distance(inWatch, l.axis[AXIS_ESCAPE]));
      }
    }
    CHECK(least > ESCAPE_ROOT + 0.005f && least < WHEEL_RADIUS);
  }
}

// 60 fps continuous winding from empty: must accumulate tension without
// stalling/falling back, then self-start and advance beats cleanly.
void testEmptyWindingRecovery60fps() {
  Mechanism m;
  m.reset(0, 0.0f);
  CHECK(m.state().wound == 0.0f && !m.state().running);
  constexpr float DT = 1.0f / 60.0f;
  float prevWound = 0.0f;
  bool monotonic = true;
  for (int i = 0; i < 120; i++) {
    const float turned = m.turnCrown(6.0f * DT);
    CHECK(turned > 0.0f);
    m.update(DT);
    if (m.state().wound + 1e-6f < prevWound) monotonic = false;
    prevWound = m.state().wound;
  }
  CHECK(monotonic);
  CHECK(m.state().wound > 0.10f);
  const int64_t stepsAfterWind = m.steps();
  const double shownAfterWind = m.shownSeconds();
  for (int i = 0; i < 300; i++) m.update(DT);  // 5 seconds free run at 60 fps
  CHECK(m.state().running);
  CHECK(m.steps() >= stepsAfterWind + 16);
  CHECK(m.shownSeconds() > shownAfterWind + 3.5);
}

// Full-wind hold drain check:
// After reaching full wind, holding the wind input should allow mainspring
// drain to proceed (stop-work latch), and releasing + re-pressing should
// resume winding. We run 30 minutes of simulated time (expected drain ~0.071
// turns = ~2.57 ratchet teeth) so real drain is cleanly separated from any
// <1-tooth click settle oscillation.
void testFullWindHoldDrain() {
  const float ratchetTeeth = (float)layout().gear[GEAR_RATCHET].teeth;
  Mechanism m;
  m.reset(0, 1.0f);
  m.turnCrown(10.0f);  // top off to exact full
  CHECK(near(m.state().wound, 1.0, 1e-5));
  const float tensionAtFull = m.state().tension;
  const int64_t stepsStart = m.steps();

  constexpr float DT = 1.0f / 30.0f;
  // 30 minutes at 30 fps (54000 frames): expected drain ~0.0714 turns (~2.57 teeth)
  for (int i = 0; i < 1800 * 30; i++) {
    m.turnCrown(6.0f * DT);
    m.update(DT);
  }
  CHECK(m.steps() >= stepsStart + 7190);
  const float tensionAfterHold = m.state().tension;
  const float drainedWhileHeld = tensionAtFull - tensionAfterHold;
  // Exceeding 1.5 ratchet teeth proves real drain rather than click settle jitter
  const float drainThreshold = 1.5f / ratchetTeeth;
  CHECK(drainedWhileHeld > drainThreshold);

  // Stop-work latch active: verify release + re-press tops back up
  m.update(DT);  // release for one frame
  const float beforeTopUp = m.state().tension;
  for (int i = 0; i < 60; i++) {
    m.turnCrown(6.0f * DT);
    m.update(DT);
  }
  CHECK(m.state().tension > beforeTopUp + 1e-3f);
}

// Short-period click settle rounding check:
// Across different dt values, idle runs from empty must not fabricate power
// from rounding, and repeated short wind-then-release cycles must never gain
// tension during unpowered/idle steps.
void testClickSettleShortPeriodRounding() {
  const float pitch = layout().gear[GEAR_RATCHET].pitchAngle();
  const float crownPerTooth = pitch * (float)layout().gear[GEAR_RATCHET].teeth / (float)WINDING_PINION_TEETH;

  for (float dt : {1.0f / 200.0f, 1.0f / 60.0f, 1.0f / 30.0f, 1.0f / 15.0f}) {
    // 1. Empty watch never gains power from rounding
    Mechanism z;
    z.reset(0, 0.0f);
    for (int i = 0; i < 60; i++) {
      z.update(dt);
      CHECK(z.state().tension == 0.0f && z.state().wound == 0.0f && !z.state().running);
    }

    // 2. Repeated short wind + release cycles: idle steps must never increase tension
    Mechanism m;
    m.reset(0, 0.15f);
    bool gainedWhileIdle = false;
    for (int cycle = 0; cycle < 12; cycle++) {
      const float frac = 0.07f + 0.14f * (float)cycle;  // spans <1 tooth to ~1.6 teeth
      m.turnCrown(frac * crownPerTooth);
      m.update(dt);
      float prevTension = m.state().tension;
      const int idleSteps = (int)std::ceil(0.25f / dt);
      for (int s = 0; s < idleSteps; s++) {
        m.update(dt);
        if (m.state().tension > prevTension + 1e-6f) gainedWhileIdle = true;
        prevTension = m.state().tension;
      }
    }
    CHECK(!gainedWhileIdle);
  }
}

// Verify zero dynamic allocations during movement update, winding, let-down,
// and spring curve evaluation.
void testZeroAllocMovement() {
  Mechanism m;
  m.reset(10 * 3600 + 8 * 60 + 42, 0.5f);
  Pt pts[120];
  g_allocCount = 0;
  g_allocCounting = true;
  for (int i = 0; i < 120; i++) {
    if (i < 20) m.turnCrown(0.15f);
    else if (i >= 40 && i < 60) m.letDown(0.1f, 0.2f);
    m.update(1.0f / 60.0f);
    mainspringCurve(m.state().tension, m.state().ratchet, pts, 120);
    hairspringCurve(m.state().balance, pts, 80);
  }
  g_allocCounting = false;
  CHECK(g_allocCount == 0);
}

// Verify the "Powered by" caption and official ShapoGFX logo are engraved
// onto the 128x128 medallion surface and horizontally mirrored so they read
// left-to-right when open.
void testMedallionLogo() {
  constexpr int N = 128;
  static uint16_t buf[N * N];
  const g2::Surface s = g2::makeSurface(g2::PixelFormat::RGB565_SWAPPED, N, N, buf);
  dial::paintMedallion(s);
  auto lumaAt = [&](int x, int y) {
    const uint16_t raw = buf[y * N + x];
    const uint16_t p = (uint16_t)((raw >> 8) | (raw << 8));
    const float r = (float)((p >> 11) & 0x1F) * (255.0f / 31.0f);
    const float g = (float)((p >> 5) & 0x3F) * (255.0f / 63.0f);
    const float b = (float)(p & 0x1F) * (255.0f / 31.0f);
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
  };
  int upperDark = 0;
  for (int y = 34; y <= 56; y++) {
    for (int x = 20; x <= 107; x++) {
      if (lumaAt(x, y) < 90.0f) upperDark++;
    }
  }
  int darkTotal = 0, asym = 0, darkLeftBottom = 0, darkRightBottom = 0;
  for (int y = 58; y <= 82; y++) {
    for (int x = 16; x <= 111; x++) {
      const bool d = lumaAt(x, y) < 90.0f;
      const bool dm = lumaAt(N - 1 - x, y) < 90.0f;
      if (d) darkTotal++;
      if (d != dm) asym++;
      // Descender of 'p' sits in lower rows of the logo (y=76..79): mirrored
      // horizontally, 'Shapo' is on the RIGHT half (x >= 64) in texture space.
      if (d && y >= 76 && y <= 79) {
        if (x < 64) darkLeftBottom++;
        else darkRightBottom++;
      }
    }
  }
  CHECK(upperDark >= 60);
  CHECK(darkTotal >= 200);
  CHECK(asym > 100);
  CHECK(darkRightBottom > darkLeftBottom);
}

}  // namespace

int main() {
  testTrain();
  testEscapement();
  testPower();
  testLidAndHands();
  testSprings();
  testDial();
  testParts();
  testMaterials();
  testLayoutError();
  testPalletIntervals();
  testPalletStoneMesh();
  testDialColors();
  testMedallionLogo();
  testEmptyWindingRecovery60fps();
  testFullWindHoldDrain();
  testClickSettleShortPeriodRounding();
  testZeroAllocMovement();
  std::printf("%d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
