// Standalone numerical checks. The normal test target globs all .cpp files.
#ifdef WATCH_TEST_ESCAPEMENT
#include "movement.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
using namespace watch;
using namespace watch::escapement;

static void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "failed: %s\n", what);
    std::exit(1);
  }
}

static float gap(Pt p, Pt a, Pt b) {
  const Pt v = {b.x - a.x, b.z - a.z};
  const float t = clamp01(((p.x - a.x) * v.x + (p.z - a.z) * v.z) / (v.x * v.x + v.z * v.z));
  return distance(p, {a.x + t * v.x, a.z + t * v.z});
}

// Close the working faces radially on the outside for a point-in-polygon
// check. Sample the circular lock in 16 chords.
struct Stone {
  Pt p[20];
  explicit Stone(int side) {
    for (int i = 0; i <= 16; ++i) p[i] = lockPoint(side, LOCK * i / 16);
    p[17] = pallet(side).heel;
    const float a = lockAngle(side) - side * FORK_SWING;
    p[18] = polar(0.032f, a, p[17]);
    p[19] = polar(0.014f, a, p[0]);
  }
  float penetration(Pt t) const {
    if (distance(t, p[0]) > 0.04f) return 0;
    bool in = false;
    float depth = 1;
    Pt a = p[19];
    for (Pt b : p) {
      if ((a.z > t.z) != (b.z > t.z) && t.x < a.x + (t.z - a.z) * (b.x - a.x) / (b.z - a.z)) in = !in;
      depth = std::min(depth, gap(t, a, b));
      a = b;
    }
    return in ? depth : 0;
  }
};

static void sweep(int side) {
  const Stone entry(1), exitStone(-1);
  const Pallet &p = pallet(side);
  float prev = 0, error = 0, depth = 0, clearance = 1;
  for (int i = 0; i <= 20000; ++i) {
    const float travel = i * 0.001f * DEG, fork = side * (FORK_SWING - travel);
    const float f = advance(side, fork);
    check(f >= prev && f <= 1, "monotonic");
    prev = f;
    const Pt c = {forkDistance() * std::sin(fork), forkDistance() * std::cos(fork)};
    const float at = layout().escapePhase - AXIS_ANGLE - (side < 0 ? 7 * HALF_PITCH : 0) - fork - f * HALF_PITCH;
    const Pt tip = polar(WHEEL_RADIUS, at, c);
    if (i <= 2000) error = std::max(error, distance(tip, lockPoint(side, travel)));
    else if (i <= 14000) error = std::max(error, gap(tip, p.corner, p.heel));
    else clearance = std::min(clearance, gap(c, p.corner, p.heel) - WHEEL_RADIUS);
    if (i == 14000) check(distance(tip, p.heel) < 2e-7f, "release");
    for (int j = 0; j < TEETH; ++j) {
      const Pt t = polar(WHEEL_RADIUS, at + j * 2 * HALF_PITCH, c);
      depth = std::max(depth, std::max(entry.penetration(t), exitStone.penetration(t)));
    }
    if (i == 20000) {
      const Pt next = polar(WHEEL_RADIUS, at + (side > 0 ? -3 : 4) * 2 * HALF_PITCH, c);
      check(f == 1 && distance(next, lockPoint(-side, 0)) < 2e-7f, "opposite bank");
    }
  }
  std::printf("side=%d contact=%g penetration=%g clearance=%g release=%g wheel=%g stop=%g monotonic=ok\n",
              side, error, depth, clearance, IMPULSE_END / DEG, THROW / DEG, prev * HALF_PITCH / DEG);
  check(error < 2e-7f && depth < 2e-7f && clearance > 0, "contact and clearance");
}

int main() {
  sweep(1);
  sweep(-1);
  std::printf("layoutError=%g\n", layoutError());
  check(layoutError() < 1e-7f, "layout");
  Mechanism m;
  m.reset(0, 0);
  m.turnCrown(100);
  const float full = m.state().wound;
  for (int i = 0; i < 600; ++i) {
    check(m.turnCrown(0.1f) == 0, "held");
    m.update(1.f / 60);
  }
  const float held = m.state().wound;
  m.update(1.f / 60);
  const float again = m.turnCrown(0.1f);
  std::printf("full=%.9f held=%.9f again=%g\n", full, held, again);
  check(full == 1 && held < full && again > 0, "drain and re-arm");
  const float pitch = layout().gear[GEAR_RATCHET].pitchAngle();
  for (float dt : {1.f / 240, 1.f / 60, 1.f / 15}) {
    m.reset(0, .01f);
    m.letDown(.9e-6f * pitch);
    for (int i = 0; i * dt < .15f; ++i) {
      const float before = m.state().tension;
      m.update(dt);
      check(m.state().tension <= before, "rounding at seat");
    }
    m.reset(0, .5f);
    const float seat = m.state().ratchet;
    for (int j = 0; j < 50; ++j) {
      m.turnCrown(.12f);
      for (int i = 0; i * dt < .2f; ++i) {
        const float before = m.state().tension;
        m.update(dt);
        check(m.state().tension <= before, "free energy");
      }
    }
    for (int i = 0; i * dt < 1; ++i) m.update(dt);
    const float drift = std::fabs(m.state().ratchet - seat) / pitch;
    std::printf("dt=%g cycles=50 seatDrift=%g teeth\n", dt, drift);
    check(drift < 1e-5f, "seat");
  }
}
#endif
