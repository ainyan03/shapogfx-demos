#ifndef WATCH_MOVEMENT_HPP
#define WATCH_MOVEMENT_HPP

// The movement of the watch: where its arbors stand, how many teeth its
// wheels have, and how everything turns. Arithmetic only, no drawing, so that
// it can be checked without a picture (test/).
//
// A key-less, stem-wound movement with a Swiss lever escapement:
//
//   mainspring barrel -> center wheel (minute hand) -> third wheel ->
//   fourth wheel (seconds hand) -> escape wheel -> pallet fork -> balance
//
//   crown -> winding pinion -> crown wheel -> ratchet wheel on the barrel
//   arbor, held by the click
//
// The mainspring is what lies between the two: its inner end is hooked to
// the barrel's arbor, which the ratchet turns, and its outer end to the wall
// of the barrel, which drives the train. How far it is wound is therefore
// not a number of its own but the turns the arbor is ahead of the barrel:
// winding turns the arbor, running turns the barrel after it, and both go
// the same way round (counter-clockwise from the dial side).
//
// The train does not turn evenly: the balance swings at 2 Hz and lets the
// escape wheel go half a tooth at each pass through its middle, so the whole
// train, and the seconds hand with it, moves in four small jumps a second.
//
// Angles are in radians, clockwise as seen from the dial side.

#include "common.hpp"

namespace watch {

// ---------------------------------------------------------------------------
// Heights above the top of the main plate. The watch is only ever seen from
// the dial side, so what matters is what lies over what.
namespace level {
constexpr float PLATE = 0.0f;
// Three levels of wheels: wheels that would touch in the plane are on
// different ones
constexpr float L1_LO = 0.018f, L1_HI = 0.036f;  // barrel teeth, center pinion, escape wheel, fork, roller
constexpr float L2_LO = 0.048f, L2_HI = 0.064f;  // third wheel, fourth pinion
constexpr float L3_LO = 0.076f, L3_HI = 0.092f;  // center wheel, third pinion, fourth wheel, escape pinion
constexpr float BARREL_TOP = 0.070f;             // the open drum of the barrel
constexpr float BARREL_FLOOR = 0.024f, SPRING_TOP = 0.060f;  // the mainspring's band stands between them
constexpr float BALANCE_LO = 0.100f, BALANCE_HI = 0.118f;  // the rim of the balance, over the wheels
constexpr float HAIRSPRING = 0.128f;
constexpr float BRIDGE_LO = 0.104f, BRIDGE_HI = 0.122f;  // the bridges of the train
constexpr float WINDING_LO = 0.124f, WINDING_HI = 0.140f;  // ratchet and crown wheel, on the barrel bridge
constexpr float COCK_LO = 0.140f, COCK_HI = 0.158f;      // the balance cock
constexpr float DIAL_LO = 0.170f, DIAL_HI = 0.178f;      // the chapter ring
constexpr float SECONDS_HAND = 0.186f, HOUR_HAND = 0.192f, MINUTE_HAND = 0.202f;
constexpr float CRYSTAL_EDGE = 0.215f, CRYSTAL_TOP = 0.275f;
}  // namespace level

// ---------------------------------------------------------------------------

enum Axis : uint8_t {
  AXIS_BARREL,
  AXIS_CENTER,
  AXIS_THIRD,
  AXIS_FOURTH,
  AXIS_ESCAPE,
  AXIS_PALLET,
  AXIS_BALANCE,
  AXIS_CROWN_WHEEL,
  AXIS_CLICK,
  AXIS_COUNT
};

enum GearId : uint8_t {
  GEAR_BARREL,
  GEAR_CENTER_PINION,
  GEAR_CENTER,
  GEAR_THIRD_PINION,
  GEAR_THIRD,
  GEAR_FOURTH_PINION,
  GEAR_FOURTH,
  GEAR_ESCAPE_PINION,
  GEAR_RATCHET,
  GEAR_CROWN_WHEEL,
  GEAR_COUNT
};

struct Gear {
  int teeth;
  float pitchRadius;
  Axis axis;

  float module() const { return 2 * pitchRadius / (float)teeth; }
  float pitchAngle() const { return TAU / (float)teeth; }
  float tipRadius() const { return pitchRadius + 0.95f * module(); }
  float rootRadius() const { return pitchRadius - 1.15f * module(); }
};

// The escapement, around the line from the escape wheel to the balance
namespace escapement {
constexpr int TEETH = 20;
constexpr float WHEEL_RADIUS = 0.105f;       // to the tips of the teeth
constexpr float PALLET_SPAN = 31.5f * DEG;   // from that line to each pallet stone, at the escape wheel
constexpr float STONE_WIDTH = 5.0f * DEG;    // of a pallet stone, at the escape wheel
constexpr float FORK_SWING = 10.0f * DEG;    // of the fork to either side, against its banking pins
constexpr float IMPULSE_RADIUS = 0.034f;     // of the impulse jewel around the balance staff
constexpr float BALANCE_RADIUS = 0.195f;     // of the balance's rim
constexpr float AXIS_ANGLE = 320.0f * DEG;   // of that line in the watch
constexpr float BALANCE_DISTANCE = 0.25f;    // from the escape wheel to the balance
// From the escape wheel to the fork's arbor: where the tangents to the wheel
// at the two stones meet
inline float forkDistance() { return WHEEL_RADIUS / std::cos(PALLET_SPAN); }
// From the fork's arbor on to the balance staff
inline float forkToBalance() { return BALANCE_DISTANCE - forkDistance(); }

// Fork travel from the banking pin, and wheel travel at release.
constexpr float LOCK = 2 * DEG, IMPULSE_END = 14 * DEG, THROW = 5 * DEG;
constexpr float HALF_PITCH = PI / TEETH;
constexpr float lockAngle(int side) { return side * PALLET_SPAN + STONE_WIDTH * 0.5f; }
static_assert(LOCK < IMPULSE_END && IMPULSE_END < 2 * FORK_SWING && THROW < HALF_PITCH);

// In addFork coordinates (fork arbor at the origin, slot towards -Z).
// side +1 entry, -1 exit. The lock is an arc about the fork arbor from
// lockPoint(side, 0) to corner. The straight impulse face ends at heel.
struct Pallet {
  Pt corner, heel;
};
Pt lockPoint(int side, float travel);
const Pallet &pallet(int side);
// Fraction of a half pitch, given the departing stone and signed fork angle.
float advance(int side, float fork);
}  // namespace escapement

// The way from the barrel's arbor out to the foot of the barrel bridge, on
// which the click sits
constexpr float BARREL_BRIDGE_ANGLE = 104.0f * DEG;

struct Layout {
  Pt axis[AXIS_COUNT];
  Gear gear[GEAR_COUNT];
  // The angle of the middle of tooth 0 of each gear when its arbor is at
  // angle 0, chosen so that the teeth of a driven gear lie in the gaps of
  // its driver
  float phase[GEAR_COUNT];
  // The same for the tips of the escape wheel's teeth: at 0 steps a tooth
  // rests on the entry pallet
  float escapePhase;
  // The fork: from its arbor to the slot that takes the impulse jewel, and
  // the angle of the balance to either side of its rest within which the
  // jewel is in the slot. Both follow from the distances above.
  float forkLength, liftAngle;

  Layout();
};
const Layout &layout();
float layoutError();  // largest absolute centre distance error among MESHES

// The pairs of gears that mesh: the driver, the driven one, and the ratio of
// the driven arbor's turn to the driver's (negative: they turn opposite ways)
struct Mesh2 {
  GearId driver, driven;
};
constexpr Mesh2 MESHES[] = {
    {GEAR_BARREL, GEAR_CENTER_PINION}, {GEAR_CENTER, GEAR_THIRD_PINION},  {GEAR_THIRD, GEAR_FOURTH_PINION},
    {GEAR_FOURTH, GEAR_ESCAPE_PINION}, {GEAR_RATCHET, GEAR_CROWN_WHEEL},
};

// ---------------------------------------------------------------------------

constexpr int BEATS_PER_SECOND = 4;            // each lets the escape wheel go half a tooth
constexpr float BEAT_HZ = BEATS_PER_SECOND * 0.5f;  // swings of the balance per second
constexpr float STEP_SECONDS = 0.5f / BEAT_HZ; // the train's time per beat

// The teeth of the train. The watch keeps time by them alone, so what they
// have to add up to is checked where they are compiled: a wheel with a tooth
// too few does not build. (test/ checks the same of the wheels as they turn.)
namespace train {
constexpr int BARREL = 56, CENTER_PINION = 8;
constexpr int CENTER = 48, THIRD_PINION = 6;
constexpr int THIRD = 45, FOURTH_PINION = 6;
constexpr int FOURTH = 48, ESCAPE_PINION = 8;
// The fourth wheel, which carries the seconds hand, once a minute: the beats
// of a turn of it, two for each tooth of the escape wheel that passes
static_assert(2 * escapement::TEETH * FOURTH == 60 * BEATS_PER_SECOND * ESCAPE_PINION,
              "the fourth wheel does not turn once a minute");
// The center wheel, which carries the minute hand, once in sixty turns of it
static_assert(CENTER * THIRD == 60 * THIRD_PINION * FOURTH_PINION, "the center wheel does not turn once an hour");
}  // namespace train
constexpr float AMPLITUDE_MAX = 250.0f * DEG;  // of the balance, fully wound
constexpr float AMPLITUDE_MIN = 150.0f * DEG;  // nearly run down
constexpr float AMPLITUDE_TO_UNLOCK = 45.0f * DEG;  // below this the balance cannot let a tooth go
// The power reserve is what the spring holds: its winding turns (some four,
// mainspring::windingTurns()) of a barrel that the train lets turn once in
// seven hours, so a little more than a day. Nothing runs it down faster for
// the demo's sake; to show the spring uncoil the demo lets it down as a
// watchmaker does (Mechanism::letDown()) and winds it again.
constexpr int WINDING_PINION_TEETH = 12;       // on the stem, turning the crown wheel
constexpr float LID_OPEN_ANGLE = 128.0f * DEG;
constexpr float CLICK_LIFT = 13.0f * DEG;      // of the click as a tooth of the ratchet passes
constexpr float HAND_SETTING_RATE = 2400.0f;   // seconds on the dial per second, while the hands are set

// Every angle and position a picture of the movement needs
struct MechState {
  float barrel, center, third, fourth, escape;  // arbors of the train
  float pallet;      // the fork, -FORK_SWING..FORK_SWING
  float balance;     // from its position of rest
  float ratchet, crownWheel;  // arbors of the winding work
  float crown;       // the crown and its stem, around the stem
  float click;       // lifted off the ratchet by this much
  float tension;     // of the mainspring: turns the arbor is ahead of the barrel, 0 run down
  float crownPush;   // 0..1: the crown pressed in (it releases the lid)
  float lid;         // the front cover, 0 closed
  float wound;       // 0..1: the mainspring
  float hourHand, minuteHand, secondsHand;
  float amplitude;   // of the balance now
  bool running;      // the escapement lets teeth go
};

// The angle of the fork for an angle of the balance: the jewel carries the
// fork along while it is in the slot, and leaves it against a banking pin
float forkAngle(float balance);

class Mechanism {
 public:
  // Start with the hands at `clockSeconds` after 12 o'clock and the spring
  // wound to `wound` (0..1)
  void reset(double clockSeconds, float wound);

  // Advance by dt seconds
  void update(float dt);

  // Turn the crown by `radians`. Forwards it winds the spring, until that is
  // full and the crown stops; backwards it only clicks idly. Returns how far
  // the crown really went.
  float turnCrown(float radians);

  // Let the spring down, as a watchmaker does before taking a movement
  // apart: the click is held off the ratchet and the spring turns its arbor
  // back by up to `radians`, the crown turning backwards between the fingers
  // that brake it. Not below `keep` (0..1) of the spring. Returns how far the
  // arbor went.
  float letDown(float radians, float keep = 0.0f);

  void setLidOpen(bool open);
  bool lidOpen() const { return lidTarget_; }

  // For pictures and tests: the lid standing at an angle, the spring wound
  // to a part of its full, as if they had come to be so
  void placeLid(float angle);
  void setWound(float wound);

  // Set the hands towards `clockSeconds` after 12 o'clock: they run there
  // over the next moments. Only the hour and minute hands are set, and by
  // whole minutes: the seconds hand sits on the fourth wheel and cannot be
  // set, so the minute hand keeps its place against it (on a minute mark as
  // the seconds hand passes 60) and the hands come to within half a minute
  // of the time asked for. shownSeconds() so always reads the seconds that
  // the seconds hand shows.
  void setHands(double clockSeconds);

  const MechState &state() const { return state_; }
  // Beats of the escapement since reset(): each is half a tooth of the
  // escape wheel and STEP_SECONDS on the dial
  int64_t steps() const { return steps_; }
  // The time the hands show, seconds after 12 o'clock (0..43200)
  double shownSeconds() const;

 private:
  MechState state_ = {};
  int64_t steps_ = 0;     // completed beats
  float within_ = 0;      // of the beat under way, 0..1
  float phase_ = 0;       // of the balance within the current half swing, -PI/2..PI/2
  int64_t half_ = 0;      // half swings since reset()
  bool engaged_ = false;  // the current half swing lets a tooth go
  float amplitude_ = 0;
  double crown_ = 0;
  double ratchet_ = 0;      // the barrel's arbor; winding turns it counter-clockwise (down)
  bool windInput_ = false, windStopLatched_ = false;
  float sinceWinding_ = 1;  // seconds since the crown last wound
  float sinceLetDown_ = 1;  // seconds since the click was last held off
  float crownPush_ = 0;
  bool lidTarget_ = false;
  float lid_ = 0, lidSpeed_ = 0;
  double handOffset_ = 0;   // seconds the hands are ahead of the train
  double handPending_ = 0;  // seconds the hands still have to be moved by
  float secondsOffset_ = 0;

  bool canEngage() const;
  void solve();
  // The barrel's angle (not wrapped) after `beats` of the escapement
  static double barrelAt(double beats);
  // The spring: turns the arbor is ahead of the barrel, and that as 0..1
  double tension() const;
  float wound() const;
};

// ---------------------------------------------------------------------------
// The two springs, as lines of points in the plane around their own arbors

// The mainspring in its barrel, from its hook on the arbor outwards to its
// hook on the wall, `count` points around the barrel's arbor. Run down it
// lies against the wall of the barrel, wound it is coiled tight around the
// arbor; in between it is partly both, with one turn crossing the gap.
//
// `tension` is MechState::tension, the turns the arbor is ahead of the
// barrel, and `innerAngle` where the hook on the arbor is: the angle of the
// ratchet. The spring is as long as it is, so those two decide where it
// ends: always at mainspring::outerHookAngle() of the barrel, whatever the
// arbor and the barrel have done (test/ checks it). The points lie closer
// together on the small turns than on the large ones.
void mainspringCurve(float tension, float innerAngle, Pt *out, int count);
namespace mainspring {
constexpr float ARBOR_RADIUS = 0.050f, WALL_RADIUS = 0.228f;
constexpr float PITCH = 0.013f;        // from one turn to the next where the spring is coiled
constexpr float CROSSING_TURNS = 0.6f; // of the stretch between the two coils
// Turns of the coil around the arbor (fully wound) and against the wall (run down)
float turnsWound();
float turnsRunDown();
// Turns of the ratchet from run down to fully wound: what the spring gains
inline float windingTurns() { return turnsWound() - turnsRunDown(); }
// Where the spring's outer end is hooked to the barrel's wall, in the barrel
float outerHookAngle();
}  // namespace mainspring

// The balance spring: from the collet on the balance staff, which turns with
// the balance (`balance`: its angle from rest), out to the stud that holds
// its other end still; `count` points around the staff
void hairspringCurve(float balance, Pt *out, int count);
namespace hairspring {
constexpr float INNER_RADIUS = 0.030f, OUTER_RADIUS = 0.120f;
constexpr float TURNS = 4.5f;
constexpr float STUD_ANGLE = 232.0f * DEG;  // of the stud around the staff, in the watch
}  // namespace hairspring

}  // namespace watch

#endif
