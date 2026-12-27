#ifndef WATCH_GEOM_HPP
#define WATCH_GEOM_HPP

// Meshes built at start-up. The parts of the watch are turned and milled
// pieces, so a few tools make all of them: a lathe (surfaces of revolution),
// walls along an outline, flat caps of any outline, and bands between two
// outlines around a center.
//
// Every face is added with the direction it has to face, and the builder
// orders its corners to match: no part can come out inside out by a slip in
// the order of its points.

#include "common.hpp"
#include "pool.hpp"

namespace watch {

// A mesh as the renderer takes it: packed vertices (16 bytes each) and a
// list of triangles, both in the pool. Not copied once built, because the
// primitive refers to the vertex buffer beside it.
struct Mesh {
  g3::VertexBuffer vb = {0, nullptr};
  g3::Primitive prim = {g3::PrimitiveType::TRIANGLES, 0, 0, nullptr, nullptr, nullptr};

  Mesh() = default;
  Mesh(const Mesh &) = delete;
  Mesh &operator=(const Mesh &) = delete;

  int triangles() const { return prim.indexCount / 3; }
  int vertices() const { return vb.vertexCount; }
  bool empty() const { return prim.indexCount == 0; }
};

// A point of the outline that a lathe turns around the Y axis. The outline is
// followed with the material on its left when drawn with r to the right and
// y up (counter-clockwise around the section), so that the surface faces
// away from the material. `sharp` makes an edge at the point; otherwise the
// surface is smooth across it.
struct LathePt {
  float r, y;
  bool sharp;
};

class MeshBuilder {
 public:
  // The largest outline cap() and band() take
  static constexpr int OUTLINE_MAX = 160;

  // Working memory for one mesh at a time, from `pool`
  bool init(Pool &pool, int maxVertices, int maxIndices);

  // Start a mesh. The placement is reset.
  void begin();
  // Pack what was added into `pool` as `out`. False when the mesh did not
  // fit the working memory or the pool; `out` is then empty.
  bool end(Pool &pool, Mesh &out);

  // Where what is added next goes: turned by `turn` around Y (clockwise from
  // the dial side), then moved to (x, y, z). For parts made around their own
  // axis and used in several places.
  void placeAt(float x, float y, float z, float turn = 0);
  void place(const mat4f &m) { xf_ = m; }
  void resetPlacement() { xf_ = mat4f::identity(); }

  // The vertex color of what is added next (materials with VERTEX_COLOR
  // read it)
  void setColor(g2::Color c) { color_ = c; }
  // The faces added next that look straight up are turned on a lathe: their
  // normals lean away from `center` by `lean` (the tangent of the angle;
  // negative: towards it), as those of a shallow cone. A polished wheel so
  // mirrors a ring of its surroundings instead of one spot of them, and what
  // it shows stays where it is while the wheel turns under it. 0: flat.
  void setLean(float lean, Pt center = {0, 0}) { lean_ = lean, leanCenter_ = center; }
  // Texture coordinates of what is added next: its position in the plane of
  // the watch, `perUnit` repeats per unit, (0.5, 0.5) at `center`
  void setUvPlanar(float perUnit, Pt center = {0, 0}) { uvScale_ = perUnit, uvCenter_ = center; }

  int vertex(const vec3f &p, const vec3f &n);
  // Other texture coordinates for a vertex than its place in the plane
  void setUv(int v, float u, float w) {
    if (v >= 0 && v < vertexCount_) vertices_[v].uv = {u, w};
  }
  // Triangles and quads (corners in order around it) that face n
  void triFacing(int a, int b, int c, const vec3f &n);
  void quadFacing(int a, int b, int c, int d, const vec3f &n);

  // A surface of revolution around Y from angle a0 to a1 (the whole turn by
  // default), in `segments` steps
  void lathe(const LathePt *outline, int count, int segments, float a0 = 0, float a1 = TAU);

  // A wall from y0 up to y1 along an outline, facing away from the inside of
  // a closed outline (`outward`) or into it. Corners sharper than the angle
  // whose cosine is `smoothCos` become edges; 2 makes every corner one.
  void wall(const Pt *pts, int count, float y0, float y1, bool outward, float smoothCos = 2.0f);
  // The same along an open line of points, facing the left of the way along
  // it as seen from the dial side (`left`) or the right
  void wallOpen(const Pt *pts, int count, float y0, float y1, bool left, float smoothCos = 2.0f);

  // A flat face of any simple outline at height y, facing up (or down)
  void cap(const Pt *pts, int count, float y, bool up = true);
  // A flat face between two closed outlines that both run around `center`
  // the same way, such as the teeth of a wheel and the inside of its rim
  // (`yInner`: the inner outline at another height, which makes it a cone)
  void band(const Pt *outer, int nOuter, const Pt *inner, int nInner, float y, Pt center = {0, 0}, bool up = true,
            float yInner = SAME_HEIGHT);
  static constexpr float SAME_HEIGHT = 1e9f;

  // cap() on top of wall(): a plate cut to an outline. Without a bottom: the
  // watch is only ever seen from the dial side.
  void plate(const Pt *pts, int count, float y0, float y1, float smoothCos = 2.0f) {
    cap(pts, count, y1, true);
    wall(pts, count, y0, y1, true, smoothCos);
  }

  // A box with its faces along the axes of the placement
  void box(const vec3f &center, const vec3f &size, bool bottom = false);

  int vertexCount() const { return vertexCount_; }
  int indexCount() const { return indexCount_; }
  bool overflowed() const { return overflow_; }

 private:
  g3::Vertex *vertices_ = nullptr;
  uint16_t *indices_ = nullptr;
  int maxVertices_ = 0, maxIndices_ = 0;
  int vertexCount_ = 0, indexCount_ = 0;
  bool overflow_ = false;
  mat4f xf_ = mat4f::identity();
  g2::Color color_ = g3::VERTEX_WHITE;
  float uvScale_ = 1.0f;
  Pt uvCenter_ = {0, 0};
  float lean_ = 0;
  Pt leanCenter_ = {0, 0};

  void tri(int a, int b, int c);
  void wallImpl(const Pt *pts, int count, bool closed, float y0, float y1, float side, float smoothCos);
};

// Outlines are built into a fixed array of points (the few that the parts
// need are taken from the pool: neither static memory nor the stack)
struct Outline {
  Pt pts[MeshBuilder::OUTLINE_MAX];
  int count;
  bool overflow;

  void clear() { count = 0, overflow = false; }
  void add(Pt p) {
    if (count < MeshBuilder::OUTLINE_MAX) pts[count++] = p;
    else overflow = true;
  }
  // Points of the arc around `center` from angle a0 to a1 (either way) in
  // `steps` steps; the first is left out unless `withFirst`
  void arc(Pt center, float radius, float a0, float a1, int steps, bool withFirst = true) {
    for (int i = withFirst ? 0 : 1; i <= steps; i++) {
      add(polar(radius, a0 + (a1 - a0) * (float)i / (float)steps, center));
    }
  }
  // A full circle, clockwise from the dial side
  void circle(Pt center, float radius, int steps, float a0 = 0) {
    for (int i = 0; i < steps; i++) add(polar(radius, a0 + TAU * (float)i / (float)steps, center));
  }
};

}  // namespace watch

#endif
