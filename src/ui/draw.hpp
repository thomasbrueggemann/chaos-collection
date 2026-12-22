#pragma once
// 2D drawing toolkit: font, outlined comic text, panels, N64 button icons, pictograms.
#include "raylib.h"
#include "sim/game.hpp"
#include <string>

namespace cc::ui {

enum Align { Left, Center, Right };

bool initFont();
Font makeComicFont();   // font_gen.cpp: procedurally drawn all-caps comic lettering
void shutdownFont();
Font& font();

void text(const std::string& s, float x, float y, float size, Color c, Align a = Left, Color outline = Color{20, 15, 40, 255}, float ow = 0.f);
float textWidth(const std::string& s, float size);
void panel(Rectangle r, Color fill, float radius = 0.25f, Color border = Color{20, 15, 40, 255}, float bw = 3.f);
void bar(Rectangle r, float v, Color fill, Color back = Color{30, 25, 50, 255});
// The buttons of one device: an N64 pad (A blue, B green, C yellow with arrows, Z/L/R grey, Start red) or a keyboard with the
// real keys, always drawn as key caps so nobody takes the A button for the A key.
struct GlyphSet { bool keys = false; std::string label[14]; };   // up down left right, then as Btn; an empty direction is an arrow key
void keyCap(float cx, float cy, float w, float h, const std::string& s, Color c, bool on = false, float glow = 0, int arrow = -1);   // arrow: 0 up 1 down 2 left 3 right
void glyph(const GlyphSet& g, Btn b, float x, float y, float r, bool on = false, float glow = 0);                                    // Btn::COUNT = the stick or the four keys
float glyphWidth(const GlyphSet& g, Btn b, float r);
void setGlyphs(const GlyphSet& a, const GlyphSet* b = nullptr);   // whose buttons the following buttonIcon calls show; two sets: both, side by side
void buttonIcon(Btn b, float cx, float cy, float r);
float buttonWidth(Btn b, float r);
float buttonSpan(Btn b, float r);                                 // the whole width of buttonIcon, both sets included
void pictogram(Ico i, float cx, float cy, float r, Color c);
const char* icoLabel(Ico i);
void drawStar(float cx, float cy, float r, Color c, float rot = 0);
void speechBubble(const std::string& text, float x, float y, float size, bool gary, Color tint, int icon);
void orderIcon(int id, float cx, float cy, float r);
Color withAlpha(Color c, float a);
Color shade(Color c, float f);

// ---- comic art direction kit (kit.cpp): one look for every screen ----------------------------------------------------
// palette: ink #140F28, banana #FFDC32, bubblegum #FF6E8C, sky #5AA0EB, cream #FFF8E1, grape #6E4696
enum class Icon : int { None, Play, Pad, Gear, Quit, Truck, Paint, Stripes, Horn, Duck, Wheel, Perk, Sun, Skull, Flag, Next, Again, Garage, Home,
                        Music, Sound, Volume, Screen, Split, Quality, Zoom, Back, Resume, Robot, Kid, Star, Trophy, Flame, Fist, Phone };
Icon iconForLabel(const std::string& label);
void icon(Icon ic, float cx, float cy, float r, Color c, float t = 0.f);
void decisionIcon(PhFx f, float cx, float cy, float r, float t);   // phone_icons.cpp: the picture for every phone decision
void comicButton(Rectangle r, const std::string& label, const std::string& value, Icon ic, bool sel, bool arrows, float t, Color swatch = Color{0, 0, 0, 0});
void sunburst(float cx, float cy, float r, int rays, float rot, Color a, Color b);
void halftone(Rectangle area, Color c, float cell, float t, int corner);   // dots shrinking away from a corner (0 TL, 1 TR, 2 BL, 3 BR)
void hazardStripe(Rectangle r, float t, float h);
void titleBanner(const std::string& s, float cx, float y, float size, Color fill, Color ink, float t, float tilt = -0.02f);
void logoText(const std::string& s, float cx, float y, float size, Color fill, Color ink, float t, float intro, float phase = 0.f);   // letters drop in and bob
void ticket(Rectangle r, Color fill, float tilt);   // cream card with perforation and a hard drop shadow
float easeOutBack(float x);
float easeOutElastic(float x);

}  // namespace cc::ui
