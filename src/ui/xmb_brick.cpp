// Brick home screen (boot_ui=brick): a light, tabbed launcher for the
// TrimUI Brick in the spirit of JukaHub, styled after retro consoles.
//
//   Recent  - last played games as a cover carousel
//   Games   - one tile per console, then that console's game list
//   Apps    - installed PortalOS apps, PortMaster ports, App Store, My Apps
//   System  - Wi-Fi, Bluetooth, display, update, ... (the XMB's settings
//             screens), the classic XMB, restart and power off
//
// Everything it shows comes from what the XMB already loads (games_,
// game_stats_, installed_apps_), so it costs no extra scan, no network and
// no background work. It draws in the panel's native 1024x768 instead of the
// XMB's stretched 1280x720.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>

#include "core/i18n.hpp"
#include "media/retro_scanner.hpp"
#include "ui/style.hpp"
#include "ui/xmb.hpp"

namespace portal {
namespace {

constexpr float kW = 1024.0f;
constexpr float kH = 768.0f;
constexpr float kMargin = 48.0f;
constexpr float kHeaderH = 64.0f;
constexpr float kTabsY = 82.0f;
constexpr float kContentY = 156.0f;
constexpr float kFooterY = 724.0f;
constexpr const char* kStateFile = "/tmp/portal_brick_state";

// The four accent colours of the boot logo: crimson, amber, teal, cobalt.
constexpr Color4 kAccent[4] = {
    {0.902f, 0.224f, 0.275f, 1.0f},
    {0.957f, 0.635f, 0.380f, 1.0f},
    {0.165f, 0.616f, 0.561f, 1.0f},
    {0.282f, 0.584f, 0.937f, 1.0f},
};
constexpr Color4 kBgTop{0.039f, 0.051f, 0.078f, 1.0f};
constexpr Color4 kBgBottom{0.071f, 0.094f, 0.145f, 1.0f};
constexpr Color4 kCard{0.098f, 0.125f, 0.188f, 1.0f};
constexpr Color4 kCardHi{0.149f, 0.192f, 0.282f, 1.0f};
constexpr Color4 kText{0.957f, 0.973f, 1.0f, 1.0f};
constexpr Color4 kSub{0.620f, 0.784f, 0.941f, 1.0f};
constexpr Color4 kDim{0.478f, 0.537f, 0.631f, 1.0f};

Color4 with_alpha(Color4 c, float a) {
  c.a *= a;
  return c;
}

Color4 mix(Color4 a, Color4 b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

// Same colour for the same name, so a console keeps its colour everywhere.
Color4 accent_for(const std::string& key) {
  unsigned h = 2166136261u;
  for (unsigned char c : key) h = (h ^ c) * 16777619u;
  return kAccent[h % 4];
}

std::string fit(Renderer& r, const std::string& text, int size_px, float max_w) {
  if (r.measure_text_width(text, size_px) <= static_cast<int>(max_w)) return text;
  std::string out = text;
  while (out.size() > 3 && r.measure_text_width(out + "...", size_px) > static_cast<int>(max_w)) {
    out.pop_back();
    while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80) out.pop_back();
    if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0xC0) out.pop_back();
  }
  return out + "...";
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

// The XMB's settings entries, in the order the System tab lists them.
constexpr SystemEntryInfo kSystemEntries[] = {
    {SettingsEntry::Wifi, "set.wifi", "set.wifi_sub", "sub_wifi.png"},
    {SettingsEntry::Bluetooth, "set.bt", "set.bt_sub", "sub_bluetooth.png"},
    {SettingsEntry::Display, "set.display", "set.display_sub", "sub_theme_store.png"},
    {SettingsEntry::Controls, "set.controls", "set.controls_sub", "cat_game.png"},
    {SettingsEntry::Performance, "set.perf", "set.perf_sub", "sub_cfw.png"},
    {SettingsEntry::Lighting, "set.rgb", "set.rgb_sub", "cat_settings.png"},
    {SettingsEntry::Update, "set.update", "set.update_sub", "sub_refresh.png"},
    {SettingsEntry::Storage, "set.storage", "set.storage_sub", "sub_app.png"},
    {SettingsEntry::System, "set.system", "set.system_sub", "sub_info.png"},
    {SettingsEntry::Restart, "set.reboot", "set.reboot_sub", "sub_refresh.png"},
    {SettingsEntry::Shutdown, "set.shutdown", "set.shutdown_sub", ""},
};
constexpr int kSystemEntryCount = static_cast<int>(sizeof(kSystemEntries) / sizeof(kSystemEntries[0]));

}  // namespace

void XmbApp::rebuild_brick_systems() {
  std::string open_id;
  if (brick_system_ >= 0 && brick_system_ < static_cast<int>(brick_systems_.size())) {
    open_id = brick_systems_[brick_system_].id;
  }
  brick_systems_.clear();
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
  for (auto& sys : brick_systems_) {
    std::sort(sys.games.begin(), sys.games.end(), [this](int a, int b) {
      return games_[a].title < games_[b].title;
    });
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

std::vector<XmbApp::BrickItem> XmbApp::brick_items(BrickTab tab) const {
  const Language lang = cfg_.language;
  std::vector<BrickItem> items;
  auto system_name = [](const PspGameEntry& g) -> std::string {
    if (g.format == "Port") return "PortMaster";
    for (const auto& spec : retro_system_specs()) {
      if (!g.retro_core.empty() && g.disc_id == spec.id) return spec.name;
    }
    return is_psp_format(g.format) ? "PlayStation Portable" : g.format;
  };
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
        items.push_back({BrickItem::Kind::Game, i, g.title, sub, g.icon_path});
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
          items.push_back({BrickItem::Kind::Game, gi, g.title, sub, g.icon_path});
        }
      }
      break;
    case BrickTab::Apps:
      for (int i = 0; i < static_cast<int>(installed_apps_.size()); ++i) {
        const auto& a = installed_apps_[i];
        // Services are started and stopped in My Apps; JukaHub is a frontend of its own.
        if (a.is_service() || a.id == "jukahub") continue;
        std::string desc = a.kind == InstalledKind::Package ? a.manifest.description.get(app_lang()) : "";
        items.push_back({BrickItem::Kind::App, i, a.display_name(app_lang()), desc, a.icon_path});
      }
      for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
        if (games_[i].format == "Port") {
          items.push_back({BrickItem::Kind::Game, i, games_[i].title, "PortMaster", games_[i].icon_path});
        }
      }
      items.push_back({BrickItem::Kind::Store, -1, tr(lang, "store.apps"), tr(lang, "store.apps_sub"),
                       cfg_.assets_root + "/icons/sub_app_store.png"});
      items.push_back({BrickItem::Kind::MyApps, -1, tr(lang, "store.myapps"), tr(lang, "store.myapps_sub"),
                       cfg_.assets_root + "/icons/sub_app.png"});
      break;
    case BrickTab::System:
      for (int i = 0; i < kSystemEntryCount; ++i) {
        const auto& e = kSystemEntries[i];
        // The classic XMB sits right before restart / power off.
        if (e.id == SettingsEntry::Restart) {
          items.push_back({BrickItem::Kind::ClassicXmb, -1, tr(lang, "brick.classic"), tr(lang, "brick.classic_sub"),
                           cfg_.assets_root + "/icons/app_portalos.png"});
        }
        items.push_back({BrickItem::Kind::Setting, i, tr(lang, e.key), tr(lang, e.sub_key),
                         e.icon[0] ? cfg_.assets_root + "/icons/" + e.icon : ""});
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

  auto switch_tab = [&](int dir) {
    const int n = static_cast<int>(BrickTab::Count);
    brick_tab_ = static_cast<BrickTab>((static_cast<int>(brick_tab_) + dir + n) % n);
    brick_tab_anim_ = 0.0f;
    const bool in_list = brick_tab_ == BrickTab::Games && brick_system_ >= 0;
    brick_smooth_ = static_cast<float>(in_list ? brick_game_cursor_ : brick_cursor_[static_cast<int>(brick_tab_)]);
    play_sfx(sfx_scroll_);
  };
  if (input.is_pressed(Action::L1) || input.is_pressed(Action::L2)) {
    switch_tab(-1);
    return res;
  }
  if (input.is_pressed(Action::R1) || input.is_pressed(Action::R2)) {
    switch_tab(1);
    return res;
  }

  const bool game_list = brick_tab_ == BrickTab::Games && brick_system_ >= 0;
  const bool system_grid = brick_tab_ == BrickTab::Games && brick_system_ < 0;
  // Recent and Apps are horizontal carousels, the rest vertical lists / a grid.
  const bool carousel = brick_tab_ == BrickTab::Recent || brick_tab_ == BrickTab::Apps;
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
  if (system_grid) {
    constexpr int kCols = 4;
    if (input.is_pressed(Action::Left)) move(-1);
    if (input.is_pressed(Action::Right)) move(1);
    if (input.is_pressed(Action::Up)) move(-kCols);
    if (input.is_pressed(Action::Down)) move(kCols);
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
    case BrickItem::Kind::App:
      if (item.index >= 0 && item.index < static_cast<int>(installed_apps_.size())) {
        save_brick_state();
        launch_installed_app(installed_apps_[item.index], res);
      }
      break;
    case BrickItem::Kind::Store:
      play_sfx(sfx_select_);
      open_app_store();
      break;
    case BrickItem::Kind::MyApps:
      play_sfx(sfx_select_);
      open_my_apps();
      break;
    case BrickItem::Kind::Setting:
      play_sfx(sfx_select_);
      save_brick_state();
      open_settings_entry(kSystemEntries[item.index].id, res);
      break;
    case BrickItem::Kind::ClassicXmb:
      play_sfx(sfx_select_);
      brick_classic_ = true;
      screen_ = AppScreen::MainXmb;
      show_toast(tr(cfg_.language, "brick.classic_back"));
      break;
  }
  return res;
}

void XmbApp::render_brick_home(Renderer& r) {
  r.set_logical_size(static_cast<int>(kW), static_cast<int>(kH));
  const Language lang = cfg_.language;
  const int tab = static_cast<int>(brick_tab_);
  const Color4 accent = kAccent[tab];

  // Background: dark gradient with faint scanlines, like the boot logo.
  constexpr int kBands = 24;
  for (int i = 0; i < kBands; ++i) {
    const float t = static_cast<float>(i) / (kBands - 1);
    r.draw_rect(0.0f, kH * i / kBands, kW, kH / kBands + 1.0f, mix(kBgTop, kBgBottom, t));
  }
  for (float y = 1.0f; y < kH; y += 4.0f) r.draw_rect(0.0f, y, kW, 1.0f, {0.0f, 0.0f, 0.0f, 0.10f});

  // Header: wordmark left, clock and battery right.
  r.draw_text("PORTAL OS", kMargin + 2.0f, 20.0f, 26, {0.125f, 0.361f, 0.627f, 1.0f});
  r.draw_text("PORTAL OS", kMargin, 18.0f, 26, kText);
  static int bat = -1;
  static bool charging = false;
  static float bat_age = 99.0f;
  bat_age += 1.0f / 60.0f;
  if (bat < 0 || bat_age > 5.0f) {
    bat = ui_battery_percent();
    charging = ui_battery_charging();
    bat_age = 0.0f;
  }
  const std::string bat_str = std::to_string(bat) + "%";
  float rx = kW - kMargin;
  r.draw_text(bat_str, rx, 22.0f, 20, charging ? Color4{0.55f, 0.92f, 0.60f, 1.0f} : kText, false, true);
  rx -= static_cast<float>(r.measure_text_width(bat_str, 20)) + 12.0f;
  // Battery glyph: outline, cap and fill.
  const float bw = 34.0f, bh = 16.0f, by = 26.0f;
  r.draw_rounded_rect_outline(rx - bw, by, bw, bh, 3.0f, 2.0f, kText);
  r.draw_rect(rx + 1.0f, by + 5.0f, 3.0f, 6.0f, kText);
  const Color4 fill = bat <= 20 ? kAccent[0] : (charging ? Color4{0.55f, 0.92f, 0.60f, 1.0f} : kText);
  r.draw_rect(rx - bw + 4.0f, by + 4.0f, (bw - 8.0f) * std::clamp(bat, 0, 100) / 100.0f, bh - 8.0f, fill);
  rx -= bw + 22.0f;
  r.draw_text(ui_clock_string(cfg_.clock_12h), rx, 20.0f, 22, kText, false, true);

  // The four-colour stripe of the logo, under the header.
  for (int i = 0; i < 4; ++i) r.draw_rect(0.0f, kHeaderH + i * 3.0f, kW, 2.0f, with_alpha(kAccent[i], 0.85f));

  // Tabs: each in its stripe colour; the active one gets a pill.
  const char* tab_keys[4] = {"brick.tab_recent", "brick.tab_games", "brick.tab_apps", "brick.tab_system"};
  float tx = kMargin;
  for (int i = 0; i < 4; ++i) {
    const std::string label = upper(tr(lang, tab_keys[i]));
    const float w = static_cast<float>(r.measure_text_width(label, 22)) + 36.0f;
    if (i == tab) {
      r.draw_rounded_rect(tx, kTabsY, w, 44.0f, 22.0f, with_alpha(kAccent[i], 0.95f));
      r.draw_text(label, tx + w * 0.5f, kTabsY + 10.0f, 22, {0.04f, 0.05f, 0.08f, 1.0f}, true);
    } else {
      r.draw_rect(tx + 18.0f, kTabsY + 40.0f, w - 36.0f, 3.0f, with_alpha(kAccent[i], 0.55f));
      r.draw_text(label, tx + w * 0.5f, kTabsY + 10.0f, 22, kDim, true);
    }
    tx += w + 14.0f;
  }
  r.draw_text("L1", kW - kMargin - 64.0f, kTabsY + 12.0f, 18, kDim, false, true);
  r.draw_text("R1", kW - kMargin, kTabsY + 12.0f, 18, kDim, false, true);

  const float slide = (1.0f - brick_tab_anim_) * (1.0f - brick_tab_anim_) * 40.0f;
  const float alpha = 0.35f + 0.65f * brick_tab_anim_;
  const bool game_list = brick_tab_ == BrickTab::Games && brick_system_ >= 0;
  const bool system_grid = brick_tab_ == BrickTab::Games && brick_system_ < 0;
  const std::vector<BrickItem> items = system_grid ? std::vector<BrickItem>{} : brick_items(brick_tab_);
  std::string ok_label = tr(lang, "help.open");
  std::string back_label;

  // Cover (or a coloured placeholder with the console/app initials) in a box.
  auto draw_cover = [&](const std::string& icon, const std::string& label, Color4 col, float x, float y,
                        float w, float h, float a) {
    r.draw_rounded_rect(x, y, w, h, 10.0f, with_alpha(kCard, a));
    int iw = 0, ih = 0;
    const GLuint tex = icon.empty() ? 0 : r.load_image_texture(icon, &iw, &ih);
    if (tex && iw > 0 && ih > 0) {
      const float s = std::min((w - 12.0f) / iw, (h - 12.0f) / ih);
      const float dw = iw * s, dh = ih * s;
      r.draw_texture(tex, x + (w - dw) * 0.5f, y + (h - dh) * 0.5f, dw, dh, a);
    } else {
      r.draw_rect(x, y + h - 8.0f, w, 8.0f, with_alpha(col, a));
      const int fs = w > 200.0f ? 40 : 26;
      r.draw_text(fit(r, label, fs, w - 20.0f), x + w * 0.5f, y + h * 0.5f - fs * 0.6f, fs, with_alpha(kText, a * 0.9f), true);
    }
  };

  if (system_grid) {
    // Console tiles, four per row.
    constexpr int kCols = 4;
    const float gap = 18.0f;
    const float tw = (kW - 2.0f * kMargin - gap * (kCols - 1)) / kCols;
    const float th = 150.0f;
    const int n = static_cast<int>(brick_systems_.size());
    const int cur = brick_cursor_[tab];
    const int first_row = std::max(0, cur / kCols - 2);
    if (n == 0) {
      r.draw_text(tr(lang, "brick.no_games"), kW * 0.5f, 360.0f, 24, kSub, true);
      r.draw_text(tr(lang, "brick.no_games_sub"), kW * 0.5f, 400.0f, 18, kDim, true);
    }
    for (int i = first_row * kCols; i < n && i < (first_row + 3) * kCols; ++i) {
      const auto& sys = brick_systems_[i];
      const float x = kMargin + (i % kCols) * (tw + gap);
      const float y = kContentY + 20.0f + slide + (i / kCols - first_row) * (th + gap);
      const Color4 col = accent_for(sys.id);
      const bool sel = i == cur;
      r.draw_rounded_rect(x, y, tw, th, 12.0f, with_alpha(sel ? kCardHi : kCard, alpha));
      r.draw_rect(x, y + 14.0f, 6.0f, th - 28.0f, with_alpha(col, alpha));
      r.draw_text(sys.short_name, x + 24.0f, y + 22.0f, 40, with_alpha(sel ? kText : kSub, alpha));
      r.draw_text(fit(r, sys.name, 17, tw - 36.0f), x + 24.0f, y + 80.0f, 17, with_alpha(kSub, alpha));
      char buf[48];
      std::snprintf(buf, sizeof(buf), tr(lang, "brick.n_games"), static_cast<int>(sys.games.size()));
      r.draw_text(buf, x + 24.0f, y + 106.0f, 16, with_alpha(kDim, alpha));
      if (sel) r.draw_rounded_rect_outline(x - 3.0f, y - 3.0f, tw + 6.0f, th + 6.0f, 14.0f, 3.0f, col);
    }
  } else if (game_list) {
    // List left, cover and details right.
    const auto& sys = brick_systems_[brick_system_];
    const Color4 col = accent_for(sys.id);
    r.draw_rect(kMargin, kContentY + slide, 6.0f, 30.0f, col);
    r.draw_text(upper(sys.name), kMargin + 18.0f, kContentY + 2.0f + slide, 24, with_alpha(kText, alpha));
    char buf[48];
    std::snprintf(buf, sizeof(buf), tr(lang, "brick.n_games"), static_cast<int>(items.size()));
    r.draw_text(buf, kW - kMargin, kContentY + 6.0f + slide, 18, kDim, false, true);
    constexpr float kRowH = 46.0f;
    constexpr int kRows = 11;
    const float list_y = kContentY + 50.0f;
    const float list_w = 560.0f;
    const int n = static_cast<int>(items.size());
    const float top = std::clamp(brick_smooth_ - kRows / 2 + 0.5f, 0.0f, std::max(0.0f, static_cast<float>(n - kRows)));
    const int first = static_cast<int>(top);
    const float sel_y = list_y + (brick_smooth_ - top) * kRowH;
    r.draw_rounded_rect(kMargin, sel_y, list_w, kRowH - 4.0f, 8.0f, with_alpha(col, 0.30f));
    r.draw_rect(kMargin, sel_y + 8.0f, 4.0f, kRowH - 20.0f, col);
    for (int i = first; i < n && i <= first + kRows; ++i) {
      const float y = list_y + (i - top) * kRowH;
      if (y < list_y - 1.0f || y > list_y + kRows * kRowH) continue;
      const bool sel = i == brick_game_cursor_;
      r.draw_text(fit(r, items[i].title, 21, list_w - 120.0f), kMargin + 20.0f, y + 9.0f, 21, sel ? kText : kSub);
      if (!items[i].sub.empty()) r.draw_text(items[i].sub, kMargin + list_w - 14.0f, y + 12.0f, 16, kDim, false, true);
    }
    if (brick_game_cursor_ < n) {
      const auto& it = items[brick_game_cursor_];
      const float cx = kMargin + list_w + 30.0f, cw = kW - kMargin - cx;
      draw_cover(it.icon, sys.short_name, col, cx, list_y, cw, cw * 1.05f, 1.0f);
      r.draw_text(fit(r, it.title, 20, cw), cx, list_y + cw * 1.05f + 16.0f, 20, kText);
      const auto st = game_stats_.find(game_stats_key(games_[it.index]));
      if (st != game_stats_.end() && st->second.last_played > 0) {
        r.draw_text(std::string(tr(lang, "brick.last_played")) + ": " + when_played(lang, st->second.last_played), cx,
                    list_y + cw * 1.05f + 46.0f, 16, kDim);
      }
    }
    ok_label = tr(lang, "brick.play");
    back_label = tr(lang, "help.back");
  } else if (brick_tab_ == BrickTab::System) {
    // Two columns of settings tiles.
    const int n = static_cast<int>(items.size());
    const int cur = brick_cursor_[tab];
    const float gap = 14.0f;
    const float cw = (kW - 2.0f * kMargin - gap) * 0.5f;
    const float ch = 74.0f;
    for (int i = 0; i < n; ++i) {
      const float x = kMargin + (i % 2) * (cw + gap);
      const float y = kContentY + 10.0f + slide + (i / 2) * (ch + 12.0f);
      const bool sel = i == cur;
      r.draw_rounded_rect(x, y, cw, ch, 10.0f, with_alpha(sel ? kCardHi : kCard, alpha));
      draw_icon_fit(r, items[i].icon, x + 40.0f, y + ch * 0.5f, 40.0f, 40.0f, alpha * (sel ? 1.0f : 0.75f));
      r.draw_text(fit(r, items[i].title, 21, cw - 96.0f), x + 76.0f, y + 12.0f, 21, with_alpha(sel ? kText : kSub, alpha));
      r.draw_text(fit(r, items[i].sub, 15, cw - 96.0f), x + 76.0f, y + 42.0f, 15, with_alpha(kDim, alpha));
      if (sel) r.draw_rounded_rect_outline(x - 3.0f, y - 3.0f, cw + 6.0f, ch + 6.0f, 12.0f, 3.0f, accent);
    }
    ok_label = tr(lang, "help.open");
  } else {
    // Recent and Apps: a cover carousel with the details below.
    const int n = static_cast<int>(items.size());
    if (n == 0) {
      r.draw_text(tr(lang, brick_tab_ == BrickTab::Recent ? "brick.no_recent" : "brick.no_apps"), kW * 0.5f, 360.0f,
                  24, kSub, true);
      if (brick_tab_ == BrickTab::Recent) {
        r.draw_text(tr(lang, "brick.no_recent_sub"), kW * 0.5f, 400.0f, 18, kDim, true);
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
      if (x > kW || x + card_w < 0.0f) continue;
      const float focus = std::max(0.0f, 1.0f - std::fabs(d));
      const float s = 0.84f + 0.16f * focus;
      const float w = card_w * s, h = card_h * s;
      const float cx = x + (card_w - w) * 0.5f, cy = y0 + (card_h - h) * 0.5f;
      const Color4 col = accent_for(items[i].sub.empty() ? items[i].title : items[i].sub);
      const float a = (0.45f + 0.55f * focus) * alpha;
      std::string initials = items[i].title.substr(0, std::min<std::size_t>(items[i].title.size(), 2));
      const bool sel = i == brick_cursor_[tab];
      if (sel) r.draw_pill_glow(cx - 10.0f, cy - 10.0f, w + 20.0f, h + 20.0f, 18.0f, with_alpha(accent, 0.30f));
      draw_cover(items[i].icon, upper(initials), col, cx, cy, w, h, a);
      if (sel) r.draw_rounded_rect_outline(cx - 4.0f, cy - 4.0f, w + 8.0f, h + 8.0f, 13.0f, 3.0f, accent);
    }
    if (n > 0) {
      const auto& it = items[std::clamp(brick_cursor_[tab], 0, n - 1)];
      const float iy = y0 + card_h + 44.0f;
      r.draw_rect(kMargin, iy + 4.0f, 6.0f, 34.0f, accent);
      r.draw_text(fit(r, it.title, 32, kW - 2.0f * kMargin - 30.0f), kMargin + 22.0f, iy, 32, kText);
      r.draw_text(fit(r, it.sub, 18, kW - 2.0f * kMargin - 30.0f), kMargin + 22.0f, iy + 48.0f, 18, kSub);
      char pos[32];
      std::snprintf(pos, sizeof(pos), "%d / %d", std::clamp(brick_cursor_[tab], 0, n - 1) + 1, n);
      r.draw_text(pos, kW - kMargin, iy + 10.0f, 18, kDim, false, true);
      ok_label = tr(lang, it.kind == BrickItem::Kind::Game ? "brick.play" : "help.open");
    }
  }

  // Footer: button hints.
  r.draw_rect(0.0f, kFooterY - 1.0f, kW, 1.0f, {1.0f, 1.0f, 1.0f, 0.08f});
  float fx = kMargin;
  auto hint = [&](const std::string& btn, const std::string& label) {
    if (label.empty()) return;
    r.draw_rounded_rect(fx, kFooterY + 10.0f, 26.0f, 26.0f, 13.0f, {1.0f, 1.0f, 1.0f, 0.9f});
    r.draw_glyph_centered(btn, fx + 13.0f, kFooterY + 23.0f, 15, {0.04f, 0.05f, 0.08f, 1.0f});
    r.draw_text(label, fx + 34.0f, kFooterY + 13.0f, 17, kSub);
    fx += 34.0f + static_cast<float>(r.measure_text_width(label, 17)) + 28.0f;
  };
  hint("A", ok_label);
  hint("B", back_label);
  r.draw_text(tr(lang, "brick.help_right"), kW - kMargin, kFooterY + 13.0f, 16, kDim, false, true);

  r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
}

}  // namespace portal
