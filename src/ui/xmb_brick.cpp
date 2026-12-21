// PortalRetro: the home screen of the TrimUI Brick (TG3040), which has no XMB,
// and an optional second interface on the Smart Pro (TG5040/TG5050).
// A light, tabbed launcher in the spirit of JukaHub, styled after retro
// consoles, with 15 themes (src/ui/brick_theme.cpp).
//
//   Recent  - last played games as a cover carousel
//   Games   - one tile per console, then that console's game list
//   Apps    - installed PortalOS apps, App Store, My Apps (ports are games)
//   System  - Wi-Fi, Bluetooth, themes, settings pages, update, power
//
// Everything it shows comes from what portal-xmb already loads (games_,
// game_stats_, installed_apps_): no extra scan, no network, no background
// work. It draws 768 units high and as wide as the panel's aspect needs:
// 1024x768 on the Brick, about 1365x768 on the 16:9 Smart Pro, where
// PortalRetro is an optional second interface (boot_ui=brick).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "core/i18n.hpp"
#include "media/retro_scanner.hpp"
#include "ui/brick_draw.hpp"
#include "ui/brick_theme.hpp"
#include "ui/style.hpp"
#include "ui/xmb.hpp"

namespace portal {
namespace {

// Width of the drawing space and console tiles per row; set by begin_brick()
// each frame (update_brick_home() runs between frames and uses g_cols).
float g_w = 1024.0f;
int g_cols = 4;
constexpr float kH = 768.0f;
constexpr float kMargin = 48.0f;
constexpr float kHeaderH = 64.0f;
constexpr float kTabsY = 82.0f;
constexpr float kContentY = 156.0f;
constexpr float kFooterY = 724.0f;
constexpr const char* kStateFile = "/tmp/portal_brick_state";

Color4 with_alpha(Color4 c, float a) {
  c.a *= a;
  return c;
}

std::string fit(Renderer& r, const std::string& text, int size_px, float max_w) {
  return r.fit_text(text, size_px, max_w);
}

std::string upper(std::string s) {
  for (char& c : s) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  }
  return s;
}

bool is_psp_format(const std::string& f) {
  return f == "ISO" || f == "CSO" || f == "CHD" || f == "EBOOT" || f == "PBP";
}

// "today", "yesterday", "3 days ago", or the date.
std::string when_played(Language lang, int64_t t) {
  if (t <= 0) return {};
  const int64_t now = static_cast<int64_t>(std::time(nullptr));
  std::tm a{}, b{};
  const std::time_t tt = static_cast<std::time_t>(t), tn = static_cast<std::time_t>(now);
  localtime_r(&tt, &a);
  localtime_r(&tn, &b);
  const int days = (b.tm_year - a.tm_year) * 365 + (b.tm_yday - a.tm_yday);
  if (days <= 0) return tr(lang, "brick.today");
  if (days == 1) return tr(lang, "brick.yesterday");
  if (days < 7) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), tr(lang, "brick.days_ago"), days);
    return buf;
  }
  char buf[32];
  std::strftime(buf, sizeof(buf), "%d.%m.%Y", &a);
  return buf;
}

struct SystemEntryInfo {
  SettingsEntry id;
  const char* key;
  const char* sub_key;
  const char* icon;
};

// The settings screens, in the order the System tab lists them (two per
// row): connections, look, controls, games, maintenance, system and power.
// The theme picker comes before Display.
constexpr SystemEntryInfo kSystemEntries[] = {
    {SettingsEntry::Wifi, "set.wifi", "brick.wifi_sub", "sub_wifi.png"},
    {SettingsEntry::Bluetooth, "set.bt", "brick.bt_sub", "sub_bluetooth.png"},
    {SettingsEntry::Display, "brick.display", "brick.display_sub", "sub_music_note.png"},
    {SettingsEntry::Controls, "set.controls", "brick.controls_sub", "cat_game.png"},
#ifdef PORTAL_TARGET_TG3040
    {SettingsEntry::Lighting, "brick.rgb", "brick.rgb_sub", "cat_settings.png"},
#else
    {SettingsEntry::Lighting, "set.rgb", "brick.rgb_sp_sub", "cat_settings.png"},
#endif
    {SettingsEntry::Games, "brick.games", "brick.games_sub", "default_game.png"},
#ifdef PORTAL_TARGET_TG3040
    {SettingsEntry::Performance, "brick.perf", "brick.perf_sub", "sub_cfw.png"},
#else
    // Smart Pro: PPSSPP is built in, the page keeps its PSP and fan options.
    {SettingsEntry::Performance, "set.perf", "brick.perf_sp_sub", "sub_cfw.png"},
#endif
    {SettingsEntry::Update, "set.update", "brick.update_sub", "sub_refresh.png"},
    {SettingsEntry::Storage, "set.storage", "brick.storage_sub", "sub_app.png"},
    {SettingsEntry::System, "set.system", "brick.system_sub", "sub_info.png"},
    {SettingsEntry::Power, "brick.power", "brick.power_sub", ""},
};
constexpr int kSystemEntryCount = static_cast<int>(sizeof(kSystemEntries) / sizeof(kSystemEntries[0]));

// Header (wordmark, clock, battery) and the logo stripe; shared by the home
// screen and the settings pages.
// Wi-Fi and Bluetooth for the header, from sysfs (cheap, read every 3 s).
// wifi_bars: -1 = no Wi-Fi, 0 = not connected, 1..4 = signal.
struct RadioState {
  int wifi_bars = -1;
  bool bt_on = false;
  bool bt_connected = false;
};

std::string read_first_line(const std::string& path) {
  std::ifstream f(path);
  std::string line;
  std::getline(f, line);
  return line;
}

RadioState read_radio_state() {
  namespace fs = std::filesystem;
  RadioState st;
  std::error_code ec;
  std::string ifn = "wlan0";
#ifndef PORTAL_TARGET_TRIMUI
  if (const char* e = std::getenv("PORTAL_PREVIEW_WLAN")) ifn = e;  // PC previews
#endif
  if (fs::exists("/sys/class/net/" + ifn, ec)) {
    st.wifi_bars = 0;
    // Some drivers (TG5050) report operstate "unknown" while associated; the
    // carrier then tells whether the link is there.
    const std::string oper = read_first_line("/sys/class/net/" + ifn + "/operstate");
    if (oper == "up" ||
        (oper == "unknown" && read_first_line("/sys/class/net/" + ifn + "/carrier") == "1")) {
      // /proc/net/wireless: "wlan0: 0000   58.  -52.  -256 ..." (link, level dBm)
      std::ifstream w("/proc/net/wireless");
      std::string line;
      while (std::getline(w, line)) {
        const auto pos = line.find(ifn + ":");
        if (pos == std::string::npos) continue;
        unsigned status = 0;
        float link = 0.0f, level = 0.0f;
        if (std::sscanf(line.c_str() + pos + ifn.size() + 1, "%x %f %f", &status, &link, &level) == 3) {
          st.wifi_bars = level >= -55.0f ? 4 : level >= -65.0f ? 3 : level >= -75.0f ? 2 : 1;
        } else {
          st.wifi_bars = 2;
        }
      }
      if (st.wifi_bars == 0) st.wifi_bars = 3;  // up but no statistics: connected
    }
  }
  for (const auto& e : fs::directory_iterator("/sys/class/rfkill", ec)) {
    if (read_first_line((e.path() / "type").string()) != "bluetooth") continue;
    if (read_first_line((e.path() / "state").string()) == "1") st.bt_on = true;
  }
  if (st.bt_on) {
    // Connections show up as hci0:<handle> next to hci0.
    for (const auto& e : fs::directory_iterator("/sys/class/bluetooth", ec)) {
      if (e.path().filename().string().find(':') != std::string::npos) st.bt_connected = true;
    }
  }
  return st;
}

// Signal bars (4, rising) ending at x (right edge), bottom at y.
float draw_wifi_bars(Renderer& r, const BrickTheme& th, float x, float y, int bars) {
  const float bw = 5.0f, gap = 3.0f, w = 4 * bw + 3 * gap;
  for (int i = 0; i < 4; ++i) {
    const float h = 6.0f + i * 4.0f;
    const bool on = i < bars;
    r.draw_rect(x - w + i * (bw + gap), y - h, bw, h, on ? th.text : with_alpha(th.dim, 0.45f));
  }
  if (bars == 0) {  // not connected: a small cross over the bars
    for (int i = 0; i < 5; ++i) {
      r.draw_rect(x - w + 4.0f + i * 2.0f, y - 18.0f + i * 2.0f, 2.0f, 2.0f, th.accent[0]);
      r.draw_rect(x - w + 12.0f - i * 2.0f, y - 18.0f + i * 2.0f, 2.0f, 2.0f, th.accent[0]);
    }
  }
  return w;
}

// The Bluetooth rune in pixels, right edge at x, top at y.
float draw_bt_rune(Renderer& r, float x, float y, Color4 c) {
  static const char* kRune[11] = {"...#...", "...##..", "...#.#.", ".#.#..#", "..##.#.", "...##..",
                                  "..##.#.", ".#.#..#", "...#.#.", "...##..", "...#..."};
  const float px = 2.0f, w = 7 * px;
  for (int row = 0; row < 11; ++row) {
    for (int col = 0; col < 7; ++col) {
      if (kRune[row][col] == '#') r.draw_rect(x - w + col * px, y + row * px, px, px, c);
    }
  }
  return w;
}

void draw_header(Renderer& r, const BrickTheme& th, bool clock_12h, bool show_pct) {
  r.draw_text("PORTAL OS", kMargin + 2.0f, 20.0f, 26, with_alpha(th.accent[3], th.pixel ? 1.0f : 0.7f));
  r.draw_text("PORTAL OS", kMargin, 18.0f, 26, th.text);
  static int bat = -1;
  static bool charging = false;
  static Uint32 bat_ticks = 0;
  const Uint32 now = SDL_GetTicks();
  if (bat < 0 || now - bat_ticks > 5000) {
    bat = ui_battery_percent();
    charging = ui_battery_charging();
    bat_ticks = now;
  }
  const Color4 good{0.40f, 0.85f, 0.50f, 1.0f};
  float rx = g_w - kMargin;
  if (show_pct) {
    const std::string bat_str = std::to_string(bat) + "%";
    r.draw_text(bat_str, rx, 22.0f, 20, charging ? good : th.text, false, true);
    rx -= static_cast<float>(r.measure_text_width(bat_str, 20)) + 12.0f;
  }
  const float bw = 34.0f, bh = 16.0f, by = 26.0f;
  r.draw_rounded_rect_outline(rx - bw, by, bw, bh, th.pixel ? 0.0f : 3.0f, 2.0f, th.text);
  r.draw_rect(rx + 1.0f, by + 5.0f, 3.0f, 6.0f, th.text);
  const Color4 fill = bat <= 20 ? th.accent[0] : (charging ? good : th.text);
  r.draw_rect(rx - bw + 4.0f, by + 4.0f, (bw - 8.0f) * std::clamp(bat, 0, 100) / 100.0f, bh - 8.0f, fill);
  rx -= bw + 22.0f;
  static RadioState radio;
  static Uint32 radio_ticks = 0;
  if (radio_ticks == 0 || now - radio_ticks > 3000) {
    radio = read_radio_state();
    radio_ticks = now | 1u;
  }
  if (radio.bt_on) {
    rx -= draw_bt_rune(r, rx, 22.0f, radio.bt_connected ? th.accent[3] : with_alpha(th.text, 0.6f)) + 16.0f;
  }
  if (radio.wifi_bars >= 0) rx -= draw_wifi_bars(r, th, rx, 42.0f, radio.wifi_bars) + 18.0f;
  r.draw_text(ui_clock_string(clock_12h), rx, 20.0f, 22, th.text, false, true);
  for (int i = 0; i < 4; ++i) r.draw_rect(0.0f, kHeaderH + i * 3.0f, g_w, 2.0f, with_alpha(th.accent[i], 0.85f));
}

// Button hints along the bottom edge.
struct Hint {
  const char* button;
  std::string label;
};
void draw_footer(Renderer& r, const BrickTheme& th, const std::vector<Hint>& hints, const std::string& right) {
  r.draw_rect(0.0f, kFooterY - 1.0f, g_w, 1.0f, with_alpha(th.dim, 0.35f));
  float fx = kMargin;
  for (const auto& h : hints) {
    if (h.label.empty()) continue;
    r.draw_rounded_rect(fx, kFooterY + 10.0f, 26.0f, 26.0f, th.pixel ? 0.0f : 13.0f, th.text);
    r.draw_glyph_centered(h.button, fx + 13.0f, kFooterY + 23.0f, 15, th.bg_top);
    r.draw_text(h.label, fx + 34.0f, kFooterY + 13.0f, 17, th.sub);
    fx += 34.0f + static_cast<float>(r.measure_text_width(h.label, 17)) + 28.0f;
  }
  r.draw_text(right, g_w - kMargin, kFooterY + 13.0f, 16, th.dim, false, true);
}

// A tile: rounded card, or a square one with a hard drop shadow for pixel themes.
void draw_card(Renderer& r, const BrickTheme& th, float x, float y, float w, float h, bool focused, float a) {
  if (th.pixel) r.draw_rect(x + 4.0f, y + 4.0f, w, h, {0.0f, 0.0f, 0.0f, 0.45f * a});
  r.draw_rounded_rect(x, y, w, h, th.radius, with_alpha(focused ? th.card_hi : th.card, a));
}

// Starts a PortalRetro frame: 768 units high, width from the panel aspect.
void begin_brick(Renderer& r) {
  const int vw = r.viewport_width(), vh = r.viewport_height();
  g_w = (vw > 0 && vh > 0) ? std::round(kH * static_cast<float>(vw) / static_cast<float>(vh)) : 1024.0f;
  g_w = std::clamp(g_w, 1024.0f, 1440.0f);
  g_cols = g_w >= 1200.0f ? 5 : 4;
  r.set_logical_size(static_cast<int>(g_w), static_cast<int>(kH));
}

void draw_focus(Renderer& r, const BrickTheme& th, float x, float y, float w, float h, Color4 col) {
  const float g = th.pixel ? 4.0f : 3.0f;
  r.draw_rounded_rect_outline(x - g, y - g, w + 2 * g, h + 2 * g, th.radius > 0.0f ? th.radius + 2.0f : 0.0f, g, col);
}

}  // namespace

namespace brick {

float width() { return g_w; }

void page_begin(Renderer& r, const BrickTheme& th, bool clock_12h, bool show_pct, const std::string& title,
                const std::string& status, int accent) {
  begin_brick(r);
  draw_brick_background(r, th, g_w, kH);
  draw_header(r, th, clock_12h, show_pct);
  r.draw_rect(kMargin, kTabsY + 8.0f, 6.0f, 30.0f, th.accent[accent & 3]);
  r.draw_text(::portal::fit(r, upper(title), 24, g_w * 0.6f), kMargin + 18.0f, kTabsY + 10.0f, 24, th.text);
  if (!status.empty()) {
    r.draw_text(::portal::fit(r, status, 17, g_w * 0.35f), g_w - kMargin, kTabsY + 14.0f, 17, th.dim, false, true);
  }
}

void page_end(Renderer& r, const BrickTheme& th, const std::vector<Hint>& hints, const std::string& right) {
  std::vector<::portal::Hint> h;
  for (const auto& x : hints) h.push_back({x.button, x.label});
  draw_footer(r, th, h, right);
  r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
}

Color4 tone_color(const BrickTheme& th, Tone t, int accent) {
  switch (t) {
    case Tone::Good: return {0.40f, 0.85f, 0.50f, 1.0f};
    case Tone::Accent: return th.accent[accent & 3];
    case Tone::Warn: return th.accent[0];
    case Tone::Text: return th.text;
    case Tone::Dim: break;
  }
  return th.dim;
}

void card(Renderer& r, const BrickTheme& th, float x, float y, float w, float h, bool focused, float a) {
  draw_card(r, th, x, y, w, h, focused, a);
}

void focus(Renderer& r, const BrickTheme& th, float x, float y, float w, float h, Color4 col) {
  draw_focus(r, th, x, y, w, h, col);
}

std::string fit(Renderer& r, const std::string& text, int size_px, float max_w) {
  return ::portal::fit(r, text, size_px, max_w);
}

void list(Renderer& r, const BrickTheme& th, const std::vector<Row>& rows, int cursor, float y, float row_h,
          int accent) {
  const int n = static_cast<int>(rows.size());
  const int visible = std::max(1, static_cast<int>((kFooterY - 8.0f - y) / row_h));
  const int first = std::clamp(cursor - visible / 2, 0, std::max(0, n - visible));
  const float w = g_w - 2.0f * kMargin;
  const float ch = row_h - 12.0f;
  const Color4 acc = th.accent[accent & 3];
  for (int i = first; i < n && i < first + visible; ++i) {
    const Row& row = rows[i];
    const float ry = y + static_cast<float>(i - first) * row_h;
    const bool sel = i == cursor && row.selectable;
    draw_card(r, th, kMargin, ry, w, ch, sel, row.selectable ? 1.0f : 0.6f);
    float tx = kMargin + 22.0f;
    if (!row.icon.empty()) {
      const float box = std::min(ch - 16.0f, 56.0f);
      int iw = 0, ih = 0;
      if (GLuint tex = r.load_image_texture(row.icon, &iw, &ih)) {
        if (iw > 0 && ih > 0) {
          const float sc = std::min(box / iw, box / ih);
          r.draw_texture(tex, tx + (box - iw * sc) * 0.5f, ry + (ch - ih * sc) * 0.5f, iw * sc, ih * sc,
                         sel ? 1.0f : 0.85f);
        }
      }
      tx += box + 18.0f;
    }
    float tag_w = 0.0f;
    if (!row.tag.empty()) {
      tag_w = static_cast<float>(r.measure_text_width(row.tag, 17));
      r.draw_text(row.tag, kMargin + w - 22.0f, ry + 14.0f, 17, tone_color(th, row.tone, accent), false, true);
    }
    const float text_w = kMargin + w - 22.0f - tx;
    const bool lines2 = !row.sub.empty(), lines3 = !row.meta.empty();
    const float title_y = lines3 ? ry + 8.0f : (lines2 ? ry + (ch - 46.0f) * 0.5f : ry + (ch - 24.0f) * 0.5f);
    r.draw_text(::portal::fit(r, row.title, 21, text_w - tag_w - 20.0f), tx, title_y, 21, sel ? th.text : th.sub);
    if (lines2) r.draw_text(::portal::fit(r, row.sub, 16, text_w), tx, title_y + 28.0f, 16, th.dim);
    if (lines3) r.draw_text(::portal::fit(r, row.meta, 14, text_w), tx, title_y + 50.0f, 14, with_alpha(th.dim, 0.8f));
    if (sel) draw_focus(r, th, kMargin, ry, w, ch, acc);
  }
  if (n > visible) {
    // Scroll position along the right edge.
    const float track_y = y, track_h = visible * row_h - 12.0f;
    const float knob_h = std::max(24.0f, track_h * visible / n);
    const float knob_y = track_y + (track_h - knob_h) * first / std::max(1, n - visible);
    r.draw_rect(g_w - kMargin + 14.0f, track_y, 3.0f, track_h, with_alpha(th.dim, 0.25f));
    r.draw_rect(g_w - kMargin + 14.0f, knob_y, 3.0f, knob_h, acc);
  }
}

void dialog(Renderer& r, const BrickTheme& th, const std::string& title, const std::vector<std::string>& items,
            int cursor, int accent) {
  const float w = 520.0f;
  const float h = 92.0f + static_cast<float>(items.size()) * 54.0f;
  const float x = (g_w - w) * 0.5f, y = (kH - h) * 0.5f;
  r.draw_rect(0.0f, 0.0f, g_w, kH, {0.0f, 0.0f, 0.0f, 0.55f});
  draw_card(r, th, x, y, w, h, false, 1.0f);
  r.draw_rect(x, y, w, 4.0f, th.accent[accent & 3]);
  r.draw_text(::portal::fit(r, title, 22, w - 60.0f), x + 28.0f, y + 26.0f, 22, th.text);
  for (int i = 0; i < static_cast<int>(items.size()); ++i) {
    const float ry = y + 74.0f + static_cast<float>(i) * 54.0f;
    const bool sel = i == cursor;
    draw_card(r, th, x + 18.0f, ry, w - 36.0f, 44.0f, sel, 1.0f);
    r.draw_text(::portal::fit(r, items[i], 19, w - 80.0f), x + 38.0f, ry + 11.0f, 19, sel ? th.text : th.sub);
    if (sel) draw_focus(r, th, x + 18.0f, ry, w - 36.0f, 44.0f, th.accent[accent & 3]);
  }
}

}  // namespace brick

void XmbApp::draw_brick_backdrop(Renderer& r) {
  draw_brick_background(r, brick_theme(cfg_.brick_theme), Renderer::kWidth, Renderer::kHeight);
}

namespace {
struct PortKind {
  const char* id;
  const char* name;
  const char* short_name;
};
constexpr PortKind kPortKinds[] = {
    {"RPGMaker", "RPG Maker", "RPG"},
    {"DC", "Dreamcast", "DC"},
    {"NDS", "Nintendo DS", "NDS"},
    {"Ports", "Ports", "PORTS"},
};
const char* port_kind_name(const std::string& id) {
  for (const auto& k : kPortKinds) {
    if (id == k.id) return k.name;
  }
  return "Ports";
}
}  // namespace

void XmbApp::rebuild_brick_systems() {
  std::string open_id;
  if (brick_system_ >= 0 && brick_system_ < static_cast<int>(brick_systems_.size())) {
    open_id = brick_systems_[brick_system_].id;
  }
  brick_systems_.clear();
  // Global search tile when a query is active in PortalRetro.
  if (!brick_game_search_query_.empty()) {
    auto lower_s = [](const std::string& s) {
      std::string out = s;
      std::transform(out.begin(), out.end(), out.begin(),
                     [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return out;
    };
    const std::string q = lower_s(brick_game_search_query_);
    BrickSystem srch{"SEARCH", brick_game_search_query_, "?", {}};
    for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
      const auto& g = games_[i];
      if (lower_s(g.title).find(q) != std::string::npos ||
          lower_s(g.disc_id).find(q) != std::string::npos ||
          lower_s(brick_system_name(g)).find(q) != std::string::npos) {
        srch.games.push_back(i);
      }
    }
    brick_systems_.push_back(std::move(srch));
  }
  // Favorites tile (all favorited games across retro consoles, PSP & Ports).
  BrickSystem fav{"FAV", tr(cfg_.language, "game.filter_fav"), "★", {}};
  for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
    if (is_game_favorite(games_[i])) fav.games.push_back(i);
  }
  if (!fav.games.empty()) brick_systems_.push_back(std::move(fav));
  // Console order of retro_system_specs(), then PSP.
  for (const auto& spec : retro_system_specs()) {
    BrickSystem sys;
    sys.id = spec.id;
    sys.name = spec.name;
    sys.short_name = spec.short_name;
    for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
      if (!games_[i].retro_core.empty() && games_[i].disc_id == spec.id) sys.games.push_back(i);
    }
    if (!sys.games.empty()) brick_systems_.push_back(std::move(sys));
  }
  BrickSystem psp{"PSP", "PlayStation Portable", "PSP", {}};
  for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
    if (games_[i].retro_core.empty() && is_psp_format(games_[i].format)) psp.games.push_back(i);
  }
  if (!psp.games.empty()) brick_systems_.push_back(std::move(psp));
  // Ports (/Data/ports): games of the PortalOS players get a tile of their
  // own, everything else (PortMaster, OldBits, ...) shares "Ports".
  for (const auto& kind : kPortKinds) {
    BrickSystem sys{std::string("PORT_") + kind.id, kind.name, kind.short_name, {}};
    for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
      if (games_[i].format == "Port" && games_[i].port_kind == kind.id) sys.games.push_back(i);
    }
    if (!sys.games.empty()) brick_systems_.push_back(std::move(sys));
  }
  for (auto& sys : brick_systems_) {
    std::sort(sys.games.begin(), sys.games.end(), [this](int a, int b) { return games_[a].title < games_[b].title; });
  }
  brick_system_ = -1;
  for (int i = 0; i < static_cast<int>(brick_systems_.size()); ++i) {
    if (brick_systems_[i].id == open_id) brick_system_ = i;
  }
  if (brick_preview_list_ && brick_system_ < 0 && !brick_systems_.empty()) brick_system_ = 0;
  if (brick_system_ >= 0) {
    const int n = static_cast<int>(brick_systems_[brick_system_].games.size());
    brick_game_cursor_ = std::clamp(brick_game_cursor_, 0, std::max(0, n - 1));
  }
}

std::string XmbApp::brick_system_name(const PspGameEntry& g) const {
  if (g.format == "Port") return port_kind_name(g.port_kind);
  for (const auto& spec : retro_system_specs()) {
    if (!g.retro_core.empty() && g.disc_id == spec.id) return spec.name;
  }
  return is_psp_format(g.format) ? "PlayStation Portable" : g.format;
}

void XmbApp::draw_brick_gameboot(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  begin_brick(r);
  draw_brick_background(r, th, g_w, kH);
  const float t = state_timer_;
  // In over 0.3 s, the bar fills until 1.3 s, then the screen goes black.
  const float in = std::clamp(t / 0.3f, 0.0f, 1.0f);
  const float ease = 1.0f - (1.0f - in) * (1.0f - in);
  const float fill = std::clamp((t - 0.15f) / 1.15f, 0.0f, 1.0f);
  const float out = std::clamp((t - 1.3f) / 0.3f, 0.0f, 1.0f);
  const float a = ease;
  const float cx = g_w * 0.5f;
  const float rise = (1.0f - ease) * 24.0f;

  // Cover card.
  const float box = 300.0f;
  const float card_x = cx - box * 0.5f - 14.0f, card_y = 150.0f + rise;
  draw_card(r, th, card_x, card_y, box + 28.0f, box + 28.0f, true, a);
  r.draw_rect(card_x, card_y, box + 28.0f, 6.0f, with_alpha(th.accent[3], a));
  int iw = 0, ih = 0;
  const GLuint tex = pending_game_icon_.empty() ? 0 : r.load_image_texture(pending_game_icon_, &iw, &ih);
  if (tex && iw > 0 && ih > 0) {
    const float sc = std::min(box / iw, box / ih);
    r.draw_texture(tex, cx - iw * sc * 0.5f, card_y + 14.0f + (box - ih * sc) * 0.5f, iw * sc, ih * sc, a);
  } else {
    // No cover: the title's first letter, big.
    std::string letter = "?";
    if (!pending_game_title_.empty()) {  // one UTF-8 character
      const unsigned char c0 = static_cast<unsigned char>(pending_game_title_[0]);
      letter = pending_game_title_.substr(0, c0 >= 0xF0 ? 4 : c0 >= 0xE0 ? 3 : c0 >= 0xC0 ? 2 : 1);
    }
    for (char& c : letter) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    r.draw_text(letter, cx, card_y + box * 0.5f - 50.0f, 110, with_alpha(th.sub, a), true);
  }

  // Title and system.
  const float ty = card_y + box + 52.0f;
  r.draw_text(::portal::fit(r, pending_game_title_, 34, g_w - 2.0f * kMargin), cx, ty, 34, with_alpha(th.text, a), true);
  if (!pending_game_system_.empty()) {
    const std::string sys = upper(pending_game_system_);
    const float pw = static_cast<float>(r.measure_text_width(sys, 17)) + 32.0f;
    r.draw_rounded_rect(cx - pw * 0.5f, ty + 50.0f, pw, 30.0f, th.pixel ? 0.0f : 15.0f, with_alpha(th.accent[1], a));
    r.draw_text(sys, cx, ty + 56.0f, 17, with_alpha(th.on_accent, a), true);
  }

  // Loading bar: a row of blocks, like the music player's.
  constexpr int kSeg = 24;
  const float bw = std::min(560.0f, g_w - 2.0f * kMargin), gap = 4.0f;
  const float seg_w = (bw - gap * (kSeg - 1)) / kSeg, bx = cx - bw * 0.5f, by = ty + 112.0f;
  const int lit = static_cast<int>(std::floor(fill * kSeg + 0.001f));
  for (int i = 0; i < kSeg; ++i) {
    const Color4 c = i < lit ? th.accent[i * 4 / kSeg] : with_alpha(th.card_hi, 0.55f);
    r.draw_rect(bx + i * (seg_w + gap), by, seg_w, 14.0f, with_alpha(c, a));
  }
  const bool blink = th.pixel && std::fmod(t, 0.5f) < 0.25f;
  r.draw_text(std::string(tr(cfg_.language, "empty.loading")) + (blink ? "_" : ""), cx, by + 28.0f, 17, with_alpha(th.dim, a), true);

  if (out > 0.0f) r.draw_rect(0.0f, 0.0f, g_w, kH, {0.0f, 0.0f, 0.0f, out});
  r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
}

std::vector<XmbApp::BrickItem> XmbApp::brick_items(BrickTab tab) {
  const Language lang = cfg_.language;
  std::vector<BrickItem> items;
  auto system_name = [this](const PspGameEntry& g) { return brick_system_name(g); };
  switch (tab) {
    case BrickTab::Recent: {
      std::vector<std::pair<int64_t, int>> played;
      for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
        const auto it = game_stats_.find(game_stats_key(games_[i]));
        if (it != game_stats_.end() && it->second.last_played > 0) played.push_back({it->second.last_played, i});
      }
      std::sort(played.begin(), played.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
      if (played.size() > 15) played.resize(15);
      for (const auto& [when, i] : played) {
        const auto& g = games_[i];
        const auto& st = game_stats_.at(game_stats_key(g));
        std::string sub = system_name(g) + "  •  " + when_played(lang, when);
        const std::string pt = format_playtime(st.playtime_sec);
        if (!pt.empty()) sub += "  •  " + pt;
        items.push_back({BrickItem::Kind::Game, i, g.title, sub, g.icon_path, {}, 0});
      }
      break;
    }
    case BrickTab::Games:
      if (brick_system_ >= 0 && brick_system_ < static_cast<int>(brick_systems_.size())) {
        for (int gi : brick_systems_[brick_system_].games) {
          const auto& g = games_[gi];
          std::string sub;
          const auto it = game_stats_.find(game_stats_key(g));
          if (it != game_stats_.end()) {
            if (it->second.favorite) sub = "★";
            const std::string pt = format_playtime(it->second.playtime_sec);
            if (!pt.empty()) sub += (sub.empty() ? "" : "  ") + pt;
          }
          items.push_back({BrickItem::Kind::Game, gi, g.title, sub, g.icon_path, {}, 0});
        }
      }
      break;
    case BrickTab::Apps:
    {
      // Everything of My Apps, which PortalRetro does not have: the App Store,
      // apps, services (A starts/stops them), input tester and key mapper.
      items.push_back({BrickItem::Kind::Store, -1, tr(lang, "store.apps"), tr(lang, "store.apps_sub"),
                       cfg_.assets_root + "/icons/sub_app_store.png", {}, 0});
      const auto rows = my_app_rows();
      for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        BrickItem it;
        it.kind = BrickItem::Kind::App;
        it.index = i;
        it.tone = my_app_text(rows[i], it.title, it.sub, it.tag, it.icon);
        items.push_back(std::move(it));
      }
      break;
    }
    case BrickTab::System:
      for (int i = 0; i < kSystemEntryCount; ++i) {
        const auto& e = kSystemEntries[i];
        if (e.id == SettingsEntry::Display) {
          const std::string name = brick_theme_name(brick_theme(cfg_.brick_theme), lang == Language::German);
          items.push_back({BrickItem::Kind::Themes, -1, tr(lang, "brick.themes"), name,
                           cfg_.assets_root + "/icons/sub_theme_store.png", {}, 0});
        }
        items.push_back({BrickItem::Kind::Setting, i, tr(lang, e.key), tr(lang, e.sub_key),
                         e.icon[0] ? cfg_.assets_root + "/icons/" + e.icon : "", {}, 0});
      }
      break;
    case BrickTab::Music:
      // The search row, then the songs (filtered and sorted like the XMB's).
      items.push_back({BrickItem::Kind::Search, -1, tr(lang, "music.search"), "", "", {}, 0});
      for (int mi : visible_music_indices_) {
        if (mi < 0 || mi >= static_cast<int>(music_.size())) continue;
        items.push_back({BrickItem::Kind::Track, mi, music_[mi].display_name, "", music_[mi].cover_path, {}, 0});
      }
      break;
    case BrickTab::Photos:
      for (int i = 0; i < static_cast<int>(photos_.size()); ++i) {
        items.push_back({BrickItem::Kind::Photo, i, photos_[i].display_name, "", photos_[i].path, {}, 0});
      }
      break;
    case BrickTab::Count:
      break;
  }
  return items;
}

void XmbApp::save_brick_state() const {
  std::ofstream f(kStateFile, std::ios::trunc);
  if (!f.is_open()) return;
  f << static_cast<int>(brick_tab_);
  for (int c : brick_cursor_) f << ' ' << c;
  const std::string sys =
      (brick_system_ >= 0 && brick_system_ < static_cast<int>(brick_systems_.size())) ? brick_systems_[brick_system_].id : "-";
  f << ' ' << sys << ' ' << brick_game_cursor_ << '\n';
}

// Back from a game or an app: the same tab, console and cursor as before.
void XmbApp::load_brick_state() {
  std::ifstream f(kStateFile);
  int tab = 0;
  std::string sys = "-";
  if (!(f >> tab)) return;
  for (int& c : brick_cursor_) f >> c;
  f >> sys >> brick_game_cursor_;
  brick_tab_ = static_cast<BrickTab>(std::clamp(tab, 0, static_cast<int>(BrickTab::Count) - 1));
  // Games arrive later (background scan): rebuild_brick_systems() opens the
  // console again by its id.
  brick_systems_.clear();
  if (sys != "-") brick_systems_.push_back({sys, sys, sys, {}});
  brick_system_ = sys != "-" ? 0 : -1;
  brick_smooth_ = static_cast<float>(brick_system_ >= 0 && brick_tab_ == BrickTab::Games
                                         ? brick_game_cursor_
                                         : brick_cursor_[static_cast<int>(brick_tab_)]);
}

XmbUpdateResult XmbApp::update_brick_home(const InputState& input) {
  XmbUpdateResult res;
  brick_tab_anim_ = std::min(1.0f, brick_tab_anim_ + 0.12f);

  // Theme picker: a list; every move shows the theme at once.
  if (brick_picker_open_) {
    const int n = static_cast<int>(brick_themes().size());
    int d = 0;
    if (input.is_pressed(Action::Up)) d = -1;
    if (input.is_pressed(Action::Down)) d = 1;
    if (input.is_pressed(Action::Left)) d = -5;
    if (input.is_pressed(Action::Right)) d = 5;
    if (d != 0) {
      const int next = std::clamp(brick_picker_cursor_ + d, 0, n - 1);
      if (next != brick_picker_cursor_) {
        brick_picker_cursor_ = next;
        cfg_.brick_theme = brick_themes()[next].id;
        play_sfx(sfx_scroll_);
      }
    }
    if (input.is_pressed(Action::Confirm)) {
      brick_picker_open_ = false;
      if (cfg_.brick_theme != brick_picker_orig_) config_dirty_ = true;
      save_config_if_dirty();
      play_sfx(sfx_select_);
    } else if (input.is_pressed(Action::Cancel)) {
      brick_picker_open_ = false;
      cfg_.brick_theme = brick_picker_orig_;
      play_sfx(sfx_back_);
    }
    return res;
  }

  // The menu of an app (X in the Apps tab).
  if (app_menu_open_) {
    update_app_menu(input);
    return res;
  }

  // Global game search overlay (Y in Games tab).
  if (brick_game_search_open_) {
    handle_brick_game_search_input(input);
    return res;
  }

  auto switch_tab = [&](int dir) {
    const int n = static_cast<int>(BrickTab::Count);
    brick_tab_ = static_cast<BrickTab>((static_cast<int>(brick_tab_) + dir + n) % n);
    brick_tab_anim_ = 0.0f;
    const bool in_list = brick_tab_ == BrickTab::Games && brick_system_ >= 0;
    brick_smooth_ = static_cast<float>(in_list ? brick_game_cursor_ : brick_cursor_[static_cast<int>(brick_tab_)]);
    play_sfx(sfx_scroll_);
    if (brick_tab_ == BrickTab::Apps) {
      // Services and installs change while elsewhere: fresh state on entry.
      refresh_installed_apps();
      sysinfo_ip_ = get_local_ip_address();
    }
  };
  if (input.is_pressed(Action::L1) || input.is_pressed(Action::L2)) {
    switch_tab(-1);
    return res;
  }
  if (input.is_pressed(Action::R1) || input.is_pressed(Action::R2)) {
    switch_tab(1);
    return res;
  }

  if (brick_tab_ == BrickTab::Music || brick_tab_ == BrickTab::Photos) return update_brick_media_tab(input);

  const bool game_list = brick_tab_ == BrickTab::Games && brick_system_ >= 0;
  const bool system_grid = brick_tab_ == BrickTab::Games && brick_system_ < 0;
  const bool settings_grid = brick_tab_ == BrickTab::System;
  // Recent is a horizontal carousel, Apps too unless it is a list.
  const bool carousel = brick_tab_ == BrickTab::Recent || (brick_tab_ == BrickTab::Apps && !brick_apps_list());
  int& cursor = game_list ? brick_game_cursor_ : brick_cursor_[static_cast<int>(brick_tab_)];
  const int count = system_grid ? static_cast<int>(brick_systems_.size())
                                : static_cast<int>(brick_items(brick_tab_).size());
  if (count > 0) cursor = std::clamp(cursor, 0, count - 1);

  auto move = [&](int d) {
    if (count <= 0) return;
    const int next = std::clamp(cursor + d, 0, count - 1);
    if (next != cursor) {
      cursor = next;
      play_sfx(sfx_scroll_);
    }
  };
  // Grids move in all four directions: Left/Right within a row, Up/Down a row.
  auto grid = [&](int cols) {
    if (input.is_pressed(Action::Left) && cursor % cols > 0) move(-1);
    if (input.is_pressed(Action::Right) && cursor % cols < cols - 1 && cursor + 1 < count) move(1);
    if (input.is_pressed(Action::Up) && cursor >= cols) move(-cols);
    if (input.is_pressed(Action::Down) && cursor + cols < count) move(cols);
  };
  if (system_grid) {
    grid(g_cols);
  } else if (settings_grid) {
    grid(2);
  } else if (carousel) {
    if (input.is_pressed(Action::Left)) move(-1);
    if (input.is_pressed(Action::Right)) move(1);
  } else {
    if (input.is_pressed(Action::Up)) move(-1);
    if (input.is_pressed(Action::Down)) move(1);
    // Page through long game lists.
    if (input.is_pressed(Action::Left)) move(-8);
    if (input.is_pressed(Action::Right)) move(8);
  }
  brick_smooth_ += (static_cast<float>(cursor) - brick_smooth_) * 0.28f;
  if (std::fabs(static_cast<float>(cursor) - brick_smooth_) < 0.002f) brick_smooth_ = static_cast<float>(cursor);

  if (input.is_pressed(Action::Cancel)) {
    if (game_list) {
      brick_system_ = -1;
      brick_smooth_ = static_cast<float>(brick_cursor_[static_cast<int>(BrickTab::Games)]);
      play_sfx(sfx_back_);
    }
    return res;
  }
  if (brick_tab_ == BrickTab::Apps && input.is_pressed(Action::Options) && count > 0) {
    const BrickItem item = brick_items(brick_tab_)[cursor];
    const auto rows = my_app_rows();
    if (item.kind == BrickItem::Kind::App && item.index < static_cast<int>(rows.size())) {
      my_apps_cursor_ = item.index;
      open_app_menu(rows[item.index]);
    }
    return res;
  }
  if ((brick_tab_ == BrickTab::Recent || game_list) && input.is_pressed(Action::Options) && count > 0) {
    const BrickItem item = brick_items(brick_tab_)[cursor];
    if (item.kind == BrickItem::Kind::Game && item.index >= 0 &&
        item.index < static_cast<int>(games_.size())) {
      play_sfx(sfx_select_);
      game_options_open_ = true;
      game_options_is_port_ = (games_[item.index].format == "Port");
      game_options_confirm_ = false;
      game_options_target_idx_ = item.index;
      game_options_cursor_ = 0;
    }
    return res;
  }
  // Y in Recent: Quick Resume (start game with auto save state flag).
  if (brick_tab_ == BrickTab::Recent && input.is_pressed(Action::Square) && count > 0) {
    const BrickItem item = brick_items(brick_tab_)[cursor];
    if (item.kind == BrickItem::Kind::Game && item.index >= 0 &&
        item.index < static_cast<int>(games_.size())) {
      save_brick_state();
      quick_resume_requested_ = true;
      trigger_gameboot(games_[item.index]);
      state_timer_ = 1.55f;
    }
    return res;
  }
  // Y in Games tab: open global game search across all consoles.
  if (brick_tab_ == BrickTab::Games && input.is_pressed(Action::Square)) {
    play_sfx(sfx_select_);
    osk_row_ = 1;
    osk_col_ = 0;
    osk_shift_ = false;
    brick_game_search_open_ = true;
    return res;
  }
  if (!input.is_pressed(Action::Confirm) || count <= 0) return res;

  if (system_grid) {
    brick_system_ = cursor;
    brick_game_cursor_ = 0;
    brick_smooth_ = 0.0f;
    play_sfx(sfx_select_);
    return res;
  }
  const BrickItem item = brick_items(brick_tab_)[cursor];
  switch (item.kind) {
    case BrickItem::Kind::Game:
      if (item.index >= 0 && item.index < static_cast<int>(games_.size())) {
        save_brick_state();
        trigger_gameboot(games_[item.index]);
        state_timer_ = 1.55f;  // no PSP gameboot animation here
      }
      break;
    case BrickItem::Kind::App: {
      const auto rows = my_app_rows();
      if (item.index >= 0 && item.index < static_cast<int>(rows.size())) {
        my_apps_cursor_ = item.index;
        save_brick_state();
        activate_my_app(rows[item.index], res);
      }
      break;
    }
    case BrickItem::Kind::Store:
      play_sfx(sfx_select_);
      open_app_store();
      break;
    case BrickItem::Kind::Themes:
      play_sfx(sfx_select_);
      brick_picker_open_ = true;
      brick_picker_orig_ = cfg_.brick_theme;
      brick_picker_cursor_ = brick_theme_index(cfg_.brick_theme);
      break;
    case BrickItem::Kind::Setting:
      play_sfx(sfx_select_);
      save_brick_state();
      open_settings_entry(kSystemEntries[item.index].id, res);
      break;
    case BrickItem::Kind::Search:
    case BrickItem::Kind::Track:
    case BrickItem::Kind::Photo:
      break;  // update_brick_media_tab
  }
  return res;
}

void XmbApp::render_brick_home(Renderer& r) {
  begin_brick(r);
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  const int tab = static_cast<int>(brick_tab_);
  const Color4 accent = th.accent[tab % 4];

  draw_brick_background(r, th, g_w, kH);
  draw_header(r, th, cfg_.clock_12h, cfg_.show_battery_percent);

  // Tabs: each in its stripe colour; the active one gets a pill.
  const char* tab_keys[6] = {"brick.tab_recent", "brick.tab_games", "brick.tab_music",
                             "brick.tab_photos", "brick.tab_apps", "brick.tab_system"};
  // Six tabs share the row: narrower padding on the 4:3 screen.
  const float pad = g_w < 1200.0f ? 24.0f : 36.0f;
  float tx = kMargin;
  for (int i = 0; i < 6; ++i) {
    const std::string label = upper(tr(lang, tab_keys[i]));
    const float w = static_cast<float>(r.measure_text_width(label, 22)) + pad;
    if (i == tab) {
      if (th.pixel) r.draw_rect(tx + 4.0f, kTabsY + 4.0f, w, 44.0f, {0.0f, 0.0f, 0.0f, 0.45f});
      r.draw_rounded_rect(tx, kTabsY, w, 44.0f, th.pixel ? 0.0f : 22.0f, th.accent[i % 4]);
      r.draw_text(label, tx + w * 0.5f, kTabsY + 10.0f, 22, th.on_accent, true);
    } else {
      r.draw_rect(tx + pad * 0.5f, kTabsY + 40.0f, w - pad, 3.0f, with_alpha(th.accent[i % 4], 0.6f));
      r.draw_text(label, tx + w * 0.5f, kTabsY + 10.0f, 22, th.dim, true);
    }
    tx += w + (g_w < 1200.0f ? 8.0f : 14.0f);
  }
  r.draw_text("L1", g_w - kMargin - 64.0f, kTabsY + 12.0f, 18, th.dim, false, true);
  r.draw_text("R1", g_w - kMargin, kTabsY + 12.0f, 18, th.dim, false, true);

  const float slide = (1.0f - brick_tab_anim_) * (1.0f - brick_tab_anim_) * 40.0f;
  const float alpha = 0.35f + 0.65f * brick_tab_anim_;
  const bool game_list = brick_tab_ == BrickTab::Games && brick_system_ >= 0;
  const bool system_grid = brick_tab_ == BrickTab::Games && brick_system_ < 0;
  const std::vector<BrickItem> items = system_grid ? std::vector<BrickItem>{} : brick_items(brick_tab_);
  std::vector<Hint> hints = {{"A", tr(lang, "help.open")}};

  // Cover (or a placeholder with the console/app initials) in a box.
  auto draw_cover = [&](const std::string& icon, const std::string& label, Color4 col, float x, float y, float w,
                        float h, float a) {
    draw_card(r, th, x, y, w, h, false, a);
    int iw = 0, ih = 0;
    const GLuint tex = icon.empty() ? 0 : r.load_image_texture(icon, &iw, &ih);
    if (tex && iw > 0 && ih > 0) {
      const float s = std::min((w - 12.0f) / iw, (h - 12.0f) / ih);
      const float dw = iw * s, dh = ih * s;
      r.draw_texture(tex, x + (w - dw) * 0.5f, y + (h - dh) * 0.5f, dw, dh, a);
    } else {
      r.draw_rect(x, y + h - 8.0f, w, 8.0f, with_alpha(col, a));
      const int fs = w > 200.0f ? 40 : 26;
      r.draw_text(fit(r, label, fs, w - 20.0f), x + w * 0.5f, y + h * 0.5f - fs * 0.6f, fs, with_alpha(th.sub, a),
                  true);
    }
  };
  auto accent_for = [&](const std::string& key) {
    unsigned h = 2166136261u;
    for (unsigned char c : key) h = (h ^ c) * 16777619u;
    return th.accent[h % 4];
  };

  if (brick_picker_open_) {
    // Theme list left, a sample right (the whole screen shows it already).
    const auto& all = brick_themes();
    const int n = static_cast<int>(all.size());
    const bool german = lang == Language::German;
    r.draw_text(upper(tr(lang, "brick.themes")), kMargin, kContentY - 6.0f, 24, th.text);
    constexpr float kRowH = 34.0f;
    const float list_y = kContentY + 34.0f;
    for (int i = 0; i < n; ++i) {
      const float y = list_y + i * kRowH;
      const bool sel = i == brick_picker_cursor_;
      if (sel) {
        r.draw_rounded_rect(kMargin, y - 2.0f, 360.0f, kRowH - 2.0f, th.pixel ? 0.0f : 8.0f, with_alpha(accent, 0.30f));
        r.draw_rect(kMargin, y + 4.0f, 4.0f, kRowH - 14.0f, accent);
      }
      for (int k = 0; k < 4; ++k) r.draw_rect(kMargin + 16.0f + k * 9.0f, y + 8.0f, 7.0f, 14.0f, all[i].accent[k]);
      r.draw_text(brick_theme_name(all[i], german), kMargin + 66.0f, y + 4.0f, 19, sel ? th.text : th.sub);
    }
    const float px = kMargin + 400.0f, pw = g_w - kMargin - px;
    draw_card(r, th, px, list_y, pw, 180.0f, true, 1.0f);
    draw_cover("", "GBA", th.accent[1], px + 20.0f, list_y + 20.0f, 110.0f, 140.0f, 1.0f);
    r.draw_text(fit(r, brick_theme_name(th, german), 28, pw - 170.0f), px + 150.0f, list_y + 30.0f, 28, th.text);
    r.draw_text(fit(r, tr(lang, "brick.theme_sample"), 17, pw - 170.0f), px + 150.0f, list_y + 76.0f, 17, th.sub);
    for (int k = 0; k < 4; ++k) r.draw_rect(px + 150.0f + k * 50.0f, list_y + 120.0f, 42.0f, 22.0f, th.accent[k]);
    draw_card(r, th, px, list_y + 200.0f, pw, 64.0f, false, 1.0f);
    r.draw_text(tr(lang, "brick.tab_games"), px + 20.0f, list_y + 220.0f, 21, th.sub);
    draw_focus(r, th, px, list_y + 200.0f, pw, 64.0f, accent);
    draw_footer(r, th, {{"A", tr(lang, "help.confirm")}, {"B", tr(lang, "help.back")}}, tr(lang, "brick.help_theme"));
    r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
    return;
  }

  if (system_grid) {
    // Console tiles, four per row (five on 16:9).
    const int kCols = g_cols;
    const float gap = 18.0f;
    const float tw = (g_w - 2.0f * kMargin - gap * (kCols - 1)) / kCols;
    const float tile_h = 150.0f;
    const int n = static_cast<int>(brick_systems_.size());
    const int cur = brick_cursor_[tab];
    const int first_row = std::max(0, cur / kCols - 2);
    if (n == 0) {
      r.draw_text(tr(lang, "brick.no_games"), g_w * 0.5f, 360.0f, 24, th.sub, true);
      r.draw_text(tr(lang, "brick.no_games_sub"), g_w * 0.5f, 400.0f, 18, th.dim, true);
    }
    for (int i = first_row * kCols; i < n && i < (first_row + 3) * kCols; ++i) {
      const auto& sys = brick_systems_[i];
      const float x = kMargin + (i % kCols) * (tw + gap);
      const float y = kContentY + 20.0f + slide + (i / kCols - first_row) * (tile_h + gap);
      const Color4 col = accent_for(sys.id);
      const bool sel = i == cur;
      draw_card(r, th, x, y, tw, tile_h, sel, alpha);
      r.draw_rect(x, y + 14.0f, 6.0f, tile_h - 28.0f, with_alpha(col, alpha));
      r.draw_text(sys.short_name, x + 24.0f, y + 22.0f, 40, with_alpha(sel ? th.text : th.sub, alpha));
      r.draw_text(fit(r, sys.name, 17, tw - 36.0f), x + 24.0f, y + 80.0f, 17, with_alpha(th.sub, alpha));
      char buf[48];
      std::snprintf(buf, sizeof(buf), tr(lang, "brick.n_games"), static_cast<int>(sys.games.size()));
      r.draw_text(buf, x + 24.0f, y + 106.0f, 16, with_alpha(th.dim, alpha));
      if (sel) draw_focus(r, th, x, y, tw, tile_h, col);
    }
  } else if (game_list) {
    // List left, cover and details right.
    const auto& sys = brick_systems_[brick_system_];
    const Color4 col = accent_for(sys.id);
    r.draw_rect(kMargin, kContentY + slide, 6.0f, 30.0f, col);
    r.draw_text(upper(sys.name), kMargin + 18.0f, kContentY + 2.0f + slide, 24, with_alpha(th.text, alpha));
    char buf[48];
    std::snprintf(buf, sizeof(buf), tr(lang, "brick.n_games"), static_cast<int>(items.size()));
    r.draw_text(buf, g_w - kMargin, kContentY + 6.0f + slide, 18, th.dim, false, true);
    constexpr float kRowH = 46.0f;
    constexpr int kRows = 11;
    const float list_y = kContentY + 50.0f;
    // The cover keeps the Brick's size; a wider panel gives the list the room.
    const float cover_w = 368.0f;
    const float list_w = g_w - 2.0f * kMargin - 30.0f - cover_w;
    const int n = static_cast<int>(items.size());
    const float top =
        std::clamp(brick_smooth_ - kRows / 2 + 0.5f, 0.0f, std::max(0.0f, static_cast<float>(n - kRows)));
    const int first = static_cast<int>(top);
    const float sel_y = list_y + (brick_smooth_ - top) * kRowH;
    r.draw_rounded_rect(kMargin, sel_y, list_w, kRowH - 4.0f, th.pixel ? 0.0f : 8.0f, with_alpha(col, 0.30f));
    r.draw_rect(kMargin, sel_y + 8.0f, 4.0f, kRowH - 20.0f, col);
    for (int i = first; i < n && i <= first + kRows; ++i) {
      const float y = list_y + (i - top) * kRowH;
      if (y < list_y - 1.0f || y > list_y + kRows * kRowH) continue;
      const bool sel = i == brick_game_cursor_;
      r.draw_text(fit(r, items[i].title, 21, list_w - 120.0f), kMargin + 20.0f, y + 9.0f, 21, sel ? th.text : th.sub);
      if (!items[i].sub.empty()) {
        r.draw_text(items[i].sub, kMargin + list_w - 14.0f, y + 12.0f, 16, th.dim, false, true);
      }
    }
    if (brick_game_cursor_ < n) {
      const auto& it = items[brick_game_cursor_];
      const float cx = kMargin + list_w + 30.0f, cw = cover_w;
      draw_cover(it.icon, sys.short_name, col, cx, list_y, cw, cw * 1.05f, 1.0f);
      r.draw_text(fit(r, it.title, 20, cw), cx, list_y + cw * 1.05f + 16.0f, 20, th.text);
      const auto st = game_stats_.find(game_stats_key(games_[it.index]));
      if (st != game_stats_.end() && st->second.last_played > 0) {
        r.draw_text(std::string(tr(lang, "brick.last_played")) + ": " + when_played(lang, st->second.last_played),
                    cx, list_y + cw * 1.05f + 46.0f, 16, th.dim);
      }
    }
    hints = {{"A", tr(lang, "brick.play")}, {"B", tr(lang, "help.back")}, {"X", tr(lang, "help.options")}};
  } else if (brick_tab_ == BrickTab::System) {
    // Two columns of settings tiles.
    const int n = static_cast<int>(items.size());
    const int cur = brick_cursor_[tab];
    const float gap = 14.0f;
    const float cw = (g_w - 2.0f * kMargin - gap) * 0.5f;
    const float ch = 74.0f;
    // Scroll only when the rows do not fit above the footer (they used to
    // move up a row as soon as the last row was selected).
    const float row_step = ch + 12.0f;
    const int vis_rows = std::max(1, static_cast<int>((kFooterY - kContentY - 10.0f + 12.0f) / row_step));
    const int total_rows = (n + 1) / 2;
    const int first_row = std::clamp(cur / 2 - (vis_rows - 2), 0, std::max(0, total_rows - vis_rows));
    for (int i = first_row * 2; i < n && i < (first_row + vis_rows) * 2; ++i) {
      const float x = kMargin + (i % 2) * (cw + gap);
      const float y = kContentY + 10.0f + slide + (i / 2 - first_row) * (ch + 12.0f);
      const bool sel = i == cur;
      draw_card(r, th, x, y, cw, ch, sel, alpha);
      draw_icon_fit(r, items[i].icon, x + 40.0f, y + ch * 0.5f, 40.0f, 40.0f, alpha * (sel ? 1.0f : 0.75f));
      r.draw_text(fit(r, items[i].title, 21, cw - 96.0f), x + 76.0f, y + 12.0f, 21,
                  with_alpha(sel ? th.text : th.sub, alpha));
      r.draw_text(fit(r, items[i].sub, 15, cw - 96.0f), x + 76.0f, y + 42.0f, 15, with_alpha(th.dim, alpha));
      if (sel) draw_focus(r, th, x, y, cw, ch, accent);
    }
  } else if (brick_tab_ == BrickTab::Music) {
    render_brick_music_tab(r, slide);
    hints = {{"A", tr(lang, "help.play")}, {"X", tr(lang, "help.delete")}, {"Y", tr(lang, "help.sort")}};
  } else if (brick_tab_ == BrickTab::Photos) {
    render_brick_photo_tab(r, slide);
    hints = {{"A", tr(lang, "help.view")}};
  } else if (brick_tab_ == BrickTab::Apps && brick_apps_list()) {
    // Apps as a list (like My Apps): icon, name, description, state.
    std::vector<brick::Row> rows;
    for (const auto& it : items) {
      brick::Row row;
      row.icon = it.icon;
      row.title = it.title;
      row.sub = it.sub;
      row.tag = it.tag;
      row.tone = static_cast<brick::Tone>(it.tone);
      rows.push_back(std::move(row));
    }
    brick::list(r, th, rows, brick_cursor_[tab], kContentY + slide, 84.0f, tab % 4);
  } else {
    // Recent and Apps: a cover carousel with the details below.
    const int n = static_cast<int>(items.size());
    if (n == 0) {
      r.draw_text(tr(lang, brick_tab_ == BrickTab::Recent ? "brick.no_recent" : "brick.no_apps"), g_w * 0.5f, 360.0f,
                  24, th.sub, true);
      if (brick_tab_ == BrickTab::Recent) {
        r.draw_text(tr(lang, "brick.no_recent_sub"), g_w * 0.5f, 400.0f, 18, th.dim, true);
      }
    }
    const bool apps = brick_tab_ == BrickTab::Apps;
    const float card_w = apps ? 200.0f : 230.0f;
    const float card_h = apps ? 200.0f : 300.0f;
    const float step = card_w + 26.0f;
    const float base_x = kMargin + 40.0f;
    const float y0 = kContentY + 36.0f + slide;
    for (int i = 0; i < n; ++i) {
      const float d = static_cast<float>(i) - brick_smooth_;
      const float x = base_x + d * step;
      if (x > g_w || x + card_w < 0.0f) continue;
      const float focus = std::max(0.0f, 1.0f - std::fabs(d));
      const float s = 0.84f + 0.16f * focus;
      const float w = card_w * s, h = card_h * s;
      const float cx = x + (card_w - w) * 0.5f, cy = y0 + (card_h - h) * 0.5f;
      const Color4 col = accent_for(items[i].sub.empty() ? items[i].title : items[i].sub);
      const float a = (0.45f + 0.55f * focus) * alpha;
      const bool sel = i == brick_cursor_[tab];
      if (sel && !th.pixel) {
        r.draw_pill_glow(cx - 10.0f, cy - 10.0f, w + 20.0f, h + 20.0f, 18.0f, with_alpha(accent, 0.30f));
      }
      const std::string initials = upper(items[i].title.substr(0, std::min<std::size_t>(items[i].title.size(), 2)));
      draw_cover(items[i].icon, initials, col, cx, cy, w, h, a);
      if (sel) draw_focus(r, th, cx, cy, w, h, accent);
    }
    if (n > 0) {
      const int cur = std::clamp(brick_cursor_[tab], 0, n - 1);
      const auto& it = items[cur];
      const float iy = y0 + card_h + 44.0f;
      r.draw_rect(kMargin, iy + 4.0f, 6.0f, 34.0f, accent);
      r.draw_text(fit(r, it.title, 32, g_w - 2.0f * kMargin - 30.0f), kMargin + 22.0f, iy, 32, th.text);
      r.draw_text(fit(r, it.sub, 18, g_w - 2.0f * kMargin - 30.0f), kMargin + 22.0f, iy + 48.0f, 18, th.sub);
      char pos[32];
      std::snprintf(pos, sizeof(pos), "%d / %d", cur + 1, n);
      r.draw_text(pos, g_w - kMargin, iy + 10.0f, 18, th.dim, false, true);
      if (it.kind == BrickItem::Kind::Game) {
        hints[0].label = tr(lang, "brick.play");
        hints.push_back({"X", tr(lang, "help.options")});
        hints.push_back({"Y", "Quick Resume"});
      }
    }
  }

  if (brick_tab_ == BrickTab::Games) {
    hints.push_back({"Y", tr(lang, "music.search")});
  }

  if (brick_game_search_open_) {
    render_brick_game_search(r);
    r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
    return;
  }

  if (brick_tab_ == BrickTab::Apps) {
    hints.push_back({"X", tr(lang, "help.app_options")});
    if (app_menu_open_) {
      std::vector<std::string> menu;
      for (int i = 0; i < static_cast<int>(app_menu_items_.size()); ++i) {
        menu.push_back(i == app_menu_confirm_ ? std::string(tr(lang, "apps.menu_confirm")) : app_menu_items_[i].label);
      }
      brick::dialog(r, th, app_menu_title_, menu, app_menu_cursor_, tab % 4);
      hints = {{"A", tr(lang, "help.confirm")}, {"B", tr(lang, "help.back")}};
    }
  }
  draw_footer(r, th, hints, tr(lang, "brick.help_right"));
  r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
}

// A settings page (Display, Controls, ...) in PortalRetro look: rows of
// label and value; Left/Right change a value, A runs an action row. Input is
// handled by XmbApp::update_settings_page.
void XmbApp::render_brick_settings_page(Renderer& r) {
  begin_brick(r);
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  const Color4 accent = th.accent[3];
  draw_brick_background(r, th, g_w, kH);
  draw_header(r, th, cfg_.clock_12h, cfg_.show_battery_percent);

  std::string title;
  for (const auto& e : kSystemEntries) {
    if (e.id == settings_page_) title = tr(lang, e.key);
  }
  r.draw_rect(kMargin, kTabsY + 8.0f, 6.0f, 30.0f, accent);
  r.draw_text(upper(title), kMargin + 18.0f, kTabsY + 10.0f, 24, th.text);

  const std::vector<SettingRow> rows = build_settings_rows(settings_page_);
  const int n = static_cast<int>(rows.size());
  constexpr float kRowH = 62.0f;
  constexpr int kRows = 9;
  const float list_y = kContentY;
  const float top =
      std::clamp(settings_smooth_ - kRows / 2 + 0.5f, 0.0f, std::max(0.0f, static_cast<float>(n - kRows)));
  const float w = g_w - 2.0f * kMargin;
  for (int i = 0; i < n; ++i) {
    const float y = list_y + (i - top) * kRowH;
    if (y < list_y - 1.0f || y > list_y + (kRows - 1) * kRowH + 1.0f) continue;
    const bool sel = i == settings_cursor_;
    draw_card(r, th, kMargin, y, w, kRowH - 10.0f, sel, 1.0f);
    r.draw_text(fit(r, rows[i].label, 21, w * 0.55f), kMargin + 22.0f, y + 12.0f, 21, sel ? th.text : th.sub);
    std::string value = rows[i].value;
    if (value.empty()) {
      value = rows[i].activate ? ">" : "";
    } else if (sel) {
      value = "<  " + value + "  >";
    }
    r.draw_text(fit(r, value, 19, w * 0.42f), kMargin + w - 22.0f, y + 14.0f, 19, sel ? accent : th.dim, false, true);
    if (sel) draw_focus(r, th, kMargin, y, w, kRowH - 10.0f, accent);
  }
  const bool action_row = n > 0 && rows[std::clamp(settings_cursor_, 0, n - 1)].value.empty();
  draw_footer(r, th, {{"A", tr(lang, action_row ? "help.open" : "help.select")}, {"B", tr(lang, "help.back")}},
              tr(lang, "brick.help_settings"));
  r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
}

void XmbApp::handle_brick_game_search_input(const InputState& input) {
  static const char* kRowsLower[4] = {
      "1234567890-",
      "qwertyuiop_",
      "asdfghjkl.@",
      "zxcvbnm",
  };
  static const char* kRowsUpper[4] = {
      "!@#$%^&*()_+",
      "QWERTYUIOP+",
      "ASDFGHJKL:,",
      "ZXCVBNM",
  };

  auto apply_and_close = [this]() {
    brick_game_search_open_ = false;
    rebuild_brick_systems();
    if (!brick_game_search_query_.empty() && !brick_systems_.empty() &&
        brick_systems_[0].id == "SEARCH") {
      brick_system_ = 0;
      brick_game_cursor_ = 0;
      brick_smooth_ = 0.0f;
    }
  };

  if (!input.text_input.empty()) {
    brick_game_search_query_ += input.text_input;
    rebuild_brick_systems();
  }
  if (input.backspace_pressed && !brick_game_search_query_.empty()) {
    brick_game_search_query_.pop_back();
    rebuild_brick_systems();
  }
  if (input.is_pressed(Action::Options)) {
    brick_game_search_query_.clear();
    rebuild_brick_systems();
    play_sfx(sfx_back_);
    return;
  }
  if (input.is_pressed(Action::Start)) {
    apply_and_close();
    play_sfx(sfx_select_);
    return;
  }
  constexpr int kCols = 11;
  if (input.is_pressed(Action::Up)) {
    osk_row_ = (osk_row_ - 1 + 4) % 4;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Down)) {
    osk_row_ = (osk_row_ + 1) % 4;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Left)) {
    osk_col_ = (osk_col_ - 1 + kCols) % kCols;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Right)) {
    osk_col_ = (osk_col_ + 1) % kCols;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Cancel)) {
    brick_game_search_open_ = false;
    play_sfx(sfx_back_);
    return;
  }
  if (input.is_pressed(Action::Confirm)) {
    if (osk_row_ == 3 && osk_col_ >= 7) {
      if (osk_col_ == 7) {
        osk_shift_ = !osk_shift_;
        play_sfx(sfx_scroll_);
      } else if (osk_col_ == 8) {
        brick_game_search_query_.push_back(' ');
        rebuild_brick_systems();
        play_sfx(sfx_select_);
      } else if (osk_col_ == 9) {
        if (!brick_game_search_query_.empty()) {
          brick_game_search_query_.pop_back();
          rebuild_brick_systems();
        }
        play_sfx(sfx_back_);
      } else if (osk_col_ == 10) {
        apply_and_close();
        play_sfx(sfx_select_);
      }
      return;
    }
    const char* row_str = osk_shift_ ? kRowsUpper[osk_row_] : kRowsLower[osk_row_];
    const int len = static_cast<int>(std::strlen(row_str));
    if (osk_col_ < len) {
      brick_game_search_query_.push_back(row_str[osk_col_]);
      rebuild_brick_systems();
      play_sfx(sfx_select_);
    }
  }
}

void XmbApp::render_brick_game_search(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  int hits = 0;
  if (!brick_systems_.empty() && brick_systems_[0].id == "SEARCH") {
    hits = static_cast<int>(brick_systems_[0].games.size());
  }
  const std::string status = std::to_string(hits) + " " + tr(lang, "music.results");
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent,
                    tr(lang, "brick.tab_games"), status, 1);
  render_brick_osk(r, kContentY - 6.0f, tr(lang, "music.search_hint"), brick_game_search_query_,
                   tr(lang, "brick.search_start"));
  brick::page_end(r, th, {{"A", tr(lang, "help.select")}, {"B", tr(lang, "help.back")}}, "");
}

}  // namespace portal
