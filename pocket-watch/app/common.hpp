#ifndef WATCH_COMMON_HPP
#define WATCH_COMMON_HPP

// Names and small helpers shared by the sources of the pocket watch.
//
// The watch is modelled lying on its back: +Y points out of the dial, +X at
// 3 o'clock and -Z at 12 o'clock. Angles of things in the plane of the watch
// are measured from 12 o'clock, clockwise as seen from the dial side: the
// point at angle a and radius r is (r sin a, y, -r cos a). One unit is the
// outer radius of the case.

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "shapoco/gfx2d/graphics2d.hpp"
#include "shapoco/gfx3d/gfx3d.hpp"

namespace watch {

namespace g2 = shapoco::gfx2d;
namespace g3 = shapoco::gfx3d;

using g2::clamp01;
using g2::clampf;
using g2::lerp;
using g2::smoothstep;
using g3::colorf;
using g3::mat4f;
using g3::vec2f;
using g3::vec3f;

constexpr float PI = 3.14159265358979f;
constexpr float TAU = 2 * PI;
constexpr float DEG = PI / 180;

// A point of an outline in the plane of the watch
struct Pt {
  float x, z;
};

// The point at `angle` from 12 o'clock (clockwise from the dial side) and
// `radius` from `center`
inline Pt polar(float radius, float angle, Pt center = {0, 0}) {
  return {center.x + radius * std::sin(angle), center.z - radius * std::cos(angle)};
}
// The angle of a point as polar() takes it, -PI..PI
inline float angleOf(Pt p, Pt center = {0, 0}) { return std::atan2(p.x - center.x, -(p.z - center.z)); }
inline float distance(Pt a, Pt b) { return std::hypot(a.x - b.x, a.z - b.z); }

// An angle brought into -PI..PI
inline float wrapAngle(float a) {
  a = std::fmod(a + PI, TAU);
  if (a < 0) a += TAU;
  return a - PI;
}

// 0 below e0, 1 above e1, eased in between (smoothstep with its ends given)
inline float ease(float e0, float e1, float x) { return smoothstep(e0, e1, x); }

}  // namespace watch

#endif
