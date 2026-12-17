#pragma once

// Drawing blocks of PortalRetro (src/ui/xmb_brick.cpp) for its sub-pages:
// App Store, My Apps, Wi-Fi, Bluetooth, storage, system info and update use
// them in brick mode so every page looks like the home screen.
//
// A page draws between page_begin() and page_end(): 768 units high, as wide
// as the panel's aspect needs (width()).

#include <string>
#include <vector>

#include "ui/brick_theme.hpp"
#include "ui/renderer.hpp"

namespace portal::brick {

constexpr float kMargin = 48.0f;
constexpr float kHeight = 768.0f;
constexpr float kTitleY = 82.0f;     // page title, in the tab row
constexpr float kContentY = 156.0f;  // first content row
constexpr float kFooterY = 724.0f;

// Width of the drawing space of the current frame.
float width();

struct Hint {
  const char* button;  // "A", "B", "X", "Y"
  std::string label;
};

// Starts a page: background, header with clock and battery, title with an
// accent bar and an optional status text on the right.
void page_begin(Renderer& r, const BrickTheme& th, bool clock_12h, bool show_pct, const std::string& title,
                const std::string& status = {}, int accent = 3);
// Footer with button hints and the text on the right; restores the
// renderer's logical size.
void page_end(Renderer& r, const BrickTheme& th, const std::vector<Hint>& hints, const std::string& right);

enum class Tone { Dim, Good, Accent, Warn, Text };
Color4 tone_color(const BrickTheme& th, Tone t, int accent = 3);

// One row of a card list: icon (optional), title, up to two lines below,
// a tag on the right.
struct Row {
  std::string icon;
  std::string title;
  std::string sub;
  std::string meta;
  std::string tag;
  Tone tone = Tone::Dim;
  bool selectable = true;
};

// A scrolling card list from y down to the footer; keeps the cursor row in
// view. row_h includes the gap below each card.
void list(Renderer& r, const BrickTheme& th, const std::vector<Row>& rows, int cursor, float y, float row_h,
          int accent = 3);

void card(Renderer& r, const BrickTheme& th, float x, float y, float w, float h, bool focused, float a = 1.0f);
void focus(Renderer& r, const BrickTheme& th, float x, float y, float w, float h, Color4 col);
std::string fit(Renderer& r, const std::string& text, int size_px, float max_w);

// A dialog card in the middle of the page (dims what is behind it).
void dialog(Renderer& r, const BrickTheme& th, const std::string& title, const std::vector<std::string>& items,
            int cursor, int accent = 3);

}  // namespace portal::brick
