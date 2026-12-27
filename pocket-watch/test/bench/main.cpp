// Deterministic fixed-input benchmark runner for representative views.
//
// Runs one view in its own process so app.cpp's cumulative stats ("report")
// measure that single view cleanly, with fixed clock, fixed dt (1/30 s), and
// fixed button inputs. Also verifies zero dynamic allocations during frame
// update/draw.
//
//   watch_bench <WxH> <scene>
//     scenes: watch, movement, escapement, winding, profile, lid_half,
//             corner_nw, corner_ne, corner_sw, corner_se

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>
#include <vector>

#include "app.hpp"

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

bool platform::localTime(std::tm &out) {
  out = {};
  out.tm_year = 2026 - 1900;
  out.tm_mon = 0;
  out.tm_mday = 1;
  out.tm_hour = 10;
  out.tm_min = 8;
  out.tm_sec = 42;
  return true;
}

namespace {

int W = SCREEN_W, H = SCREEN_H;
constexpr float STEP = 1.0f / 30.0f;
std::vector<uint16_t> fb;
g2::Graphics2D gfx[2];

void drawScreen() {
  const int stripRows = H >= 400 ? 24 : app::STRIP_ROWS;
  int strip = 0;
  for (int y = 0; y < H; y += stripRows, strip++) {
    const int rows = (H - y < stripRows) ? H - y : stripRows;
    const int core = (app::DRAW_CORES > 1) ? (strip & 1) : 0;
    gfx[core].setTarget({g2::PixelFormat::RGB565_SWAPPED, (int16_t)W, (int16_t)rows, (uint32_t)(W * 2),
                         fb.data() + (size_t)y * W});
    gfx[core].resetTransform();
    gfx[core].translate(0.0f, (float)-y);
    app::draw(gfx[core], y, rows, core);
  }
}

struct SceneSpec {
  const char *name;
  const char *cmd1;
  const char *cmd2;
  const char *cmd3;
  const char *perFrameCmd;
  uint16_t buttons;
  int frames;
};

constexpr SceneSpec SCENES[] = {
    {"watch", "auto 0", "lidat 128", "view 0", nullptr, 0, 60},
    {"movement", "auto 0", "lidat 128", "view 1", nullptr, 0, 60},
    {"escapement", "auto 0", "lidat 128", "view 2", nullptr, 0, 60},
    {"winding", "auto 0", "lidat 128", "view 3", nullptr, app::BUTTON_A, 60},
    {"profile", "auto 0", "lidat 128", "view 4", nullptr, 0, 60},
    {"lid_half", "auto 0", "lidat 45", "cam 10 8 3.2 -0.70 0.10 -0.16", "lidat 45", 0, 60},
    {"corner_nw", "auto 0", "lidat 128", "cam -62 -50 2.2 0 0 0", nullptr, 0, 60},
    {"corner_ne", "auto 0", "lidat 128", "cam 62 -50 2.2 0 0 0", nullptr, 0, 60},
    {"corner_sw", "auto 0", "lidat 128", "cam -62 50 2.2 0 0 0", nullptr, 0, 60},
    {"corner_se", "auto 0", "lidat 128", "cam 62 50 2.2 0 0 0", nullptr, 0, 60},
};

const SceneSpec *findScene(const char *name) {
  for (const SceneSpec &s : SCENES) {
    if (std::strcmp(s.name, name) == 0) return &s;
  }
  return nullptr;
}

}  // namespace

void platform::drawFrame() { drawScreen(); }

int main(int argc, char **argv) {
  if (argc != 3) {
    std::fprintf(stderr, "usage: watch_bench <WxH> <scene>\n");
    return 1;
  }
  if (std::sscanf(argv[1], "%dx%d", &W, &H) != 2 || W < 16 || H < 16 || W > 4096 || H > 4096) {
    std::fprintf(stderr, "bad screen size: %s\n", argv[1]);
    return 1;
  }
  const SceneSpec *spec = findScene(argv[2]);
  if (!spec) {
    std::fprintf(stderr, "unknown scene: %s\n", argv[2]);
    return 1;
  }

  fb.assign((size_t)W * H, 0);
  for (g2::Graphics2D &g : gfx) {
    const size_t bytes = g2::Graphics2D::arenaBytes(16384);
    g.init(platform::alloc(bytes, platform::Memory::FAST), bytes);
  }

  app::setup(W, H);
  if (spec->cmd1) app::hooks.command(spec->cmd1);
  if (spec->cmd2) app::hooks.command(spec->cmd2);
  if (spec->cmd3) app::hooks.command(spec->cmd3);
  if (std::strcmp(spec->name, "winding") == 0) app::hooks.command("wound 0.30");

  float now = 0.0f;
  g_allocCount = 0;
  for (int i = 0; i < spec->frames; i++) {
    if (spec->perFrameCmd) app::hooks.command(spec->perFrameCmd);
    const app::Frame frame = {now, i == 0 ? 0.0f : STEP, {}, spec->buttons};
    g_allocCounting = true;
    app::update(frame);
    if (app::hooks.present) app::hooks.present();
    drawScreen();
    g_allocCounting = false;
    now += STEP;
  }

  app::hooks.command("report");
  std::printf("bench: screen=%dx%d scene=%s allocs=%d\n", W, H, spec->name, g_allocCount);
  return g_allocCount == 0 ? 0 : 1;
}
