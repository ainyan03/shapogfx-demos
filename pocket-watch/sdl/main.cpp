// The pocket watch in a window on the PC (SDL2): the application of ../app/
// drawn in strips into a frame buffer of the board's size, as a board would
// draw it, and shown scaled up.
//
//   pocket_watch [options]
//     --scale N       window pixels per pixel of the screen (default 3)
//     --strip ROWS    rows per strip (default app::STRIP_ROWS; 0: one strip)
//     --size WxH      the size of the screen (default: the 320x240 boards';
//                     480x480 is the other board's)
//     -x LINE         a line for app::hooks.command, after setup(); may be
//                     given several times (README.md lists the commands)
//     --smoke FRAMES  no window on the desktop and no waiting: draw FRAMES
//                     frames of 1/30 s through the same path, print the
//                     application's report and exit. The exit code is 0 only
//                     if what the window's renderer shows is the frame
//                     buffer.
//     --frames N      in the window: quit after N frames, with the report
//                     and the exit code of --smoke (a check of the window's
//                     own path, which --smoke does not take)
//     --shot FILE     with --smoke or --frames: write the last frame as a
//                     PNG file
//
//   Mouse: drag turns the watch; the wheel zooms; the buttons along the
//   bottom of the screen are the application's own.
//   Keys:  arrows turn the watch, + and - zoom
//          Space (hold) winds the crown        L  opens and closes the lid
//          V  next view   1..5  a view         A  the demo on and off
//          T  set the hands to the PC's time   P  write a PNG of the screen
//          Esc or Q quits

#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "app.hpp"

namespace g2 = shapoco::gfx2d;

void *platform::alloc(size_t bytes, Memory) { return std::aligned_alloc(16, (bytes + 15) & ~(size_t)15); }

bool platform::localTime(std::tm &out) {
  const std::time_t now = std::time(nullptr);
  localtime_r(&now, &out);
  return true;
}

namespace {

int W = SCREEN_W, H = SCREEN_H;  // (--size: another board's screen)
constexpr float SMOKE_STEP = 1.0f / 30.0f;
constexpr uint64_t MIN_FRAME_MS = 8;  // the window draws 125 frames a second at most

std::vector<uint16_t> fb;      // the frame as the panel of a board gets it: RGB565, bytes swapped
std::vector<uint16_t> shown;   // the same in the byte order of the PC, for the texture
int stripRows = app::STRIP_ROWS;
g2::Graphics2D gfx;
SDL_Renderer *renderer = nullptr;
SDL_Texture *texture = nullptr;

// Draw the frame in strips, top to bottom, as a board does
void drawScreen() {
  for (int y = 0; y < H; y += stripRows) {
    const int rows = (H - y < stripRows) ? H - y : stripRows;
    gfx.setTarget({g2::PixelFormat::RGB565_SWAPPED, (int16_t)W, (int16_t)rows, (uint32_t)(W * 2),
                   fb.data() + (size_t)y * W});
    gfx.resetTransform();
    gfx.translate(0.0f, (float)-y);
    app::draw(gfx, y, rows, 0);
  }
}

void present() {
  for (size_t i = 0; i < fb.size(); i++) shown[i] = (uint16_t)((fb[i] >> 8) | (fb[i] << 8));
  SDL_UpdateTexture(texture, nullptr, shown.data(), W * 2);
  SDL_RenderClear(renderer);
  SDL_RenderCopy(renderer, texture, nullptr, nullptr);
  SDL_RenderPresent(renderer);
}

// --- PNG (stored, not compressed: no library needed) ------------------------

uint32_t crc32(const uint8_t *p, size_t n) {
  static uint32_t table[256];
  if (!table[1]) {
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t c = i;
      for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      table[i] = c;
    }
  }
  uint32_t crc = ~0u;
  for (size_t i = 0; i < n; i++) crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
  return ~crc;
}

void put32(std::vector<uint8_t> &v, uint32_t x) {
  for (int s = 24; s >= 0; s -= 8) v.push_back((uint8_t)(x >> s));
}

void chunk(std::FILE *f, const char *type, const std::vector<uint8_t> &data) {
  std::vector<uint8_t> v;
  put32(v, (uint32_t)data.size());
  v.insert(v.end(), type, type + 4);
  v.insert(v.end(), data.begin(), data.end());
  put32(v, crc32(v.data() + 4, v.size() - 4));
  std::fwrite(v.data(), 1, v.size(), f);
}

bool writePng(const char *path) {
  std::vector<uint8_t> raw;
  for (int y = 0; y < H; y++) {
    raw.push_back(0);  // filter: none
    for (int x = 0; x < W; x++) {
      const uint16_t c = shown[(size_t)y * W + x];
      const int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
      raw.push_back((uint8_t)((r << 3) | (r >> 2)));
      raw.push_back((uint8_t)((g << 2) | (g >> 4)));
      raw.push_back((uint8_t)((b << 3) | (b >> 2)));
    }
  }
  std::vector<uint8_t> z = {0x78, 0x01};
  uint32_t a = 1, b = 0;
  for (uint8_t v : raw) {
    a = (a + v) % 65521;
    b = (b + a) % 65521;
  }
  for (size_t off = 0; off < raw.size();) {
    const size_t n = raw.size() - off < 65535 ? raw.size() - off : 65535;
    z.push_back(off + n == raw.size() ? 1 : 0);
    z.push_back((uint8_t)n);
    z.push_back((uint8_t)(n >> 8));
    z.push_back((uint8_t)~n);
    z.push_back((uint8_t)(~n >> 8));
    z.insert(z.end(), raw.begin() + (long)off, raw.begin() + (long)(off + n));
    off += n;
  }
  put32(z, (b << 16) | a);

  std::FILE *f = std::fopen(path, "wb");
  if (!f) return false;
  static const uint8_t SIGNATURE[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  std::fwrite(SIGNATURE, 1, 8, f);
  std::vector<uint8_t> head;
  put32(head, (uint32_t)W);
  put32(head, (uint32_t)H);
  head.insert(head.end(), {8, 2, 0, 0, 0});  // 8 bits, RGB
  chunk(f, "IHDR", head);
  chunk(f, "IDAT", z);
  chunk(f, "IEND", {});
  return std::fclose(f) == 0;
}

// --- Input -------------------------------------------------------------------

void command(const char *line) {
  if (app::hooks.command) app::hooks.command(line);
}

uint16_t heldButtons() {
  const uint8_t *keys = SDL_GetKeyboardState(nullptr);
  uint16_t b = 0;
  if (keys[SDL_SCANCODE_UP]) b |= app::BUTTON_UP;
  if (keys[SDL_SCANCODE_DOWN]) b |= app::BUTTON_DOWN;
  if (keys[SDL_SCANCODE_LEFT]) b |= app::BUTTON_LEFT;
  if (keys[SDL_SCANCODE_RIGHT]) b |= app::BUTTON_RIGHT;
  if (keys[SDL_SCANCODE_SPACE]) b |= app::BUTTON_A;
  if (keys[SDL_SCANCODE_L]) b |= app::BUTTON_B;
  if (keys[SDL_SCANCODE_A]) b |= app::BUTTON_X;
  if (keys[SDL_SCANCODE_V]) b |= app::BUTTON_Y;
  return b;
}

// The pointer in pixels of the screen, from the window's (the renderer
// scales and centers the screen in it)
app::Pointer pointerNow() {
  int mx = 0, my = 0;
  const uint32_t buttons = SDL_GetMouseState(&mx, &my);
  float x = 0, y = 0;
  SDL_RenderWindowToLogical(renderer, mx, my, &x, &y);
  app::Pointer p = {};
  const bool inside = x >= 0 && y >= 0 && x < (float)W && y < (float)H;
  p.x = (int16_t)(x < 0 ? 0 : x >= (float)W ? W - 1 : (int)x);
  p.y = (int16_t)(y < 0 ? 0 : y >= (float)H ? H - 1 : (int)y);
  p.down = (buttons & SDL_BUTTON_LMASK) != 0;
  p.hover = !p.down && inside;
  return p;
}

const char *rendererName() {
  SDL_RendererInfo info = {};
  return SDL_GetRendererInfo(renderer, &info) == 0 ? info.name : "?";
}

// Does the window's renderer show the frame buffer? Compares pixels of its
// output with those of the frame (colors within the rounding of RGB565).
bool rendererShowsFrame() {
  // (what a renderer holds after it has presented is not defined: draw the
  // frame again and read before presenting)
  SDL_RenderClear(renderer);
  SDL_RenderCopy(renderer, texture, nullptr, nullptr);
  // (the screen is shown at a whole scale in the middle of the window, and
  // reading without a rectangle reads just that part)
  float sx = 1, sy = 1;
  SDL_RenderGetScale(renderer, &sx, &sy);
  const int scale = sx < 1.5f ? 1 : (int)(sx + 0.5f);
  std::vector<uint32_t> out((size_t)W * scale * H * scale);
  if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, out.data(), W * scale * 4) != 0) {
    std::fprintf(stderr, "SDL_RenderReadPixels: %s\n", SDL_GetError());
    return false;
  }
  int wrong = 0;
  for (int y = 0; y < H; y++) {
    for (int x = 0; x < W; x++) {
      const uint16_t c = shown[(size_t)y * W + x];
      const int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
      const uint32_t o = out[(size_t)(y * scale + scale / 2) * W * scale + x * scale + scale / 2];
      const int dr = (int)((o >> 16) & 255) - r, dg = (int)((o >> 8) & 255) - g, db = (int)(o & 255) - b;
      if (dr < 0 || dr > 7 || dg < 0 || dg > 3 || db < 0 || db > 7) wrong++;
    }
  }
  std::printf("window: %d of %d pixels differ from the frame buffer\n", wrong, W * H);
  return wrong == 0;
}

}  // namespace

void platform::drawFrame() {
  drawScreen();
  if (renderer) present();
}

int main(int argc, char **argv) {
  int scale = 3, smoke = 0, limit = 0;
  std::string shot;
  std::vector<std::string> commands;
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    const char *v = (i + 1 < argc) ? argv[i + 1] : "";
    if (!std::strcmp(a, "--scale")) scale = std::atoi(v), i++;
    else if (!std::strcmp(a, "--strip")) stripRows = std::atoi(v), i++;
    else if (!std::strcmp(a, "--size") && std::sscanf(v, "%dx%d", &W, &H) == 2 && W > 0 && H > 0) i++;
    else if (!std::strcmp(a, "--smoke")) smoke = std::atoi(v), i++;
    else if (!std::strcmp(a, "--frames")) limit = std::atoi(v), i++;
    else if (!std::strcmp(a, "--shot")) shot = v, i++;
    else if (!std::strcmp(a, "-x")) commands.push_back(v), i++;
    else {
      const bool help = !std::strcmp(a, "-h") || !std::strcmp(a, "--help");
      std::fprintf(help ? stdout : stderr,
                   "usage: pocket_watch [--scale N] [--strip ROWS] [--size WxH] [-x LINE]...\n"
                   "                    [--smoke FRAMES | --frames FRAMES] [--shot FILE.png]\n"
                   "  mouse: drag turns the watch, the wheel zooms\n"
                   "  keys:  arrows turn, +/- zoom, Space winds, L lid, V view, 1..5 a view, A demo,\n"
                   "         T set the hands, P write a PNG, Esc quits\n");
      return help ? 0 : 1;
    }
  }
  if (scale < 1) scale = 1;
  if (scale > 8) scale = 8;
  if (stripRows <= 0 || stripRows > H) stripRows = H;

  // (the smoke run needs no desktop: SDL's dummy video driver and its
  // software renderer take the same calls)
  if (smoke > 0) SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");  // nearest: the pixels of the screen stay pixels
  SDL_Window *window = SDL_CreateWindow("Pocket watch - ShapoGFX", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                        W * scale, H * scale, smoke > 0 ? 0 : SDL_WINDOW_RESIZABLE);
  if (window) {
    renderer = SDL_CreateRenderer(window, -1, smoke > 0 ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_PRESENTVSYNC);
    if (!renderer && smoke == 0) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
  }
  if (renderer) texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, W, H);
  if (!texture) {
    std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
    return 1;
  }
  SDL_RenderSetLogicalSize(renderer, W, H);
  SDL_RenderSetIntegerScale(renderer, SDL_TRUE);

  fb.assign((size_t)W * H, 0);
  shown.assign((size_t)W * H, 0);
  const size_t bytes = g2::Graphics2D::arenaBytes(16384);
  gfx.init(platform::alloc(bytes, platform::Memory::FAST), bytes);

  app::setup(W, H);
  for (const std::string &line : commands) command(line.c_str());

  int code = 0;
  if (smoke > 0) {
    for (int n = 0; n < smoke; n++) {
      const app::Frame frame = {(float)n * SMOKE_STEP, n ? SMOKE_STEP : 0.0f, {}, 0};
      app::update(frame);
      if (app::hooks.present) app::hooks.present();
      drawScreen();
      present();
    }
    command("report");
    if (!rendererShowsFrame()) code = 2;
  } else {
    const uint64_t perSecond = SDL_GetPerformanceFrequency();
    const uint64_t start = SDL_GetPerformanceCounter();
    uint64_t before = start, titleAt = start;
    int frames = 0, shots = 0, total = 0;
    bool first = true;
    for (bool running = true; running;) {
      SDL_Event e;
      while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) running = false;
        if (e.type == SDL_MOUSEWHEEL && e.wheel.y != 0) command(e.wheel.y > 0 ? "zoom 0.9" : "zoom 1.11");
        if (e.type != SDL_KEYDOWN || e.key.repeat) continue;
        const SDL_Keycode key = e.key.keysym.sym;
        if (key == SDLK_ESCAPE || key == SDLK_q) running = false;
        else if (key >= SDLK_1 && key <= SDLK_5) command(("view " + std::to_string(key - SDLK_1)).c_str());
        else if (key == SDLK_PLUS || key == SDLK_EQUALS || key == SDLK_KP_PLUS) command("zoom 0.85");
        else if (key == SDLK_MINUS || key == SDLK_KP_MINUS) command("zoom 1.18");
        else if (key == SDLK_t) command("set");
        else if (key == SDLK_p) {
          char name[32];
          std::snprintf(name, sizeof(name), "pocket_watch_%03d.png", shots++);
          std::printf("%s %s\n", writePng(name) ? "wrote" : "cannot write", name);
        }
      }
      const uint64_t now = SDL_GetPerformanceCounter();
      float dt = (float)((double)(now - before) / (double)perSecond);
      before = now;
      if (dt > 0.1f) dt = 0.1f;  // (the window was dragged, the PC slept)
      const app::Frame frame = {(float)((double)(now - start) / (double)perSecond), first ? 0.0f : dt, pointerNow(),
                                heldButtons()};
      first = false;
      app::update(frame);
      if (app::hooks.present) app::hooks.present();
      drawScreen();
      present();
      // (where presenting does not wait for the display -- a window that is
      // not on a screen, a renderer without vsync -- do not spin)
      const uint64_t took = (SDL_GetPerformanceCounter() - now) * 1000 / perSecond;
      if (took < MIN_FRAME_MS) SDL_Delay((Uint32)(MIN_FRAME_MS - took));
      frames++;
      if (++total == limit) running = false;
      if (now - titleAt >= perSecond) {
        char title[64];
        std::snprintf(title, sizeof(title), "Pocket watch - ShapoGFX - %d fps", frames);
        SDL_SetWindowTitle(window, title);
        frames = 0;
        titleAt = now;
      }
    }
    command("report");
    if (limit > 0) {
      const double seconds = (double)(SDL_GetPerformanceCounter() - start) / (double)perSecond;
      std::printf("window: %d frames in %.2f s (%s, %s)\n", total, seconds, SDL_GetCurrentVideoDriver(),
                  rendererName());
      if (total < limit || !rendererShowsFrame()) code = 2;  // (closed by hand: not a check)
    }
  }
  if ((smoke > 0 || limit > 0) && !shot.empty() && !writePng(shot.c_str())) {
    std::fprintf(stderr, "cannot write %s\n", shot.c_str());
    code = 1;
  }
  SDL_DestroyTexture(texture);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return code;
}
