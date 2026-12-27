#ifndef WATCH_PARTS_HPP
#define WATCH_PARTS_HPP

// The meshes of the watch, built once at start-up (parts.cpp).
//
// The watch is only ever seen from the dial side, so no part has an
// underside. Parts that turn are built around their own arbor as they stand
// with the arbor at angle 0, and drawn turned (scene.cpp).
//
// A mesh has one material (materials.hpp). A polished part is a mirror of
// the studio: its top is turned on a lathe (MeshBuilder::setLean()), so it
// shows a ring of the studio and not one spot of it. What is too small to
// mirror anything (teeth, screws, jewels) is painted: lit by the renderer's
// lamp, in the colors of its vertices. So a wheel is two meshes, its
// polished body and its painted teeth.
//
// The movement exists at three levels of detail, since most of what it is
// made of is finer than a pixel when the whole watch is on the screen: far
// (lower train wheels without teeth; barrel and winding work keep their teeth
// and metallic rims), middle (every tooth a triangle) and near (with the
// sides, the leaves of the pinions and the slots of the screws).

#include "dial.hpp"
#include "geom.hpp"
#include "movement.hpp"

namespace watch {

// Sizes and places of the case that drawing needs too
namespace dim {
constexpr float CASE_RADIUS = 1.0f;
constexpr float BEZEL_RADIUS = 0.875f;   // where the crystal sits
constexpr float PLATE_RADIUS = 0.862f;   // of the room inside the case
constexpr float DIAL_INNER = dial::INNER;  // of the chapter ring, around the open movement
constexpr float DIAL_OUTER = dial::OUTER;  // its edge, under the bezel
// The hinge of the lid: a line along Z at 9 o'clock
constexpr float HINGE_X = -0.985f, HINGE_Y = 0.195f;
// The pendant at 12 o'clock: the crown turns around a line along Z
constexpr float PENDANT_Y = 0.03f;
constexpr float CROWN_Z = -1.115f;       // where the crown meets the pendant
constexpr float CROWN_PUSH = 0.022f;     // how far it goes in
constexpr float BOW_Z = -1.20f;          // the middle of the bow
// The stem ends in the pinion that turns the crown wheel
constexpr float STEM_Y = 0.105f, PINION_Z = -0.625f;
// The medallion in the middle of the lid's inside
constexpr float MEDALLION_RADIUS = 0.76f;
// Repeats of the main plate's finish per unit
constexpr float PLATE_TILES = 3.0f;
}  // namespace dim

enum Detail : int { DETAIL_FAR, DETAIL_MID, DETAIL_NEAR, DETAIL_COUNT };

// The movement at one level of detail, in the order it is drawn: from the
// plate up. The watch is only ever seen from the dial side, where a part
// that lies higher is in front of one that lies lower wherever the two
// overlap; so the renderer is given the parts in that order and need not
// sort them by depth (Scene::build()). A wheel is up to three meshes for
// that: what lies under its body (its teeth, a hair lower), the body, and
// what lies on it (a screw; at the middle level of detail its spokes and
// hub too, which are painted there and only the rim is polished).
//
// Painted unless said otherwise; the meshes of what turns are built around
// their own arbors.
struct Works {
  Mesh barrelUnder, barrel;     // the floor under the spring, the teeth, the spring's hook; the body (brass)
  Mesh arbor;                   // the barrel's arbor with its hook: turns with the ratchet wheel
  // The first level of wheels
  Mesh centerPinion;
  Mesh escapeUnder, escape, escapeOver;  // (steel)
  Mesh fork;
  Mesh roller;                  // under the balance, with the impulse jewel
  // The second
  Mesh thirdUnder, third, thirdOver;     // (brass)
  Mesh fourthPinion;
  // The third
  Mesh centerUnder, center, centerOver;  // (brass)
  Mesh fourthUnder, fourth, fourthOver;  // (brass)
  Mesh thirdPinion, escapePinion;
  Mesh balanceUnder, balance;   // the screws around the rim; the rim with its arms (gold)
  // The bridges of the train and of the barrel: their sides, their tops in
  // Geneva stripes (nickel), their screws and jewels
  Mesh bridgeSides, bridges, bridgeFittings;
  Mesh collet;                  // on the balance staff, over the balance spring
  // The winding work, on the barrel bridge
  Mesh stem;                    // the stem's pinion (around Y)
  Mesh ratchetUnder, ratchet, ratchetOver;           // (steel)
  Mesh crownWheelUnder, crownWheel, crownWheelOver;  // (steel)
  Mesh click;
  // The balance cock, over the balance and its spring, with the regulator
  Mesh cockSides, cock, cockFittings;

  int triangles() const;
};

struct Parts {
  // In the coordinates of the watch
  Mesh caseBand;   // gold: the band and the bezel
  Mesh fittings;   // gold: the pendant and the hinge
  Mesh bow;        // gold
  Mesh lid;        // gold: its outside, closed; it turns around the hinge
  Mesh lidInside;  // gold: the dish that the open lid shows
  Mesh medallion;  // a picture: the engine turning in the middle of that dish
  Mesh crystal;    // the glass
  // The chapter ring, for its three pictures (dial.hpp, materials.hpp): the
  // whole ring coarsely and finely, and finer still in two halves
  // The chapter ring for each of its pictures (dial.hpp): the far one, the
  // middle one, and the two halves of the near one, those once in fewer
  // steps, for where the movement is at its middle level of detail (a large
  // screen shows the near picture from there already)
  Mesh dialFar, dialMid, dialNear[2], dialNearCoarse[2];
  Mesh plate;      // a picture: the main plate, under the dial too
  // Around their own arbors
  Mesh crown;      // gold (around Y, from where it meets the pendant)
  // Painted. Each hand comes with what holds it: the hour hand with the
  // post it turns on, the minute hand with the cap over both, the seconds
  // hand with its post and cap.
  Mesh hourHand, minuteHand, secondsHand;
  Works works[DETAIL_COUNT];

  // The click: the way from its pivot to its tip at rest, and which way it
  // lifts (+1: clockwise)
  float clickAngle = 0, clickLift = 1;

  // False when the pool is too small
  bool build(Pool &pool);
  // Triangles of all the meshes that a picture at `detail` is made of
  int triangles(int detail) const;
};

}  // namespace watch

#endif
