#include "movement.hpp"

namespace watch {

namespace {

constexpr float OMEGA = TAU * BEAT_HZ;  // of the balance's swing
// The escape wheel per beat: half a tooth
constexpr double STEP_ANGLE = (double)TAU / (2 * escapement::TEETH);

// How far the fork is turned by the impulse jewel at angle `balance` of the
// balance, while the jewel is in its slot (unsigned for a positive angle)
inline float forkTurn(float balance) {
  const float r = escapement::IMPULSE_RADIUS;
  return std::atan2(r * std::sin(balance), escapement::forkToBalance() - r * std::cos(balance));
}

inline double wrapTurn(double a) {
  a = std::fmod(a, (double)TAU);
  return a < 0 ? a + (double)TAU : a;
}

}  // namespace

// ---------------------------------------------------------------------------

namespace escapement {
namespace {
// Express a tooth in the fork frame. The two locked teeth differ by
// 3.5 pitches, so each successive bank takes exactly half a pitch.
Pt tip(int side, float travel, float turn) {
  const float fork = side * (FORK_SWING - travel);
  const float at = lockAngle(side);
  return polar(WHEEL_RADIUS, at - turn - fork, polar(forkDistance(), PI - fork));
}
}  // namespace

Pt lockPoint(int side, float travel) { return tip(side, travel, 0); }

const Pallet &pallet(int side) {
  static const Pallet entry = {lockPoint(1, LOCK), tip(1, IMPULSE_END, THROW)};
  static const Pallet exit = {lockPoint(-1, LOCK), tip(-1, IMPULSE_END, THROW)};
  return side > 0 ? entry : exit;
}

float advance(int side, float fork) {
  const float travel = FORK_SWING - side * fork;
  if (travel <= LOCK) return 0;
  if (travel >= 2 * FORK_SWING) return 1;
  if (travel >= IMPULSE_END) {
    const float t = (travel - IMPULSE_END) / (2 * FORK_SWING - IMPULSE_END);
    return (THROW + (HALF_PITCH - THROW) * t * t) / HALF_PITCH;
  }

  // In the fork frame intersect the tip circle with corner + u*(heel-corner).
  // The face runs inwards, so the first intersection is the smaller root.
  const Pallet &p = pallet(side);
  const Pt c = polar(forkDistance(), PI - fork);
  const Pt a = {p.corner.x - c.x, p.corner.z - c.z};
  const Pt v = {p.heel.x - p.corner.x, p.heel.z - p.corner.z};
  const float b = a.x * v.x + a.z * v.z;
  const float q = a.x * a.x + a.z * a.z - WHEEL_RADIUS * WHEEL_RADIUS;
  const float u = q / (-b + std::sqrt(b * b - q * (v.x * v.x + v.z * v.z)));
  const float at = lockAngle(side);
  const float turn = at - fork - angleOf({a.x + u * v.x, a.z + u * v.z});
  return clampf(turn, 0, THROW) / HALF_PITCH;
}
}  // namespace escapement

float layoutError() {
  const Layout &l = layout();
  float worst = 0;
  for (const auto &mesh : MESHES) {
    const Gear &a = l.gear[mesh.driver], &b = l.gear[mesh.driven];
    const float error = std::fabs(distance(l.axis[a.axis], l.axis[b.axis]) - (a.pitchRadius + b.pitchRadius));
    if (error > worst) worst = error;
  }
  return worst;
}

Layout::Layout() {
  using namespace escapement;
  axis[AXIS_CENTER] = {0, 0};
  axis[AXIS_BARREL] = polar(0.32f, 40.0f * DEG);
  axis[AXIS_THIRD] = polar(0.225f, 156.0f * DEG);
  axis[AXIS_FOURTH] = polar(0.40f, 180.0f * DEG);  // the small seconds at 6 o'clock
  axis[AXIS_ESCAPE] = polar(0.186f, 290.0f * DEG, axis[AXIS_FOURTH]);
  axis[AXIS_PALLET] = polar(forkDistance(), AXIS_ANGLE, axis[AXIS_ESCAPE]);
  axis[AXIS_BALANCE] = polar(BALANCE_DISTANCE, AXIS_ANGLE, axis[AXIS_ESCAPE]);
  axis[AXIS_CROWN_WHEEL] = {0, -0.47f};  // under the stem, which comes in at 12 o'clock
  // The click sits on the barrel bridge, which runs from the barrel out to
  // the edge of the plate at this angle
  axis[AXIS_CLICK] = polar(0.235f, BARREL_BRIDGE_ANGLE, axis[AXIS_BARREL]);

  // Two gears that mesh share the distance of their arbors by their teeth
  auto mesh = [&](GearId a, int na, Axis xa, GearId b, int nb, Axis xb) {
    const float d = distance(axis[xa], axis[xb]);
    gear[a] = {na, d * (float)na / (float)(na + nb), xa};
    gear[b] = {nb, d * (float)nb / (float)(na + nb), xb};
  };
  mesh(GEAR_BARREL, train::BARREL, AXIS_BARREL, GEAR_CENTER_PINION, train::CENTER_PINION, AXIS_CENTER);
  mesh(GEAR_CENTER, train::CENTER, AXIS_CENTER, GEAR_THIRD_PINION, train::THIRD_PINION, AXIS_THIRD);
  mesh(GEAR_THIRD, train::THIRD, AXIS_THIRD, GEAR_FOURTH_PINION, train::FOURTH_PINION, AXIS_FOURTH);
  mesh(GEAR_FOURTH, train::FOURTH, AXIS_FOURTH, GEAR_ESCAPE_PINION, train::ESCAPE_PINION, AXIS_ESCAPE);
  mesh(GEAR_RATCHET, 36, AXIS_BARREL, GEAR_CROWN_WHEEL, 28, AXIS_CROWN_WHEEL);

  // A tooth of the driver on the line between the arbors faces a gap of the
  // driven gear. With u the place of that line in a gear, in teeth from the
  // middle of a tooth: the two turn so that uDriver + uDriven stays the
  // same, and it has to be half a tooth.
  for (float &p : phase) p = 0;
  for (const Mesh2 &m : MESHES) {
    const Gear &a = gear[m.driver], &b = gear[m.driven];
    const float towards = angleOf(axis[b.axis], axis[a.axis]);
    const float uDriver = (towards - phase[m.driver]) / a.pitchAngle();
    phase[m.driven] = towards + PI - (0.5f - uDriver) * b.pitchAngle();
  }

  // A tooth of the escape wheel comes to the entry pallet first: the wheel
  // turns counter-clockwise, and the entry pallet is the one clockwise of
  // the line to the balance. It locks on the face of the stone towards it.
  escapePhase = AXIS_ANGLE + lockAngle(1);

  // The jewel leaves the slot of the fork where the fork meets its banking
  // pin: the angle of the balance at which the jewel has turned the fork by
  // FORK_SWING (the turn grows with the angle up to there)
  float lo = 0, hi = std::acos(IMPULSE_RADIUS / escapement::forkToBalance());
  for (int i = 0; i < 40; i++) {
    const float mid = (lo + hi) * 0.5f;
    if (forkTurn(mid) < FORK_SWING) lo = mid;
    else hi = mid;
  }
  liftAngle = (lo + hi) * 0.5f;
  forkLength = std::hypot(IMPULSE_RADIUS * std::sin(liftAngle),
                          escapement::forkToBalance() - IMPULSE_RADIUS * std::cos(liftAngle));
}

const Layout &layout() {
  static const Layout l;
  return l;
}

// The fork turns against the balance, like a wheel in mesh with it
float forkAngle(float balance) {
  const float lift = layout().liftAngle;
  if (balance >= lift) return -escapement::FORK_SWING;
  if (balance <= -lift) return escapement::FORK_SWING;
  return -forkTurn(balance);
}

// ---------------------------------------------------------------------------

void Mechanism::reset(double clockSeconds, float wound) {
  steps_ = 0;
  within_ = 0;
  half_ = 0;
  phase_ = -PI * 0.5f;  // at the end of a swing, about to turn clockwise
  crown_ = 0;
  ratchet_ = 0;
  setWound(wound);
  amplitude_ = this->wound() > 0 ? lerp(AMPLITUDE_MIN, AMPLITUDE_MAX, ease(0.0f, 0.5f, this->wound())) : 0.0f;
  engaged_ = canEngage();
  sinceWinding_ = 1;
  sinceLetDown_ = 1;
  crownPush_ = 0;
  lidTarget_ = false;
  lid_ = lidSpeed_ = 0;
  clockSeconds = std::fmod(clockSeconds, 43200.0);
  if (clockSeconds < 0) clockSeconds += 43200.0;
  handOffset_ = clockSeconds;
  handPending_ = 0;
  // The seconds hand is pressed onto the fourth wheel's arbor at any angle
  secondsOffset_ = (float)(std::fmod(clockSeconds, 60.0) / 60.0) * TAU;
  solve();
}

// The swing that starts now lets a tooth go if there is power, the balance
// swings far enough, and the tooth waits on the pallet that this swing
// withdraws: the entry pallet (an even count of beats) for a clockwise swing
// (an even count of swings)
bool Mechanism::canEngage() const {
  return tension() > 0 && amplitude_ >= AMPLITUDE_TO_UNLOCK && ((half_ & 1) == (steps_ & 1));
}

// The barrel turns counter-clockwise, as the arbor does when it is wound:
// each arbor of the train by the teeth between it and the escape wheel
double Mechanism::barrelAt(double beats) {
  const Layout &l = layout();
  auto ratio = [&](GearId driver, GearId driven) {
    return (double)l.gear[driver].teeth / (double)l.gear[driven].teeth;
  };
  return -beats * STEP_ANGLE /
         (ratio(GEAR_FOURTH, GEAR_ESCAPE_PINION) * ratio(GEAR_THIRD, GEAR_FOURTH_PINION) *
          ratio(GEAR_CENTER, GEAR_THIRD_PINION) * ratio(GEAR_BARREL, GEAR_CENTER_PINION));
}

double Mechanism::tension() const {
  const double t = (barrelAt((double)steps_ + (double)within_) - ratchet_) / (double)TAU;
  return t > 0 ? t : 0;
}

float Mechanism::wound() const { return clamp01((float)(tension() / (double)mainspring::windingTurns())); }

void Mechanism::update(float dt) {
  if (dt > 0.25f) dt = 0.25f;  // a stalled frame does not make the watch leap
  if (dt > 0) {
    // The balance, from one end of a swing to the next
    float left = dt;
    while (left > 0) {
      const float toEnd = (PI * 0.5f - phase_) / OMEGA;
      const float h = left < toEnd ? left : toEnd;
      // The impulses keep the swing up; without them it dies down
      const float w = wound();
      const bool power = w > 0;
      const float target = power ? lerp(AMPLITUDE_MIN, AMPLITUDE_MAX, ease(0.0f, 0.5f, w)) : 0.0f;
      amplitude_ += (target - amplitude_) * (1 - std::exp(-h / (power ? 0.8f : 1.2f)));
      phase_ += OMEGA * h;
      left -= h;
      if (h >= toEnd) {
        if (engaged_) steps_++;
        half_++;
        phase_ = -PI * 0.5f;
        engaged_ = canEngage();
      }
    }

    // The click lets the ratchet fall back onto its tooth once the crown is
    // let go, and the spring loses what the ratchet gives back. The time
    // since the crown wound is the time up to this step: a step in which the
    // crown turned does not count as let go, however long the step is. (With
    // the step counted in, a crown held at 15 frames a second fell back after
    // every frame, each being longer than the click waits, and never got
    // over a tooth.)
    // (The ratchet winds counter-clockwise, so it falls back clockwise, up
    // to the next whole tooth. The same catches it when the click is let go
    // after the spring was let down.)
    if (sinceWinding_ > 0.05f && sinceLetDown_ > 0.05f) {
      const double pitch = (double)layout().gear[GEAR_RATCHET].pitchAngle();
      const double barrel = barrelAt((double)steps_ + (double)within_);
      double rest = std::ceil(ratchet_ / pitch - 1e-6) * pitch;
      if (rest > barrel) rest = barrel;
      // Rounding near a seat must never pull the spring tighter.
      if (rest > ratchet_) ratchet_ += (rest - ratchet_) * (double)(1 - std::exp(-dt / 0.03f));
    }
    // A positive turn request precedes update on every held frame. Keep
    // the stop engaged even as running makes room for another turn.
    if (!windInput_) windStopLatched_ = false;
    windInput_ = false;
    sinceWinding_ += dt;
    sinceLetDown_ += dt;

    crownPush_ -= dt / 0.25f;
    if (crownPush_ < 0) crownPush_ = 0;

    // The lid: sprung open against its stop, where it bounces; pushed shut
    for (float t = dt; t > 0; t -= 1.0f / 240) {
      const float h = t < 1.0f / 240 ? t : 1.0f / 240;
      if (lidTarget_) {
        lidSpeed_ += (130.0f * (LID_OPEN_ANGLE - lid_) - 7.0f * lidSpeed_) * h;
        lid_ += lidSpeed_ * h;
        if (lid_ > LID_OPEN_ANGLE) {
          lid_ = LID_OPEN_ANGLE;
          lidSpeed_ = lidSpeed_ > 0.3f ? -0.38f * lidSpeed_ : 0.0f;
        }
      } else {
        lidSpeed_ += (-70.0f * lid_ - 15.0f * lidSpeed_) * h;
        lid_ += lidSpeed_ * h;
        if (lid_ < 0.002f) lid_ = lidSpeed_ = 0;
      }
    }

    // The hands on their way to the time they are set to
    if (handPending_ != 0) {
      const double most = (double)(HAND_SETTING_RATE * dt);
      const double move = handPending_ > most ? most : (handPending_ < -most ? -most : handPending_);
      handOffset_ += move;
      handPending_ -= move;
    }
  }
  solve();
}

float Mechanism::turnCrown(float radians) {
  if (radians > 0) {
    windInput_ = true;
    sinceWinding_ = 0;
    if (windStopLatched_) return 0;
    // The stem's pinion turns the crown wheel, and that the ratchet
    const float perCrown = (float)WINDING_PINION_TEETH / (float)layout().gear[GEAR_RATCHET].teeth;
    // Keep the stop in the same precision as the arbor. Rounding the
    // available angle to float can leave the latched reserve below 1.
    const double room = ((double)mainspring::windingTurns() - tension()) * TAU;
    double turn = radians * perCrown;
    if (turn >= room) {
      windStopLatched_ = true;
      turn = room > 0 ? room : 0;  // the spring is full: the crown stops
      radians = (float)(turn / perCrown);
    }
    ratchet_ -= turn;  // counter-clockwise, the way the barrel turns
    if (wound() >= 1) windStopLatched_ = true;
  }
  crown_ += (double)radians;  // backwards the crown turns alone
  solve();
  return radians;
}

float Mechanism::letDown(float radians, float keep) {
  const float perCrown = (float)WINDING_PINION_TEETH / (float)layout().gear[GEAR_RATCHET].teeth;
  // Where the arbor stands with `keep` of the spring left: it turns back
  // (clockwise) as far as there and no further
  const double barrel = barrelAt((double)steps_ + (double)within_);
  const double end = barrel - (double)(clamp01(keep) * mainspring::windingTurns() * TAU);
  const double most = end - ratchet_;
  if (most <= 1e-6 || radians <= 0) return 0;
  windInput_ = windStopLatched_ = false;
  if ((double)radians >= most) {
    radians = (float)most;
    ratchet_ = end;  // (exactly: run down is no turn ahead of the barrel)
  } else {
    ratchet_ += (double)radians;
  }
  crown_ -= (double)(radians / perCrown);  // the crown wheel turns the stem back
  sinceLetDown_ = 0;
  solve();
  return radians;
}

void Mechanism::setLidOpen(bool open) {
  if (open && !lidTarget_ && lid_ < 0.05f) crownPush_ = 1;  // the push on the crown that lets it go
  lidTarget_ = open;
}

void Mechanism::placeLid(float angle) {
  lid_ = clampf(angle, 0.0f, LID_OPEN_ANGLE);
  lidSpeed_ = 0;
  lidTarget_ = lid_ > LID_OPEN_ANGLE * 0.5f;
  solve();
}

// (As if the arbor had been turned there: it rests on a whole tooth of the
// ratchet, so the spring comes to within half a tooth of what is asked for.)
void Mechanism::setWound(float wound) {
  windInput_ = windStopLatched_ = false;
  const double pitch = (double)layout().gear[GEAR_RATCHET].pitchAngle();
  const double barrel = barrelAt((double)steps_ + (double)within_);
  const double want = barrel - (double)(clamp01(wound) * mainspring::windingTurns() * TAU);
  ratchet_ = std::round(want / pitch) * pitch;
  if (ratchet_ > barrel) ratchet_ -= pitch;  // never less than run down
  solve();
}

double Mechanism::shownSeconds() const {
  double s = handOffset_ + ((double)steps_ + (double)within_) * (double)STEP_SECONDS;
  s = std::fmod(s, 43200.0);
  return s < 0 ? s + 43200.0 : s;
}

void Mechanism::setHands(double clockSeconds) {
  // The shorter way around the dial
  double d = std::fmod(clockSeconds - shownSeconds(), 43200.0);
  if (d > 21600.0) d -= 43200.0;
  if (d < -21600.0) d += 43200.0;
  // By whole minutes: the seconds are the seconds hand's, which is not set
  handPending_ = std::round(d / 60.0) * 60.0;
}

void Mechanism::solve() {
  using namespace escapement;
  const float dir = (half_ & 1) ? -1.0f : 1.0f;
  const float balance = dir * amplitude_ * std::sin(phase_);
  const float fork = forkAngle(balance);

  // The tooth follows the pallet that lets it go: it has moved its half
  // pitch when the fork has crossed to the other banking pin
  within_ = engaged_ ? advance(dir > 0 ? 1 : -1, fork) : 0;

  // The train, each arbor by the teeth between it and the escape wheel
  const Layout &l = layout();
  auto ratio = [&](GearId driver, GearId driven) {
    return (double)l.gear[driver].teeth / (double)l.gear[driven].teeth;
  };
  const double beats = (double)steps_ + (double)within_;
  const double escape = -beats * STEP_ANGLE;  // counter-clockwise
  const double fourth = -escape / ratio(GEAR_FOURTH, GEAR_ESCAPE_PINION);
  const double third = -fourth / ratio(GEAR_THIRD, GEAR_FOURTH_PINION);
  const double center = -third / ratio(GEAR_CENTER, GEAR_THIRD_PINION);
  const double barrel = barrelAt(beats);

  state_.escape = (float)wrapTurn(escape);
  state_.fourth = (float)wrapTurn(fourth);
  state_.third = (float)wrapTurn(third);
  state_.center = (float)wrapTurn(center);
  state_.barrel = (float)wrapTurn(barrel);
  state_.pallet = fork;
  state_.balance = balance;
  state_.amplitude = amplitude_;
  state_.running = engaged_;

  const double pitch = (double)l.gear[GEAR_RATCHET].pitchAngle();
  state_.ratchet = (float)wrapTurn(ratchet_);
  state_.crownWheel = (float)wrapTurn(-ratchet_ * ratio(GEAR_RATCHET, GEAR_CROWN_WHEEL));
  state_.crown = (float)wrapTurn(crown_);
  // A tooth of the ratchet lifts the click as it passes under it (the wheel
  // winds counter-clockwise: towards the next whole tooth below); held off
  // to let the spring down, the click stands clear of the teeth
  const double passed = ratchet_ / pitch;
  state_.click = sinceLetDown_ < 0.05f ? CLICK_LIFT * 1.6f : CLICK_LIFT * (float)(std::ceil(passed) - passed);
  state_.crownPush = crownPush_;
  state_.lid = lid_;
  state_.tension = (float)tension();
  state_.wound = wound();

  const double shown = shownSeconds();
  state_.hourHand = (float)(shown / 43200.0) * TAU;
  state_.minuteHand = (float)(std::fmod(shown, 3600.0) / 3600.0) * TAU;
  state_.secondsHand = (float)wrapTurn(fourth + (double)secondsOffset_);
}

// ---------------------------------------------------------------------------

namespace mainspring {
// The spring fills half of the room between the arbor and the wall, so that
// it has as much room to uncoil into as it takes up: `part` of it coiled
// reaches from the arbor out to coiledTo(), and against the wall it reaches
// in to againstWallFrom()
constexpr float HALF_ROOM = (WALL_RADIUS * WALL_RADIUS - ARBOR_RADIUS * ARBOR_RADIUS) * 0.5f;
inline float coiledTo(float part) { return std::sqrt(ARBOR_RADIUS * ARBOR_RADIUS + part * HALF_ROOM); }
inline float againstWallFrom(float part) { return std::sqrt(WALL_RADIUS * WALL_RADIUS - part * HALF_ROOM); }
float turnsWound() { return (coiledTo(1) - ARBOR_RADIUS) / PITCH; }
float turnsRunDown() { return (WALL_RADIUS - againstWallFrom(1)) / PITCH; }
// Turns of the two coils together when `part` of the spring is on the arbor
inline float coilTurns(float part) {
  return (coiledTo(part) - ARBOR_RADIUS) / PITCH + (WALL_RADIUS - againstWallFrom(1 - part)) / PITCH;
}
// (run down, the spring trails clockwise from the arbor's hook by its turns
// against the wall and the crossing; winding adds whole relative turns of the
// arbor, so the end stays there in the barrel)
float outerHookAngle() {
  const float turns = turnsRunDown() + CROSSING_TURNS;
  return (turns - std::floor(turns)) * TAU;
}
}  // namespace mainspring

void mainspringCurve(float tension, float innerAngle, Pt *out, int count) {
  using namespace mainspring;
  if (count < 2) return;
  // The part of the spring on the arbor for which its turns are those the
  // arbor is ahead of the barrel: more of it there makes more turns, since
  // the turns around the arbor are the shorter ones
  const float want = turnsRunDown() + clampf(tension, 0.0f, windingTurns());
  float lo = 0, hi = 1;
  for (int i = 0; i < 24; i++) {
    const float mid = (lo + hi) * 0.5f;
    if (coilTurns(mid) < want) lo = mid;
    else hi = mid;
  }
  const float part = (lo + hi) * 0.5f;
  const float r1 = coiledTo(part), r2 = againstWallFrom(1 - part);
  const float inner = (r1 - ARBOR_RADIUS) / PITCH;
  const float turns = want + CROSSING_TURNS;
  auto radiusAt = [&](float at) {
    if (at <= inner) return ARBOR_RADIUS + PITCH * at;
    if (at < inner + CROSSING_TURNS) return lerp(r1, r2, ease(0.0f, 1.0f, (at - inner) / CROSSING_TURNS));
    return r2 + PITCH * (at - inner - CROSSING_TURNS);
  };
  // A turn of radius r takes points in proportion to sqrt(r) to look as
  // round as the others: the points are spread evenly over that measure
  constexpr int STEPS = 96;
  float measure[STEPS + 1];
  measure[0] = 0;
  for (int k = 1; k <= STEPS; k++) {
    measure[k] = measure[k - 1] + std::sqrt(radiusAt(turns * ((float)k - 0.5f) / STEPS));
  }
  int k = 1;
  for (int i = 0; i < count; i++) {
    const float m = measure[STEPS] * (float)i / (float)(count - 1);
    while (k < STEPS && measure[k] < m) k++;
    const float within = (m - measure[k - 1]) / (measure[k] - measure[k - 1]);
    const float at = i == count - 1 ? turns : turns * ((float)(k - 1) + within) / STEPS;
    // The arbor winds counter-clockwise, so the spring trails clockwise
    out[i] = polar(radiusAt(at), innerAngle + TAU * at);
  }
}

void hairspringCurve(float balance, Pt *out, int count) {
  using namespace hairspring;
  // The stud end stays; the turn of the balance is shared out evenly along
  // the spring, which so opens and closes as it breathes. The points lie
  // closer together (in angle) on the large turns than on the small ones,
  // as far apart as sqrt(1 / radius): every turn then looks as round as the
  // others, and the corners of one turn do not line up with the next one's.
  const float m0 = INNER_RADIUS * std::sqrt(INNER_RADIUS), m1 = OUTER_RADIUS * std::sqrt(OUTER_RADIUS);
  for (int i = 0; i < count; i++) {
    const float m = lerp(m0, m1, (float)i / (float)(count - 1));
    const float radius = i == count - 1 ? OUTER_RADIUS : std::cbrt(m * m);
    const float s = (radius - INNER_RADIUS) / (OUTER_RADIUS - INNER_RADIUS);
    out[i] = polar(radius, STUD_ANGLE - (1 - s) * (TURNS * TAU - balance));
  }
}

}  // namespace watch
