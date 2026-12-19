#pragma once
// Buttons and keys as the player knows them, drawn the same on every screen.
#include "input/input.hpp"
#include "sim/practice.hpp"
#include "ui/draw.hpp"

namespace cc {
ui::GlyphSet glyphsFor(const Device* d);
void drawGlyph(const Device* d, Btn b, float x, float y, float r, bool on = false, float glow = 0);                                   // Btn::COUNT = the stick
float glyphWidth(const Device* d, Btn b, float r);
void drawCmdIcon(PCmd c, float x, float y, float r, Color k);
}  // namespace cc
