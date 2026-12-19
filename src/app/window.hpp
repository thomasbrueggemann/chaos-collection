#pragma once
namespace cc {
// Opens the raylib window without ever asking the OS for something it cannot place.
// GLFW/Cocoa aborts (NSInternalInconsistencyException in -[NSWindow _reallySetFrame:], window origin overflowing INT_MAX)
// when the requested window is wider or taller than the display's usable area, so the window is created small and then
// sized to fit: `fit` clamps it to the monitor and centres it (live windows), otherwise it keeps the requested size
// (hidden windows for screenshots, which never get placed on screen).
void openWindow(int w, int h, const char* title, bool fit, unsigned flags);
// Re-fit an open window to the usable area of the monitor it is on.
void fitWindowToMonitor(int wantW, int wantH);
// Ask for the keyboard: a program started from a terminal may open behind it.
void bringToFront();
}  // namespace cc
