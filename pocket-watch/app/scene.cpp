#include "scene.hpp"

#include <cstdio>

namespace watch {

namespace {

const vec3f X_AXIS = {1, 0, 0}, Y_AXIS = {0, 1, 0}, Z_AXIS = {0, 0, 1};

// A spring as a line through `count` points at height y, in `color` from
// `dim` of it at the inner end to all of it at the outer one (the inner
// coils lie in the shade of what is above them). Lines are not lit. Each
// piece of the line has its own two vertices, both in the piece's color:
// the renderer keeps less for a piece in one color.
void lineOf(const Pt *pts, int count, float y, g3::Vertex *out, const vec3f &color, float dim) {
  for (int i = 0; i + 1 < count; i++) {
    const float k = lerp(dim, 1.0f, (float)i / (float)(count - 2)) * 255.0f;
    const g2::Color c = g2::makeColor((int)(color.x * k), (int)(color.y * k), (int)(color.z * k));
    for (int e = 0; e < 2; e++) {
      g3::Vertex &v = out[2 * i + e];
      v.position = {pts[i + e].x, y, pts[i + e].z};
      v.normal = Y_AXIS;
      v.uv = {0, 0};
      v.color = c;
    }
  }
}

}  // namespace

// Points for a spiral of `turns` turns whose radius is `radius` on average
// (as the mean of its square root), `pixels` pixels to the unit, so that
// the line through them is nowhere more than `sag` pixels from the curve: a
// chord across the angle a of a circle of r pixels is r a^2 / 8 inside it
int pointsFor(float turns, float rootOfRadius, float pixels, float sag, int most) {
  const int n = (int)std::ceil(turns * TAU * rootOfRadius * std::sqrt(pixels / (8.0f * sag))) + 1;
  return n < 12 ? 12 : (n > most ? most : n);
}

bool Scene::init(Pool &pool) {
  constexpr int VERTICES = (POINTS_MAX - 1) * 2;  // two to a piece
  hair_ = pool.take<g3::Vertex>(VERTICES);
  main_ = pool.take<g3::Vertex>(VERTICES);
  points_ = pool.take<Pt>(POINTS_MAX);
  order_ = pool.take<uint16_t>(VERTICES);
  if (!hair_ || !main_ || !points_ || !order_) return false;
  for (int i = 0; i < VERTICES; i++) order_[i] = (uint16_t)i;
  hairBuffer_ = {0, hair_};
  mainBuffer_ = {0, main_};
  hairLine_ = {g3::PrimitiveType::LINES, 0, 0, &hairBuffer_, order_, nullptr};
  mainLine_ = {g3::PrimitiveType::LINES, 0, 0, &mainBuffer_, order_, nullptr};
  return true;
}

void Scene::build(g3::Graphics3D &g3d, const Parts &parts, const Materials &materials, const MechState &state,
                  const View &view, float aspect, const Fineness &fineness, bool trace) {
  const Layout &l = layout();
  const int detail = fineness.detail;
  const Works &works = parts.works[detail];
  // From far the bodies of the lower train wheels are painted in the colors
  // of their vertices; the barrel and winding work stay polished
  const bool far = detail == DETAIL_FAR;
  const g3::Material &brass = far ? materials.paint : materials.brass;
  const g3::Material &steel = far ? materials.paint : materials.steel;
  const g3::Material &paint = materials.paint;

  // (with `trace`, what each part takes of the renderer's memory is printed)
  int tracedTriangles = 0;
  size_t tracedBytes = 0;
  auto traced = [&](const char *name) {
    if (!trace) return;
    const g3::Stats st = g3d.getStats();
    std::printf("budget: %-12s %4d triangles %6u bytes\n", name, st.triCount - tracedTriangles,
                (unsigned)(st.triBytes - tracedBytes));
    tracedTriangles = st.triCount, tracedBytes = st.triBytes;
  };
  auto put = [&](const Mesh &mesh, const g3::Material &material, const char *name = nullptr) {
    if (mesh.empty()) return;
    g3d.setMaterial(material);
    g3d.putPrimitive(mesh.prim);
    if (name) traced(name);
  };
  // A part around the arbor at `at`, turned clockwise by `angle`: what lies
  // under its body, the body, and what lies on it
  auto putAt = [&](const char *name, Pt at, float angle, const Mesh *under, const Mesh *body,
                   const g3::Material &material, const Mesh *over = nullptr, float y = 0) {
    g3d.pushState();
    g3d.translate(at.x, y, at.z);
    g3d.rotate(-angle, Y_AXIS);
    if (under) put(*under, paint);
    if (body) put(*body, material);
    if (over) put(*over, paint);
    g3d.popState();
    traced(name);
  };
  // A spring: a line through `points` points around `at`
  auto putLine = [&](const char *name, Pt at, g3::Primitive &line, g3::VertexBuffer &buffer, int points) {
    buffer.vertexCount = (uint16_t)((points - 1) * 2);
    line.indexCount = (uint16_t)((points - 1) * 2);
    g3d.pushState();
    g3d.translate(at.x, 0, at.z);
    g3d.setMaterial(materials.line);
    g3d.putPrimitive(line);
    g3d.popState();
    traced(name);
  };

  // The camera sees `span` units of the world at its focus
  const float cp = std::cos(view.pitch);
  const vec3f eye = view.focus +
                    vec3f{std::sin(view.yaw) * cp, std::sin(view.pitch), std::cos(view.yaw) * cp} * view.distance;
  const float fov = 2 * std::atan(view.span * 0.5f / view.distance);
  g3d.setPerspectiveProjection(fov, aspect, view.distance * 0.4f, view.distance + 40.0f);

  g3d.beginScene();
  g3d.lookAt(eye, view.focus);
  Materials::setLights(g3d);
  // From here on in the coordinates of the watch, which stands on its edge
  g3d.rotate(PI * 0.5f, X_AXIS);

  // The movement, under the open lid: in a layer without depth, from the
  // plate up. The camera is always on the dial side, where what lies higher
  // is in front of what lies lower, so the order of the parts is their depth
  // and the renderer need not keep one for each triangle (which makes their
  // records smaller: more of the watch fits its memory).
  if (state.lid > 0.01f) {
    g3d.beginLayer(g3::LayerFlags::NO_DEPTH);
    put(parts.plate, materials.plate[fineness.plate], "plate");

    // The barrel with its spring. The spring is hooked to the barrel's wall
    // and to the arbor, which the ratchet wheel turns: its coils are those
    // the arbor is ahead by.
    const Pt barrel = l.axis[AXIS_BARREL];
    putAt("barrel", barrel, state.barrel, &works.barrelUnder, &works.barrel, materials.brass);
    // (the coil against the wall is of larger turns than the one on the arbor)
    const float part = clamp01(state.tension / mainspring::windingTurns());
    const int mainPoints = pointsFor(mainspring::turnsRunDown() + mainspring::CROSSING_TURNS + state.tension,
                                     lerp(0.44f, 0.32f, part), fineness.pixels, SPRING_SAG, MAIN_POINTS_MAX);
    mainspringCurve(state.tension, state.ratchet, points_, mainPoints);
    lineOf(points_, mainPoints, level::SPRING_TOP, main_, {0.66f, 0.74f, 0.92f}, 0.55f);
    putLine("mainspring", barrel, mainLine_, mainBuffer_, mainPoints);
    putAt("arbor", barrel, state.ratchet, nullptr, &works.arbor, paint);

    // The first level of wheels: the escapement
    const Pt balance = l.axis[AXIS_BALANCE];
    putAt("center pinion", l.axis[AXIS_CENTER], state.center, nullptr, &works.centerPinion, paint);
    putAt("escape", l.axis[AXIS_ESCAPE], state.escape, &works.escapeUnder, &works.escape, steel, &works.escapeOver);
    putAt("fork", l.axis[AXIS_PALLET], escapement::AXIS_ANGLE + state.pallet, nullptr, &works.fork, paint);
    putAt("roller", balance, state.balance, nullptr, &works.roller, paint);
    // The second and the third
    putAt("third", l.axis[AXIS_THIRD], state.third, &works.thirdUnder, &works.third, brass, &works.thirdOver);
    putAt("fourth pinion", l.axis[AXIS_FOURTH], state.fourth, nullptr, &works.fourthPinion, paint);
    putAt("center", l.axis[AXIS_CENTER], state.center, &works.centerUnder, &works.center, brass, &works.centerOver);
    putAt("fourth", l.axis[AXIS_FOURTH], state.fourth, &works.fourthUnder, &works.fourth, brass, &works.fourthOver);
    putAt("third pinion", l.axis[AXIS_THIRD], state.third, nullptr, &works.thirdPinion, paint);
    putAt("escape pinion", l.axis[AXIS_ESCAPE], state.escape, nullptr, &works.escapePinion, paint);

    // The balance over them, then the bridges, and the balance spring
    putAt("balance", balance, state.balance, &works.balanceUnder, &works.balance, materials.gold);
    put(works.bridgeSides, paint);
    put(works.bridges, materials.nickel);
    put(works.bridgeFittings, paint, "bridges");
    const int hairPoints = pointsFor(hairspring::TURNS, 0.27f, fineness.pixels, SPRING_SAG, HAIR_POINTS_MAX);
    hairspringCurve(state.balance, points_, hairPoints);
    lineOf(points_, hairPoints, level::HAIRSPRING, hair_, {0.50f, 0.66f, 1.0f}, 0.75f);
    putLine("hairspring", balance, hairLine_, hairBuffer_, hairPoints);
    putAt("collet", balance, state.balance, nullptr, &works.collet, paint);

    // The winding work, on the barrel bridge: the stem's pinion turns the
    // crown wheel, which turns the ratchet wheel
    g3d.pushState();
    g3d.translate(0, dim::STEM_Y, dim::PINION_Z);
    g3d.rotate(-PI * 0.5f, X_AXIS);
    g3d.rotate(state.crown, Y_AXIS);
    put(works.stem, paint, "stem");
    g3d.popState();
    putAt("ratchet", barrel, state.ratchet, &works.ratchetUnder, &works.ratchet, materials.steel, &works.ratchetOver);
    putAt("crown wheel", l.axis[AXIS_CROWN_WHEEL], state.crownWheel, &works.crownWheelUnder, &works.crownWheel,
          materials.steel, &works.crownWheelOver);
    putAt("click", l.axis[AXIS_CLICK], parts.clickAngle + parts.clickLift * state.click, nullptr, &works.click, paint);

    // The balance cock, over the balance spring
    put(works.cockSides, paint);
    put(works.cock, materials.nickel);
    put(works.cockFittings, paint, "cock");

    // The chapter ring and the hands
    if (fineness.dial == 0) {
      put(parts.dialFar, materials.dialFar, "dial");
    } else if (fineness.dial == 1) {
      put(parts.dialMid, materials.dialMid, "dial");
    } else {
      const Mesh *halves = detail == DETAIL_NEAR ? parts.dialNear : parts.dialNearCoarse;
      put(halves[0], materials.dialNear[0]);
      put(halves[1], materials.dialNear[1], "dial");
    }
    putAt("seconds hand", l.axis[AXIS_FOURTH], state.secondsHand, nullptr, &parts.secondsHand, paint, nullptr,
          level::SECONDS_HAND);
    putAt("hour hand", l.axis[AXIS_CENTER], state.hourHand, nullptr, &parts.hourHand, paint, nullptr,
          level::HOUR_HAND);
    putAt("minute hand", l.axis[AXIS_CENTER], state.minuteHand, nullptr, &parts.minuteHand, paint, nullptr,
          level::MINUTE_HAND);
  }

  // The case around it, with depth: it is in front of the movement wherever
  // the two overlap (nothing of the movement stands higher than the bezel)
  g3d.beginLayer();
  put(parts.caseBand, materials.gold, "case");
  put(parts.fittings, materials.gold, "fittings");
  put(parts.bow, materials.gold, "bow");

  // The crown turns the stem, and goes in when it is pressed
  g3d.pushState();
  g3d.translate(0, dim::PENDANT_Y, dim::CROWN_Z + dim::CROWN_PUSH * state.crownPush);
  g3d.rotate(-PI * 0.5f, X_AXIS);
  g3d.rotate(state.crown, Y_AXIS);
  put(parts.crown, materials.gold, "crown");
  g3d.popState();

  // The glass shows by the lamp it mirrors
  if (state.lid > 0.01f && fineness.glass) put(parts.crystal, materials.glass, "crystal");

  // The lid turns around its hinge
  g3d.pushState();
  g3d.translate(dim::HINGE_X, dim::HINGE_Y, 0);
  g3d.rotate(state.lid, Z_AXIS);
  g3d.translate(-dim::HINGE_X, -dim::HINGE_Y, 0);
  put(parts.lid, materials.gold, "lid");
  if (state.lid > 0.01f) {
    put(parts.lidInside, materials.satin, "lid inside");
    put(parts.medallion, materials.medallion, "medallion");
  }
  g3d.popState();

  g3d.endScene();
}

}  // namespace watch
