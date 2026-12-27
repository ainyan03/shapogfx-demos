#include "geom.hpp"

#include <cstring>

namespace watch {

namespace {

// Twice the area of the outline in (x, z); negative for an outline that runs
// counter-clockwise as seen from the dial side (x to the right, z down)
float area2(const Pt *p, int n) {
  float a = 0;
  for (int i = 0; i < n; i++) {
    const Pt &u = p[i], &v = p[(i + 1) % n];
    a += u.x * v.z - v.x * u.z;
  }
  return a;
}

inline float cross2(Pt o, Pt a, Pt b) { return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x); }

}  // namespace

bool MeshBuilder::init(Pool &pool, int maxVertices, int maxIndices) {
  vertices_ = pool.take<g3::Vertex>((size_t)maxVertices);
  indices_ = pool.take<uint16_t>((size_t)maxIndices);
  if (!vertices_ || !indices_) {
    maxVertices_ = maxIndices_ = 0;
    return false;
  }
  // (a vertex is referred to by 16 bits)
  maxVertices_ = maxVertices > 65535 ? 65535 : maxVertices;
  maxIndices_ = maxIndices > 65535 ? 65535 : maxIndices;
  return true;
}

void MeshBuilder::begin() {
  vertexCount_ = indexCount_ = 0;
  overflow_ = false;
  xf_ = mat4f::identity();
  color_ = g3::VERTEX_WHITE;
  uvScale_ = 1.0f;
  uvCenter_ = {0, 0};
  lean_ = 0;
  leanCenter_ = {0, 0};
}

void MeshBuilder::placeAt(float x, float y, float z, float turn) {
  // (clockwise from the dial side is a negative turn around +Y)
  xf_ = mat4f::translation(x, y, z) * mat4f::rotation(-turn, {0, 1, 0});
}

int MeshBuilder::vertex(const vec3f &p, const vec3f &n) {
  if (vertexCount_ >= maxVertices_) {
    overflow_ = true;
    return 0;
  }
  g3::Vertex &v = vertices_[vertexCount_];
  v.position = xf_.transformPoint(p);
  vec3f turned = n;
  if (lean_ != 0 && n.y > 0.99f) {
    const float dx = p.x - leanCenter_.x, dz = p.z - leanCenter_.z, d = std::hypot(dx, dz);
    if (d > 1e-5f) turned = {lean_ * dx / d, 1, lean_ * dz / d};
  }
  v.normal = g3::normalize(xf_.transformDir(turned));
  v.uv = {0.5f + (v.position.x - uvCenter_.x) * uvScale_, 0.5f + (v.position.z - uvCenter_.z) * uvScale_};
  v.color = color_;
  return vertexCount_++;
}

void MeshBuilder::tri(int a, int b, int c) {
  if (a == b || b == c || a == c) return;
  if (indexCount_ + 3 > maxIndices_) {
    overflow_ = true;
    return;
  }
  indices_[indexCount_++] = (uint16_t)a;
  indices_[indexCount_++] = (uint16_t)b;
  indices_[indexCount_++] = (uint16_t)c;
}

// n is given in the space of the part, like the normals of vertex()
void MeshBuilder::triFacing(int a, int b, int c, const vec3f &n) {
  if (overflow_) return;
  const vec3f &pa = vertices_[a].position, &pb = vertices_[b].position, &pc = vertices_[c].position;
  const vec3f face = g3::cross(pb - pa, pc - pa);
  if (g3::dot(face, xf_.transformDir(n)) >= 0) tri(a, b, c);
  else tri(a, c, b);
}

void MeshBuilder::quadFacing(int a, int b, int c, int d, const vec3f &n) {
  triFacing(a, b, c, n);
  triFacing(a, c, d, n);
}

// ---------------------------------------------------------------------------

void MeshBuilder::lathe(const LathePt *o, int count, int segments, float a0, float a1) {
  if (count < 2 || segments < 3) return;
  const bool whole = std::fabs(a1 - a0) >= TAU - 1e-4f;
  const int columns = whole ? segments : segments + 1;

  // The normal of each stretch of the outline, in (r, y)
  constexpr int MAX = 64;
  if (count > MAX) count = MAX;
  float nr[MAX], ny[MAX];
  for (int i = 0; i + 1 < count; i++) {
    const float dr = o[i + 1].r - o[i].r, dy = o[i + 1].y - o[i].y;
    const float len = std::hypot(dr, dy);
    nr[i] = len > 0 ? dy / len : 0;
    ny[i] = len > 0 ? -dr / len : 0;
  }

  // A ring of vertices for a point of the outline and a normal; a point on
  // the axis is a single vertex
  struct Ring {
    int first, n;
  };
  auto ring = [&](const LathePt &p, float rn, float yn) {
    const float len = std::hypot(rn, yn);
    if (len > 0) rn /= len, yn /= len;
    Ring r = {vertexCount_, columns};
    if (p.r <= 1e-6f) {
      r.n = 1;
      vertex({0, p.y, 0}, {0, yn >= 0 ? 1.0f : -1.0f, 0});
      return r;
    }
    for (int k = 0; k < columns; k++) {
      const float a = a0 + (a1 - a0) * (float)k / (float)segments;
      const float s = std::sin(a), c = std::cos(a);
      vertex({p.r * s, p.y, -p.r * c}, {rn * s, yn, -rn * c});
    }
    return r;
  };

  Ring before = {0, 0};  // of the point a stretch starts at
  for (int i = 0; i < count; i++) {
    Ring here = {0, 0};  // of the point the stretch before ends at
    const bool first = i == 0, last = i == count - 1;
    if (first) {
      before = ring(o[i], nr[0], ny[0]);
      continue;
    }
    Ring next = {0, 0};
    if (last) {
      here = ring(o[i], nr[i - 1], ny[i - 1]);
    } else if (o[i].sharp) {
      here = ring(o[i], nr[i - 1], ny[i - 1]);
      next = ring(o[i], nr[i], ny[i]);
    } else {
      here = next = ring(o[i], nr[i - 1] + nr[i], ny[i - 1] + ny[i]);
    }
    // The stretch from point i - 1 to point i
    for (int k = 0; k < segments; k++) {
      const float a = a0 + (a1 - a0) * ((float)k + 0.5f) / (float)segments;
      const vec3f n = {nr[i - 1] * std::sin(a), ny[i - 1], -nr[i - 1] * std::cos(a)};
      const int k1 = (k + 1) % columns;
      const int b0 = before.first + (before.n > 1 ? k : 0), b1 = before.first + (before.n > 1 ? k1 : 0);
      const int h0 = here.first + (here.n > 1 ? k : 0), h1 = here.first + (here.n > 1 ? k1 : 0);
      quadFacing(b0, b1, h1, h0, n);
    }
    before = next;
  }
}

// ---------------------------------------------------------------------------

void MeshBuilder::wall(const Pt *pts, int count, float y0, float y1, bool outward, float smoothCos) {
  if (count < 3) return;
  // The outside of an outline that runs counter-clockwise (negative area) is
  // on the right of the way along it
  const float right = area2(pts, count) < 0 ? 1.0f : -1.0f;
  wallImpl(pts, count, true, y0, y1, outward ? right : -right, smoothCos);
}

void MeshBuilder::wallOpen(const Pt *pts, int count, float y0, float y1, bool left, float smoothCos) {
  if (count < 2) return;
  wallImpl(pts, count, false, y0, y1, left ? -1.0f : 1.0f, smoothCos);
}

// side: +1 for a wall that faces the right of the way along the points (as
// seen from the dial side: x to the right, z down), -1 for the left
void MeshBuilder::wallImpl(const Pt *pts, int count, bool closed, float y0, float y1, float side,
                           float smoothCos) {
  const int edges = closed ? count : count - 1;
  // The normal of the edge that leaves point i
  auto edgeNormal = [&](int i) {
    const Pt &a = pts[i % count], &b = pts[(i + 1) % count];
    const float dx = b.x - a.x, dz = b.z - a.z;
    const float len = std::hypot(dx, dz);
    if (len <= 0) return vec3f{0, 0, 0};
    return vec3f{-dz / len * side, 0, dx / len * side};
  };
  // Two vertices (bottom, top) per point and normal
  auto column = [&](const Pt &p, const vec3f &n) {
    const int at = vertex({p.x, y0, p.z}, n);
    vertex({p.x, y1, p.z}, n);
    return at;
  };

  int firstIn = -1;  // the column the last edge of a closed wall ends at
  int from = -1;
  for (int e = 0; e < edges; e++) {
    const vec3f n = edgeNormal(e);
    if (from < 0) {
      // The first point: smooth with the edge that arrives there (closed)
      bool smooth = false;
      vec3f nIn = n;
      if (closed) {
        nIn = edgeNormal(count - 1);
        smooth = g3::dot(n, nIn) > smoothCos;
      }
      if (smooth) {
        from = firstIn = column(pts[0], g3::normalize(n + nIn));
      } else {
        from = column(pts[0], n);
        if (closed) firstIn = -2;  // made when the last edge needs it
      }
    }
    // The point the edge ends at
    const int pi = (e + 1) % count;
    const bool lastEdge = e == edges - 1;
    int to, next;
    if (lastEdge && closed) {
      to = firstIn >= 0 ? firstIn : column(pts[pi], n);
      next = -1;
    } else if (lastEdge) {
      to = column(pts[pi], n);
      next = -1;
    } else {
      const vec3f nOut = edgeNormal(e + 1);
      if (g3::dot(n, nOut) > smoothCos) {
        to = next = column(pts[pi], g3::normalize(n + nOut));
      } else {
        to = column(pts[pi], n);
        next = column(pts[pi], nOut);
      }
    }
    quadFacing(from, to, to + 1, from + 1, n);
    from = next;
  }
}

// ---------------------------------------------------------------------------

// Ear clipping: good for the few dozen points of the parts cut here
void MeshBuilder::cap(const Pt *pts, int count, float y, bool up) {
  if (count < 3) return;
  if (count > OUTLINE_MAX) {
    overflow_ = true;
    return;
  }
  const vec3f n = {0, up ? 1.0f : -1.0f, 0};
  const int base = vertexCount_;
  for (int i = 0; i < count; i++) vertex({pts[i].x, y, pts[i].z}, n);
  if (overflow_) return;

  int16_t idx[OUTLINE_MAX];
  for (int i = 0; i < count; i++) idx[i] = (int16_t)i;
  const float turn = area2(pts, count) < 0 ? -1.0f : 1.0f;  // the sign of a convex corner
  int left = count;
  int stuck = 0;
  int i = 0;
  while (left > 3 && stuck < left) {
    const int ip = idx[(i + left - 1) % left], ic = idx[i % left], in = idx[(i + 1) % left];
    const Pt &a = pts[ip], &b = pts[ic], &c = pts[in];
    bool ear = cross2(a, b, c) * turn > 1e-12f;
    for (int k = 0; ear && k < left; k++) {
      const int q = idx[k];
      if (q == ip || q == ic || q == in) continue;
      const Pt &p = pts[q];
      // Inside the triangle or on its border
      if (cross2(a, b, p) * turn >= 0 && cross2(b, c, p) * turn >= 0 && cross2(c, a, p) * turn >= 0) ear = false;
    }
    if (ear) {
      triFacing(base + ip, base + ic, base + in, n);
      const int at = i % left;
      for (int k = at; k + 1 < left; k++) idx[k] = idx[k + 1];
      left--;
      stuck = 0;
      if (at > 0) i = at - 1;
      else i = 0;
    } else {
      i = (i + 1) % left;
      stuck++;
    }
  }
  // What is left: a triangle, or an outline no ear was found in (points in a
  // line, a crossing), closed as a fan so that no hole stays
  for (int k = 1; k + 1 < left; k++) triFacing(base + idx[0], base + idx[k], base + idx[k + 1], n);
}

void MeshBuilder::band(const Pt *outer, int nOuter, const Pt *inner, int nInner, float y, Pt center, bool up,
                       float yInner) {
  if (nOuter < 2 || nInner < 1) return;
  const vec3f n = {0, up ? 1.0f : -1.0f, 0};
  const float yi = yInner >= SAME_HEIGHT ? y : yInner;
  const int ob = vertexCount_;
  for (int i = 0; i < nOuter; i++) vertex({outer[i].x, y, outer[i].z}, n);
  const int ib = vertexCount_;
  for (int i = 0; i < nInner; i++) vertex({inner[i].x, yi, inner[i].z}, n);
  if (overflow_) return;

  // The way the outer outline runs around the center
  float sum = 0;
  for (int i = 0; i < nOuter; i++) {
    sum += wrapAngle(angleOf(outer[(i + 1) % nOuter], center) - angleOf(outer[i], center));
  }
  const float dir = sum >= 0 ? 1.0f : -1.0f;
  // Angles along both outlines from the first outer point, growing
  const float start = angleOf(outer[0], center);
  int j0 = 0;
  float best = 1e9f;
  for (int j = 0; j < nInner; j++) {
    const float d = std::fabs(wrapAngle(angleOf(inner[j], center) - start));
    if (d < best) best = d, j0 = j;
  }
  // How far around the center the step from point k of an outline leads. An
  // outline may step back a little (an undercut tooth); what counts is that
  // a whole turn adds up to TAU.
  auto step = [&](const Pt *p, int count, int k) {
    if (count < 3) return TAU / (float)count;
    return wrapAngle(angleOf(p[(k + 1) % count], center) - angleOf(p[k % count], center)) * dir;
  };
  // Walk both outlines around the center, always stepping along the one
  // whose next point comes first: each step is one triangle
  float ao = 0, ai = wrapAngle(angleOf(inner[j0], center) - start) * dir;
  int i = 0, j = 0;
  while (i < nOuter || j < nInner) {
    const float aoNext = ao + step(outer, nOuter, i), aiNext = ai + step(inner, nInner, j0 + j);
    const bool stepOuter = j >= nInner || (i < nOuter && aoNext <= aiNext);
    const int o0 = ob + i % nOuter, i0 = ib + (j0 + j) % nInner;
    if (stepOuter) {
      triFacing(o0, ob + (i + 1) % nOuter, i0, n);
      i++;
      ao = aoNext;
    } else {
      if (nInner > 1) triFacing(o0, ib + (j0 + j + 1) % nInner, i0, n);
      j++;
      ai = aiNext;
    }
  }
}

void MeshBuilder::box(const vec3f &c, const vec3f &size, bool bottom) {
  const vec3f h = size * 0.5f;
  // For each face: its normal and the two axes across it
  static const vec3f AXES[6][3] = {
      {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}, {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {{-1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {1, 0, 0}, {0, 1, 0}},
  };
  for (int f = 0; f < 6; f++) {
    if (f == 1 && !bottom) continue;
    const vec3f &n = AXES[f][0], &u = AXES[f][1], &v = AXES[f][2];
    auto corner = [&](float su, float sv) {
      const vec3f p = {c.x + n.x * h.x + (u.x * su + v.x * sv) * h.x, c.y + n.y * h.y + (u.y * su + v.y * sv) * h.y,
                       c.z + n.z * h.z + (u.z * su + v.z * sv) * h.z};
      return vertex(p, n);
    };
    const int a = corner(-1, -1), b = corner(1, -1), cc = corner(1, 1), d = corner(-1, 1);
    quadFacing(a, b, cc, d, n);
  }
}

// ---------------------------------------------------------------------------

bool MeshBuilder::end(Pool &pool, Mesh &out) {
  out.vb = {0, nullptr};
  out.prim = {g3::PrimitiveType::TRIANGLES, 0, 0, nullptr, nullptr, nullptr};
  if (overflow_ || vertexCount_ == 0 || indexCount_ == 0) return false;

  auto *packed = pool.take<g3::PackedVertex>((size_t)vertexCount_);
  auto *indices = pool.take<uint16_t>((size_t)indexCount_);
  if (!packed || !indices) return false;

  // Positions as 16-bit steps of the mesh's own extent along each axis
  vec3f lo = vertices_[0].position, hi = lo;
  for (int i = 1; i < vertexCount_; i++) {
    const vec3f &p = vertices_[i].position;
    lo = {std::fmin(lo.x, p.x), std::fmin(lo.y, p.y), std::fmin(lo.z, p.z)};
    hi = {std::fmax(hi.x, p.x), std::fmax(hi.y, p.y), std::fmax(hi.z, p.z)};
  }
  const vec3f bias = (lo + hi) * 0.5f;
  auto stepOf = [](float extent) { return extent > 1e-9f ? extent * 0.5f / 32767.0f : 1.0f; };
  const vec3f scale = {stepOf(hi.x - lo.x), stepOf(hi.y - lo.y), stepOf(hi.z - lo.z)};
  auto q16 = [](float v) {
    const float r = std::round(v);
    return (int16_t)(r < -32767 ? -32767 : (r > 32767 ? 32767 : r));
  };
  for (int i = 0; i < vertexCount_; i++) {
    const g3::Vertex &v = vertices_[i];
    g3::PackedVertex &p = packed[i];
    p.position[0] = q16((v.position.x - bias.x) / scale.x);
    p.position[1] = q16((v.position.y - bias.y) / scale.y);
    p.position[2] = q16((v.position.z - bias.z) / scale.z);
    p.uv[0] = q16(v.uv.x / g3::PACKED_UV_SCALE);
    p.uv[1] = q16(v.uv.y / g3::PACKED_UV_SCALE);
    p.normal[0] = (int8_t)std::round(v.normal.x * 127.0f);
    p.normal[1] = (int8_t)std::round(v.normal.y * 127.0f);
    p.normal[2] = (int8_t)std::round(v.normal.z * 127.0f);
    p.color[0] = (uint8_t)g2::colorR(v.color);
    p.color[1] = (uint8_t)g2::colorG(v.color);
    p.color[2] = (uint8_t)g2::colorB(v.color);
  }
  std::memcpy(indices, indices_, (size_t)indexCount_ * sizeof(uint16_t));

  out.vb.vertexCount = (uint16_t)vertexCount_;
  out.vb.vertices = nullptr;
  out.vb.packed = packed;
  out.vb.scale = scale;
  out.vb.bias = bias;
  out.prim.indexCount = (uint16_t)indexCount_;
  out.prim.vertexBuffer = &out.vb;
  out.prim.indices = indices;
  return true;
}

}  // namespace watch
