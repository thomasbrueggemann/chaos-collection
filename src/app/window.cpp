#include "app/window.hpp"
#include "raylib.h"
#ifdef __APPLE__
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#include <algorithm>
#include <cstdio>

namespace cc {

void fitWindowToMonitor(int wantW, int wantH) {
  int mon = GetCurrentMonitor();
  int mw = GetMonitorWidth(mon), mh = GetMonitorHeight(mon);
  if (mw <= 0 || mh <= 0) return;
  Vector2 mp = GetMonitorPosition(mon);
  int availW = std::max(640, mw - 24), availH = std::max(400, mh - 120);   // title bar + menu bar + dock
  int w = std::clamp(wantW, 640, availW), h = std::clamp(wantH, 360, availH);
  if (w != GetScreenWidth() || h != GetScreenHeight()) SetWindowSize(w, h);
  int x = (int)mp.x + std::max(0, (mw - w) / 2), y = (int)mp.y + std::max(30, (mh - h) / 2 - 10);
  SetWindowPosition(x, y);
  SetWindowMinSize(640, 360);
  if (w < wantW || h < wantH)
    std::fprintf(stderr, "window %dx%d does not fit this display (%dx%d usable): using %dx%d. F11 toggles full screen.\n", wantW, wantH, availW, availH, w, h);
}

void bringToFront() {
  SetWindowFocused();
#ifdef __APPLE__
  // newer macOS versions ignore the old request while another program is active, the running application may still ask for itself
  using Get = id (*)(Class, SEL); using Act = BOOL (*)(id, SEL, unsigned long);
  if (Class k = objc_getClass("NSRunningApplication"))
    if (id me = ((Get)objc_msgSend)(k, sel_registerName("currentApplication"))) ((Act)objc_msgSend)(me, sel_registerName("activateWithOptions:"), 3ul);
#endif
}

void openWindow(int w, int h, const char* title, bool fit, unsigned flags) {
  bool big = w > 1280 || h > 720;
  if (!big) { InitWindow(w, h, title); return; }
  if (fit) {
    // live window: open small, then size it to what the display can hold
    InitWindow(std::min(w, 1280), std::min(h, 720), title);
    if (IsWindowReady()) fitWindowToMonitor(w, h);
    return;
  }
  // hidden screenshot window: it is never placed on screen, but GLFW still tries to position it. Measure the display with a
  // throw-away window and open the real one no larger than the display (growing a window after InitWindow leaves the GL
  // viewport at the old size, so the size has to be right from the start).
  SetConfigFlags(flags | FLAG_WINDOW_HIDDEN);
  InitWindow(64, 64, title);
  int mon = GetCurrentMonitor(), mw = GetMonitorWidth(mon), mh = GetMonitorHeight(mon);
  CloseWindow();
  if (mw > 0 && mh > 0 && (w > mw - 24 || h > mh - 120)) {
    std::fprintf(stderr, "screenshot window %dx%d does not fit this display (%dx%d): using %dx%d\n", w, h, mw, mh, std::min(w, mw - 24), std::min(h, mh - 120));
    w = std::min(w, mw - 24); h = std::min(h, mh - 120);
  }
  SetConfigFlags(flags | FLAG_WINDOW_HIDDEN);
  InitWindow(w, h, title);
}

}  // namespace cc
