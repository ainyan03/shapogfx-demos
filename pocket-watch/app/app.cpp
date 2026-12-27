// A stem-wound pocket watch with its movement in the open: a hunter case
// whose lid springs up, a train of wheels from the mainspring to a Swiss
// lever escapement, a balance on its spring, and winding work that the crown
// turns. See movement.hpp for how it runs and README.md for how to use it.
//
// Everything on the screen is drawn by the library as it comes: its
// renderer with its own lighting, textures and environment mapping, and
// Graphics2D for the controls. The application only makes the meshes and
// pictures at start-up and moves the parts.
//
// Two renderers take turns. update() moves the watch and builds the scene
// of the next frame into the one that is not being drawn; draw() only
// rasterizes the other, strip by strip, on either core, and puts the few
// controls on top; present() swaps the two. So on a board with two cores
// the next frame is built while this one is drawn.

#include "app.hpp"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "shapoco/gfx2d/fonts.hpp"

#include "pointer_events.hpp"
#include "scene.hpp"

namespace app {

namespace {

using namespace watch;

// Memory for the meshes and pictures (platform::Memory::LARGE)
constexpr size_t POOL_BYTES = 768 * 1024;
// Spans of a scanline that each renderer holds for each core: the busiest
// row of the watch takes some 150 (the command "report" says how many: a
// row across the coils of the mainspring and the teeth around them); what
// is not kept for spans is room for triangles
constexpr int SPAN_CAPACITY = 192;

int screenW = 0, screenH = 0;
bool ready = false;  // setup() got its memory
Pool pool;
Materials materials;
Parts parts;
Scene scene;
Mechanism mech;

// ---------------------------------------------------------------------------
// The two renderers, and what draw() shows of the application's state
// beside the scene: made in update() for the frame built there, since draw()
// runs while update() is already at the next frame

struct Shown {
  char timeText[16];
  const char *viewName;
  int reservePermille;
  bool hud, gauge;  // the controls and the time; the reserve
  bool winding, lidOpen, demo;
  int pressed;
};

struct Renderer {
  g3::Graphics3D g3d;
  bool rendering = false;         // between beginRender() and endRender()
  bool counted = false;           // its frame is in the account (worst)
  std::atomic<int> rowsDrawn{0};  // of its frame, by all cores
  Fineness fineness = {};
  int level = 0;                  // the level of detail its frame was built at (LEVEL_BARE: without the glass)
  Shown shown = {};
};
Renderer *renderers = nullptr;  // two of them (in memory from setup())
int front = 0;                  // the one draw() shows
bool built = false;             // the other holds a frame that present() has not shown yet

// ---------------------------------------------------------------------------
// The camera: a few views, between which it moves smoothly

struct Preset {
  const char *name;
  float yaw, pitch;  // degrees
  // What the view has to show around its focus, in units of the watch: this
  // much from top to bottom and this much from left to right. The screen's
  // shape decides which of the two it is that fits.
  float span, width;
  vec3f focus;  // in the watch
  // The views of the whole watch make room for the open lid, which stands
  // to the left of the case: with the lid shut they look this much (of
  // focus.x) less to the left
  float roomForLid;
};
constexpr Preset PRESETS[] = {
    {"WATCH", 10, 8, 3.2f, 4.2f, {-0.70f, 0.10f, -0.16f}, 1.0f},
    {"MOVEMENT", -6, 14, 1.40f, 1.50f, {-0.02f, 0.10f, 0.03f}, 0},
    {"ESCAPEMENT", -16, -20, 0.66f, 0.80f, {-0.27f, 0.06f, 0.22f}, 0},
    {"WINDING", 24, 22, 1.56f, 1.70f, {0.10f, 0.10f, -0.62f}, 0},
    {"PROFILE", 40, 14, 2.95f, 3.9f, {-0.62f, 0.10f, -0.05f}, 0.8f},
};
constexpr int PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);
constexpr int VIEW_WINDING = 3;
constexpr float CAMERA_DISTANCE = 7.0f;
constexpr float YAW_LIMIT = 62 * DEG, PITCH_LIMIT = 50 * DEG;

int viewIndex = 0;
float userYaw = 0, userPitch = 0, userZoom = 1;  // what the user added to the view
bool fixedView = false;                          // the command "cam": the view as given
View view = {}, viewTarget = {};

inline float aspect() { return (float)screenW / (float)screenH; }

View presetView(int index) {
  const Preset &p = PRESETS[index];
  vec3f focus = p.focus;
  focus.x *= 1 - p.roomForLid * (1 - clamp01(mech.state().lid / LID_OPEN_ANGLE));
  return {p.yaw * DEG, p.pitch * DEG, std::fmax(p.span, p.width / aspect()), worldOf(focus), CAMERA_DISTANCE};
}

// ---------------------------------------------------------------------------
// What runs the demo when nobody does: it opens the lid and goes from view
// to view. At the winding work it lets the spring down, which shows it
// uncoil against the barrel's wall, and winds it up again.

constexpr float VIEW_SECONDS = 9.0f;     // in each view
constexpr float HANDS_OFF_SECONDS = 12;  // the camera is the user's for this long after a touch
constexpr float WOUND_AT_START = 0.82f;
constexpr float LET_DOWN_TO = 0.12f, WIND_UP_TO = 0.82f;
constexpr float WIND_BELOW = 0.06f;      // run down this far, the demo winds whatever it shows
constexpr float CROWN_SPEED = 6.0f;      // radians per second, wound by hand or by the demo
constexpr float LET_DOWN_SPEED = 5.0f;   // of the ratchet wheel, radians per second

enum DemoWinding { DEMO_RUNS, DEMO_LETS_DOWN, DEMO_WINDS };
bool autoDemo = true;
float viewAge = 0;       // seconds in the current view
float untouched = 1e9f;  // seconds since the user last moved the camera
DemoWinding demoWinding = DEMO_RUNS;
bool woundThisView = false;  // the demo has been through its winding in this view
int viewBeforeWinding = 0;

// ---------------------------------------------------------------------------
// The controls: four buttons along the bottom

enum Control { CONTROL_WIND, CONTROL_LID, CONTROL_VIEW, CONTROL_AUTO, CONTROL_COUNT };
constexpr const char *CONTROL_NAMES[CONTROL_COUNT] = {"WIND", "LID", "VIEW", "AUTO"};
constexpr const char *CONTROL_SHORT_NAMES[CONTROL_COUNT] = {"W", "L", "V", "A"};
constexpr int CONTROL_W = 58, CONTROL_H = 17, CONTROL_GAP = 6, CONTROL_MARGIN = 5;

g2::Rect controlRect(int i) {
  if (screenW >= 260) {
    const int total = CONTROL_COUNT * CONTROL_W + (CONTROL_COUNT - 1) * CONTROL_GAP;
    return {(screenW - total) / 2 + i * (CONTROL_W + CONTROL_GAP), screenH - CONTROL_MARGIN - CONTROL_H, CONTROL_W,
            CONTROL_H};
  }
  const int margin = screenW >= 160 ? 3 : 2;
  const int gap = screenW >= 160 ? 3 : 2;
  const int h = screenH >= 80 ? CONTROL_H : 15;
  const int w = (screenW - 2 * margin - (CONTROL_COUNT - 1) * gap) / CONTROL_COUNT;
  const int total = CONTROL_COUNT * w + (CONTROL_COUNT - 1) * gap;
  return {(screenW - total) / 2 + i * (w + gap), screenH - margin - h, w, h};
}
int controlAt(int x, int y) {
  const int padX = screenW >= 260 ? 3 : (screenW >= 160 ? 1 : 0);
  const int padYTop = screenH >= 80 ? 6 : 2;
  const int padYBot = screenW >= 260 ? CONTROL_MARGIN : (screenW >= 160 ? 3 : 2);
  for (int i = 0; i < CONTROL_COUNT; i++) {
    const g2::Rect r = controlRect(i);
    // (a finger is not a mouse: a few pixels around the button count)
    if (x >= r.x - padX && x < r.x + r.width + padX && y >= r.y - padYTop && y < r.y + r.height + padYBot) return i;
  }
  return -1;
}

PointerEvents pointerEvents;
int pressed = -1;       // the control under the pointer that went down on it
bool dragging = false;  // the pointer went down beside the controls: it turns the watch
int dragX = 0, dragY = 0;
uint16_t buttonsBefore = 0;

// The time, the name of the view and the controls show for a while after a
// touch or a button, and are gone while the watch is only looked at: nothing
// lies over the watch then. (A touch where a control would be, while they do
// not show, only brings them up.) The reserve alone also shows while the
// crown winds or the spring is let down, by whomever: that is when it changes.
constexpr float HUD_SECONDS = 6.0f;
float hudAge = 1e9f;  // seconds since the last touch or button

// ---------------------------------------------------------------------------
// The renderers' account of the frames (the commands "stats", "report"):
// the most that any of them took, and what was dropped in all of them

bool printStats = false;
struct {
  int frames, drawn;
  int triangles, layers;
  size_t triBytes, arenaUsed;
  int spanPeak;
  long triDropped, spanDropped, other;
} worst = {};
// The level of detail that did not fit the renderer's memory when it was
// last tried (update() says what becomes of it): the levels of Detail, and
// one below them, which is the least of them without the glass
constexpr int LEVEL_BARE = -1;
struct Tight {
  int level;   // this one and the finer ones do not fit
  float span;  // of the view it was tried in
  int frames;  // for which it is not tried again, unless the view gets closer
} tight = {DETAIL_COUNT, 0, 0};
constexpr int RETRY_FRAMES = 45;
constexpr float RETRY_CLOSER = 0.93f;  // or when the view's span is this much of what it was
// A level that has failed is taken up again only if it then fills no more
// than this of the memory, in thousandths: a still view changes what it
// takes by a hundredth or two from frame to frame (the springs' points, the
// hands), and a level that just fits must not come and go with that
constexpr int ROOM_TO_RETURN = 960;
int rebuilt = 0;                       // frames that were built twice

// The other limit is the spans of a row (SPAN_CAPACITY), and what a frame
// takes of them is known only when it has been drawn: seen from the side,
// a row of the screen crosses twice as much of the movement as from the
// front. A frame whose fullest row was crowded makes the next ones one
// level less fine; the level comes back, after a while, when the rows of
// the coarser one have room for half as much again (a level takes up to a
// third more spans than the one below it). The views of the demo stay
// below that (the command "report" says what the fullest row took): this
// is for the views the user turns the watch to.
constexpr int ROWS_CROWDED = SPAN_CAPACITY * 7 / 8, ROWS_ROOMY = SPAN_CAPACITY * 11 / 20;
std::atomic<int> rowsLevel{DETAIL_COUNT - 1};  // the finest level the rows have room for
std::atomic<int> rowsHold{0};                  // frames for which it does not come back
int forcedDetail = -1;  // the command "detail": the level as given, whatever it takes
bool tracing = false;    // the command "budget": every frame says what each of its parts takes

// Once per frame: when its last strip has been drawn, or for a frame that
// was not drawn (the preview draws only the frames it writes) before the
// renderer builds its next one
void account(Renderer &r, bool drawn) {
  if (r.counted) return;
  r.counted = true;
  const g3::Stats st = r.g3d.getStats();
  worst.frames++;
  if (drawn) worst.drawn++;
  if (st.triCount > worst.triangles) worst.triangles = st.triCount;
  if (st.layerCount > worst.layers) worst.layers = st.layerCount;
  if (st.triBytes > worst.triBytes) worst.triBytes = st.triBytes;
  if (st.arenaUsed > worst.arenaUsed) worst.arenaUsed = st.arenaUsed;
  if (st.spanPeak > worst.spanPeak) worst.spanPeak = st.spanPeak;
  worst.triDropped += st.triDropped;
  worst.spanDropped += st.spanDropped;
  worst.other += st.layersDropped + st.badIndices + st.nodesDropped + st.shadersDropped;
  if (drawn) {
    const int allowed = rowsLevel.load();
    if (st.spanPeak > ROWS_CROWDED && r.level <= allowed) {
      rowsLevel.store(r.level > LEVEL_BARE ? r.level - 1 : LEVEL_BARE);
      rowsHold.store(RETRY_FRAMES);
    } else if (st.spanPeak < ROWS_ROOMY && r.level == allowed && allowed < DETAIL_COUNT - 1 && rowsHold.load() == 0) {
      rowsLevel.store(allowed + 1);
    }
  }
  if (printStats && drawn) {
    std::printf("stats: triCount=%d triDropped=%d triBytes=%u/%u arenaUsed=%u/%u spanPeak=%d/%d spanDropped=%d "
                "layers=%d detail=%d dial=%d\n",
                st.triCount, st.triDropped, (unsigned)st.triBytes, (unsigned)st.triBytesTotal, (unsigned)st.arenaUsed,
                (unsigned)st.arenaSize, st.spanPeak, st.spanCapacity, st.spanDropped, st.layerCount, r.fineness.detail,
                r.fineness.dial);
  }
}

void report() {
  const g3::Stats st = renderers[front].g3d.getStats();
  std::printf("report: frames=%d drawn=%d triCountMax=%d triBytesMax=%u/%u arenaUsedMax=%u/%u spanPeakMax=%d/%d "
              "triDropped=%ld spanDropped=%ld otherDropped=%ld layersMax=%d renderers=%ux2 arenas=%ux2 "
              "meshTriangles=%d/%d/%d poolUsed=%u/%u rebuilt=%d\n",
              worst.frames, worst.drawn, worst.triangles, (unsigned)worst.triBytes, (unsigned)st.triBytesTotal,
              (unsigned)worst.arenaUsed, (unsigned)st.arenaSize, worst.spanPeak, st.spanCapacity, worst.triDropped,
              worst.spanDropped, worst.other, worst.layers, (unsigned)sizeof(Renderer), (unsigned)ARENA3D_BYTES,
              parts.triangles(DETAIL_FAR),
              parts.triangles(DETAIL_MID), parts.triangles(DETAIL_NEAR), (unsigned)pool.used(), (unsigned)pool.size(),
              rebuilt);
}

// ---------------------------------------------------------------------------

void touched() {
  untouched = 0;
  fixedView = false;
}

void showView(int index, bool atOnce) {
  viewIndex = ((index % PRESET_COUNT) + PRESET_COUNT) % PRESET_COUNT;
  viewAge = 0;
  woundThisView = false;
  userYaw = userPitch = 0;
  userZoom = 1;
  fixedView = false;
  if (atOnce) view = presetView(viewIndex);
}

// Seconds after 12 o'clock on the PC's or the board's clock; ten past ten
// while that is not set
double clockSeconds() {
  std::tm tm;
  if (!platform::localTime(tm)) return 10 * 3600 + 8 * 60 + 42;
  return (double)((tm.tm_hour % 12) * 3600 + tm.tm_min * 60 + tm.tm_sec);
}

// A line for the application: see README.md
void command(const char *line) {
  if (!ready) return;
  float a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
  int n = 0;
  if (std::sscanf(line, "view %d", &n) == 1) {
    showView(n, true);
    autoDemo = false;
  } else if (std::sscanf(line, "cam %f %f %f %f %f %f", &a, &b, &c, &d, &e, &f) == 6) {
    if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(c) || !std::isfinite(d) || !std::isfinite(e) ||
        !std::isfinite(f) || c < 0.05f || c > 50.0f || std::fabs(d) > 100.0f || std::fabs(e) > 100.0f ||
        std::fabs(f) > 100.0f) {
      std::printf("watch: invalid cam arguments\n");
    } else {
      view = {a * DEG, b * DEG, c, worldOf({d, e, f}), CAMERA_DISTANCE};
      fixedView = true;
      autoDemo = false;
    }
  } else if (std::sscanf(line, "auto %d", &n) == 1) {
    autoDemo = n != 0;
    demoWinding = DEMO_RUNS;
  } else if (std::sscanf(line, "lidat %f", &a) == 1) {
    mech.placeLid(a * DEG);
  } else if (std::sscanf(line, "lid %d", &n) == 1) {
    mech.setLidOpen(n != 0);
  } else if (std::sscanf(line, "wound %f", &a) == 1) {
    mech.setWound(a);
  } else if (std::sscanf(line, "letdown %f", &a) == 1) {
    mech.letDown(a);
  } else if (std::sscanf(line, "time %f:%f:%f", &a, &b, &c) == 3) {
    const float lid = mech.state().lid;
    const bool open = mech.lidOpen();
    mech.reset((double)a * 3600 + (double)b * 60 + (double)c, mech.state().wound);
    mech.placeLid(lid);
    mech.setLidOpen(open);
  } else if (std::sscanf(line, "zoom %f", &a) == 1) {
    userZoom = clampf(userZoom * a, 0.35f, 1.6f);
    touched();
  } else if (std::sscanf(line, "detail %d", &n) == 1) {
    forcedDetail = n < 0 ? -1 : (n >= DETAIL_COUNT ? DETAIL_COUNT - 1 : n);
  } else if (!std::strcmp(line, "set")) {
    mech.setHands(clockSeconds());
  } else if (!std::strcmp(line, "budget")) {
    tracing = true;
  } else if (!std::strcmp(line, "stats")) {
    printStats = true;
  } else if (!std::strcmp(line, "report")) {
    report();
  } else {
    std::printf("watch: unknown command: %s\n", line);
  }
}

void act(int control) {
  switch (control) {
    case CONTROL_LID:
      mech.setLidOpen(!mech.lidOpen());
      untouched = 0;  // (the demo leaves it as the user put it for a while)
      break;
    case CONTROL_VIEW:
      showView(viewIndex + 1, false);
      untouched = 0;
      break;
    case CONTROL_AUTO:
      autoDemo = !autoDemo;
      demoWinding = DEMO_RUNS;
      untouched = 1e9f;
      viewAge = 0;
      break;
    default: break;
  }
}

// The frame that update() has built becomes the one that draw() shows
void present() {
  if (!built) return;
  built = false;
  front ^= 1;
}

}  // namespace

void setup(int width, int height) {
  screenW = width;
  screenH = height;
  hooks.command = command;
  hooks.present = present;

  // The renderers' working memory first: it is what has to be fast
  void *arenas[2] = {platform::alloc(ARENA3D_BYTES, platform::Memory::FAST),
                     platform::alloc(ARENA3D_BYTES, platform::Memory::FAST)};
  void *two = platform::alloc(2 * sizeof(Renderer), platform::Memory::FAST);
  void *memory = platform::alloc(POOL_BYTES, platform::Memory::LARGE);
  if (!arenas[0] || !arenas[1] || !two || !memory) {
    std::printf("watch: no memory for the renderers and the meshes\n");
    return;
  }
  renderers = new (two) Renderer[2];
  for (int i = 0; i < 2; i++) {
    g3::Config cfg = g3::defaultConfig((int16_t)width, (int16_t)height, arenas[i], ARENA3D_BYTES);
    cfg.renderContexts = DRAW_CORES;
    cfg.spanCapacity = SPAN_CAPACITY;
    renderers[i].g3d.init(cfg);
    renderers[i].g3d.setClearColor({0.045f, 0.047f, 0.066f, 1.0f});
  }

  pool.init(memory, POOL_BYTES);
  if (!materials.init(pool) || !scene.init(pool) || !parts.build(pool)) {
    std::printf("watch: the meshes and pictures do not fit their memory (%u bytes)\n", (unsigned)POOL_BYTES);
    return;
  }
  mech.reset(clockSeconds(), WOUND_AT_START);
  showView(0, true);
  ready = true;
}

void update(const Frame &frame) {
  if (!ready) return;
  // (a host that does not call present(): the frame before this one shows now)
  if (built) present();
  Renderer &r = renderers[front ^ 1];
  if (r.rendering) {
    account(r, false);  // (unless draw() has done it after the last strip)
    r.g3d.endRender();
    r.rendering = false;
  }
  const float dt = frame.dt;

  // --- The user -------------------------------------------------------------
  bool windNow = (frame.buttons & BUTTON_A) != 0;
  const bool controlsShown = hudAge < HUD_SECONDS;
  switch (pointerEvents.next(frame.pointer)) {
    case PointerEvents::DOWN: {
      const int at = controlAt(frame.pointer.x, frame.pointer.y);
      pressed = controlsShown ? at : -1;
      dragging = at < 0;
      dragX = frame.pointer.x, dragY = frame.pointer.y;
      if (pressed >= 0) act(pressed);
      break;
    }
    case PointerEvents::MOVE:
      if (dragging) {
        // The watch follows the finger: the camera goes the other way
        userYaw -= (float)(frame.pointer.x - dragX) * 0.011f;
        userPitch += (float)(frame.pointer.y - dragY) * 0.011f;
        dragX = frame.pointer.x, dragY = frame.pointer.y;
        touched();
      }
      break;
    case PointerEvents::UP:
      pressed = -1;
      dragging = false;
      break;
    default: break;
  }
  if (pressed == CONTROL_WIND) windNow = true;

  const uint16_t went = (uint16_t)(frame.buttons & ~buttonsBefore);
  buttonsBefore = frame.buttons;
  if (went & BUTTON_B) act(CONTROL_LID);
  if (went & BUTTON_X) act(CONTROL_AUTO);
  if (went & BUTTON_Y) act(CONTROL_VIEW);
  const float turn = dt * 1.4f;
  if (frame.buttons & (BUTTON_LEFT | BUTTON_RIGHT | BUTTON_UP | BUTTON_DOWN)) touched();
  if (frame.buttons & BUTTON_LEFT) userYaw -= turn;
  if (frame.buttons & BUTTON_RIGHT) userYaw += turn;
  if (frame.buttons & BUTTON_UP) userPitch += turn;
  if (frame.buttons & BUTTON_DOWN) userPitch -= turn;

  if (frame.pointer.down || frame.buttons != 0) hudAge = 0;
  else hudAge += dt;

  // --- The demo -------------------------------------------------------------
  untouched += dt;
  viewAge += dt;
  bool letDownNow = false;
  if (windNow) demoWinding = DEMO_RUNS;  // (the user winds: the demo leaves the crown alone)
  if (autoDemo) {
    const bool handsOff = untouched > HANDS_OFF_SECONDS;
    if (!mech.lidOpen() && frame.time > 0.8f && pressed != CONTROL_LID && handsOff) mech.setLidOpen(true);
    const float wound = mech.state().wound;
    if (demoWinding == DEMO_RUNS && !windNow && mech.lidOpen()) {
      if (wound < WIND_BELOW) {
        // Run down: to the winding work, and wind
        demoWinding = DEMO_WINDS;
        viewBeforeWinding = viewIndex;
        if (handsOff && viewIndex != VIEW_WINDING) showView(VIEW_WINDING, false);
        woundThisView = true;
      } else if (viewIndex == VIEW_WINDING && !woundThisView && viewAge > 1.5f && handsOff && !fixedView) {
        demoWinding = wound > LET_DOWN_TO + 0.1f ? DEMO_LETS_DOWN : DEMO_WINDS;
        viewBeforeWinding = viewIndex;
        woundThisView = true;
      }
    }
    if (demoWinding == DEMO_LETS_DOWN) {
      letDownNow = true;
      if (wound <= LET_DOWN_TO + 0.004f) demoWinding = DEMO_WINDS;
    } else if (demoWinding == DEMO_WINDS) {
      windNow = true;
      if (wound >= WIND_UP_TO) {
        demoWinding = DEMO_RUNS;
        mech.setHands(clockSeconds());  // it may have stopped meanwhile
        if (handsOff && viewIndex != viewBeforeWinding) showView(viewBeforeWinding, false);
        viewAge = VIEW_SECONDS - 2.0f;  // (a moment to look at it wound, then on)
      }
    }
    if (demoWinding == DEMO_RUNS && viewAge > VIEW_SECONDS && handsOff) showView(viewIndex + 1, false);
  }

  // --- The watch ------------------------------------------------------------
  bool winding = false;
  if (letDownNow) mech.letDown(LET_DOWN_SPEED * dt, LET_DOWN_TO);
  else winding = windNow && mech.turnCrown(CROWN_SPEED * dt) > 0;
  mech.update(dt);

  // --- The camera -----------------------------------------------------------
  if (!fixedView) {
    viewTarget = presetView(viewIndex);
    // (it never stands quite still: the reflections live from that)
    const float sway = (autoDemo && untouched > HANDS_OFF_SECONDS) ? 1.0f : 0.25f;
    const float yaw = viewTarget.yaw + userYaw + sway * 9.0f * DEG * std::sin(frame.time * 0.37f);
    const float pitch = viewTarget.pitch + userPitch + sway * 5.0f * DEG * std::sin(frame.time * 0.29f + 1.0f);
    viewTarget.yaw = clampf(yaw, -YAW_LIMIT, YAW_LIMIT);
    viewTarget.pitch = clampf(pitch, -PITCH_LIMIT, PITCH_LIMIT);
    // (the user's part stays within what the limits leave of it)
    userYaw = clampf(userYaw, -2 * YAW_LIMIT, 2 * YAW_LIMIT);
    userPitch = clampf(userPitch, -2 * PITCH_LIMIT, 2 * PITCH_LIMIT);
    viewTarget.span *= userZoom;
    const float k = dt > 0 ? 1 - std::exp(-dt * 3.2f) : 1.0f;
    view.yaw += (viewTarget.yaw - view.yaw) * k;
    view.pitch += (viewTarget.pitch - view.pitch) * k;
    view.span += (viewTarget.span - view.span) * k;
    view.focus = view.focus + (viewTarget.focus - view.focus) * k;
    view.distance = viewTarget.distance;
  }

  // --- The scene ------------------------------------------------------------
  // How finely: by the view, and then by the renderer's memory. The view
  // says which level of detail its size asks for; a view that shows more of
  // the watch than that level has room for (the movement at the middle level
  // with all of the case around it, on the way from one view to the next) is
  // built again one level less finely, in this same frame, so that nothing
  // is ever drawn with holes. The level that did not fit is left alone for a
  // while, or until the view has come closer, and then taken up again only
  // if it leaves some room: the picture does not go back and forth.
  Fineness fineness = finenessFor(view.span, screenH);
  if (forcedDetail >= 0) {
    fineness.detail = forcedDetail;
    r.level = DETAIL_COUNT;  // (as given: it is not the rows' business)
    if (tracing) std::printf("budget: frame at %.2f s\n", (double)frame.time);
    scene.build(r.g3d, parts, materials, mech.state(), view, aspect(), fineness, tracing);
  } else {
    int level = fineness.detail;
    if (level > rowsLevel.load()) level = rowsLevel.load();
    if (rowsHold.load() > 0) rowsHold.fetch_sub(1);
    const bool known = tight.frames > 0 && view.span > tight.span * RETRY_CLOSER;
    if (tight.frames > 0) tight.frames--;
    if (known && level >= tight.level) level = tight.level > LEVEL_BARE ? tight.level - 1 : LEVEL_BARE;
    const bool glass = fineness.glass;
    for (bool again = false;; again = true) {
      fineness.detail = level < DETAIL_FAR ? DETAIL_FAR : level;
      fineness.glass = glass && level >= DETAIL_FAR;
      if (tracing) std::printf("budget: frame at %.2f s\n", (double)frame.time);
      scene.build(r.g3d, parts, materials, mech.state(), view, aspect(), fineness, tracing);
      if (again) rebuilt++;
      const g3::Stats st = r.g3d.getStats();
      // (a level that has failed before is back when it leaves some room)
      const bool returning = level >= tight.level;
      const bool fits = st.triDropped == 0 &&
                        (!returning || st.triBytes * 1000 <= st.triBytesTotal * (size_t)ROOM_TO_RETURN);
      if (fits) {
        if (returning) tight.level = level + 1;
        break;
      }
      tight = {level, view.span, RETRY_FRAMES};
      if (level <= LEVEL_BARE) break;  // (nothing less to draw)
      level--;
    }
    r.level = level;
  }
  r.g3d.beginRender();
  r.rendering = true;
  r.counted = false;
  r.rowsDrawn.store(0);
  r.fineness = fineness;

  // What draw() puts on top of it
  Shown &s = r.shown;
  const int shown = (int)mech.shownSeconds();
  const int hour = shown / 3600;
  std::snprintf(s.timeText, sizeof(s.timeText), "%d:%02d:%02d", hour == 0 ? 12 : hour, shown / 60 % 60, shown % 60);
  s.viewName = fixedView ? "" : PRESETS[viewIndex].name;
  s.reservePermille = (int)(mech.state().wound * 1000.0f + 0.5f);
  s.hud = hudAge < HUD_SECONDS;
  s.gauge = s.hud || winding || letDownNow;
  s.winding = winding;
  s.lidOpen = mech.lidOpen();
  s.demo = autoDemo;
  s.pressed = pressed;
  built = true;
}

void draw(g2::Graphics2D &g, int y, int rows, int core) {
  if (!ready) {
    g.clear(g2::Colors::BLACK);
    return;
  }
  Renderer &r = renderers[front];
  if (!r.rendering) return;  // (no frame yet)
  r.g3d.render(core, 0, (int16_t)y, (int16_t)screenW, (int16_t)rows, g.target());

  // The time the hands show and what is left of the spring, top left
  const Shown &s = r.shown;
  constexpr g2::Color INK = 0xFFE8D9A8, DIM = 0xFFA89F84, PANEL = 0xA0101218, LINE = 0xFF5A5546;
  constexpr g2::Color EDGE = 0xFF14161E;
  const int controlsTop = controlRect(0).y;
  const int gaugeW = (screenW - 12 < 50) ? (screenW - 12) : 50;
  if (y < 30 && s.gauge && gaugeW > 0) {
    g.fillRect(6, 20, gaugeW, 3, 0xFF2A2A30);
    g.fillRect(6, 20, s.reservePermille * gaugeW / 1000, 3, s.reservePermille < 220 ? 0xFFE0603A : 0xFFD8B050);
  }
  if (s.hud && (y < 30 || y + rows > controlsTop - 1)) {
    g.setFont(&g2::ShapoSansP_s12c09a01w02);
    if (y < 30) {
      // (outlined: the dial may be behind them)
      g.setTextOutline(EDGE);
      g.setTextColor(INK);
      g.drawString(6, 4, s.timeText);
      const int timeW = g.textMetrics(s.timeText).width;
      const int viewW = g.textMetrics(s.viewName).width;
      if (s.viewName[0] != '\0' && 6 + timeW + 6 <= screenW - 6 - viewW) {
        g.setTextColor(DIM);
        g.drawString(screenW - 6 - viewW, 4, s.viewName);
      }
      g.setTextOutline(g2::Colors::TRANSPARENT);
    }
    // The controls, bottom
    if (y + rows > controlsTop - 1) {
      bool useShort = false;
      for (int i = 0; i < CONTROL_COUNT; i++) {
        if (g.textMetrics(CONTROL_NAMES[i]).inkWidth > controlRect(i).width - 4) useShort = true;
      }
      for (int i = 0; i < CONTROL_COUNT; i++) {
        const g2::Rect rect = controlRect(i);
        const bool lit = (i == CONTROL_WIND && s.winding) || (i == CONTROL_LID && s.lidOpen) ||
                         (i == CONTROL_AUTO && s.demo) || i == s.pressed;
        g.fillRoundRect(rect, 4, lit ? 0xC0403A24 : PANEL);
        g.drawRoundRect(rect, 4, lit ? INK : LINE);
        g.setTextColor(lit ? INK : DIM);
        const char *label = useShort ? CONTROL_SHORT_NAMES[i] : CONTROL_NAMES[i];
        const g2::TextMetrics m = g.textMetrics(label);
        g.drawString(rect.x + (rect.width - m.inkWidth) / 2 - m.inkX, rect.y + (rect.height - m.inkHeight) / 2 - m.inkY,
                     label);
      }
    }
  }

  // Whoever draws the last rows of the frame, on whichever core: the
  // renderer knows then what the frame took
  if (r.rowsDrawn.fetch_add(rows) + rows >= screenH) account(r, true);
}

}  // namespace app
