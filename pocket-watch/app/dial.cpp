#include "dial.hpp"

#include "shapoco/gfx2d/fonts.hpp"

namespace watch {
namespace dial {

namespace {

// A numeral is made of bars from its top to its foot, each upright or
// leaning, and two thin bars that close it at its top and its foot. Its
// width is measured along the circle through the middle of its height.
constexpr float H = NUMERAL_HEIGHT;
constexpr float GAP = H * 0.11f, SERIF = H * 0.07f, THICK = H * 0.19f, THIN = H * 0.095f;
constexpr float I_WIDTH = H * 0.20f, VX_WIDTH = H * 0.56f;
constexpr float MIDDLE_RADIUS = NUMERAL_TOP - H * 0.5f;
// XII and its mark are red, as on many a railway watch. (As dark as the ink
// in green, the channel that the eye reads the shape by.)
constexpr g2::Color CRIMSON = 0xFFB0121E;
// The enamel where the ring is highest, and the light on the edge of the ink:
// the ink lies a little deeper than the enamel, and its edge away from the
// lamp, which is up and to the left, catches the light
constexpr g2::Color ENAMEL_TOP = 0xFFFBF6E9, INK_EDGE = 0xFFFFFFFA;
constexpr float RELIEF = 0.0035f;
const char *const NUMERALS[12] = {"XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"};

inline g2::Color mix(g2::Color a, g2::Color b, float t) {
  auto channel = [&](int shift) {
    const float x = (float)((a >> shift) & 0xFF), y = (float)((b >> shift) & 0xFF);
    return (g2::Color)(x + (y - x) * t + 0.5f) << shift;
  };
  return 0xFF000000u | channel(16) | channel(8) | channel(0);
}

}  // namespace

void paintRing(const g2::Surface &picture, float from, float to) {
  const int w = picture.width, h = picture.height;
  g2::Graphics2D g(picture);
  g.setAntialias(true);

  // The enamel: lightest along its middle and darker towards both edges, as a
  // ring that is domed
  for (int y = 0; y < h; y++) {
    const float t = std::fabs(((float)y + 0.5f) / (float)h * 2 - 1);
    g.fillRect(0, y, w, 1, t < 0.6f ? mix(ENAMEL_TOP, ENAMEL, ease(0, 0.6f, t)) : mix(ENAMEL, ENAMEL_EDGE, ease(0.6f, 1, t)));
  }

  const float perRadian = (float)w / (to - from);
  auto row = [&](float radius) { return rowOf(radius, h); };
  // The color of what is being drawn, and how far it is moved, in pixels
  g2::Color color = INK;
  vec2f shift = {0, 0};
  // A bar between two radii, `width` wide (measured at `atRadius`) around `angle`
  auto bar = [&](float angle, float width, float atRadius, float outer, float inner) {
    const float x = (angle - from) * perRadian, half = width / atRadius * perRadian * 0.5f;
    g.fillRect(g2::RectF{x - half + shift.x, row(outer) + shift.y, half * 2, row(inner) - row(outer)}, color);
  };

  // The circles
  for (float radius : CIRCLES) {
    g.fillRect(g2::RectF{0, row(radius + CIRCLE_WIDTH * 0.5f), (float)w, row(radius - CIRCLE_WIDTH * 0.5f) -
                                                                             row(radius + CIRCLE_WIDTH * 0.5f)},
               INK);
  }
  // What stands around the dial, in every turn of it that the picture shows
  // a part of: the part of XII to the left of 12 o'clock is at the right end
  // of a picture of the whole ring
  for (int turn = -1; turn <= 1; turn++) {
    const float base = TAU * (float)turn;
    // The marks of the minutes, wider at every fifth
    for (int m = 0; m < 60; m++) {
      const float a = base + TAU * (float)m / 60;
      if (a < from - 0.1f || a > to + 0.1f) continue;
      color = m == 0 ? CRIMSON : INK;
      bar(a, m % 5 == 0 ? FIVE_MARK_WIDTH : MARK_WIDTH, (TRACK_FROM + TRACK_TO) * 0.5f, TRACK_TO, TRACK_FROM);
    }
    // The numerals
    for (int i = 0; i < 12; i++) {
      const float middle = base + TAU * (float)i / 12;
      if (middle < from - 0.4f || middle > to + 0.4f) continue;
      float width = -GAP;
      for (const char *p = NUMERALS[i]; *p; p++) width += (*p == 'I' ? I_WIDTH : VX_WIDTH) + GAP;
      // A stroke from `top` (across, at the top of the numeral) to `foot`
      auto stroke = [&](float top, float foot, float thickness) {
        const float xt = (middle + top / MIDDLE_RADIUS - from) * perRadian + shift.x;
        const float xf = (middle + foot / MIDDLE_RADIUS - from) * perRadian + shift.x;
        const float half = thickness / MIDDLE_RADIUS * perRadian * 0.5f;
        const float y0 = row(NUMERAL_TOP) + shift.y, y1 = row(NUMERAL_TOP - H) + shift.y;
        const vec2f quad[4] = {{xt - half, y0}, {xt + half, y0}, {xf + half, y1}, {xf - half, y1}};
        g.fillPolygon(quad, 4, color);
      };
      // The light on its edges, then the numeral itself over it. (The lamp
      // stays where it is, so around the dial the light moves from one side
      // of the strokes to the other.)
      for (int pass = 0; pass < 2; pass++) {
        const bool inked = pass == 1;
        color = !inked ? INK_EDGE : i == 0 ? CRIMSON : INK;
        const float along = (std::cos(middle) + std::sin(middle)) * RELIEF * 0.707f;
        const float outward = (std::sin(middle) - std::cos(middle)) * RELIEF * 0.707f;
        shift = inked ? vec2f{0, 0} : vec2f{along / MIDDLE_RADIUS * perRadian, -outward / (OUTER - INNER) * (float)h};
        float x = -width * 0.5f;
        for (const char *p = NUMERALS[i]; *p; p++) {
          const float cw = *p == 'I' ? I_WIDTH : VX_WIDTH;
          if (*p == 'I') {
            stroke(x + cw * 0.5f, x + cw * 0.5f, THICK);
          } else if (*p == 'V') {
            stroke(x + THICK * 0.5f, x + cw * 0.5f, THICK);
            stroke(x + cw - THIN * 0.5f, x + cw * 0.5f, THIN);
          } else {  // X
            stroke(x + THICK * 0.5f, x + cw - THICK * 0.5f, THICK);
            stroke(x + cw - THIN * 0.5f, x + THIN * 0.5f, THIN);
          }
          x += cw + GAP;
        }
        // The bars that close it
        bar(middle, width + SERIF * 2, MIDDLE_RADIUS, NUMERAL_TOP + SERIF * 0.5f, NUMERAL_TOP - SERIF * 0.5f);
        bar(middle, width + SERIF * 2, MIDDLE_RADIUS, NUMERAL_TOP - H + SERIF * 0.5f, NUMERAL_TOP - H - SERIF * 0.5f);
      }
    }
  }
}

void paintPlate(const g2::Surface &picture) {
  const int n = picture.width;
  g2::Graphics2D g(picture);
  g.setAntialias(true);
  // (dark and without a color of its own, so that the brass, the blued steel
  // and the rubies over it stand out)
  constexpr g2::Color DARK = 0xFF17171A, BASE = 0xFF333235, LIGHT = 0xFF66646A;
  g.clear(BASE);
  // Rows of ground spots, each over the one before it and over the row
  // before its own, every other row half a spot along. The rows and spots
  // beyond the edges are those of the opposite edges, so that the tile
  // repeats.
  constexpr int SPOTS = 4;
  const float pitch = (float)n / SPOTS, radius = pitch * 0.66f;
  const float edge = std::fmax(1.0f, radius * 0.09f);  // the shadow around a spot
  for (int j = -1; j <= SPOTS; j++) {
    for (int i = -1; i <= SPOTS; i++) {
      const vec2f c = {((float)i + ((j & 1) ? 0.5f : 0.0f)) * pitch + pitch * 0.25f, (float)j * pitch + pitch * 0.25f};
      g.fillCircle(c, radius, DARK);
      g.fillCircle(c, radius - edge, BASE);
      // (the grinding leaves two bright fans opposite each other, the one
      // towards the lamp the brighter; each fades out to its sides)
      constexpr int STEPS = 4;
      for (int k = 0; k < STEPS; k++) {
        const float half = 0.72f * (1 - (float)k / STEPS), t = (float)(k + 1) / STEPS;
        g.fillCircleSector(c, radius - edge, -2.2f - half, -2.2f + half, mix(BASE, LIGHT, t));
        g.fillCircleSector(c, radius - edge, 0.94f - half, 0.94f + half, mix(BASE, LIGHT, t * 0.5f));
      }
      g.fillCircle(c, radius * 0.18f, BASE);
    }
  }
}

namespace {

// Official ShapoGFX wordmark from shapo-gfx/docs/image/ogp.png (MIT License,
// Copyright (c) 2026 Shapoco). Upper wordmark bbox (x=171..628, y=170..252)
// area-averaged to 92x17 and packed as 4-bit coverage (2 px/byte, high nibble first).
constexpr int LOGO_W = 92, LOGO_H = 17;
constexpr uint8_t LOGO_MASK[(LOGO_W / 2) * LOGO_H] = {
    0x00, 0x28, 0xBD, 0xDD, 0xDD, 0x53, 0xDD, 0xD2, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x8C, 0xDD, 0xDD, 0xD4, 0x6D, 0xDD, 0xDD, 0xDD, 0xDD, 0xDD, 0x70, 0x00, 0x00, 0x1C, 0xDD, 0xD8,
    0x07, 0xFF, 0xFF, 0xFF, 0xFF, 0x63, 0xFF, 0xF3, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x8F, 0xFF, 0xFF, 0xFF, 0xF4, 0x6F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF5, 0x00, 0x01, 0xCF, 0xFF, 0xC1,
    0x6F, 0xFF, 0xFD, 0xDD, 0xDD, 0x53, 0xFF, 0xF3, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0A, 0xFF, 0xFF, 0xDD, 0xDD, 0xD4, 0x6F, 0xFF, 0xDD, 0xDD, 0xDD, 0xFF, 0xFE, 0x30, 0x09, 0xFF, 0xFD, 0x10,
    0xCF, 0xFF, 0x70, 0x00, 0x00, 0x03, 0xFF, 0xF3, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5F, 0xFF, 0xA2, 0x00, 0x00, 0x00, 0x6F, 0xFF, 0x20, 0x00, 0x00, 0x9F, 0xFF, 0xD2, 0x8F, 0xFF, 0xE2, 0x00,
    0xEF, 0xFF, 0x30, 0x00, 0x00, 0x03, 0xFF, 0xFA, 0xA9, 0x40, 0x00, 0x00, 0x27, 0xA9, 0x7A, 0xAA, 0x34, 0xAA, 0xA6, 0x9A, 0x72, 0x00, 0x00, 0x03, 0x8A, 0x96, 0x10, 0x00, 0xDF, 0xFC, 0x00, 0x00, 0x00, 0x00, 0x6F, 0xFF, 0x20, 0x00, 0x00, 0x0B, 0xFF, 0xFD, 0xFF, 0xFF, 0x40, 0x00,
    0xBF, 0xFF, 0xC5, 0x41, 0x00, 0x03, 0xFF, 0xFF, 0xFF, 0xFB, 0x10, 0x05, 0xEF, 0xFF, 0xFF, 0xFF, 0x45, 0xFF, 0xFF, 0xFF, 0xFE, 0x50, 0x00, 0x8F, 0xFF, 0xFF, 0xD3, 0x03, 0xFF, 0xF5, 0x01, 0x55, 0x55, 0x52, 0x6F, 0xFF, 0x65, 0x55, 0x55, 0x11, 0xDF, 0xFF, 0xFF, 0xF6, 0x00, 0x00,
    0x3E, 0xFF, 0xFF, 0xFF, 0xA2, 0x03, 0xFF, 0xFF, 0xFF, 0xFF, 0xA0, 0x3E, 0xFF, 0xFF, 0xFF, 0xFF, 0x45, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0x08, 0xFF, 0xFF, 0xFF, 0xFE, 0x25, 0xFF, 0xF1, 0x04, 0xFF, 0xFF, 0xF4, 0x6F, 0xFF, 0xFF, 0xFF, 0xFF, 0x30, 0x2E, 0xFF, 0xFF, 0x80, 0x00, 0x00,
    0x03, 0xCF, 0xFF, 0xFF, 0xFE, 0x33, 0xFF, 0xF6, 0x3A, 0xFF, 0xF2, 0xAF, 0xFE, 0x53, 0xCF, 0xFF, 0x45, 0xFF, 0xFC, 0x35, 0xEF, 0xFA, 0x1F, 0xFF, 0xB3, 0x5F, 0xFF, 0x95, 0xFF, 0xF1, 0x04, 0xFF, 0xFF, 0xF4, 0x6F, 0xFF, 0xFF, 0xFF, 0xFF, 0x30, 0x1D, 0xFF, 0xFF, 0x60, 0x00, 0x00,
    0x00, 0x03, 0x67, 0xCF, 0xFF, 0xB3, 0xFF, 0xF3, 0x02, 0xFF, 0xF5, 0xEF, 0xF9, 0x00, 0x4F, 0xFF, 0x45, 0xFF, 0xF4, 0x00, 0x8F, 0xFE, 0x5F, 0xFF, 0x30, 0x09, 0xFF, 0xD3, 0xFF, 0xF4, 0x02, 0x89, 0xFF, 0xF4, 0x6F, 0xFF, 0x98, 0x88, 0x88, 0x20, 0xBF, 0xFF, 0xFF, 0xF4, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x2F, 0xFF, 0xF4, 0xFF, 0xF3, 0x02, 0xFF, 0xF5, 0xEF, 0xF8, 0x00, 0x3F, 0xFF, 0x45, 0xFF, 0xF3, 0x00, 0x7F, 0xFF, 0x6F, 0xFF, 0x10, 0x08, 0xFF, 0xD1, 0xEF, 0xFB, 0x00, 0x02, 0xFF, 0xF4, 0x6F, 0xFF, 0x20, 0x00, 0x00, 0x09, 0xFF, 0xFE, 0xFF, 0xFE, 0x30, 0x00,
    0x00, 0x00, 0x00, 0x4F, 0xFF, 0xE3, 0xFF, 0xF3, 0x02, 0xFF, 0xF4, 0xCF, 0xFD, 0x10, 0x8F, 0xFF, 0x45, 0xFF, 0xF8, 0x01, 0xCF, 0xFC, 0x3F, 0xFF, 0x70, 0x1D, 0xFF, 0xB0, 0x7F, 0xFF, 0x80, 0x02, 0xFF, 0xF4, 0x6F, 0xFF, 0x20, 0x00, 0x00, 0x7F, 0xFF, 0xE3, 0x9F, 0xFF, 0xD1, 0x00,
    0xBB, 0xBB, 0xBB, 0xEF, 0xFF, 0x93, 0xFF, 0xF3, 0x02, 0xFF, 0xF4, 0x6F, 0xFF, 0xDC, 0xFF, 0xFF, 0x45, 0xFF, 0xFF, 0xCD, 0xFF, 0xF6, 0x0B, 0xFF, 0xFC, 0xEF, 0xFF, 0x40, 0x0B, 0xFF, 0xFD, 0xBC, 0xFF, 0xF4, 0x6F, 0xFF, 0x20, 0x00, 0x05, 0xFF, 0xFF, 0x50, 0x0B, 0xFF, 0xFC, 0x10,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFB, 0x13, 0xFF, 0xF3, 0x02, 0xFF, 0xF4, 0x09, 0xFF, 0xFF, 0xFF, 0xFF, 0x45, 0xFF, 0xFF, 0xFF, 0xFF, 0xA0, 0x02, 0xDF, 0xFF, 0xFF, 0xF8, 0x00, 0x01, 0xBF, 0xFF, 0xFF, 0xFF, 0xF4, 0x6F, 0xFF, 0x20, 0x00, 0x3E, 0xFF, 0xF7, 0x00, 0x01, 0xDF, 0xFF, 0xA0,
    0xEE, 0xEE, 0xEE, 0xEB, 0x60, 0x03, 0xEE, 0xE3, 0x02, 0xEE, 0xE4, 0x00, 0x6C, 0xEE, 0xCE, 0xEE, 0x45, 0xFF, 0xFB, 0xEE, 0xD6, 0x00, 0x00, 0x18, 0xDE, 0xEB, 0x50, 0x00, 0x00, 0x05, 0xBE, 0xEE, 0xEE, 0xE4, 0x6E, 0xEE, 0x20, 0x02, 0xDE, 0xEE, 0x90, 0x00, 0x00, 0x2E, 0xEE, 0xE7,
    0x11, 0x11, 0x11, 0x00, 0x00, 0x00, 0x11, 0x10, 0x00, 0x11, 0x10, 0x00, 0x00, 0x10, 0x01, 0x11, 0x05, 0xFF, 0xF1, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x11, 0x10, 0x01, 0x11, 0x00, 0x00, 0x11, 0x11, 0x00, 0x00, 0x00, 0x01, 0x11, 0x11,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0xFF, 0xF1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0xDD, 0xD1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

inline uint8_t logoAlpha(int x, int y) {
  const uint8_t byte = LOGO_MASK[y * (LOGO_W / 2) + (x >> 1)];
  return (x & 1) ? (byte & 0x0F) : (byte >> 4);
}

}  // namespace

void paintMedallion(const g2::Surface &picture) {
  const int n = picture.width;
  g2::Graphics2D g(picture);
  g.setAntialias(true);
  constexpr g2::Color RIM = 0xFF8A6420, FIELD = 0xFFD0A147, BRIGHT = 0xFFF6DF9C, CUT = 0xFF7A5618, DEEP = 0xFF3A2206;
  const vec2f c = {(float)n * 0.5f - 0.5f, (float)n * 0.5f - 0.5f};
  const float r = (float)n * 0.5f;
  // A ring around `at`, `width` wide inwards from `outer`, in short pieces
  // that overlap a little: without an arena Graphics2D draws a smooth shape
  // with 24 edges at most, and a ring in one piece would have eight corners
  auto ring = [&](const vec2f &at, float outer, float width, g2::Color color) {
    constexpr int PIECES = 40;
    const float inner = outer - width, lap = 0.3f / outer;
    for (int i = 0; i < PIECES; i++) {
      const float a0 = TAU * (float)i / PIECES - lap, a1 = TAU * (float)(i + 1) / PIECES + lap;
      const vec2f d0 = {std::cos(a0), std::sin(a0)}, d1 = {std::cos(a1), std::sin(a1)};
      const vec2f quad[4] = {at + d0 * inner, at + d0 * outer, at + d1 * outer, at + d1 * inner};
      g.fillPolygon(quad, 4, color);
    }
  };
  g.clear(mix(FIELD, RIM, 0.35f));
  // The field, brighter towards its middle (all border rings stay inside
  // the 12-gon inscribed circle r * cos(15 deg) ~= 0.966 * r)
  constexpr int STEPS = 12;
  for (int i = 0; i < STEPS; i++) {
    g.fillCircle(c, r * 0.90f * (1 - (float)i / STEPS), mix(FIELD, BRIGHT, (float)i / STEPS * 0.8f));
  }
  // The rosette: circles through the middle, all the way round
  constexpr int PETALS = 24;
  for (int i = 0; i < PETALS; i++) {
    const float a = TAU * (float)i / PETALS;
    const vec2f at = {c.x + std::cos(a) * r * 0.42f, c.y + std::sin(a) * r * 0.42f};
    ring(at, r * 0.42f, r * 0.022f, CUT);
  }
  // Its border: kept inside the 12-gon edge so nothing clips at the sides
  ring(c, r * 0.94f, r * 0.032f, BRIGHT);
  ring(c, r * 0.905f, r * 0.024f, CUT);
  ring(c, r * 0.875f, r * 0.018f, BRIGHT);
  // The shield that carries the "Powered by" caption and official logo
  g.fillCircle(c, r * 0.81f, (BRIGHT & 0xFFFFFFu) | 0xC8000000u);
  ring(c, r * 0.82f, r * 0.026f, CUT);

  // Official ShapoGFX logo as engraved relief (4-bit coverage merged into
  // horizontal integer fillRect runs; works regardless of GRAY1 build flags).
  // Mirrored horizontally because the open lid flips the dish inside-out.
  const int logoX0 = (n - LOGO_W) / 2;
  const int logoY0 = (int)std::round(c.y + 0.11f * r - (float)LOGO_H * 0.5f);
  auto paintLogo = [&](int offX, int offY, g2::Color color, bool skipOpaqueBody) {
    const uint32_t rgb = color & 0xFFFFFFu;
    g.setAntialias(false);
    g.resetTransform();
    for (int row = 0; row < LOGO_H; row++) {
      int col = 0;
      while (col < LOGO_W) {
        const uint8_t v = logoAlpha(LOGO_W - 1 - col, row);
        if (v == 0) {
          col++;
          continue;
        }
        if (skipOpaqueBody) {
          // Only draw the light-catching bevel where the main cut isn't solid
          const int bx = col - offX, by = row - offY;
          if (bx >= 0 && bx < LOGO_W && by >= 0 && by < LOGO_H &&
              logoAlpha(LOGO_W - 1 - bx, by) >= 13) {
            col++;
            continue;
          }
        }
        int end = col + 1;
        while (end < LOGO_W && logoAlpha(LOGO_W - 1 - end, row) == v) {
          if (skipOpaqueBody) {
            const int bx = end - offX, by = row - offY;
            if (bx >= 0 && bx < LOGO_W && by >= 0 && by < LOGO_H &&
                logoAlpha(LOGO_W - 1 - bx, by) >= 13) break;
          }
          end++;
        }
        const g2::Color cAlpha = ((g2::Color)(v * 17u) << 24) | rgb;
        g.fillRect(logoX0 + col + offX, logoY0 + row + offY, end - col, 1, cAlpha);
        col = end;
      }
    }
    g.setAntialias(true);
  };
  paintLogo(-1, 1, 0xFFFFF6D0, true);
  paintLogo(0, 0, DEEP, false);

  // The sub-text, `half` the width there is for it and `middle` its height
  // in the picture (both of r), mirrored like the logo above.
  auto engrave = [&](const g2::Font &font, const char *text, float middle, float half, float height) {
    g.setFont(font);
    const g2::TextMetrics m = g.textMetrics(text);
    const float sx = 2 * half * r / (float)m.inkWidth, sy = height * r / (float)m.inkHeight;
    auto put = [&](float dx, float dy, g2::Color color) {
      g.resetTransform();
      g.translate(c.x + 0.5f - dx, c.y + 0.5f + middle * r + dy);
      g.scale(-sx, sy);
      g.translate(-((float)m.inkX + (float)m.inkWidth * 0.5f), -((float)m.inkY + (float)m.inkHeight * 0.5f));
      g.setTextColor(color);
      g.drawString(0, 0, text);
    };
    put(r * 0.016f, r * 0.016f, 0xFFFFF6D0);  // (the edge that catches the light)
    put(0, 0, DEEP);
    g.resetTransform();
  };
  engrave(&g2::ShapoSansP_s12c09a01w02, "Powered by", -0.24f, 0.547f, 0.172f);
}

}  // namespace dial
}  // namespace watch
