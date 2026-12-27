#ifndef WATCH_MATERIALS_HPP
#define WATCH_MATERIALS_HPP

// The looks of the watch's parts, all of them the renderer's own: there is
// no shader in the watch. Three kinds:
//
// - Mirrors (the case, the wheels, the bridges): the renderer's environment
//   mapping, with pictures of a photographer's studio computed at start-up,
//   one for each metal and already in the metal's color. The material adds
//   no color of its own, so the renderer copies the picture's pixels as they
//   are. RGB565 cannot hold the studio's smooth ramps, so each texel is
//   ordered-dithered once at start-up; the pictures stay the same size.
//   What gives a part its finish is its mesh: the normals of a turned
//   wheel lean as those of a cone, those of a striped bridge across each
//   stripe (parts.cpp).
// - Pictures (the dial, the main plate, the medallion in the lid): drawn
//   once at start-up with Graphics2D (dial.cpp), copied likewise.
// - Paint (teeth, screws, jewels, hands): the color of the vertices, lit by
//   the renderer's lamp.

#include "common.hpp"
#include "pool.hpp"

namespace watch {

class Materials {
 public:
  // The pictures are made in `pool`; false when it is too small
  bool init(Pool &pool);

  // Once per frame, right after lookAt(): the renderer's lights
  static void setLights(g3::Graphics3D &g3d);

  g3::Material gold;    // mirrors: the case, the lid, the crown, the balance
  g3::Material satin;   // gold with a satin finish: the inside of the lid
  g3::Material brass;   // the wheels of the train, the barrel
  g3::Material steel;   // the winding wheels, the escape wheel
  g3::Material nickel;  // the bridges
  g3::Material glass;   // the crystal: adds the lamp it mirrors
  g3::Material paint;   // the colors of the vertices, lit
  g3::Material line;    // for lines: the colors of the vertices
  // Pictures. The dial exists in three sizes (dial.hpp); the last is in two
  // halves.
  g3::Material dialFar, dialMid, dialNear[2];
  // The main plate's finish, a tile that repeats, in three sizes: the one
  // whose pixels are nearest to those of the screen is drawn (scene.hpp)
  static constexpr int PLATE_SIZES = 3;
  g3::Material plate[PLATE_SIZES];
  g3::Material medallion;

 private:
  // The studio's pictures: 128x64, and twice as many rows for the gold of
  // the case and the lid, whose large round faces show the rows of a
  // picture as bands (a row is the least step from one shade to the next)
  static constexpr int ENV_W = 128, ENV_H = 64, ENV_H_FINE = 128;
  g2::Texture goldMap_ = {}, satinMap_ = {}, brassMap_ = {}, steelMap_ = {}, nickelMap_ = {}, glassMap_ = {};
  g2::Texture dialFar_ = {}, dialMid_ = {}, dialNear_[2] = {}, plate_[PLATE_SIZES] = {}, medallion_ = {};
};

}  // namespace watch

#endif
