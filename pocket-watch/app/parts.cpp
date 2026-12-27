#include "parts.hpp"

namespace watch {

namespace {

using namespace level;

// The colors of what is painted (the materials of the polished parts have
// their own, in the pictures they mirror)
constexpr g2::Color GOLD = 0xFFF2C65A, BRASS = 0xFFDDB45A, STEEL = 0xFFC8CEDA, BLUED = 0xFF2C52DC,
                    HAND_LIGHT = 0xFFF6F0E0, HAND_DARK = 0xFF121828,
                    SEC_LIGHT = 0xFF70BAFF, SEC_DARK = 0xFF1846B8,
                    RUBY = 0xFFD2143E, RUBY_GLINT = 0xFFFF93AA, DARK = 0xFF272523, FLOOR = 0xFF171615,
                    SPRING_HOOK = 0xFF8E9AB6;

const vec3f UP = {0, 1, 0}, DOWN = {0, -1, 0};

// The outlines being built: in the pool (Parts::build()), neither static
// memory nor the stack of a board
Outline *rim, *ring, *inner, *window;

inline bool teethAt(int detail) { return detail >= DETAIL_MID; }
// From far the lower train wheels are painted and flat; the barrel and
// winding work stay polished with their teeth so their details stay visible
inline float leanAt(int detail, float lean) { return detail == DETAIL_FAR ? 0.0f : lean; }
inline bool sidesAt(int detail) { return detail >= DETAIL_NEAR; }

// ---------------------------------------------------------------------------
// Wheels

// The teeth of a gear around its arbor, a triangle each: pointed, and as
// wide as the pitch at their roots, so that the teeth of one gear fit the
// gaps of the other where two meet. They stand on the circle of radius
// `foot`, a hair under the body of the wheel.
void addTeeth(MeshBuilder &b, const Gear &g, float phase, float foot, float y) {
  const float p = g.pitchAngle();
  const int first = b.vertexCount();
  for (int k = 0; k < g.teeth; k++) {
    const Pt root = polar(foot, phase + p * ((float)k - 0.5f)), tip = polar(g.tipRadius(), phase + p * (float)k);
    b.vertex({root.x, y, root.z}, UP);
    b.vertex({tip.x, y, tip.z}, UP);
  }
  for (int k = 0; k < g.teeth; k++) {
    const int k1 = (k + 1) % g.teeth;
    b.triFacing(first + 2 * k, first + 2 * k + 1, first + 2 * k1, UP);
  }
}

// The polished body of a wheel at height y: its rim from the circle the
// teeth stand on inwards, its spokes and its hub
struct Body {
  float outer;      // the radius of its edge
  int outerEdges;   // of that edge: the teeth hide its corners
  int spokes;       // 0: a disc
  float rimInner;   // the inside of the rim
  int rimEdges;     // of the inside of the rim per spoke, one of them across the spoke's end
  float hub;        // the radius of the hub
  int hubEdges;     // of the hub per spoke, likewise
  float atRim, atHub;  // the width of a spoke at its ends
  float phase;      // the angle of the first spoke
  float lean;       // of the rim's face (MeshBuilder::setLean())
};

// The radius at which a polygon with an edge across `angle` has that edge
inline float edgeDistance(float radius, int edges) { return radius * std::cos(PI / (float)edges); }

// What of a body: its rim, what is inside the rim (the spokes and the hub),
// or all of it. At the middle level the rim alone is polished, a mesh of its
// own, and the rest is painted: a spoke is a few pixels wide there, and a
// painted triangle takes half the memory of one that mirrors.
enum : int { RIM = 1, SPOKES = 2, WHOLE = RIM | SPOKES };
inline int polishedAt(int detail) { return detail == DETAIL_MID ? RIM : WHOLE; }
inline int paintedAt(int detail) { return detail == DETAIL_MID ? SPOKES : 0; }

// (the caller has set the color of the metal: from far the body is painted)
void addBody(MeshBuilder &b, const Body &s, float y, int what = WHOLE) {
  if (what == 0) return;
  ring->clear();
  ring->circle({0, 0}, s.outer, s.outerEdges, s.phase);
  if (s.spokes == 0) {
    if (!(what & RIM)) return;
    b.setLean(s.lean);
    // A disc: a fan around its middle
    const int middle = b.vertex({0, y, 0}, UP);
    const int first = b.vertexCount();
    for (int i = 0; i < ring->count; i++) b.vertex({ring->pts[i].x, y, ring->pts[i].z}, UP);
    for (int i = 0; i < ring->count; i++) b.triFacing(middle, first + i, first + (i + 1) % ring->count, UP);
    b.setLean(0);
    return;
  }
  b.setLean(s.lean);
  const float step = TAU / (float)s.spokes;
  // The inside of the rim and the hub as polygons with a side across the end
  // of each spoke, so that the spokes fit them without a gap
  inner->clear();
  window->clear();
  for (int i = 0; i < s.spokes; i++) {
    const float a = s.phase + step * (float)i;
    for (int k = 0; k < s.rimEdges; k++) inner->add(polar(s.rimInner, a + step * ((float)k - 0.5f) / (float)s.rimEdges));
    for (int k = 0; k < s.hubEdges; k++) window->add(polar(s.hub, a + step * ((float)k - 0.5f) / (float)s.hubEdges));
  }
  if (what & RIM) b.band(ring->pts, ring->count, inner->pts, inner->count, y);
  if (!(what & SPOKES)) {
    b.setLean(0);
    return;
  }
  b.setLean(s.lean * 0.45f);
  const float dRim = edgeDistance(s.rimInner, s.spokes * s.rimEdges) + 0.004f;
  const float dHub = edgeDistance(s.hub, s.spokes * s.hubEdges) - 0.003f;
  for (int i = 0; i < s.spokes; i++) {
    const float a = s.phase + step * (float)i;
    const Pt along = polar(1.0f, a), across = polar(1.0f, a + PI * 0.5f);
    auto at = [&](float d, float side) {
      return b.vertex({along.x * d + across.x * side, y, along.z * d + across.z * side}, UP);
    };
    const int v0 = at(dRim, -s.atRim * 0.5f), v1 = at(dRim, s.atRim * 0.5f);
    const int v2 = at(dHub, s.atHub * 0.5f), v3 = at(dHub, -s.atHub * 0.5f);
    b.quadFacing(v0, v1, v2, v3, UP);
  }
  b.setLean(-s.lean * 0.6f);
  b.cap(window->pts, window->count, y);
  b.setLean(0);
}

// The body of a wheel of the train with its five spokes. (The sides of its
// edge are few: the teeth stand in front of them.)
inline int trainEdges(int detail) { return detail == DETAIL_NEAR ? 16 : (detail == DETAIL_MID ? 12 : 10); }
// The radius the teeth of a wheel stand on: just inside the sides of its
// body's edge, which has `edges` of them
inline float footOf(const Gear &g, int edges) { return edgeDistance(g.rootRadius(), edges) - 0.0015f; }
// The teeth lie a hair under the body, which so covers their feet
constexpr float UNDER = 0.0012f;

void addTrainBody(MeshBuilder &b, GearId id, int detail, float y, float rimWidth, float hub, float spoke, float phase,
                  int what) {
  const Gear &g = layout().gear[id];
  const float root = g.rootRadius();
  Body s = {};
  s.outer = root;
  s.outerEdges = trainEdges(detail);
  s.spokes = 5;
  s.rimInner = root - rimWidth;
  s.rimEdges = detail == DETAIL_NEAR ? 3 : 2;
  s.hub = hub;
  s.hubEdges = detail == DETAIL_NEAR ? 2 : 1;
  s.atRim = spoke;
  s.atHub = spoke * 1.2f;
  s.phase = phase;
  s.lean = what == SPOKES ? 0.0f : leanAt(detail, 0.24f);
  b.setColor(BRASS);
  addBody(b, s, y, what);
}

void addTrainTeeth(MeshBuilder &b, GearId id, int detail, float y) {
  if (!teethAt(detail)) return;
  const Gear &g = layout().gear[id];
  b.setColor(BRASS);
  addTeeth(b, g, layout().phase[id], footOf(g, trainEdges(detail)), y - UNDER);
}

// A pinion at height y: its leaves at the near level, a disc otherwise
void addPinion(MeshBuilder &b, GearId id, int detail, float y) {
  if (detail == DETAIL_FAR) return;
  const Gear &g = layout().gear[id];
  b.setColor(STEEL);
  ring->clear();
  if (detail == DETAIL_NEAR) {
    const float p = g.pitchAngle();
    for (int k = 0; k < g.teeth; k++) {
      const float a = layout().phase[id] + p * (float)k;
      ring->add(polar(g.rootRadius(), a - 0.5f * p));
      ring->add(polar(g.tipRadius(), a));
    }
  } else {
    ring->circle({0, 0}, g.pitchRadius, 6);
  }
  b.cap(ring->pts, ring->count, y);
}

// A flat disc lying on a surface at y
void addDisc(MeshBuilder &b, Pt c, float radius, float y, int steps = 6) {
  ring->clear();
  ring->circle(c, radius, steps);
  b.cap(ring->pts, ring->count, y);
}

// A round post from y0 to y1, without its top
void addPost(MeshBuilder &b, Pt c, float radius, float y0, float y1, int steps = 6) {
  ring->clear();
  ring->circle(c, radius, steps);
  b.wall(ring->pts, ring->count, y0, y1, true, 0.0f);
}

// The head of a screw on a surface at y, with its slot at the near level
void addScrew(MeshBuilder &b, Pt c, float y, float radius, float slotAngle, int detail, g2::Color color = BLUED) {
  const float top = y + 0.006f;
  b.setColor(color);
  if (detail == DETAIL_FAR) {
    ring->clear();
    ring->circle(c, radius, 4, slotAngle);
    b.cap(ring->pts, ring->count, top);
    return;
  }
  addDisc(b, c, radius, top, detail == DETAIL_NEAR ? 6 : 5);
  if (detail < DETAIL_NEAR) return;
  b.setColor(DARK);
  const Pt along = polar(radius * 0.94f, slotAngle), across = polar(radius * 0.19f, slotAngle + PI * 0.5f);
  const Pt q[4] = {{c.x - along.x - across.x, c.z - along.z - across.z},
                   {c.x + along.x - across.x, c.z + along.z - across.z},
                   {c.x + along.x + across.x, c.z + along.z + across.z},
                   {c.x - along.x + across.x, c.z - along.z + across.z}};
  int v[4];
  for (int k = 0; k < 4; k++) v[k] = b.vertex({q[k].x, top + 0.0015f, q[k].z}, UP);
  b.quadFacing(v[0], v[1], v[2], v[3], UP);
}

// A jewel in its gold setting, on a surface at y: a ruby, from near with
// the glint of a lamp in its middle
void addJewel(MeshBuilder &b, Pt c, float y, int detail, float radius = 0.014f) {
  if (detail != DETAIL_FAR) {
    b.setColor(GOLD);
    addDisc(b, c, radius * 1.75f, y + 0.002f, detail == DETAIL_NEAR ? 6 : 5);
  }
  if (detail != DETAIL_NEAR) {
    b.setColor(RUBY);
    ring->clear();
    ring->circle(c, radius * (detail == DETAIL_FAR ? 1.3f : 1.05f), 4, PI * 0.25f);
    b.cap(ring->pts, ring->count, y + 0.004f);
    return;
  }
  b.setColor(RUBY_GLINT);
  const int middle = b.vertex({c.x - radius * 0.2f, y + 0.005f, c.z - radius * 0.2f}, UP);
  b.setColor(RUBY);
  const int first = b.vertexCount();
  constexpr int N = 6;
  for (int i = 0; i < N; i++) {
    const Pt p = polar(radius, TAU * (float)i / N, c);
    b.vertex({p.x, y + 0.004f, p.z}, UP);
  }
  for (int i = 0; i < N; i++) b.triFacing(middle, first + i, first + (i + 1) % N, UP);
}

// The outline of a bar with round ends, of radius rFoot around `foot` and
// rTip around `tip`
void barOutline(Outline &o, Pt foot, float rFoot, Pt tip, float rTip, int stepsFoot, int stepsTip) {
  const float a = angleOf(tip, foot);
  // (the sides touch both circles where their radii stand at this angle off
  // the right angle to the bar)
  const float t = std::asin(clampf((rFoot - rTip) / distance(foot, tip), -1.0f, 1.0f));
  o.arc(foot, rFoot, a + PI * 0.5f - t, a + PI * 1.5f + t, stepsFoot);
  o.arc(tip, rTip, a - PI * 0.5f + t, a + PI * 0.5f - t, stepsTip);
}

// What of the convex outline `in` lies on one side of a line: the points
// whose distance along `across` is at least `limit` (or at most)
void clipBy(const Outline &in, Pt across, float limit, bool atLeast, Outline &out) {
  const float sign = atLeast ? 1.0f : -1.0f;
  out.clear();
  for (int i = 0; i < in.count; i++) {
    const Pt a = in.pts[i], c = in.pts[(i + 1) % in.count];
    const float sa = (a.x * across.x + a.z * across.z - limit) * sign;
    const float sc = (c.x * across.x + c.z * across.z - limit) * sign;
    if (sa >= 0) out.add(a);
    if ((sa >= 0) != (sc >= 0)) {
      const float t = sa / (sa - sc);
      out.add({a.x + (c.x - a.x) * t, a.z + (c.z - a.z) * t});
    }
  }
}

// Geneva stripes: the bridges of a good movement are ground in straight
// bands that all run the same way across the watch, each a shallow hollow,
// so that a band is bright along one of its edges and dark along the other.
// Here the finish is cut into the mesh: the top of a bridge (the convex
// outline `o`, at height y) is cut along the bands, and the normals lean
// across each band from one side to the other. The renderer's environment
// mapping does the rest: each band mirrors a stretch of the studio, and the
// stripes wander as the watch is turned.
constexpr float STRIPE_ANGLE = 28.0f * DEG;
constexpr float STRIPE_LEAN = 0.30f;  // of the normal at a band's edge (the tangent of its angle)

void addStripedCap(MeshBuilder &b, const Outline &o, float y, float width) {
  const Pt across = polar(1.0f, STRIPE_ANGLE + PI * 0.5f);
  float lo = 1e9f, hi = -1e9f;
  for (int i = 0; i < o.count; i++) {
    const float s = o.pts[i].x * across.x + o.pts[i].z * across.z;
    lo = std::fmin(lo, s), hi = std::fmax(hi, s);
  }
  for (int i = (int)std::floor(lo / width); (float)i * width < hi; i++) {
    const float from = (float)i * width;
    clipBy(o, across, from, true, *inner);
    clipBy(*inner, across, from + width, false, *window);
    int first = 0, before = 0;
    for (int k = 0; k < window->count; k++) {
      const Pt p = window->pts[k];
      const float lean = (2 * (p.x * across.x + p.z * across.z - from) / width - 1) * STRIPE_LEAN;
      const int v = b.vertex({p.x, y, p.z}, {across.x * lean, 1, across.z * lean});
      if (k == 0) first = v;
      else if (k >= 2) b.triFacing(first, before, v, UP);
      before = v;
    }
  }
}

// The bridges of the train and the balance cock: bars at y0..y1 from the
// pillar each stands on, screwed to the plate there, out to the pivot it holds
struct Bridge {
  Pt foot, tip;
  float y0, y1;
  float rFoot, rTip;
  bool jewel;
};
constexpr int BRIDGES = 5;
void bridgesOf(Bridge out[BRIDGES]) {
  const Layout &l = layout();
  const Pt barrel = l.axis[AXIS_BARREL], balance = l.axis[AXIS_BALANCE];
  out[0] = {polar(0.40f, BARREL_BRIDGE_ANGLE, barrel), barrel, BRIDGE_LO, BRIDGE_HI, 0.046f, 0.058f, false};
  out[1] = {polar(0.60f, 118.0f * DEG), l.axis[AXIS_THIRD], BRIDGE_LO, BRIDGE_HI, 0.046f, 0.032f, true};
  out[2] = {polar(0.60f, 163.0f * DEG), l.axis[AXIS_FOURTH], BRIDGE_LO, BRIDGE_HI, 0.046f, 0.032f, true};
  out[3] = {polar(0.60f, 213.0f * DEG), l.axis[AXIS_ESCAPE], BRIDGE_LO, BRIDGE_HI, 0.046f, 0.030f, true};
  // The balance cock, over the balance and its spring
  out[4] = {polar(0.612f, angleOf(balance)), balance, COCK_LO, COCK_HI, 0.046f, 0.034f, true};
}
void bridgeOutline(const Bridge &g, int detail) {
  ring->clear();
  barOutline(*ring, g.foot, g.rFoot, g.tip, g.rTip, detail == DETAIL_FAR ? 3 : 4, detail == DETAIL_FAR ? 2 : 3);
}

// ---------------------------------------------------------------------------
// The parts, one function each. They add to a mesh that the caller has
// begun; `detail` is the level they are built for.

// The band of the case from where its back turns out of sight, around its
// widest part and up to the bezel, then down to the dial. Polished: the
// renderer looks the mirrored studio up at the vertices and draws what lies
// between them straight, which a soft studio stands (materials.cpp).
constexpr int CASE_SEGMENTS = 24;

void addCaseBand(MeshBuilder &b, int) {
  static const float ARC[] = {-72.0f, -22.0f, 32.0f};
  constexpr int STEPS = sizeof(ARC) / sizeof(ARC[0]);
  LathePt p[STEPS + 2];
  for (int i = 0; i < STEPS; i++) {
    const float a = ARC[i] * DEG;
    p[i] = {0.83f + 0.17f * std::cos(a), 0.02f + 0.185f * std::sin(a), false};
  }
  p[STEPS] = {dim::BEZEL_RADIUS, CRYSTAL_EDGE, true};
  p[STEPS + 1] = {dim::PLATE_RADIUS, DIAL_HI, true};
  b.lathe(p, STEPS + 2, CASE_SEGMENTS);
}

// A line along Z through (x, y, z) as the Y axis of what is added next:
// +Y towards 12 o'clock (-Z)
void placeAlongZ(MeshBuilder &b, float x, float y, float z) {
  b.place(mat4f::translation(x, y, z) * mat4f::rotation(-PI * 0.5f, {1, 0, 0}));
}

void addFittings(MeshBuilder &b, int) {
  // The pendant, from inside the band out to the crown
  static const LathePt NECK[] = {{0.112f, 0.0f, false}, {0.080f, 0.15f, false}};
  placeAlongZ(b, 0, dim::PENDANT_Y, -0.965f);
  b.lathe(NECK, 2, 8);
  // The knuckle of the hinge
  static const LathePt KNUCKLE[] = {{0, -0.17f, true}, {0.03f, -0.17f, true}, {0.03f, 0.17f, true}, {0, 0.17f, true}};
  placeAlongZ(b, dim::HINGE_X - 0.012f, dim::HINGE_Y - 0.012f, 0);
  b.lathe(KNUCKLE, 4, 6);
  b.resetPlacement();
}

// The bow: a ring through the pendant, open where it meets it
void addBow(MeshBuilder &b, int) {
  constexpr float MAJOR = 0.205f, MINOR = 0.032f;
  constexpr int SIDES = 3;
  LathePt p[SIDES + 1];
  for (int i = 0; i <= SIDES; i++) {
    // (an edge of the section towards the dial side, where it is seen from)
    const float a = TAU * (float)i / SIDES + PI * 0.5f;
    p[i] = {MAJOR + MINOR * std::cos(a), MINOR * std::sin(a), false};
  }
  b.placeAt(0, dim::PENDANT_Y, dim::BOW_Z);
  b.lathe(p, SIDES + 1, 9, -148.0f * DEG, 148.0f * DEG);
  b.resetPlacement();
}

// The crown around Y, from where it meets the pendant: a knurled knob
void addCrown(MeshBuilder &b, int) {
  constexpr int RIDGES = 7;
  rim->clear();
  for (int i = 0; i < RIDGES * 2; i++) rim->add(polar((i & 1) ? 0.094f : 0.110f, PI * (float)i / RIDGES));
  b.wall(rim->pts, rim->count, 0.004f, 0.118f, true);
  // Its end: a shallow cone
  const int tip = b.vertex({0, 0.142f, 0}, UP);
  const int first = b.vertexCount();
  for (int i = 0; i < rim->count; i++) {
    const Pt &p = rim->pts[i];
    b.vertex({p.x, 0.118f, p.z}, g3::normalize(vec3f{p.x * 4, 0.9f, p.z * 4}));
  }
  for (int i = 0; i < rim->count; i++) b.triFacing(first + i, first + (i + 1) % rim->count, tip, UP);
}

// The lid, closed: from its lip around the edge and over its outside back
// to the middle: a shallow dome
void addLid(MeshBuilder &b, int) {
  static const LathePt P[] = {
      {0.966f, 0.205f, true}, {0.950f, 0.243f, false}, {0.56f, 0.298f, false}, {0, 0.319f, false},
  };
  b.lathe(P, sizeof(P) / sizeof(P[0]), CASE_SEGMENTS);
}

// The height of the lid's inside, a shallow dish, at radius r
float lidInsideY(float r) {
  static const float DISH[][2] = {{0, 0.300f},     {0.16f, 0.299f}, {0.34f, 0.295f}, {0.52f, 0.285f},
                                  {0.70f, 0.267f}, {0.84f, 0.244f}, {0.945f, 0.205f}};
  constexpr int N = sizeof(DISH) / sizeof(DISH[0]);
  for (int i = 1; i < N; i++) {
    if (r <= DISH[i][0]) return lerp(DISH[i - 1][1], DISH[i][1], (r - DISH[i - 1][0]) / (DISH[i][0] - DISH[i - 1][0]));
  }
  return DISH[N - 1][1];
}

// The inside of the lid, which the open lid shows: a satin dish around the
// 12-gon medallion. The inner 12 vertices match the medallion's boundary
// exactly (same radius and Y), connected to the 24-segment outer rim with
// 3 triangles per sector (36 tris total, -12 vs a 24-segment lathe, no gap).
constexpr int MEDALLION_EDGES = 12;

void addLidInside(MeshBuilder &b, int) {
  const float rIn = dim::MEDALLION_RADIUS, yIn = lidInsideY(rIn);
  const float rOut = 0.966f, yOut = 0.205f;
  const float dr = rOut - rIn, dy = yOut - yIn;
  const float len = std::hypot(dr, dy);
  const float nr = dy / len, ny = -dr / len;  // downward & inward
  int inV[MEDALLION_EDGES];
  int outV[CASE_SEGMENTS];
  for (int i = 0; i < MEDALLION_EDGES; i++) {
    const float a = TAU * (float)i / MEDALLION_EDGES;
    const float ca = std::cos(a), sa = std::sin(a);
    inV[i] = b.vertex({rIn * ca, yIn, rIn * sa}, {nr * ca, ny, nr * sa});
  }
  for (int j = 0; j < CASE_SEGMENTS; j++) {
    const float a = TAU * (float)j / CASE_SEGMENTS;
    const float ca = std::cos(a), sa = std::sin(a);
    outV[j] = b.vertex({rOut * ca, yOut, rOut * sa}, {nr * ca, ny, nr * sa});
  }
  for (int i = 0; i < MEDALLION_EDGES; i++) {
    const int i1 = (i + 1) % MEDALLION_EDGES;
    const int j0 = 2 * i, j1 = 2 * i + 1, j2 = (2 * i + 2) % CASE_SEGMENTS;
    b.triFacing(inV[i], outV[j0], outV[j1], DOWN);
    b.triFacing(inV[i], outV[j1], inV[i1], DOWN);
    b.triFacing(inV[i1], outV[j1], outV[j2], DOWN);
  }
}
void addMedallion(MeshBuilder &b, int) {
  const float y = lidInsideY(dim::MEDALLION_RADIUS);
  b.setUvPlanar(0.5f / dim::MEDALLION_RADIUS);
  ring->clear();
  ring->circle({0, 0}, dim::MEDALLION_RADIUS, MEDALLION_EDGES);
  b.cap(ring->pts, ring->count, y, false);
}

void addCrystal(MeshBuilder &b, int) {
  // (a part of a sphere; what it mirrors is soft, so a few rings do)
  static const float AT[] = {1.0f, 0.58f, 0.0f};
  constexpr int RINGS = sizeof(AT) / sizeof(AT[0]);
  LathePt p[RINGS];
  for (int i = 0; i < RINGS; i++) {
    p[i] = {dim::BEZEL_RADIUS * AT[i], CRYSTAL_EDGE + (CRYSTAL_TOP + 0.01f - CRYSTAL_EDGE) * (1 - AT[i] * AT[i]), false};
  }
  b.lathe(p, RINGS, 10);
}

// The chapter ring from angle `from` to `to` in `steps` steps, for a picture
// of that part of the ring unrolled (dial.hpp): across the picture the
// angle, down it the radius from the outer edge to the inner one.
//
// The renderer maps a picture straight across each triangle, and the ring
// is round: between its corners a triangle shows the picture a little
// beside where it belongs. So the corners of the inner edge stand half a
// step from those of the outer one, each triangle with its two long sides
// alike: that halves how far the picture is off, and puts it off the same
// way on both sides of a numeral.
void addDialRing(MeshBuilder &b, float from, float to, int steps) {
  const float step = (to - from) / (float)steps;
  const bool whole = to - from > TAU - 0.01f;
  auto corner = [&](float angle, bool inner) {
    const Pt p = polar(inner ? dim::DIAL_INNER : dim::DIAL_OUTER, angle);
    const int v = b.vertex({p.x, DIAL_HI, p.z}, UP);
    b.setUv(v, (angle - from) / (to - from), inner ? 1.0f : 0.0f);
    return v;
  };
  // (a part of the ring ends in corners at its own ends; the whole ring goes
  // on, to the left of the picture's left edge, where the picture repeats)
  int innerBefore = corner(whole ? from - step * 0.5f : from, true);
  int outerBefore = corner(from, false);
  for (int k = 0; k < steps; k++) {
    const int inner = corner(from + step * ((float)k + 0.5f), true);
    const int outer = corner(from + step * (float)(k + 1), false);
    b.triFacing(innerBefore, outerBefore, inner, UP);
    b.triFacing(outerBefore, outer, inner, UP);
    innerBefore = inner, outerBefore = outer;
  }
  if (!whole) b.triFacing(innerBefore, outerBefore, corner(to, true), UP);
}

// The main plate, under the dial too: out to the wall of the case
void addPlate(MeshBuilder &b, int) {
  constexpr int N = 12;
  b.setUvPlanar(dim::PLATE_TILES);
  const int middle = b.vertex({0, PLATE, 0}, UP);
  const int first = b.vertexCount();
  for (int i = 0; i < N; i++) {
    const Pt p = polar(dim::PLATE_RADIUS / std::cos(PI / N), TAU * (float)i / N);
    b.vertex({p.x, PLATE, p.z}, UP);
  }
  for (int i = 0; i < N; i++) b.triFacing(middle, first + i, first + (i + 1) % N, UP);
}

// The tops of the bridges `from` to `to`
void addBridgeTops(MeshBuilder &b, int detail, int from, int to) {
  static const float WIDTH[DETAIL_COUNT] = {0, 0.15f, 0.075f};
  Bridge all[BRIDGES];
  bridgesOf(all);
  for (int i = from; i < to; i++) {
    const Bridge &g = all[i];
    bridgeOutline(g, detail);
    if (detail != DETAIL_FAR) {
      addStripedCap(b, *ring, g.y1, WIDTH[detail]);
      continue;
    }
    // From far the stripes are finer than a pixel: the bridge is one face,
    // which leans a little as a stripe does, so that it mirrors another part
    // of the studio than the wheels around it
    const Pt across = polar(STRIPE_LEAN * 0.5f, STRIPE_ANGLE + PI * 0.5f);
    int first = 0, before = 0;
    for (int k = 0; k < ring->count; k++) {
      const int v = b.vertex({ring->pts[k].x, g.y1, ring->pts[k].z}, {across.x, 1, across.z});
      if (k == 0) first = v;
      else if (k >= 2) b.triFacing(first, before, v, UP);
      before = v;
    }
  }
}
// Their sides, which show from near
void addBridgeSides(MeshBuilder &b, int detail, int from, int to) {
  if (!sidesAt(detail)) return;
  Bridge all[BRIDGES];
  bridgesOf(all);
  b.setColor(0xFFB9B4A6);
  for (int i = from; i < to; i++) {
    bridgeOutline(all[i], detail);
    b.wall(ring->pts, ring->count, all[i].y0, all[i].y1, true, 0.5f);
  }
}
// The screws that hold them and the jewels of the pivots they carry
void addBridgeFittings(MeshBuilder &b, int detail, int from, int to) {
  Bridge all[BRIDGES];
  bridgesOf(all);
  for (int i = from; i < to; i++) {
    const Bridge &g = all[i];
    addScrew(b, g.foot, g.y1, g.rFoot * 0.5f, angleOf(g.tip, g.foot) + 0.6f, detail);
    if (g.jewel) addJewel(b, g.tip, g.y1, detail);
  }
}
constexpr int COCK = BRIDGES - 1;  // the balance cock is the last of them

void addBridges(MeshBuilder &b, int detail) { addBridgeTops(b, detail, 0, COCK); }
void addBridgeSides(MeshBuilder &b, int detail) { addBridgeSides(b, detail, 0, COCK); }
void addBridgeFittings(MeshBuilder &b, int detail) { addBridgeFittings(b, detail, 0, COCK); }

void addCock(MeshBuilder &b, int detail) { addBridgeTops(b, detail, COCK, BRIDGES); }
void addCockSides(MeshBuilder &b, int detail) {
  addBridgeSides(b, detail, COCK, BRIDGES);
  // The stud that holds the outer end of the balance spring, under the cock
  if (sidesAt(detail)) {
    b.setColor(STEEL);
    addPost(b, polar(hairspring::OUTER_RADIUS, hairspring::STUD_ANGLE, layout().axis[AXIS_BALANCE]), 0.008f,
            HAIRSPRING - 0.006f, COCK_LO, 5);
  }
}
void addCockFittings(MeshBuilder &b, int detail) {
  addBridgeFittings(b, detail, COCK, BRIDGES);
  // The regulator: an arm that points along the cock, around the jewel
  if (detail == DETAIL_FAR) return;
  const Pt balance = layout().axis[AXIS_BALANCE];
  b.setColor(STEEL);
  ring->clear();
  barOutline(*ring, balance, 0.026f, polar(0.105f, angleOf(balance) + 26.0f * DEG, balance), 0.007f, 3, 2);
  b.cap(ring->pts, ring->count, COCK_HI + 0.0035f);
  addJewel(b, balance, COCK_HI + 0.0035f, detail, 0.011f);
}

// The barrel around its arbor. Its body is polished at every detail level,
// from the open top of its drum down to the circle its teeth stand on.
inline int barrelOuterEdges(int detail) { return detail == DETAIL_FAR ? 12 : 14; }
inline int drumEdges(int detail) { return detail == DETAIL_NEAR ? 20 : (detail == DETAIL_MID ? 14 : 12); }

void addBarrel(MeshBuilder &b, int detail) {
  const Gear &g = layout().gear[GEAR_BARREL];
  ring->clear();
  ring->circle({0, 0}, g.rootRadius(), barrelOuterEdges(detail), layout().phase[GEAR_BARREL]);
  inner->clear();
  inner->circle({0, 0}, mainspring::WALL_RADIUS, drumEdges(detail));
  b.setColor(BRASS);
  b.setLean(0.40f);
  b.band(ring->pts, ring->count, inner->pts, inner->count, L1_HI, {0, 0}, true, BARREL_TOP);
  b.setLean(0);
}
void addBarrelUnder(MeshBuilder &b, int detail) {
  const Gear &g = layout().gear[GEAR_BARREL];
  // The floor under the spring, and from near the wall around it
  inner->clear();
  inner->circle({0, 0}, mainspring::WALL_RADIUS + 0.002f, drumEdges(detail));
  b.setColor(FLOOR);
  b.cap(inner->pts, inner->count, BARREL_FLOOR);
  if (sidesAt(detail)) {
    b.setColor(0xFF8A6E34);
    b.wall(inner->pts, inner->count, BARREL_FLOOR, BARREL_TOP, false, 0.0f);
  }
  b.setColor(BRASS);
  addTeeth(b, g, layout().phase[GEAR_BARREL], footOf(g, barrelOuterEdges(detail)), L1_HI - UNDER);
  // The hook in the wall that holds the outer end of the spring
  b.setColor(SPRING_HOOK);
  b.placeAt(0, 0, 0, mainspring::outerHookAngle());
  const float r0 = mainspring::WALL_RADIUS - 0.016f, r1 = mainspring::WALL_RADIUS + 0.003f;
  const int v0 = b.vertex({-0.010f, SPRING_TOP + 0.002f, -r0}, UP), v1 = b.vertex({0.010f, SPRING_TOP + 0.002f, -r0}, UP);
  const int v2 = b.vertex({0.010f, SPRING_TOP + 0.002f, -r1}, UP), v3 = b.vertex({-0.010f, SPRING_TOP + 0.002f, -r1}, UP);
  b.quadFacing(v0, v1, v2, v3, UP);
  b.resetPlacement();
}
// The barrel's arbor, with the hook for the inner end of the spring: it
// turns with the ratchet wheel, which is screwed to its top
void addArbor(MeshBuilder &b, int detail) {
  b.setColor(STEEL);
  addDisc(b, {0, 0}, mainspring::ARBOR_RADIUS, SPRING_TOP + 0.003f, detail == DETAIL_FAR ? 6 : 8);
  b.setColor(SPRING_HOOK);
  const float r0 = mainspring::ARBOR_RADIUS - 0.006f, r1 = mainspring::ARBOR_RADIUS + 0.012f;
  const int v0 = b.vertex({-0.008f, SPRING_TOP + 0.004f, -r0}, UP), v1 = b.vertex({0.008f, SPRING_TOP + 0.004f, -r0}, UP);
  const int v2 = b.vertex({0.008f, SPRING_TOP + 0.004f, -r1}, UP), v3 = b.vertex({-0.008f, SPRING_TOP + 0.004f, -r1}, UP);
  b.quadFacing(v0, v1, v2, v3, UP);
}

// The ratchet wheel on the barrel's arbor, which it winds: saw teeth that
// the click holds, and windows, as wide as its rim allows, that show the
// spring under it. It winds counter-clockwise, the way the barrel turns.
inline int ratchetEdges(int detail) { return detail == DETAIL_NEAR ? 18 : 12; }

void addRatchetBody(MeshBuilder &b, int detail, int what) {
  const Gear &g = layout().gear[GEAR_RATCHET];
  Body s = {};
  s.outer = g.rootRadius();
  s.outerEdges = ratchetEdges(detail);
  s.spokes = 4;
  s.rimInner = 0.140f;
  s.rimEdges = detail == DETAIL_NEAR ? 4 : 2;
  s.hub = 0.046f;
  s.hubEdges = detail == DETAIL_NEAR ? 2 : 1;
  s.atRim = 0.026f;
  s.atHub = 0.030f;
  s.phase = 0.4f;
  s.lean = what == SPOKES ? 0.0f : 0.20f;
  b.setColor(STEEL);
  addBody(b, s, WINDING_HI, what);
}
void addRatchet(MeshBuilder &b, int detail) { addRatchetBody(b, detail, detail == DETAIL_NEAR ? WHOLE : RIM); }
void addRatchetUnder(MeshBuilder &b, int detail) {
  // Each tooth rises slowly, clockwise, to its tip and falls steeply behind
  // it: the click lets it pass counter-clockwise and holds it back
  const Gear &g = layout().gear[GEAR_RATCHET];
  const float p = g.pitchAngle(), foot = footOf(g, ratchetEdges(detail));
  b.setColor(STEEL);
  const int first = b.vertexCount();
  for (int k = 0; k < g.teeth; k++) {
    const float a = layout().phase[GEAR_RATCHET] + p * (float)k;
    const Pt root = polar(foot, a - 0.92f * p), tip = polar(g.tipRadius(), a);
    b.vertex({root.x, WINDING_HI - UNDER, root.z}, UP);
    b.vertex({tip.x, WINDING_HI - UNDER, tip.z}, UP);
  }
  for (int k = 0; k < g.teeth; k++) b.triFacing(first + 2 * k, first + 2 * k + 1, first + 2 * ((k + 1) % g.teeth), UP);
}
void addRatchetOver(MeshBuilder &b, int detail) {
  addRatchetBody(b, detail, detail == DETAIL_NEAR ? 0 : SPOKES);
  addScrew(b, {0, 0}, WINDING_HI, 0.030f, 0.5f, detail);
}

inline int crownWheelEdges(int detail) { return detail == DETAIL_NEAR ? 14 : 10; }

void addCrownWheel(MeshBuilder &b, int detail) {
  Body s = {};
  s.outer = layout().gear[GEAR_CROWN_WHEEL].rootRadius();
  s.outerEdges = crownWheelEdges(detail);
  s.phase = layout().phase[GEAR_CROWN_WHEEL];
  s.lean = 0.22f;
  b.setColor(STEEL);
  addBody(b, s, WINDING_HI);
}
void addCrownWheelUnder(MeshBuilder &b, int detail) {
  const Gear &g = layout().gear[GEAR_CROWN_WHEEL];
  b.setColor(STEEL);
  addTeeth(b, g, layout().phase[GEAR_CROWN_WHEEL], footOf(g, crownWheelEdges(detail)), WINDING_HI - UNDER);
}
void addCrownWheelOver(MeshBuilder &b, int detail) { addScrew(b, {0, 0}, WINDING_HI, 0.026f, 1.3f, detail); }

// The click around its pivot, pointing up (towards 12 o'clock) from there
void addClick(MeshBuilder &b, float length, int detail) {
  b.setColor(STEEL);
  ring->clear();
  barOutline(*ring, {0, 0}, 0.022f, {0, -length}, 0.005f, detail == DETAIL_FAR ? 2 : 4, 1);
  if (sidesAt(detail)) b.wall(ring->pts, ring->count, WINDING_LO, WINDING_HI, true, 0.5f);
  b.cap(ring->pts, ring->count, WINDING_HI);
  addScrew(b, {0, 0}, WINDING_HI, 0.012f, 0.9f, detail);
}

// The stem's pinion around Y: its leaves, seen from the side, and the stem
// out to the pendant
void addStemPinion(MeshBuilder &b, int detail) {
  b.setColor(STEEL);
  rim->clear();
  if (detail == DETAIL_NEAR) {
    for (int i = 0; i < WINDING_PINION_TEETH * 2; i++) {
      rim->add(polar((i & 1) ? 0.024f : 0.033f, PI * (float)i / WINDING_PINION_TEETH));
    }
    b.wall(rim->pts, rim->count, -0.011f, 0.011f, true);
    addPost(b, {0, 0}, 0.011f, 0.011f, 0.06f, 5);
  } else if (detail == DETAIL_MID) {
    rim->circle({0, 0}, 0.030f, 8);
    b.wall(rim->pts, rim->count, -0.011f, 0.011f, true, 0.0f);
    addPost(b, {0, 0}, 0.011f, 0.011f, 0.06f, 5);
  } else {
    rim->circle({0, 0}, 0.030f, 6);
    b.wall(rim->pts, rim->count, -0.011f, 0.011f, true, 0.0f);
    addPost(b, {0, 0}, 0.011f, 0.011f, 0.06f, 4);
  }
}

// The wheels of the train: the center wheel, which the barrel turns by its
// pinion, the third and the fourth. A wheel and its pinion are on different
// levels, so they are different meshes.
void addCenterBody(MeshBuilder &b, int detail, int what) {
  addTrainBody(b, GEAR_CENTER, detail, L3_HI, 0.022f, 0.040f, 0.022f, 0.2f, what);
}
void addCenter(MeshBuilder &b, int detail) { addCenterBody(b, detail, polishedAt(detail)); }
void addCenterOver(MeshBuilder &b, int detail) { addCenterBody(b, detail, paintedAt(detail)); }
void addCenterUnder(MeshBuilder &b, int detail) { addTrainTeeth(b, GEAR_CENTER, detail, L3_HI); }
void addCenterPinion(MeshBuilder &b, int detail) { addPinion(b, GEAR_CENTER_PINION, detail, L1_HI); }
void addThirdBody(MeshBuilder &b, int detail, int what) {
  addTrainBody(b, GEAR_THIRD, detail, L2_HI, 0.020f, 0.036f, 0.020f, 0.5f, what);
}
void addThird(MeshBuilder &b, int detail) { addThirdBody(b, detail, polishedAt(detail)); }
void addThirdOver(MeshBuilder &b, int detail) { addThirdBody(b, detail, paintedAt(detail)); }
void addThirdUnder(MeshBuilder &b, int detail) { addTrainTeeth(b, GEAR_THIRD, detail, L2_HI); }
void addThirdPinion(MeshBuilder &b, int detail) { addPinion(b, GEAR_THIRD_PINION, detail, L3_HI); }
void addFourthBody(MeshBuilder &b, int detail, int what) {
  addTrainBody(b, GEAR_FOURTH, detail, L3_HI, 0.018f, 0.032f, 0.018f, 0.9f, what);
}
void addFourth(MeshBuilder &b, int detail) { addFourthBody(b, detail, polishedAt(detail)); }
void addFourthOver(MeshBuilder &b, int detail) { addFourthBody(b, detail, paintedAt(detail)); }
void addFourthUnder(MeshBuilder &b, int detail) { addTrainTeeth(b, GEAR_FOURTH, detail, L3_HI); }
void addFourthPinion(MeshBuilder &b, int detail) { addPinion(b, GEAR_FOURTH_PINION, detail, L2_HI); }
void addEscapePinion(MeshBuilder &b, int detail) { addPinion(b, GEAR_ESCAPE_PINION, detail, L3_HI); }

// The escape wheel: club teeth that lean the way the wheel turns
// (counter-clockwise), each with its tip at the wheel's radius
constexpr float ESCAPE_ROOT = 0.074f, ESCAPE_Y = L1_HI - 0.002f;
inline int escapeEdges(int detail) { return detail == DETAIL_NEAR ? 12 : (detail == DETAIL_MID ? 10 : 8); }

void addEscapeBody(MeshBuilder &b, int detail, int what) {
  Body s = {};
  s.outer = ESCAPE_ROOT;
  s.outerEdges = escapeEdges(detail);
  s.spokes = 4;
  s.rimInner = 0.060f;
  s.rimEdges = detail == DETAIL_NEAR ? 3 : 2;
  s.hub = 0.022f;
  s.hubEdges = 1;
  s.atRim = 0.012f;
  s.atHub = 0.014f;
  s.phase = 0.3f;
  s.lean = what == SPOKES ? 0.0f : leanAt(detail, 0.25f);
  b.setColor(STEEL);
  addBody(b, s, ESCAPE_Y, what);
}
void addEscape(MeshBuilder &b, int detail) { addEscapeBody(b, detail, polishedAt(detail)); }
void addEscapeOver(MeshBuilder &b, int detail) { addEscapeBody(b, detail, paintedAt(detail)); }
void addEscapeUnder(MeshBuilder &b, int detail) {
  using namespace escapement;
  if (!teethAt(detail)) return;
  const float foot = edgeDistance(ESCAPE_ROOT, escapeEdges(detail)) - 0.0015f;
  b.setColor(STEEL);
  for (int k = 0; k < TEETH; k++) {
    const float a = layout().escapePhase + TAU * (float)k / TEETH;
    const Pt front = polar(foot, a + 5.0f * DEG), toe = polar(WHEEL_RADIUS, a);
    const Pt heel = polar(WHEEL_RADIUS - 0.004f, a + 5.5f * DEG), back = polar(foot, a + 9.5f * DEG);
    const int v0 = b.vertex({front.x, ESCAPE_Y - UNDER, front.z}, UP), v1 = b.vertex({toe.x, ESCAPE_Y - UNDER, toe.z}, UP);
    const int v3 = b.vertex({back.x, ESCAPE_Y - UNDER, back.z}, UP);
    if (detail == DETAIL_NEAR) {
      const int v2 = b.vertex({heel.x, ESCAPE_Y - UNDER, heel.z}, UP);
      b.quadFacing(v0, v1, v2, v3, UP);
    } else {
      b.triFacing(v0, v1, v3, UP);
    }
  }
}

// A pallet stone, in the fork's own coordinates: the outline of its top,
// from the corner behind its lock around to the one behind its heel. Its
// working faces are the escapement's own (escapement::pallet()), not a
// picture of them: the lock, an arc around the fork's arbor that ends in the
// stone's corner, and the straight impulse face from there to the heel. So
// the tooth that the movement holds or lets slide lies on the stone that is
// drawn (test/ compares the vertices). Behind them the stone is a bar along
// the wheel's radius through the tooth it locks, into the arm that holds it.
//
// From near the arc is two chords. From further away it is left out, and the
// lock runs straight from the back of the stone to its corner: a quad, as
// many triangles as a plain bar, off the arc by a tenth of a pixel at most.
constexpr int STONE_POINTS_MAX = 6;
constexpr float STONE_BEHIND_LOCK = 0.014f, STONE_BEHIND_HEEL = 0.032f;

int stoneOutline(int side, int detail, Pt *out) {
  using namespace escapement;
  const Pallet &p = pallet(side);
  const float along = lockAngle(side) - (float)side * FORK_SWING;
  const int chords = detail == DETAIL_NEAR ? 2 : 0;
  int n = 0;
  out[n++] = polar(STONE_BEHIND_LOCK, along, lockPoint(side, 0));
  for (int i = 0; i < chords; i++) out[n++] = lockPoint(side, LOCK * (float)i / (float)chords);
  out[n++] = p.corner;
  out[n++] = p.heel;
  out[n++] = polar(STONE_BEHIND_HEEL, along, p.heel);
  return n;
}

// The pallet fork around its arbor, with the balance straight up from there
// (towards 12 o'clock) and the escape wheel straight down: the lever with
// the slot for the impulse jewel, and the two arms with the pallet stones
void addFork(MeshBuilder &b, int detail) {
  using namespace escapement;
  const float y0 = L1_LO + 0.004f, top = L1_HI + 0.006f;
  const float slot = forkToBalance() - IMPULSE_RADIUS;  // the nearest the jewel comes
  const float horn = layout().forkLength + 0.010f;
  // The lever, clockwise from the bottom of the slot
  const Pt lever[] = {
      {0.0065f, -(slot - 0.008f)}, {0.0065f, -(horn - 0.002f)}, {0.0150f, -horn}, {0.0085f, -(slot - 0.016f)},
      {0.0100f, 0.0f},             {-0.0100f, 0.0f},            {-0.0085f, -(slot - 0.016f)},
      {-0.0150f, -horn},           {-0.0065f, -(horn - 0.002f)}, {-0.0065f, -(slot - 0.008f)},
  };
  constexpr int LEVER = sizeof(lever) / sizeof(lever[0]);
  const Pt wheel = {0, forkDistance()};
  const float stoneTop = top + 0.004f;
  Pt stone[STONE_POINTS_MAX];
  // What stands up, from near: before the faces on top of it
  if (sidesAt(detail)) {
    b.setColor(STEEL);
    b.wall(lever, LEVER, y0, top, true);
    b.setColor(RUBY);
    for (int side = -1; side <= 1; side += 2) {
      const int n = stoneOutline(side, detail, stone);
      b.wall(stone, n, y0, stoneTop, true);
    }
  }
  b.setColor(STEEL);
  b.cap(lever, LEVER, top);
  for (int side = -1; side <= 1; side += 2) {
    const Pt outer = polar(WHEEL_RADIUS + 0.030f, (float)side * PALLET_SPAN, wheel);
    b.setColor(STEEL);
    ring->clear();
    barOutline(*ring, {0, 0}, 0.011f, outer, 0.010f, detail == DETAIL_NEAR ? 3 : 1, detail == DETAIL_NEAR ? 3 : 1);
    b.cap(ring->pts, ring->count, top - 0.002f);
  }
  b.setColor(RUBY);
  for (int side = -1; side <= 1; side += 2) {
    // (a fan around the heel, which sees every other corner of the stone)
    const int n = stoneOutline(side, detail, stone);
    int v[STONE_POINTS_MAX];
    for (int i = 0; i < n; i++) v[i] = b.vertex({stone[i].x, stoneTop, stone[i].z}, UP);
    for (int i = 0; i + 2 < n; i++) b.triFacing(v[n - 2], v[(n - 1 + i) % n], v[(n + i) % n], UP);
  }
  // The arbor, with its jewel
  if (detail != DETAIL_FAR) {
    b.setColor(STEEL);
    addDisc(b, {0, 0}, 0.017f, top + 0.002f);
    b.setColor(RUBY);
    addDisc(b, {0, 0}, 0.008f, top + 0.004f, 5);
  }
}

// The balance around its staff, at rest: the polished rim with its three
// arms and the screws around it that poise it, from near with its edge
inline int balanceEdges(int detail) { return detail == DETAIL_NEAR ? 18 : 12; }

void addBalanceUnder(MeshBuilder &b, int detail) {
  using namespace escapement;
  b.setColor(GOLD);
  if (sidesAt(detail)) {
    ring->clear();
    ring->circle({0, 0}, BALANCE_RADIUS, balanceEdges(detail));
    b.wall(ring->pts, ring->count, BALANCE_LO, BALANCE_HI, true, 0.0f);
  }
  if (detail != DETAIL_FAR) {
    constexpr int SCREWS = 12;
    for (int i = 0; i < SCREWS; i++) {
      b.placeAt(0, 0, 0, TAU * ((float)i + 0.5f) / SCREWS);
      const float r0 = BALANCE_RADIUS - 0.004f, r1 = BALANCE_RADIUS + 0.012f, y = BALANCE_HI - 0.002f;
      const vec3f out = {0, 1, -0.5f};  // (their heads are round: they find another light than the rim)
      const int v0 = b.vertex({-0.010f, y, -r0}, out), v1 = b.vertex({0.010f, y, -r0}, out);
      b.triFacing(v0, v1, b.vertex({0, y, -r1}, out), UP);
    }
    b.resetPlacement();
  }
}
void addBalance(MeshBuilder &b, int detail) {
  using namespace escapement;
  b.setColor(GOLD);
  Body s = {};
  s.outer = BALANCE_RADIUS;
  s.outerEdges = balanceEdges(detail);
  s.spokes = 3;
  s.rimInner = BALANCE_RADIUS - 0.024f;
  s.rimEdges = s.outerEdges / 3;
  s.hub = 0.030f;
  s.hubEdges = detail == DETAIL_NEAR ? 2 : 1;
  s.atRim = 0.024f;
  s.atHub = 0.028f;
  s.phase = 0;
  s.lean = 0.30f;
  addBody(b, s, BALANCE_HI);
}
// Under the wheel, the roller that carries the impulse jewel: the jewel
// hangs from it into the fork's slot, and at rest stands on the line to the
// fork's arbor
void addRoller(MeshBuilder &b, int detail) {
  using namespace escapement;
  if (detail == DETAIL_FAR) return;
  constexpr float ROLLER_LO = L1_HI + 0.014f, ROLLER_HI = L1_HI + 0.022f;
  if (sidesAt(detail)) {
    b.setColor(RUBY);
    b.placeAt(0, 0, 0, AXIS_ANGLE + PI);
    const Pt around[4] = {{-0.005f, -IMPULSE_RADIUS - 0.004f},
                          {0.005f, -IMPULSE_RADIUS - 0.004f},
                          {0.005f, -IMPULSE_RADIUS + 0.004f},
                          {-0.005f, -IMPULSE_RADIUS + 0.004f}};
    b.wall(around, 4, L1_LO + 0.004f, ROLLER_LO, true);
    b.resetPlacement();
  }
  b.setColor(STEEL);
  addDisc(b, {0, 0}, 0.045f, ROLLER_HI, detail == DETAIL_NEAR ? 10 : 6);
  b.setColor(RUBY);
  b.placeAt(0, 0, 0, AXIS_ANGLE + PI);
  const float y = ROLLER_HI + 0.001f, r = IMPULSE_RADIUS;
  const int v0 = b.vertex({-0.006f, y, -r + 0.005f}, UP), v1 = b.vertex({0.006f, y, -r + 0.005f}, UP);
  const int v2 = b.vertex({0.006f, y, -r - 0.005f}, UP), v3 = b.vertex({-0.006f, y, -r - 0.005f}, UP);
  b.quadFacing(v0, v1, v2, v3, UP);
  b.resetPlacement();
}
// The top of the staff, with the collet of the balance spring
void addCollet(MeshBuilder &b, int detail) {
  b.setColor(STEEL);
  addDisc(b, {0, 0}, 0.017f, HAIRSPRING + 0.004f, detail == DETAIL_FAR ? 4 : 6);
}

// A hand that points up (towards 12 o'clock) from its arbor, at height 0:
// two faces that slope down from a ridge along its middle, painted ivory
// white on the left and deep ink navy on the right so the hand stays
// legible across dark plate, brass gears, nickel bridges, and white enamel.
void addHand(MeshBuilder &b, float length, float width, float tail) {
  const Pt half[] = {
      {0, -length},          {width * 0.5f, -length * 0.42f}, {width * 0.22f, -length * 0.10f}, {0.030f, -0.022f},
      {0.030f, 0.022f},      {0.011f, tail * 0.75f},          {0, tail},
  };
  constexpr int N = sizeof(half) / sizeof(half[0]);
  for (int side = -1; side <= 1; side += 2) {
    b.setColor(side < 0 ? HAND_LIGHT : HAND_DARK);
    Pt p[N];
    for (int i = 0; i < N; i++) p[i] = {half[i].x * (float)side, half[i].z};
    // (around the line of the hand, so that the edge lies lower)
    b.place(mat4f::rotation((float)-side * 12.0f * DEG, {0, 0, 1}));
    b.cap(p, N, 0);
  }
  b.resetPlacement();
}

// The hour hand, at height 0, with the post that both hands turn on: from
// the center wheel up through them
void addHourHand(MeshBuilder &b, int) {
  b.setColor(STEEL);
  addPost(b, {0, 0}, 0.020f, L3_HI - HOUR_HAND, MINUTE_HAND + 0.012f - HOUR_HAND, 6);
  addHand(b, 0.44f, 0.098f, 0.090f);
}
// The minute hand, with the cap over both
void addMinuteHand(MeshBuilder &b, int) {
  addHand(b, 0.71f, 0.068f, 0.110f);
  b.setColor(GOLD);
  addDisc(b, {0, 0}, 0.034f, 0.012f, 8);
}
// The seconds hand on the arbor of the fourth wheel, with its post and cap.
// Two-facet blued steel (5-pt x 2 = 6 tris, +0 vs old flat 8-pt cap) so the
// small-seconds hand reads cleanly over both dark plate and bright bridges.
void addSecondsHand(MeshBuilder &b, int) {
  b.setColor(STEEL);
  addPost(b, {0, 0}, 0.009f, BRIDGE_HI - SECONDS_HAND, 0.007f, 5);
  const Pt half[] = {
      {0, -0.175f}, {0.017f, -0.028f}, {0.018f, 0.012f}, {0.017f, 0.052f}, {0, 0.062f},
  };
  constexpr int N = sizeof(half) / sizeof(half[0]);
  for (int side = -1; side <= 1; side += 2) {
    b.setColor(side < 0 ? SEC_LIGHT : SEC_DARK);
    Pt p[N];
    for (int i = 0; i < N; i++) p[i] = {half[i].x * (float)side, half[i].z};
    b.place(mat4f::rotation((float)-side * 12.0f * DEG, {0, 0, 1}));
    b.cap(p, N, 0);
  }
  b.resetPlacement();
  b.setColor(GOLD);
  addDisc(b, {0, 0}, 0.020f, 0.007f, 5);
}

// Every mesh of the movement, for both the loop that builds them and the
// one that counts their triangles
struct WorksMesh {
  Mesh Works::*mesh;
  void (*add)(MeshBuilder &, int);
};
const WorksMesh WORKS[] = {
    {&Works::barrelUnder, addBarrelUnder},
    {&Works::barrel, addBarrel},
    {&Works::arbor, addArbor},
    {&Works::centerPinion, addCenterPinion},
    {&Works::escapeUnder, addEscapeUnder},
    {&Works::escape, addEscape},
    {&Works::escapeOver, addEscapeOver},
    {&Works::fork, addFork},
    {&Works::roller, addRoller},
    {&Works::thirdUnder, addThirdUnder},
    {&Works::third, addThird},
    {&Works::thirdOver, addThirdOver},
    {&Works::fourthPinion, addFourthPinion},
    {&Works::centerUnder, addCenterUnder},
    {&Works::center, addCenter},
    {&Works::centerOver, addCenterOver},
    {&Works::fourthUnder, addFourthUnder},
    {&Works::fourth, addFourth},
    {&Works::fourthOver, addFourthOver},
    {&Works::thirdPinion, addThirdPinion},
    {&Works::escapePinion, addEscapePinion},
    {&Works::balanceUnder, addBalanceUnder},
    {&Works::balance, addBalance},
    {&Works::bridgeSides, addBridgeSides},
    {&Works::bridges, addBridges},
    {&Works::bridgeFittings, addBridgeFittings},
    {&Works::collet, addCollet},
    {&Works::stem, addStemPinion},
    {&Works::ratchetUnder, addRatchetUnder},
    {&Works::ratchet, addRatchet},
    {&Works::ratchetOver, addRatchetOver},
    {&Works::crownWheelUnder, addCrownWheelUnder},
    {&Works::crownWheel, addCrownWheel},
    {&Works::crownWheelOver, addCrownWheelOver},
    {&Works::cockSides, addCockSides},
    {&Works::cock, addCock},
    {&Works::cockFittings, addCockFittings},
};

}  // namespace

// ---------------------------------------------------------------------------

int Works::triangles() const {
  int n = click.triangles();
  for (const WorksMesh &m : WORKS) n += (this->*m.mesh).triangles();
  return n;
}

bool Parts::build(Pool &pool) {
  MeshBuilder b;
  if (!b.init(pool, 1200, 4500)) return false;
  rim = pool.take<Outline>(1);
  ring = pool.take<Outline>(1);
  inner = pool.take<Outline>(1);
  window = pool.take<Outline>(1);
  if (!rim || !ring || !inner || !window) return false;
  rim->clear(), ring->clear(), inner->clear(), window->clear();

  bool ok = true;
  // Build one mesh: begin, add, pack. (Nothing at all at a level of detail
  // that leaves the part out is not a failure.)
  auto make = [&](Mesh &mesh, void (*add)(MeshBuilder &, int), int detail = DETAIL_NEAR) {
    b.begin();
    add(b, detail);
    if (b.vertexCount() == 0 && !b.overflowed()) return;
    ok = b.end(pool, mesh) && ok;
  };

  make(caseBand, addCaseBand);
  make(fittings, addFittings);
  make(bow, addBow);
  make(lid, addLid);
  make(lidInside, addLidInside);
  make(medallion, addMedallion);
  make(crystal, addCrystal);
  make(dialFar, [](MeshBuilder &m, int) { addDialRing(m, 0, TAU, 24); });
  make(dialMid, [](MeshBuilder &m, int) { addDialRing(m, 0, TAU, 30); });
  make(dialNear[0], [](MeshBuilder &m, int) { addDialRing(m, 0, PI, 32); });
  make(dialNear[1], [](MeshBuilder &m, int) { addDialRing(m, PI, TAU, 32); });
  make(dialNearCoarse[0], [](MeshBuilder &m, int) { addDialRing(m, 0, PI, 16); });
  make(dialNearCoarse[1], [](MeshBuilder &m, int) { addDialRing(m, PI, TAU, 16); });
  make(plate, addPlate);
  make(crown, addCrown);
  make(hourHand, addHourHand);
  make(minuteHand, addMinuteHand);
  make(secondsHand, addSecondsHand);

  // The click rests in the gap behind the tooth of the ratchet nearest to
  // where its bar points, a little way round from its pivot; a tooth that
  // passes (counter-clockwise, as the wheel winds) turns it away from the
  // wheel, and one that pushes back finds it in its way
  const Layout &l = layout();
  const Gear &g = l.gear[GEAR_RATCHET];
  const Pt pivot = l.axis[AXIS_CLICK], arbor = l.axis[AXIS_BARREL];
  const float pitch = g.pitchAngle();
  const float towards = angleOf(pivot, arbor) - 16.0f * DEG;
  const float tooth = l.phase[GEAR_RATCHET] + std::round((towards - l.phase[GEAR_RATCHET]) / pitch) * pitch;
  const Pt tip = polar(g.rootRadius() + 0.25f * g.module(), tooth + 0.04f * pitch, arbor);
  clickAngle = angleOf(tip, pivot);
  // (a clockwise turn moves the tip at right angles to the click, clockwise)
  const Pt moves = polar(1.0f, clickAngle + PI * 0.5f), outwards = polar(1.0f, angleOf(tip, arbor));
  clickLift = moves.x * outwards.x + moves.z * outwards.z > 0 ? 1.0f : -1.0f;

  for (int d = 0; d < DETAIL_COUNT; d++) {
    Works &w = works[d];
    for (const WorksMesh &m : WORKS) make(w.*m.mesh, m.add, d);
    b.begin();
    addClick(b, distance(tip, pivot), d);
    ok = b.end(pool, w.click) && ok;
  }

  return ok && !pool.failed() && !rim->overflow && !ring->overflow && !inner->overflow && !window->overflow;
}

int Parts::triangles(int detail) const {
  const Mesh *all[] = {&caseBand, &fittings, &bow,   &lid,      &lidInside,  &medallion,
                       &crystal,  &plate,    &crown, &hourHand, &minuteHand, &secondsHand};
  const int d = detail < 0 ? 0 : (detail >= DETAIL_COUNT ? DETAIL_COUNT - 1 : detail);
  int n = works[d].triangles();
  for (const Mesh *m : all) n += m->triangles();
  n += d == DETAIL_FAR ? dialFar.triangles() : (d == DETAIL_MID ? dialMid.triangles()
                                                                 : dialNear[0].triangles() + dialNear[1].triangles());
  return n;
}

}  // namespace watch
