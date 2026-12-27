#include "materials.hpp"

#include "dial.hpp"

namespace watch {

namespace {

// ---------------------------------------------------------------------------
// The studio the metal mirrors. The watch stands in it with its dial towards
// +Z, where the camera is; +Y is up.
//
// A tent of white cloth, as a photographer puts around a watch: light all
// around at the height of the watch, a soft box overhead, a dark table
// below, a few black cards upright in it, which are what gives polished
// metal its dark edges, and the key lamp, a large soft one up and to the
// left of the camera, which is what the flat parts of the movement find when
// they are turned its way. Everything in it is soft: the renderer looks the
// picture up at the vertices and draws what is between them straight, and a
// sharp line in the studio would show the triangles.
//
// Where the key lamp stands, as seen from the watch. setLights() sends the
// renderer's lamp the other way, so painted parts and mirrors agree.
constexpr vec3f KEY_LAMP = {-0.40f, 0.62f, 0.68f};

// Returns how light the studio is in direction d, 0..1.
float studio(const vec3f &d) {
  const float y = d.y;
  const float az = std::atan2(d.x, d.z) / DEG;  // 0: behind the camera, 90: to its right
  // The cloth, dimmer towards the top; the table, darker away from the watch
  float v = y >= 0 ? lerp(0.66f, 0.44f, ease(0.05f, 0.85f, y)) : lerp(0.66f, 0.15f, ease(0.0f, 0.60f, -y));
  if (y < -0.60f) v = lerp(0.15f, 0.04f, ease(0.60f, 1.0f, -y));

  // The black cards
  static constexpr float CARDS[] = {-128, -62, 58, 140};
  float card = 0;
  for (float c : CARDS) {
    float da = std::fabs(az - c);
    if (da > 180) da = 360 - da;
    card = std::fmax(card, 1 - ease(5.0f, 22.0f, da));
  }
  // (they stand on the table and end below the soft box)
  card *= ease(-0.55f, -0.15f, y) * (1 - ease(0.40f, 0.75f, y));
  v *= 1 - 0.62f * card;

  // The soft box overhead, a little towards the camera, and the key lamp.
  // The key sits higher than a lamp level with the camera, so the faces that
  // point out of the dial (screw heads, jewel tables, the hands) meet it.
  const float box = ease(0.60f, 0.92f, g3::dot(d, g3::normalize(vec3f{-0.15f, 1.0f, 0.30f})));
  const float key = ease(0.80f, 0.97f, g3::dot(d, g3::normalize(KEY_LAMP)));
  // (and a strip of light low on the right, which the edges catch)
  const float strip = 0.5f * ease(0.90f, 0.985f, g3::dot(d, g3::normalize(vec3f{0.80f, -0.12f, 0.58f})));
  return lerp(v, 1.0f, std::fmax(std::fmax(box, key), strip));
}

// What the glass mirrors, which is added to what is behind it: nothing but
// the key lamp, and only the middle of that lamp. A wide image of it lay
// across the blued hands. It still wanders over the dome as the camera moves.
float glare(const vec3f &d) {
  return ease(0.978f, 0.997f, g3::dot(d, g3::normalize(KEY_LAMP)));
}

// The studio as a satin finish mirrors it: what is around d, run together
float studioSoft(const vec3f &d) {
  // (two rings of directions around d, the wider one counting less).
  // Narrow enough that a stripe of the engraving, a few degrees of normal,
  // still changes the shade; wide enough that the lid does not mirror the
  // lamps as the case does.
  const vec3f side = g3::normalize(g3::cross(d, std::fabs(d.y) < 0.9f ? vec3f{0, 1, 0} : vec3f{1, 0, 0}));
  const vec3f up = g3::cross(side, d);
  float sum = studio(d), weight = 1;
  for (int ring = 1; ring <= 2; ring++) {
    const float off = 0.16f * (float)ring, w = ring == 1 ? 0.8f : 0.45f;
    for (int k = 0; k < 6; k++) {
      const float a = TAU * ((float)k + 0.5f * (float)ring) / 6;
      sum += w * studio(g3::normalize(d + (side * std::cos(a) + up * std::sin(a)) * off));
      weight += w;
    }
  }
  return sum / weight;
}

// A metal: its color where the studio is dark, where it is as light as the
// cloth, and where a lamp shows
struct Metal {
  vec3f dark, cloth, lamp;
};
constexpr float CLOTH = 0.66f;
// Gold: a deep brown in the dark, a warm 18k in the cloth, a champagne lamp
// (not white). Brass stays yellower and duller, so a wheel does not read as
// the case. Steel is a cold blue silver; nickel is a brighter neutral gray,
// lifted in the dark so a bridge does not look dirty next to the steel.
constexpr Metal GOLD = {{0.11f, 0.020f, 0.008f}, {0.96f, 0.74f, 0.18f}, {1.0f, 0.96f, 0.68f}};
constexpr Metal SATIN = {{0.26f, 0.15f, 0.045f}, {0.76f, 0.56f, 0.22f}, {0.90f, 0.76f, 0.42f}};
constexpr Metal BRASS = {{0.11f, 0.085f, 0.030f}, {0.64f, 0.50f, 0.20f}, {0.86f, 0.74f, 0.42f}};
constexpr Metal STEEL = {{0.040f, 0.055f, 0.095f}, {0.46f, 0.55f, 0.70f}, {0.80f, 0.90f, 1.0f}};
// The dark end stays a light gray: stripe normals point into the black cards,
// and a dark nickel reads as a dirty bridge beside the blue steel.
constexpr Metal NICKEL = {{0.34f, 0.35f, 0.37f}, {0.82f, 0.84f, 0.87f}, {0.96f, 0.98f, 1.0f}};

// 4x4 Bayer, baked into the RGB565 pictures. A step of that format is wide
// enough to band across the case and the lid; the threshold moves each texel
// by less than one step, so a soft edge in the studio stays soft.
constexpr int BAYER4[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};

uint16_t packDither(float r, float g, float b, int x, int y) {
  const float t = ((float)BAYER4[((y & 3) << 2) | (x & 3)] + 0.5f) * (1.0f / 16.0f) - 0.5f;
  return g2::packRgb565Swapped(clamp01(r + t * (1.0f / 31.0f)), clamp01(g + t * (1.0f / 63.0f)),
                               clamp01(b + t * (1.0f / 31.0f)));
}

uint16_t packDither(const vec3f &c, int x, int y) { return packDither(c.x, c.y, c.z, x, y); }

inline vec3f shade(const Metal &m, float v) {
  if (v <= CLOTH) return g3::lerp(m.dark, m.cloth, v / CLOTH);
  return g3::lerp(m.cloth, m.lamp, (v - CLOTH) / (1 - CLOTH));
}

uint16_t *picture(Pool &pool, int w, int h) { return pool.take<uint16_t>((size_t)w * (size_t)h); }

}  // namespace

bool Materials::init(Pool &pool) {
  constexpr g2::PixelFormat FORMAT = g2::PixelFormat::RGB565_SWAPPED;

  // The studio in each metal's color, and what the glass mirrors of it
  // (0 the gold and 5 its satin finish, with the finer rows; 1 to 3 the
  // other metals; 4 the glass)
  uint16_t *maps[6];
  for (int k = 0; k < 6; k++) maps[k] = picture(pool, ENV_W, k == 0 || k == 5 ? ENV_H_FINE : ENV_H);
  if (pool.failed()) return false;
  const Metal *const metals[4] = {&GOLD, &BRASS, &STEEL, &NICKEL};
  for (int j = 0; j < ENV_H; j++) {
    for (int i = 0; i < ENV_W; i++) {
      const vec3f d = g3::envMapDir(((float)i + 0.5f) / ENV_W, ((float)j + 0.5f) / ENV_H);
      const float v = studio(d), w = glare(d);
      for (int k = 1; k < 4; k++) maps[k][j * ENV_W + i] = packDither(shade(*metals[k], v), i, j);
      // Cool and short, so the streak does not paint the hands white
      maps[4][j * ENV_W + i] = packDither(w * 0.55f, w * 0.72f, w * 0.85f, i, j);
    }
  }
  for (int j = 0; j < ENV_H_FINE; j++) {
    for (int i = 0; i < ENV_W; i++) {
      const vec3f d = g3::envMapDir(((float)i + 0.5f) / ENV_W, ((float)j + 0.5f) / ENV_H_FINE);
      maps[0][j * ENV_W + i] = packDither(shade(GOLD, studio(d)), i, j);
      // Satin: the middle of its own ramp, never the case's black or its lamp.
      // The engraving is a small change of normal, and it shows in that slope.
      maps[5][j * ENV_W + i] = packDither(shade(SATIN, lerp(0.34f, 0.74f, studioSoft(d))), i, j);
    }
  }
  satinMap_ = g2::makeTexture(FORMAT, ENV_W, ENV_H_FINE, maps[5]);
  goldMap_ = g2::makeTexture(FORMAT, ENV_W, ENV_H_FINE, maps[0]);
  brassMap_ = g2::makeTexture(FORMAT, ENV_W, ENV_H, maps[1]);
  steelMap_ = g2::makeTexture(FORMAT, ENV_W, ENV_H, maps[2]);
  nickelMap_ = g2::makeTexture(FORMAT, ENV_W, ENV_H, maps[3]);
  glassMap_ = g2::makeTexture(FORMAT, ENV_W, ENV_H, maps[4]);

  // The pictures that Graphics2D draws (dial.cpp)
  auto surface = [&](int w, int h) { return g2::makeSurface(FORMAT, w, h, picture(pool, w, h)); };
  const g2::Surface far = surface(512, 16), mid = surface(1024, 32);
  const g2::Surface near[2] = {surface(1024, 64), surface(1024, 64)};
  const g2::Surface plateTile[PLATE_SIZES] = {surface(32, 32), surface(64, 64), surface(128, 128)};
  const g2::Surface rosette = surface(128, 128);
  if (pool.failed()) return false;
  dial::paintRing(far, 0, TAU);
  dial::paintRing(mid, 0, TAU);
  dial::paintRing(near[0], 0, PI);
  dial::paintRing(near[1], PI, TAU);
  for (int i = 0; i < PLATE_SIZES; i++) {
    dial::paintPlate(plateTile[i]);
    plate_[i] = plateTile[i].asTexture();
  }
  dial::paintMedallion(rosette);
  dialFar_ = far.asTexture();
  dialMid_ = mid.asTexture();
  dialNear_[0] = near[0].asTexture();
  dialNear_[1] = near[1].asTexture();
  medallion_ = rosette.asTexture();

  // A mirror: the picture as it is. (The material's own color is white under
  // the white light all around, and nothing of the lamp's: the renderer then
  // copies the picture's pixels.)
  constexpr colorf NONE = {0, 0, 0, 1}, WHITE = {1, 1, 1, 1};
  constexpr uint32_t MIRROR = g3::MaterialFlags::TEXTURE | g3::MaterialFlags::ENV_MAP;
  auto mirror = [&](const g2::Texture &map) {
    return g3::Material{NONE, WHITE, &map, g3::BlendMode::NONE, 0, 0, 0, MIRROR};
  };
  auto shown = [&](const g2::Texture &tex) {
    return g3::Material{NONE, WHITE, &tex, g3::BlendMode::NONE, 0, 0, 0, g3::MaterialFlags::TEXTURE};
  };
  gold = mirror(goldMap_);
  satin = mirror(satinMap_);
  brass = mirror(brassMap_);
  steel = mirror(steelMap_);
  nickel = mirror(nickelMap_);
  // Less of the streak is added, so the hands stay blue under the dome
  glass = {{0, 0, 0, 0.40f}, WHITE, &glassMap_, g3::BlendMode::ADD, 0, 0, 0, MIRROR};
  dialFar = shown(dialFar_);
  dialMid = shown(dialMid_);
  dialNear[0] = shown(dialNear_[0]);
  dialNear[1] = shown(dialNear_[1]);
  for (int i = 0; i < PLATE_SIZES; i++) plate[i] = shown(plate_[i]);
  medallion = shown(medallion_);
  // The lamp's share is the diffuse term, the rest is ambient. The ambient is
  // most of the paint: a face turned from the lamp (the back of a hand, the
  // side of a jewel) would otherwise drop to a dark fraction of its vertex
  // color, and the blued steel and the rubies sank into the plate. The sum
  // of the two stays near 1, so a face toward the lamp is not blown white.
  paint = {{0.40f, 0.42f, 0.48f, 1}, {0.64f, 0.64f, 0.68f, 1}, nullptr, g3::BlendMode::NONE, 0, 0, 0,
           g3::MaterialFlags::VERTEX_COLOR};
  line = {WHITE, WHITE, nullptr, g3::BlendMode::NONE, 0, 0, 0, g3::MaterialFlags::VERTEX_COLOR};
  return true;
}

void Materials::setLights(g3::Graphics3D &g3d) {
  // The lamp travels away from KEY_LAMP (up, and to the left of the camera).
  // White on purpose: a mirror's ambient is white and its diffuse is 0, so
  // this light is what copies the studio pictures unchanged. The parallel
  // lamp reaches only the paint.
  g3d.enableParallelLight(vec3f{-KEY_LAMP.x, -KEY_LAMP.y, -KEY_LAMP.z}, {1, 1, 1, 1});
  g3d.enableEnvironmentLight({1, 1, 1, 1});
}

}  // namespace watch
