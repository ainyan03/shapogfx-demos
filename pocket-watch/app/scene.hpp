#ifndef WATCH_SCENE_HPP
#define WATCH_SCENE_HPP

// The frame's scene: the parts of the watch as the movement has them now,
// seen by a camera that goes around the watch.
//
// In the world the watch stands on its edge: the dial looks along +Z, where
// the camera is, and 12 o'clock is up (+Y).

#include "materials.hpp"
#include "movement.hpp"
#include "parts.hpp"

namespace watch {

// Where the camera is: it looks at `focus` from `distance` away, `yaw` to
// the right of straight in front of the dial and `pitch` above it, and sees
// `span` units of the world from the top of the screen to the bottom there
struct View {
  float yaw, pitch;
  float span;
  vec3f focus;
  float distance;
};

// A point of the watch in the world
inline vec3f worldOf(const vec3f &inWatch) { return {inWatch.x, -inWatch.z, inWatch.y}; }

// How finely the watch is drawn. The movement's level goes by how much of
// the watch the view shows: what shows the whole watch has no room in the
// renderer's memory for every tooth, and no pixels for them either. The
// dial's picture goes by the pixels a unit of the watch takes.
struct Fineness {
  int detail;  // Detail, of the movement
  int dial;    // 0: far, 1: mid, 2: near
  int plate;   // which of the main plate's tiles (Materials::plate)
  float pixels;  // of the screen per unit of the watch
  bool glass;  // the crystal shows (from far only: close, the view is through it)
};
constexpr float FAR_SPAN = 2.3f, NEAR_SPAN = 0.95f;
constexpr float DIAL_MID_PIXELS = 118.0f, DIAL_NEAR_PIXELS = 250.0f;  // per unit
constexpr float PLATE_MID_PIXELS = 130.0f, PLATE_NEAR_PIXELS = 300.0f;
inline Fineness finenessFor(float span, int screenHeight) {
  const float pixels = (float)screenHeight / span;
  return {span >= FAR_SPAN ? DETAIL_FAR : (span >= NEAR_SPAN ? DETAIL_MID : DETAIL_NEAR),
          pixels < DIAL_MID_PIXELS ? 0 : (pixels < DIAL_NEAR_PIXELS ? 1 : 2),
          pixels < PLATE_MID_PIXELS ? 0 : (pixels < PLATE_NEAR_PIXELS ? 1 : 2), pixels, span >= FAR_SPAN};
}

class Scene {
 public:
  // Memory for the springs, which are drawn anew every frame
  bool init(Pool &pool);

  // Build the scene of a frame into the renderer: beginScene() to endScene().
  // With `trace`, what each part takes of the renderer's memory is printed.
  void build(g3::Graphics3D &g3d, const Parts &parts, const Materials &materials, const MechState &state,
             const View &view, float aspect, const Fineness &fineness, bool trace = false);

 private:
  // The springs are lines through points. As many as it takes for a turn to
  // look round at the size the view shows it: no corner further than this
  // from the true curve, in pixels (but no more than the lines have room for)
  static constexpr float SPRING_SAG = 0.9f;
  static constexpr int HAIR_POINTS_MAX = 80, MAIN_POINTS_MAX = 100;
  static constexpr int POINTS_MAX = 100;
  g3::Vertex *hair_ = nullptr, *main_ = nullptr;
  Pt *points_ = nullptr;
  uint16_t *order_ = nullptr;  // 0, 1, 2, ...: the indices of the lines' pieces
  g3::VertexBuffer hairBuffer_ = {0, nullptr}, mainBuffer_ = {0, nullptr};
  g3::Primitive hairLine_ = {g3::PrimitiveType::LINES, 0, 0, nullptr, nullptr, nullptr};
  g3::Primitive mainLine_ = {g3::PrimitiveType::LINES, 0, 0, nullptr, nullptr, nullptr};
};

}  // namespace watch

#endif
