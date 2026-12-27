#ifndef WATCH_DIAL_HPP
#define WATCH_DIAL_HPP

// The pictures of the watch that are drawn rather than modelled: the chapter
// ring with its Roman numerals, minute track and fine circles, the finish of
// the main plate, and the engine turning inside the lid. Each is drawn once
// at start-up with Graphics2D into a picture in the screen's pixel format,
// which the renderer then maps onto a few triangles.
//
// The picture of the chapter ring is the ring unrolled: across it the angle
// around the dial (clockwise from 12 o'clock), down it the radius from the
// outer edge to the inner one. In it a minute mark is an upright bar and a
// circle a level one, so both are as sharp as the picture's pixels, and a
// numeral stands on the circle its feet follow, a little wider at its top
// than at its foot, as the numerals of such dials are.

#include "common.hpp"

namespace watch {
namespace dial {

// Sizes of the ring that its picture, its mesh and the tests share, in units
constexpr float OUTER = 0.868f, INNER = 0.66f;                  // its edges
constexpr float NUMERAL_TOP = 0.802f, NUMERAL_HEIGHT = 0.105f;  // the numerals stand on the middle of the dial
constexpr float TRACK_FROM = 0.820f, TRACK_TO = 0.850f;         // the marks of the minutes
constexpr float MARK_WIDTH = 0.008f, FIVE_MARK_WIDTH = 0.017f;
constexpr float CIRCLES[3] = {0.853f, 0.822f, 0.676f};
constexpr float CIRCLE_WIDTH = 0.007f;

constexpr g2::Color ENAMEL = 0xFFF3ECD9, ENAMEL_EDGE = 0xFFDDD3B8, INK = 0xFF17161C;

// The ring from angle `from` to `to` (radians, clockwise from 12 o'clock)
// across the whole of `picture`, the outer edge at its top
void paintRing(const g2::Surface &picture, float from, float to);

// Where a place on the dial is in a picture `width` by `height` of the ring
// from `from` to `to`
inline float columnOf(float angle, float from, float to, int width) {
  return (angle - from) / (to - from) * (float)width;
}
inline float rowOf(float radius, int height) { return (OUTER - radius) / (OUTER - INNER) * (float)height; }

// The finish of the main plate (perlage: overlapping ground spots), a tile
// that repeats in both directions
void paintPlate(const g2::Surface &picture);

// The engine turning in the middle of the lid's inside: a rosette of
// circles, the middle of the picture its middle, and over it the words cut
// into the lid. They are mirrored in the picture, as the open lid shows its
// inside turned over.
void paintMedallion(const g2::Surface &picture);

}  // namespace dial
}  // namespace watch

#endif
