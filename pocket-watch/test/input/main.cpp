// The application under the pointer and the buttons of a board, without a
// window: feeds app::update() what a touch screen and a pad would, draws
// every frame in strips as the board's main does (with config.hpp's
// DRAW_CORES and STRIP_ROWS), and checks that each input does its work.
//
//   watch_input [DIR [DETAIL]]   writes the screen after each step to
//                                DIR/*.bmp; with DETAIL the watch is drawn
//                                at that level of detail (the command
//                                "detail"), whatever the view
//
// Exit code 0: every input changed what it should. ./check.sh runs this
// built with the boards' config.hpp (two drawing cores, small strips:
// watch_input) and with test/input/one_core/config.hpp (one core, tall
// strips: watch_input_1), and compares the screens of the two. For that
// comparison the level of detail is given: left to itself the watch draws
// as finely as the triangles fit the renderer's memory, and a renderer for
// one core has more room for them than one for two (their records are
// smaller), so the two would show the same watch at different levels now
// and then.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <new>
#include <string>
#include <vector>

#include "app.hpp"

// Count dynamic allocations during app::update() / present() / draw().
static bool g_allocCounting = false;
static int g_allocCount = 0;

void *operator new(size_t bytes) {
  if (g_allocCounting) g_allocCount++;
  if (void *p = std::malloc(bytes ? bytes : 1)) return p;
  throw std::bad_alloc();
}
void *operator new[](size_t bytes) {
  if (g_allocCounting) g_allocCount++;
  if (void *p = std::malloc(bytes ? bytes : 1)) return p;
  throw std::bad_alloc();
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, size_t) noexcept { std::free(p); }
void operator delete[](void *p, size_t) noexcept { std::free(p); }

namespace g2 = shapoco::gfx2d;

void *platform::alloc(size_t bytes, Memory) { return std::aligned_alloc(16, (bytes + 15) & ~(size_t)15); }

// (a fixed time: the screens are the same in every run)
bool platform::localTime(std::tm &out) {
  out = {};
  out.tm_hour = 10, out.tm_min = 8, out.tm_sec = 42;
  return true;
}

namespace {

constexpr int W = SCREEN_W, H = SCREEN_H;
constexpr float STEP = 1.0f / 30.0f;
using Screen = std::vector<uint16_t>;

Screen fb((size_t)W * H);
g2::Graphics2D gfx[2];
std::string dir = ".";
float now = 0;
bool first = true;
int failed = 0;

// As a board with two drawing cores does it: the strips go to the cores in
// turn (here one after the other)
void drawScreen() {
  int strip = 0;
  for (int y = 0; y < H; y += app::STRIP_ROWS, strip++) {
    const int rows = (H - y < app::STRIP_ROWS) ? H - y : app::STRIP_ROWS;
    const int core = (app::DRAW_CORES > 1) ? (strip & 1) : 0;
    gfx[core].setTarget({g2::PixelFormat::RGB565_SWAPPED, (int16_t)W, (int16_t)rows, (uint32_t)(W * 2),
                         fb.data() + (size_t)y * W});
    gfx[core].resetTransform();
    gfx[core].translate(0.0f, (float)-y);
    app::draw(gfx[core], y, rows, core);
  }
}

void frames(int n, app::Pointer pointer, uint16_t buttons) {
  for (int i = 0; i < n; i++) {
    const app::Frame frame = {now, first ? 0.0f : STEP, pointer, buttons};
    first = false;
    g_allocCounting = true;
    app::update(frame);
    // (a board with two drawing cores shows the frame update() has built
    // when the one before it is on the panel)
    if (app::hooks.present) app::hooks.present();
    drawScreen();
    g_allocCounting = false;
    now += STEP;
  }
}

uint16_t rgb565(const Screen &s, int x, int y) {
  const uint16_t c = s[(size_t)y * W + x];
  return (uint16_t)((c >> 8) | (c << 8));
}

void save(const char *name) {
  const std::string path = dir + "/" + name + ".bmp";
  std::FILE *f = std::fopen(path.c_str(), "wb");
  if (!f) {
    std::printf("input: cannot write %s\n", path.c_str());
    failed++;
    return;
  }
  const int row = W * 3, size = 54 + row * H;
  uint8_t head[54] = {'B', 'M'};
  auto put = [&](int at, uint32_t v) {
    for (int i = 0; i < 4; i++) head[at + i] = (uint8_t)(v >> (8 * i));
  };
  put(2, (uint32_t)size), put(10, 54), put(14, 40), put(18, W), put(22, H), put(26, 1 | (24 << 16));
  put(34, (uint32_t)(row * H));
  std::fwrite(head, 1, sizeof(head), f);
  for (int y = H - 1; y >= 0; y--) {
    for (int x = 0; x < W; x++) {
      const uint16_t c = rgb565(fb, x, y);
      const uint8_t bgr[3] = {(uint8_t)((c & 31) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c >> 11) << 3)};
      std::fwrite(bgr, 1, 3, f);
    }
  }
  std::fclose(f);
}

// How far the screen is from what it was: the mean difference of a pixel's
// green, in thousandths of full scale. (Not the number of pixels that
// differ: the watch sways a little by itself, which shifts every edge.)
int changed(const Screen &before) {
  long sum = 0;
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      sum += std::abs((int)((rgb565(fb, x, y) >> 5) & 63) - (int)((rgb565(before, x, y) >> 5) & 63));
    }
  }
  return (int)(sum * 1000 / (63L * W * H));
}

// The length of the bar of the spring's reserve, top left (pixels of its
// row that are lit)
int reserveBar() {
  int n = 0;
  for (int x = 6; x < 56; x++) n += (rgb565(fb, x, 21) >> 11) > 20;
  return n;
}

// Is the application's control `index` (WIND, LID, VIEW, AUTO) lit? Its
// frame is bright then: the middle of the top edge
bool controlLit(int index) { return (rgb565(fb, 35 + index * 64 + 29, 218) >> 11) > 20; }

// Do the controls show? Each has its frame then, in one of two colors (lit
// or not, as app.cpp draws them): the middle of the top edge of each
bool controlsShown() {
  const uint16_t plain = g2::colorToRgb565(0xFF5A5546), lit = g2::colorToRgb565(0xFFE8D9A8);
  for (int i = 0; i < 4; i++) {
    const uint16_t c = rgb565(fb, 35 + i * 64 + 29, 218);
    if (c != plain && c != lit) return false;
  }
  return true;
}

void check(bool ok, const char *what, int value, const char *unit) {
  std::printf("input: %-6s %s (%d%s)\n", ok ? "ok" : "FAILED", what, value, unit);
  if (!ok) failed++;
}

// The watch runs by itself, so the screen changes without any input: an
// input counts when it changes much more of the screen than that
// (left alone it changes by some 40 thousandths; the least of the inputs,
// the drag, by some 150)
constexpr int IDLE_MOST = 80, INPUT_LEAST = 120;  // thousandths, see changed()

// A step: `feed` gives the input, then the watch is left alone for `settle`
// frames, and the screen has to differ from the one before the step
template <typename Feed>
void step(const char *name, const char *what, int settle, Feed feed) {
  const Screen before = fb;
  feed();
  frames(settle, {}, 0);
  save(name);
  const int amount = changed(before);
  check(amount >= INPUT_LEAST, what, amount, "/1000 change of the screen");
}

// As step(), for an input that winds: the bar of the reserve has to grow
template <typename Feed>
void winds(const char *name, const char *what, Feed feed) {
  app::hooks.command("wound 0.3");
  frames(2, {}, 0);
  const int before = reserveBar();
  feed();
  save(name);
  const int grown = reserveBar() - before;
  check(before > 0 && grown >= 3, what, grown, " pixels more reserve");
  frames(2, {}, 0);
}

}  // namespace

void platform::drawFrame() { drawScreen(); }

int main(int argc, char **argv) {
  if (argc > 1) dir = argv[1];
  for (g2::Graphics2D &g : gfx) {
    const size_t bytes = g2::Graphics2D::arenaBytes(16384);
    g.init(platform::alloc(bytes, platform::Memory::FAST), bytes);
  }
  app::setup(W, H);
  if (argc > 2) app::hooks.command((std::string("detail ") + argv[2]).c_str());
  app::hooks.command("auto 0");
  app::hooks.command("lid 1");
  frames(90, {}, 0);

  // Nothing touched, for as long as the longest step below: the movement
  // runs and the watch sways
  {
    const Screen before = fb;
    frames(300, {}, 0);
    save("0_open");
    const int amount = changed(before);
    check(amount <= IDLE_MOST, "left alone, the view stays", amount, "/1000 change of the screen");
  }

  // Left alone, nothing lies over the watch. A touch where a control would
  // be brings the controls up and does nothing else: the view stays.
  {
    const bool gone = !controlsShown();
    check(gone, "left alone, the controls are gone", gone, "");
    const Screen before = fb;
    frames(2, {true, 190, 226, false}, 0);
    frames(20, {}, 0);
    save("0_controls");
    const int amount = changed(before);
    check(controlsShown(), "a touch brings the controls up", controlsShown(), "");
    check(amount <= IDLE_MOST, "a touch on a hidden control does nothing else", amount, "/1000 change of the screen");
  }

  // The touch screen
  step("1_dragged", "a drag turns the watch", 30, [] {
    for (int i = 0; i <= 15; i++) {
      frames(1, {true, (int16_t)(200 - i * 80 / 15), (int16_t)(100 + i * 40 / 15), false}, 0);
    }
  });
  step("2_view_tapped", "a tap on VIEW shows the next view", 45, [] { frames(2, {true, 190, 226, false}, 0); });
  step("3_lid_tapped", "a tap on LID closes the lid", 60, [] { frames(2, {true, 128, 226, false}, 0); });
  winds("4_wind_held", "a finger on WIND winds the spring", [] { frames(90, {true, 60, 226, false}, 0); });

  // The buttons of a board
  step("5_button_b", "button B opens the lid", 60, [] { frames(2, {}, app::BUTTON_B); });
  step("6_button_y", "button Y shows the next view", 45, [] { frames(2, {}, app::BUTTON_Y); });
  step("7_turned", "the direction buttons turn the watch", 20,
       [] { frames(25, {}, app::BUTTON_RIGHT | app::BUTTON_UP); });
  winds("8_button_a", "button A winds the spring", [] { frames(90, {}, app::BUTTON_A); });
  const bool demoBefore = controlLit(3);
  bool demoLit = false;
  step("9_demo", "button X starts the demo, which moves on", 300, [&] {
    frames(2, {}, app::BUTTON_X);
    frames(3, {}, 0);
    demoLit = controlLit(3);  // (the controls show for a while after the button)
  });
  check(!demoBefore && demoLit, "AUTO is lit while the demo runs", demoLit, " after the button");
  check(!controlsShown(), "left alone again, the controls go away", !controlsShown(), "");
  check(g_allocCount == 0, "no dynamic allocations during update/draw", g_allocCount, " allocs");

  app::hooks.command("report");
  std::printf("input: %d failed (%d drawing core%s, strips of %d rows)\n", failed, app::DRAW_CORES,
              app::DRAW_CORES > 1 ? "s" : "", app::STRIP_ROWS);
  return failed ? 1 : 0;
}
