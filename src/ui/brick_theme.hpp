#pragma once

#include <string>
#include <vector>

#include "ui/renderer.hpp"

namespace portal {

// A colour scheme of the Brick home screen (PortalRetro). The Brick has no XMB
// and no XMB themes; these replace them. Picked under System > Themes.
struct BrickTheme {
  const char* id;
  const char* name_en;
  const char* name_de;
  Color4 bg_top, bg_bottom;  // vertical gradient
  Color4 card, card_hi;      // tiles, focused tile
  Color4 text, sub, dim;     // title, secondary, hints
  Color4 accent[4];          // tab colours and the logo stripe
  Color4 on_accent;          // text on an accent pill
  float radius;              // corner radius of tiles (0 = square, pixel look)
  float scanlines;           // alpha of the CRT lines, 0 = none
  bool pixel;                // pixel font, square corners, hard shadows
};

const std::vector<BrickTheme>& brick_themes();
// The theme with this id, else the first one.
const BrickTheme& brick_theme(const std::string& id);
int brick_theme_index(const std::string& id);
const char* brick_theme_name(const BrickTheme& t, bool german);

// Gradient plus scanlines over w x h (in the renderer's logical size).
void draw_brick_background(Renderer& r, const BrickTheme& t, float w, float h);

}  // namespace portal
