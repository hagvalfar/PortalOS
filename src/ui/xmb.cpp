#include "ui/xmb.hpp"

#include "core/hardware.hpp"
#include "core/i18n.hpp"
#include "media/retro_scanner.hpp"
#include "ui/brick_draw.hpp"
#include "ui/brick_theme.hpp"
#include "ui/style.hpp"

#ifdef PORTAL_HAS_SDL_MIXER
#include <SDL_mixer.h>
#endif

#include <algorithm>
#include <chrono>
#include <memory>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <type_traits>

namespace portal {
namespace fs = std::filesystem;
namespace {

float exp_approach(float current, float target, float speed, float dt) {
  const float factor = 1.0f - std::exp(-speed * dt);
  return current + (target - current) * factor;
}

std::string shell_quote(const std::string& s) {
  std::string out = "'";
  for (char c : s) {
    if (c == '\'') out += "'\\''";
    else out.push_back(c);
  }
  out.push_back('\'');
  return out;
}

std::string fit_text(Renderer& r, const std::string& text, int size_px, float max_w) {
  return r.fit_text(text, size_px, max_w);
}

void draw_ui_button(Renderer& r,
                    float cx,
                    float y,
                    float w,
                    float h,
                    const std::string& label,
                    bool selected) {
  // Flat ES-DE style button: raised dark surface, white focus fill.
  const float x = cx - w * 0.5f;
  r.draw_rounded_rect(x, y, w, h, style::kRadius,
                      selected ? Color4{1.0f, 1.0f, 1.0f, 0.22f} : style::kSurfaceRaised);
  r.draw_text(label, cx, y + (h - 26.0f) * 0.5f, 19, selected ? style::kText : style::kTextDim,
              true);
}

}  // namespace

Color4 theme_glow_color(const ThemeSpec& theme, bool use_monthly, float alpha) {
  RgbColor c = theme.wave_secondary;
  if (use_monthly && theme.use_monthly_colors) {
    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
    localtime_r(&now, &tm_now);
    const int m = std::clamp(tm_now.tm_mon, 0, 11);
    c = theme.monthly_colors[m];
  }
  // Slightly lift toward white so the translucent glow blends cleanly with the wave
  return {std::min(1.0f, c.r * 0.75f + 0.25f), std::min(1.0f, c.g * 0.75f + 0.25f),
          std::min(1.0f, c.b * 0.75f + 0.25f), alpha};
}

namespace {
// Background music styles for PortalRetro, in the order the setting cycles.
struct BgmStyle {
  const char* id;
  const char* key;
};
constexpr BgmStyle kBgmStyles[] = {
    {"zen", "brick.bgm_zen"}, {"snes", "brick.bgm_snes"}, {"gb", "brick.bgm_gb"},
    {"psx", "brick.bgm_psx"}, {"mix", "brick.bgm_mix"},   {"custom", "brick.bgm_custom"},
};
constexpr int kBgmStyleCount = static_cast<int>(sizeof(kBgmStyles) / sizeof(kBgmStyles[0]));
}  // namespace

namespace {

std::string format_size_mb(uint64_t bytes) {
  const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%.1f MB", mb);
  return buf;
}

int days_in_month(int year, int month) {
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) return 29;
  return kDays[std::clamp(month, 1, 12) - 1];
}

int read_battery_percent() {
  const char* paths[] = {
      "/sys/class/power_supply/battery/capacity",
      "/sys/class/power_supply/axp2202-battery/capacity",
      "/sys/class/power_supply/BAT0/capacity",
  };
  for (const char* p : paths) {
    std::ifstream in(p);
    int pct = -1;
    if (in.is_open() && (in >> pct)) {
      return std::clamp(pct, 0, 100);
    }
  }
  return 100;
}

// Charger connected and charging (NextUI/MinUI read the same AXP2202 nodes).
bool battery_charging() {
  std::ifstream usb("/sys/class/power_supply/axp2202-usb/online");
  int online = 0;
  if (!(usb >> online) || online != 1) return false;
  std::ifstream st("/sys/class/power_supply/axp2202-battery/status");
  std::string status;
  st >> status;
  return status == "Charging" || status == "Full";
}

std::string current_clock_str(bool use_12h) {
  std::time_t now = std::time(nullptr);
  std::tm tm_now{};
  localtime_r(&now, &tm_now);
  char buf[24];
  if (use_12h) {
    int h = tm_now.tm_hour % 12;
    if (h == 0) h = 12;
    const char* ampm = (tm_now.tm_hour >= 12) ? "PM" : "AM";
    std::snprintf(buf, sizeof(buf), "%02d:%02d %s", h, tm_now.tm_min, ampm);
  } else {
    std::snprintf(buf, sizeof(buf), "%02d:%02d", tm_now.tm_hour, tm_now.tm_min);
  }
  return buf;
}

const std::array<const char*, 6> kCategoryKeys = {{
    "cat.settings",
    "cat.photo",
    "cat.music",
    "cat.video",
    "cat.game",
    "cat.store",
}};

// Settings column, top to bottom. Adding an entry here is all the XMB needs;
// what it opens is decided in XmbApp::open_settings_entry().
struct SettingsEntryInfo {
  SettingsEntry id;
  const char* key;
  const char* sub_key;
  const char* icon;  // file in assets/icons, or "" for the drawn power glyph
};

const std::array<SettingsEntryInfo, 11> kSettingsEntries = {{
    {SettingsEntry::Display, "set.display", "set.display_sub", "sub_theme_store.png"},
    {SettingsEntry::Controls, "set.controls", "set.controls_sub", "cat_game.png"},
    {SettingsEntry::Performance, "set.perf", "set.perf_sub", "sub_cfw.png"},
    {SettingsEntry::Lighting, "set.rgb", "set.rgb_sub", "cat_settings.png"},
    {SettingsEntry::Wifi, "set.wifi", "set.wifi_sub", "sub_wifi.png"},
    {SettingsEntry::Bluetooth, "set.bt", "set.bt_sub", "sub_bluetooth.png"},
    {SettingsEntry::Update, "set.update", "set.update_sub", "sub_refresh.png"},
    {SettingsEntry::Storage, "set.storage", "set.storage_sub", "sub_app.png"},
    {SettingsEntry::System, "set.system", "set.system_sub", "sub_info.png"},
    {SettingsEntry::Restart, "set.reboot", "set.reboot_sub", "sub_refresh.png"},
    {SettingsEntry::Shutdown, "set.shutdown", "set.shutdown_sub", ""},
}};

const SettingsEntryInfo* find_settings_entry(SettingsEntry id) {
  for (const auto& e : kSettingsEntries) {
    if (e.id == id) return &e;
  }
  return nullptr;
}

// Store column: Theme Store, App Store, My Apps (installed apps), Bootscreens.
const std::array<const char*, 4> kStoreKeys = {{
    "store.themes",
    "store.apps",
    "store.myapps",
    "store.boot",
}};

const std::array<const char*, 4> kStoreSubKeys = {{
    "store.themes_sub",
    "store.apps_sub",
    "store.myapps_sub",
    "store.boot_sub",
}};

// With "Skip Coldboot" the coldboot starts here: the bootscreen is fully
// visible (fade-in ends at 1.4 s) and fades out from 2.35 s to 3.0 s.
constexpr float kColdbootSkipStart = 1.7f;

// Bootscreens bundled in assets/boot/bootscreens (see scripts/gen-logo.py).
// Names come from i18n ("boot.<id>", "boot.<id>_d"); unknown ids found on
// disk are listed with their file name.
const std::array<const char*, 5> kBundledBootscreens = {{
    "emblem", "silhouette", "glass", "wave", "classic",
}};

std::vector<std::string> discover_bootscreens(const std::string& assets_root) {
  namespace fs = std::filesystem;
  std::vector<std::string> ids;
  const fs::path dir = fs::path(assets_root) / "boot" / "bootscreens";
  std::error_code ec;
  for (const char* id : kBundledBootscreens) {
    if (fs::exists(dir / (std::string(id) + ".png"), ec)) ids.emplace_back(id);
  }
  std::vector<std::string> extra;
  for (fs::directory_iterator it_e(dir, ec), end_e; it_e != end_e; it_e.increment(ec)) {
    const auto& e = *it_e;
    const std::string stem = e.path().stem().string();
    if (e.path().extension() != ".png" || (stem.size() >= 6 && stem.compare(stem.size() - 6, 6, "_thumb") == 0)) {
      continue;
    }
    if (std::find(ids.begin(), ids.end(), stem) == ids.end()) extra.push_back(stem);
  }
  std::sort(extra.begin(), extra.end());
  ids.insert(ids.end(), extra.begin(), extra.end());
  return ids;
}

// Layout after xmb-menu-es-de (16:9, scaled to 1280x720): category icons and
// the item column share a vertical axis at x = 288, a hairline runs at
// y = 360 from the info column (x = 499) to the right edge, and status / help
// sit 17 px from the screen edges. Flat white iconography, no glow.
constexpr float kAxisX = 288.0f;
constexpr float kCatRowY = 168.0f;
constexpr float kCatSpacing = 228.0f;
constexpr float kCatIconSize = 112.0f;  // the focused category is drawn x1.2
constexpr float kLineY = 360.0f;
constexpr float kInfoX = 499.0f;
constexpr float kInfoMaxW = 1280.0f - 499.0f - 40.0f;
constexpr float kEdge = 17.0f;
constexpr Color4 kWhite{1.0f, 1.0f, 1.0f, 1.0f};
constexpr Color4 kLineColor{1.0f, 1.0f, 1.0f, 0.67f};

float lerp(float a, float b, float t) { return a + (b - a) * t; }

const char* fn_action_key(FnAction a) {
  switch (a) {
    case FnAction::TogglePerformance: return "fn.perf";
    case FnAction::ToggleRgb: return "fn.rgb";
    case FnAction::ToggleFanMax: return "fn.fan";
    case FnAction::MuteAudio: return "fn.mute";
    case FnAction::Disabled: return "fn.off";
  }
  return "fn.off";
}

}  // namespace

// For the other XmbApp source files (declared in xmb.hpp).
int ui_battery_percent() { return read_battery_percent(); }
bool ui_battery_charging() { return battery_charging(); }
std::string ui_clock_string(bool use_12h) { return current_clock_str(use_12h); }

XmbApp::XmbApp(PortalConfig& cfg, const std::string& config_path)
    : cfg_(cfg), config_path_(config_path) {}

XmbApp::~XmbApp() {
  set_dap_hold(false);
  stop_background_scraper();
  stop_bgm();
  stop_music();
#ifdef PORTAL_HAS_SDL_MIXER
  auto free_sfx = [](void*& c) {
    if (c) {
      Mix_FreeChunk(static_cast<Mix_Chunk*>(c));
      c = nullptr;
    }
  };
  free_sfx(sfx_scroll_);
  free_sfx(sfx_select_);
  free_sfx(sfx_back_);
  free_sfx(sfx_launch_);
  free_sfx(sfx_retro_launch_);
  Mix_CloseAudio();
#endif
  if (storage_thread_.joinable()) {
    storage_thread_.join();
  }
  if (app_job_thread_.joinable()) {
    app_job_thread_.join();
  }
  if (update_thread_.joinable()) {
    update_thread_.join();
  }
  if (library_thread_.joinable()) {
    library_thread_.join();
  }
  if (wifi_thread_.joinable()) {
    wifi_thread_.join();
  }
  if (bg_thread_.joinable()) {
    bg_thread_.join();
  }
  if (cover_thread_.joinable()) {
    cover_thread_.join();
  }
  if (config_dirty_) {
    save_config(config_path_, cfg_);
  }
}

void XmbApp::start_storage_scan() {
  if (storage_scanning_.load()) return;
  if (storage_thread_.joinable()) {
    storage_thread_.join();
  }
  storage_scanning_.store(true);
  const std::string root = cfg_.data_root;
  storage_thread_ = std::thread([this, root]() {
    const StorageBreakdown sb = scan_storage_breakdown(root);
    {
      std::lock_guard<std::mutex> lock(storage_mutex_);
      storage_stats_ = sb;
    }
    storage_scanning_.store(false);
  });
}

void XmbApp::init() {
  init_i18n(cfg_.assets_root);
  if (resize_ui_mode_) {
    installed_themes_ = discover_installed_themes(cfg_.data_root, cfg_.assets_root);
    apply_active_theme();
    screen_ = AppScreen::ExpandingSdView;
    state_timer_ = 0.0f;
    resize_progress_ = 0.05f;
    resize_target_progress_ = 0.05f;
    resize_poll_timer_ = 0.0f;
    resize_done_timer_ = -1.0f;
    resize_status_text_ = tr(cfg_.language, ota_ui_mode_ ? "ota.preparing" : "sd.preparing");
    return;
  }
#ifdef PORTAL_HAS_SDL_MIXER
  Mix_Init(MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_FLAC);
  Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048);
  mp3_player_.init_analyzer();
  sfx_scroll_ = Mix_LoadWAV((cfg_.assets_root + "/sounds/scroll.wav").c_str());
  sfx_select_ = Mix_LoadWAV((cfg_.assets_root + "/sounds/select.wav").c_str());
  sfx_back_ = Mix_LoadWAV((cfg_.assets_root + "/sounds/back.wav").c_str());
  sfx_launch_ = Mix_LoadWAV((cfg_.assets_root + "/sounds/launch.wav").c_str());
  sfx_retro_launch_ = Mix_LoadWAV((cfg_.assets_root + "/sounds/retro_launch.wav").c_str());
#endif
  // Themes first (a few small files): the first frame already has the
  // configured colours. Games, media and apps load in the background.
  installed_themes_ = discover_installed_themes(cfg_.data_root, cfg_.assets_root);
  apply_active_theme();
  apply_rgb_leds(cfg_, current_theme_);
  apply_timezone();
  game_stats_ = load_game_stats(cfg_.data_root);
  settle_play_session();
  recover_interrupted_installs(cfg_.data_root);
  reload_libraries();
  if (!cfg_.setup_completed) init_setup_wizard();
  {
    // Apps read the running version from here (PORTAL_VERSION).
    std::ofstream vf(cfg_.data_root + "/PortalOS/version.txt", std::ios::trunc);
    if (vf.is_open()) vf << kPortalOsVersion << "\n";
  }
  if (fast_start_) {
    // Returning from a game, an app or a resize.
    screen_ = cfg_.setup_completed ? home_screen() : AppScreen::SetupWizard;
    if (brick_mode()) load_brick_state();
    state_timer_ = 0.0f;
    std::error_code ec;
    if (cfg_.setup_completed && std::filesystem::remove("/tmp/portal_return_myapps", ec)) {
      active_cat_ = static_cast<int>(XmbCategory::Store);
      smooth_cat_ = static_cast<float>(active_cat_);
      item_index_[active_cat_] = 2;
      smooth_item_ = 2.0f;
      open_my_apps();
    }
    // A message the app left for the user (PORTAL_MESSAGE_FILE, see
    // docs/APP_FORMAT.md), e.g. "copy these files first".
    std::ifstream mf("/tmp/portal_app_message");
    if (mf.is_open()) {
      std::string msg, line;
      int n = 0;
      while (n < 3 && std::getline(mf, line)) {
        if (line.size() > 120) line.resize(120);
        msg += (n++ ? "\n" : "") + line;
      }
      mf.close();
      std::filesystem::remove("/tmp/portal_app_message", ec);
      if (!msg.empty()) show_toast(msg, 8.0f);
    }
  } else if ((cfg_.skip_coldboot || brick_mode()) && cfg_.setup_completed) {
    // "Skip Coldboot" (and always on the Brick, whose PortalRetro has no
    // wave animation): the bootscreen is only shown briefly (fully visible,
    // then the coldboot's own fade-out).
    screen_ = AppScreen::Coldboot;
    state_timer_ = kColdbootSkipStart;
  } else {
    screen_ = cfg_.skip_coldboot ? AppScreen::SetupWizard : AppScreen::Coldboot;
    state_timer_ = 0.0f;
  }

  if (path_exists("/tmp/portal_sd_expand_result")) {
    std::ifstream rf("/tmp/portal_sd_expand_result");
    std::string msg;
    if (std::getline(rf, msg) && !msg.empty()) {
      show_toast(msg);
    }
    std::error_code ec;
    std::filesystem::remove("/tmp/portal_sd_expand_result", ec);
  }
  if (path_exists("/tmp/portal_ppsspp_error")) {
    std::ifstream ef("/tmp/portal_ppsspp_error");
    std::string msg;
    if (std::getline(ef, msg) && !msg.empty()) {
      show_toast(msg);
    }
    std::error_code ec;
    std::filesystem::remove("/tmp/portal_ppsspp_error", ec);
  }
}

void XmbApp::init_setup_wizard() {
  setup_step_ = 0;
  setup_cursor_ = static_cast<int>(cfg_.language);
  std::time_t now = std::time(nullptr);
  std::tm tm_now{};
  localtime_r(&now, &tm_now);
  setup_year_ = tm_now.tm_year + 1900;
  setup_month_ = tm_now.tm_mon + 1;
  setup_day_ = tm_now.tm_mday;
  setup_hour_ = tm_now.tm_hour;
  setup_minute_ = tm_now.tm_min;
  store_catalog_ =
      load_theme_store_catalog(cfg_.data_root, cfg_.assets_root, cfg_.theme_store_url, false);
  app_catalog_ = load_app_catalog(cfg_.data_root, cfg_.assets_root);
  rebuild_setup_app_list();
  start_wifi_scan(false);
  wifi_entering_pass_ = false;
  wifi_password_.clear();
  update_info_ = UpdateInfo{};
}

void XmbApp::stop_background_scraper() {
  scrape_stop_.store(true);
  if (scrape_thread_.joinable()) {
    scrape_thread_.join();
  }
}

void XmbApp::start_background_scraper() {
  if (!cfg_.auto_scrape_boxart) return;
  // A running scraper finishes its current download first (up to 8 s of
  // curl): ask it to stop and start the new one from poll_library_scan()
  // once it is done, instead of blocking the UI in join().
  if (scrape_running_.load()) {
    scrape_stop_.store(true);
    scrape_restart_ = true;
    return;
  }
  if (scrape_thread_.joinable()) scrape_thread_.join();  // finished, returns at once
  scrape_restart_ = false;

  std::vector<PspGameEntry> snapshot;
  {
    std::lock_guard<std::mutex> lock(games_mutex_);
    snapshot = games_;
  }
  if (snapshot.empty()) return;

  scrape_stop_.store(false);
  scrape_running_.store(true);
  const std::string data_root = cfg_.data_root;
  scrape_thread_ = std::thread([this, snapshot = std::move(snapshot), data_root]() mutable {
    // Offline (no default route yet, e.g. first boot before Wi-Fi setup):
    // don't try; the next library scan starts the scraper again.
    bool online = false;
    if (std::FILE* rf = std::fopen("/proc/net/route", "r")) {
      char line[256];
      while (std::fgets(line, sizeof(line), rf)) {
        char iface[64];
        unsigned long dest = 1;
        if (std::sscanf(line, "%63s %lx", iface, &dest) == 2 && dest == 0) {
          online = true;
          break;
        }
      }
      std::fclose(rf);
    }
    if (!online) {
      scrape_running_.store(false);
      return;
    }
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
      if (scrape_stop_.load()) break;
      if (!snapshot[i].icon_path.empty() || snapshot[i].format == "Port") continue;
      const bool found = snapshot[i].retro_core.empty()
                             ? scrape_psp_boxart(snapshot[i], data_root, false, &scrape_stop_)
                             : scrape_retro_boxart(snapshot[i], data_root, false, &scrape_stop_);
      if (found) {
        std::lock_guard<std::mutex> lock(games_mutex_);
        if (i < games_.size() && games_[i].path == snapshot[i].path) {
          games_[i].icon_path = snapshot[i].icon_path;
        }
      }
    }
    scrape_running_.store(false);
  });
}

XmbApp::LibraryScan XmbApp::scan_library(const std::string& data_root) {
  LibraryScan scan;  // games: see reload_libraries()
  scan.photos = scan_media_dir(data_root, MediaKind::Photo);
  const auto music_start = std::chrono::steady_clock::now();
  scan.music = scan_media_dir(data_root, MediaKind::Music);
  scan.music_ms = static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                             std::chrono::steady_clock::now() - music_start).count());
  scan.videos = scan_media_dir(data_root, MediaKind::Video);
  scan.apps = discover_installed_apps(data_root);
  scan.autostart = load_autostart(data_root);
  for (const auto& a : scan.apps) {
    if (!a.is_service()) continue;
    const bool running = service_running(a, data_root);  // runs a shell: keep off the UI thread
    scan.running[a.id] = running;
    if (running) scan.info[a.id] = service_info_text(a, "{ip}", data_root);
  }
  return scan;
}

void XmbApp::reload_libraries() {
  if (library_loading_) {
    library_rescan_ = true;  // files changed during the scan: scan again afterwards
    return;
  }
  if (library_thread_.joinable()) library_thread_.join();
  brick_psp_app_ = path_exists(cfg_.data_root + "/PortalOS/apps/ppsspp-powervr");
  library_loading_ = true;
  library_done_.store(false);
  const std::string root = cfg_.data_root;
  const auto started = std::chrono::steady_clock::now();
  games_loading_ = true;
  library_games_ready_.store(false);
  const bool boot_ui_brick = cfg_.boot_ui == "brick";
  (void)boot_ui_brick;
  library_thread_ = std::thread([this, root, started, boot_ui_brick]() {
    using clock = std::chrono::steady_clock;
    auto ms_since = [](clock::time_point t) {
      return static_cast<long long>(
          std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - t).count());
    };
#if defined(PORTAL_TARGET_TG3040)
    const bool retro_library = true;
#elif defined(PORTAL_TARGET_TRIMUI)
    // Smart Pro: retro consoles while PortalRetro is the home screen (the
    // XMB lists PSP games and ports only).
    const bool retro_library = boot_ui_brick;
#elif !defined(PORTAL_TARGET_TRIMUI)
    // PC preview of the Brick library: PORTAL_PREVIEW_RETRO=1.
    const bool retro_library = std::getenv("PORTAL_PREVIEW_RETRO") != nullptr;
#else
    const bool retro_library = false;
#endif
    if (retro_library) {
    library_games_.clear();
    {
      auto retro_libs = scan_retro_libraries(root);
      for (const auto& lib : retro_libs) {
        if (!lib.spec) continue;
        for (const auto& rg : lib.games) {
          PspGameEntry e;
          e.path = rg.path;
          e.title = rg.title;
          e.disc_id = lib.spec->id;
          e.format = lib.spec->short_name;
          e.icon_path = rg.cover_path;
          e.retro_core = rg.core;
          e.retro_high_perf = lib.spec->high_perf;
          library_games_.push_back(std::move(e));
        }
      }
      auto ports = scan_ports(root);
      library_games_.insert(library_games_.end(), std::make_move_iterator(ports.begin()),
                            std::make_move_iterator(ports.end()));
      if (path_exists(fs::path(root) / "PortalOS/apps/ppsspp-powervr") ||
          path_exists(fs::path(root) / "Emus/PPSSPP/PPSSPPSDL")) {
        auto psp = scan_psp_games(root);
        library_games_.insert(library_games_.end(), std::make_move_iterator(psp.begin()),
                              std::make_move_iterator(psp.end()));
      }
    }
    } else {
    library_games_ = scan_psp_games(root);
    {
      auto ports = scan_ports(root);  // PortMaster ports follow the PSP games
      library_games_.insert(library_games_.end(), std::make_move_iterator(ports.begin()),
                            std::make_move_iterator(ports.end()));
    }
    }
    const long long games_ms = ms_since(started);
    const std::size_t n_games = library_games_.size();
    library_games_ready_.store(true);
    const auto media_start = clock::now();
    library_result_ = scan_library(root);
    char msg[320];
    std::snprintf(msg, sizeof(msg),
                  "library scanned: %zu games in %lld ms, %zu songs in %lld ms, %zu photos, %zu videos (media + apps %lld ms) "
                  "(total %lld ms)",
                  n_games, games_ms, library_result_.music.size(), library_result_.music_ms,
                  library_result_.photos.size(),
                  library_result_.videos.size(), ms_since(media_start), ms_since(started));
    boot_mark(root, msg);
    library_done_.store(true);
  });
}

bool XmbApp::run_in_background(std::function<void()> work, std::function<void()> finish) {
  if (bg_busy_) {
    show_toast(tr(cfg_.language, "toast.busy"));
    return false;
  }
  if (bg_thread_.joinable()) bg_thread_.join();
  bg_busy_ = true;
  bg_done_.store(false);
  bg_finish_ = std::move(finish);
  bg_thread_ = std::thread([this, work = std::move(work)]() {
    work();
    bg_done_.store(true);
  });
  return true;
}

void XmbApp::poll_background() {
  if (!bg_busy_ || !bg_done_.load()) return;
  bg_thread_.join();
  bg_busy_ = false;
  bg_done_.store(false);
  auto finish = std::move(bg_finish_);
  bg_finish_ = nullptr;
  if (finish) finish();
}

void XmbApp::connect_wifi_async(const std::string& ssid, const std::string& password) {
  auto msg = std::make_shared<std::string>();
  if (run_in_background([ssid, password, msg]() { connect_wifi(ssid, password, *msg); },
                        [this, msg]() {
                          show_toast(*msg);
                          start_wifi_scan(false);  // refreshes list and status
                        })) {
    show_toast(tr(cfg_.language, "toast.busy"));
  }
}

void XmbApp::scan_bluetooth_async(bool toast_when_done) {
  auto list = std::make_shared<std::vector<BluetoothDevice>>();
  run_in_background([list]() { *list = scan_bluetooth_devices(); },
                    [this, list, toast_when_done]() {
                      bt_list_ = std::move(*list);
                      bt_cursor_ = std::clamp(bt_cursor_, 0, static_cast<int>(bt_list_.size()) + 1);
                      if (toast_when_done) show_toast(tr(cfg_.language, "toast.bt_done"));
                    });
}

void XmbApp::start_wifi_scan(bool toast_when_done) {
  wifi_scan_toast_ = wifi_scan_toast_ || toast_when_done;
  if (wifi_scanning_) return;
  if (wifi_thread_.joinable()) wifi_thread_.join();
  wifi_scanning_ = true;
  wifi_scan_done_.store(false);
  wifi_thread_ = std::thread([this]() {
    wifi_scan_result_ = scan_wifi_networks();
    wifi_scan_status_ = get_wifi_status_text();
    wifi_scan_done_.store(true);
  });
}

void XmbApp::poll_wifi_scan() {
  if (!wifi_scanning_ || !wifi_scan_done_.load()) return;
  wifi_thread_.join();
  wifi_scanning_ = false;
  wifi_scan_done_.store(false);
  const int old_n = static_cast<int>(wifi_list_.size());
  wifi_list_ = std::move(wifi_scan_result_);
  wifi_scan_result_.clear();
  wifi_status_ = wifi_scan_status_;
  // A cursor on a network row stays in the list; one on the rows after it
  // (rescan, next) stays on the same row.
  const int n = static_cast<int>(wifi_list_.size());
  auto keep = [&](int cur, int extra_rows) {
    if (old_n == 0) return 0;  // first scan: start on the first network
    if (cur >= old_n) return std::min(n + (cur - old_n), n + extra_rows - 1);
    return n > 0 ? std::min(cur, n - 1) : 0;
  };
  wifi_cursor_ = keep(wifi_cursor_, 1);
  if (screen_ == AppScreen::SetupWizard && setup_step_ == 1) setup_cursor_ = keep(setup_cursor_, 2);
  if (wifi_scan_toast_) show_toast(tr(cfg_.language, "toast.wifi_done"));
  // Covers that could not be fetched offline can be fetched now.
  if (wifi_status_.rfind("Connected", 0) == 0 && !scrape_running_.load()) start_background_scraper();
  wifi_scan_toast_ = false;
}

void XmbApp::poll_cover_search() {
  if (!cover_busy_ || !cover_done_.load()) return;
  cover_thread_.join();
  cover_busy_ = false;
  if (cover_ok_) {
    std::lock_guard<std::mutex> lock(games_mutex_);
    for (auto& g : games_) {
      if (g.path == cover_result_.path) g.icon_path = cover_result_.icon_path;
    }
  }
  show_toast(std::string(tr(cfg_.language, cover_ok_ ? "toast.cover_ok" : "toast.cover_none")) +
             cover_result_.title);
}

void XmbApp::apply_scanned_games(std::vector<PspGameEntry>&& games) {
  // Keep the selection on the same game when the list changes.
  int& idx = item_index_[static_cast<int>(XmbCategory::Game)];
  std::string old_game;
  if (idx >= 0 && idx < static_cast<int>(visible_game_indices_.size())) {
    const int gi = visible_game_indices_[idx];
    if (gi >= 0 && gi < static_cast<int>(games_.size())) old_game = games_[gi].path;
  }
  {
    std::lock_guard<std::mutex> lock(games_mutex_);
    games_ = std::move(games);
  }
  game_stats_ = load_game_stats(cfg_.data_root);
  rebuild_visible_games();
  rebuild_brick_systems();
  const int n = static_cast<int>(visible_game_indices_.size());
  int found = -1;
  for (int i = 0; i < n && !old_game.empty(); ++i) {
    if (games_[visible_game_indices_[i]].path == old_game) {
      found = i;
      break;
    }
  }
  idx = found >= 0 ? found : std::clamp(idx, 0, std::max(0, n - 1));
  if (active_cat_ == static_cast<int>(XmbCategory::Game)) smooth_item_ = static_cast<float>(idx);
}

void XmbApp::poll_library_scan() {
  if (scrape_restart_ && !scrape_running_.load()) start_background_scraper();
  if (games_loading_ && library_games_ready_.load()) {
    library_games_ready_.store(false);
    games_loading_ = false;
    apply_scanned_games(std::move(library_games_));
    library_games_.clear();
  }
  if (!library_loading_ || !library_done_.load()) return;
  library_thread_.join();
  library_loading_ = false;
  LibraryScan scan = std::move(library_result_);
  library_result_ = LibraryScan{};

  photos_ = std::move(scan.photos);
  music_ = std::move(scan.music);
  music_playlists_ = scan_music_playlists(cfg_.data_root);
  rebuild_visible_music();
  videos_ = std::move(scan.videos);
  for (XmbCategory c : {XmbCategory::Photo, XmbCategory::Music, XmbCategory::Video}) {
    const int n = item_count_for_category(c);
    int& idx = item_index_[static_cast<int>(c)];
    idx = std::clamp(idx, 0, std::max(0, n - 1));
  }
  installed_apps_ = std::move(scan.apps);
  autostart_ids_ = std::move(scan.autostart);
  service_running_ = std::move(scan.running);
  service_info_ = std::move(scan.info);
  if (photos_.empty()) {
    photo_cursor_ = 0;
    if (screen_ == AppScreen::PhotoViewer) screen_ = home_screen();
  } else {
    photo_cursor_ = std::clamp(photo_cursor_, 0, static_cast<int>(photos_.size()) - 1);
  }
  if (active_cat_ != static_cast<int>(XmbCategory::Settings)) {
    smooth_item_ = static_cast<float>(item_index_[active_cat_]);
  }
  start_background_scraper();
  if (library_rescan_) {
    library_rescan_ = false;
    reload_libraries();
  }
}

void XmbApp::apply_active_theme() {
  current_theme_ = make_default_theme();
  for (const auto& t : installed_themes_) {
    if (t.id == cfg_.active_theme) {
      current_theme_ = t;
      break;
    }
  }
}

void XmbApp::play_sfx(void* chunk) const {
#ifdef PORTAL_HAS_SDL_MIXER
  if (chunk) {
    Mix_PlayChannel(-1, static_cast<Mix_Chunk*>(chunk), 0);
  }
#else
  (void)chunk;
#endif
}

void XmbApp::handle_wifi_osk_input(const InputState& input) {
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

  if (!input.text_input.empty()) wifi_password_ += input.text_input;
  if (input.backspace_pressed && !wifi_password_.empty()) wifi_password_.pop_back();

  if (input.is_pressed(Action::Options)) {
    osk_show_pass_ = !osk_show_pass_;
    play_sfx(sfx_scroll_);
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
    wifi_entering_pass_ = false;
    play_sfx(sfx_back_);
    return;
  }

  if (input.is_pressed(Action::Confirm)) {
    if (osk_row_ == 3 && osk_col_ >= 7) {
      if (osk_col_ == 7) {
        osk_shift_ = !osk_shift_;
        play_sfx(sfx_scroll_);
      } else if (osk_col_ == 8) {
        wifi_password_.push_back(' ');
        play_sfx(sfx_select_);
      } else if (osk_col_ == 9) {
        if (!wifi_password_.empty()) wifi_password_.pop_back();
        play_sfx(sfx_back_);
      } else if (osk_col_ == 10) {
        connect_wifi_async(wifi_target_ssid_, wifi_password_);
        wifi_entering_pass_ = false;
        play_sfx(sfx_select_);
      }
      return;
    }

    const char* row_str = osk_shift_ ? kRowsUpper[osk_row_] : kRowsLower[osk_row_];
    const int len = static_cast<int>(std::strlen(row_str));
    if (osk_col_ < len) {
      wifi_password_.push_back(row_str[osk_col_]);
      play_sfx(sfx_select_);
    }
  }
}

void XmbApp::render_wifi_osk(Renderer& r, float top_y) const {
  static const char* kRowsLower[4] = {
      "1234567890-",
      "qwertyuiop_",
      "asdfghjkl.@",
      "zxcvbnm",
  };
  static const char* kRowsUpper[4] = {
      "!@#$%^&*()_",
      "QWERTYUIOP+",
      "ASDFGHJKL:,",
      "ZXCVBNM",
  };

  r.draw_text(std::string(tr(cfg_.language, "wifi.password")) + wifi_target_ssid_, 180.0f, top_y, 20,
              {1.0f, 1.0f, 1.0f, 1.0f});
  r.draw_rounded_rect(180.0f, top_y + 34.0f, 920.0f, 46.0f, style::kRadius, style::kSurface);
  const std::string shown =
      osk_show_pass_ ? wifi_password_ : std::string(wifi_password_.size(), '*');
  r.draw_text(shown + "_", 198.0f, top_y + 44.0f, 22, {1.0f, 1.0f, 1.0f, 1.0f});

  const float grid_x = 180.0f;
  const float grid_y = top_y + 98.0f;
  const float key_w = 78.0f;
  const float key_h = 52.0f;
  const float gap = 6.0f;

  for (int row = 0; row < 4; ++row) {
    const char* row_str = osk_shift_ ? kRowsUpper[row] : kRowsLower[row];
    for (int col = 0; col < 11; ++col) {
      const float kx = grid_x + col * (key_w + gap);
      const float ky = grid_y + row * (key_h + gap);
      const bool sel = (row == osk_row_ && col == osk_col_);

      std::string label;
      if (row == 3 && col == 7) label = osk_shift_ ? "ABC" : "abc";
      else if (row == 3 && col == 8) label = "SPC";
      else if (row == 3 && col == 9) label = "DEL";
      else if (row == 3 && col == 10) label = "OK";
      else if (col < static_cast<int>(std::strlen(row_str))) label = std::string(1, row_str[col]);

      r.draw_rounded_rect(kx, ky, key_w, key_h, 10.0f,
                          sel ? Color4{0.25f, 0.58f, 0.96f, 0.95f}
                              : Color4{0.10f, 0.18f, 0.32f, 0.85f});
      if (sel) {
        r.draw_rounded_rect_outline(kx, ky, key_w, key_h, 10.0f, 2.0f,
                                    {0.80f, 0.80f, 0.80f, 0.95f});
      }
      r.draw_text(label, kx + key_w * 0.5f, ky + 13.0f, 19,
                  sel ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 0.95f},
                  true);
    }
  }
  r.draw_text(tr(cfg_.language, "wifi.osk_hint"), 180.0f,
              grid_y + 4 * (key_h + gap) + 10.0f, 16, {0.80f, 0.80f, 0.80f, 0.86f});
}

// The logo the bootloader shows at power-on lives on the internal
// boot-resource partition; target/tg5050/install_bootlogo.sh changes it with
// a backup and verification.
std::string XmbApp::bootlogo_state() {
#ifdef PORTAL_TARGET_TRIMUI
  if (bootlogo_state_.empty()) {
    const std::string cmd = "PORTAL_SDCARD='" + cfg_.data_root + "' sh '" + cfg_.data_root +
                            "/PortalOS/install_bootlogo.sh' status 2>/dev/null";
    std::string out;
    if (FILE* p = popen(cmd.c_str(), "r")) {
      char buf[64];
      while (std::fgets(buf, sizeof(buf), p)) out += buf;
      pclose(p);
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == ' ')) out.pop_back();
    bootlogo_state_ = out.empty() ? "n/a" : out;
  }
  return bootlogo_state_;
#else
  return "n/a";
#endif
}

void XmbApp::toggle_device_bootlogo() {
#ifdef PORTAL_TARGET_TRIMUI
  const std::string st = bootlogo_state();
  if (st == "n/a") {
    show_toast(tr(cfg_.language, "toast.bootlogo_err"));
    return;
  }
  if (time_sec_ > bootlogo_confirm_until_) {
    bootlogo_confirm_until_ = time_sec_ + 4.0f;
    show_toast(tr(cfg_.language, st == "portalos" ? "toast.bootlogo_confirm_stock"
                                                  : "toast.bootlogo_confirm_portal"));
    return;
  }
  bootlogo_confirm_until_ = -1.0f;
  const std::string cmd = "PORTAL_SDCARD='" + cfg_.data_root + "' sh '" + cfg_.data_root +
                          "/PortalOS/install_bootlogo.sh' " +
                          (st == "portalos" ? "restore" : "install") + " >/dev/null 2>&1";
  const int rc = std::system(cmd.c_str());
  bootlogo_state_.clear();
  play_sfx(rc == 0 ? sfx_select_ : sfx_back_);
  show_toast(tr(cfg_.language, rc == 0 ? "toast.bootlogo_ok" : "toast.bootlogo_err"));
#else
  show_toast(tr(cfg_.language, "toast.bootlogo_err"));
#endif
}

std::string XmbApp::bootscreen_name(const std::string& id) const {
  const std::string key = "boot." + id;
  const char* t = tr(cfg_.language, key.c_str());
  return key == t ? id : std::string(t);
}

std::string XmbApp::bootscreen_desc(const std::string& id) const {
  const std::string key = "boot." + id + "_d";
  const char* t = tr(cfg_.language, key.c_str());
  return key == t ? std::string() : std::string(t);
}

void XmbApp::show_toast(const std::string& msg, float seconds) {
  toast_msg_ = msg;
  toast_timer_ = seconds;
}

void XmbApp::set_dap_hold(bool hold) {
  if (music_dap_hold_ == hold) return;
  music_dap_hold_ = hold;
  std::error_code ec;
  const fs::path bl_dir("/sys/class/backlight");
  if (!fs::is_directory(bl_dir, ec)) return;
  for (const auto& entry : fs::directory_iterator(bl_dir, ec)) {
    const fs::path bp = entry.path() / "brightness";
    if (!fs::is_regular_file(bp, ec)) continue;
    if (hold) {
      std::ifstream in(bp);
      std::string cur;
      std::getline(in, cur);
      if (!cur.empty() && cur != "0") dap_saved_backlight_ = cur;
      std::ofstream out(bp, std::ios::trunc);
      if (out.is_open()) out << "0\n";
    } else {
      const std::string val = (!dap_saved_backlight_.empty() && dap_saved_backlight_ != "0")
                                  ? dap_saved_backlight_
                                  : "120";
      std::ofstream out(bp, std::ios::trunc);
      if (out.is_open()) out << val << "\n";
    }
    break;
  }
}

void XmbApp::advance_music_track(int dir) {
  if (music_.empty()) return;
  const int n = static_cast<int>(music_.size());
  if (music_repeat_mode_ == 2 && dir == 0) {
    // Repeat One (auto-advance)
    play_music_index(music_cursor_);
    return;
  }
  if (music_repeat_mode_ == 3 && n > 1) {
    // Shuffle
    int next = (music_cursor_ + 1 + static_cast<int>(std::fmod(time_sec_ * 997.0f, static_cast<float>(n - 1)))) % n;
    if (next == music_cursor_) next = (music_cursor_ + 1) % n;
    play_music_index(next);
    return;
  }
  const int step = (dir < 0) ? -1 : 1;
  if (dir == 0 && music_repeat_mode_ == 0 && music_cursor_ + 1 >= n) {
    // Repeat Off at end of list: stop cleanly
    stop_music();
    return;
  }
  const int next = (music_cursor_ + step + n) % n;
  play_music_index(next);
}

void XmbApp::play_music_index(int idx) {
  if (idx < 0 || idx >= static_cast<int>(music_.size())) return;
  stop_bgm();
  stop_music();
#ifdef PORTAL_HAS_SDL_MIXER
  const std::string& path = music_[idx].path;
  std::fprintf(stderr, "[PortalOS] play_music_index(%d): %s\n", idx, path.c_str());
  if (Mp3Player::supports_extension(path)) {
    if (mp3_player_.play(path)) {
      music_cursor_ = idx;
      music_playing_ = true;
      music_paused_ = false;
      music_vis_peaks_.fill(0.0f);
      return;
    }
    // Fallback to SDL2_mixer for non-TG5040 if native decoder rejected an exotic profile
#ifdef PORTAL_TARGET_A133P
    show_toast(std::string(tr(cfg_.language, "toast.audio_preview")) + music_[idx].display_name);
    return;
#endif
  }
  Mix_Music* m = Mix_LoadMUS(path.c_str());
  if (m) {
    Mix_PlayMusic(m, 1);
    music_handle_ = m;
    music_cursor_ = idx;
    music_playing_ = true;
    music_paused_ = false;
    music_vis_peaks_.fill(0.0f);
    return;
  }
  std::fprintf(stderr, "[PortalOS] Mix_LoadMUS failed: %s\n", Mix_GetError());
#endif
  music_cursor_ = idx;
  music_playing_ = true;
  music_paused_ = false;
  show_toast(std::string(tr(cfg_.language, "toast.audio_preview")) + music_[idx].display_name);
}

void XmbApp::stop_music() {
  mp3_player_.stop();
#ifdef PORTAL_HAS_SDL_MIXER
  if (music_handle_) {
    Mix_HaltMusic();
    Mix_FreeMusic(static_cast<Mix_Music*>(music_handle_));
    music_handle_ = nullptr;
  }
#endif
  music_playing_ = false;
  music_paused_ = false;
}

// ---- PortalRetro background music ----------------------------------------
// Our own 16-bit style tracks (scripts/gen-retro-bgm.sh), in four styles, or
// the user's files in <SD>/BGM, play in random order on the PortalRetro home
// screen. They use SDL_mixer's music channel and stop
// whenever the music player, a game or an app needs the audio. They are not
// counted as music playback, so auto sleep still works.
void XmbApp::stop_bgm() {
#ifdef PORTAL_HAS_SDL_MIXER
  if (bgm_handle_) {
    Mix_HaltMusic();
    Mix_FreeMusic(static_cast<Mix_Music*>(bgm_handle_));
    bgm_handle_ = nullptr;
    Mix_VolumeMusic(MIX_MAX_VOLUME);
  }
#endif
  bgm_fading_ = false;
}

// The tracks of a style: assets/retro_bgm/<style>/ for ours, all four for
// "mix", and <SD>/BGM (with its sub-folders) for "custom".
std::vector<std::string> XmbApp::scan_bgm_tracks(const std::string& style) const {
  std::vector<std::string> dirs;
  bool recursive = false;
  if (style == "custom") {
    dirs.push_back(cfg_.data_root + "/BGM");
    recursive = true;
  } else if (style == "mix") {
    for (const char* s : {"zen", "snes", "gb", "psx"}) dirs.push_back(cfg_.assets_root + "/retro_bgm/" + s);
  } else {
    dirs.push_back(cfg_.assets_root + "/retro_bgm/" + style);
  }
  std::vector<std::string> tracks;
  auto take = [&tracks](const std::filesystem::path& p) {
    const std::string name = p.filename().string();
    if (name.empty() || name[0] == '.') return;  // macOS "._" files and the like
    std::string ext = p.extension().string();
    for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (ext == ".ogg" || ext == ".mp3" || ext == ".wav" || ext == ".flac") tracks.push_back(p.string());
  };
  for (const auto& d : dirs) {
    std::error_code ec;
    if (recursive) {
      for (std::filesystem::recursive_directory_iterator it(d, ec), end; it != end && !ec; it.increment(ec)) {
        if (it->is_regular_file(ec)) take(it->path());
      }
    } else {
      for (const auto& e : std::filesystem::directory_iterator(d, ec)) take(e.path());
    }
  }
  std::sort(tracks.begin(), tracks.end());
  return tracks;
}

void XmbApp::update_bgm(float dt) {
#ifdef PORTAL_HAS_SDL_MIXER
  const bool want = brick_mode() && cfg_.retro_bgm && cfg_.setup_completed && !music_playing_ &&
                    !mp3_player_.is_active() && !music_handle_ &&
                    screen_ != AppScreen::Coldboot && screen_ != AppScreen::SetupWizard &&
                    screen_ != AppScreen::Gameboot && screen_ != AppScreen::MusicPlayer &&
                    screen_ != AppScreen::ExpandingSdView && screen_ != AppScreen::InputTestView;
  if (bgm_handle_) {
    if ((!want || bgm_skip_) && !bgm_fading_) {
      Mix_FadeOutMusic(bgm_skip_ ? 600 : 400);
      bgm_fading_ = true;
    }
    if (!Mix_PlayingMusic()) {
      // Track finished or faded out: the next one starts after a short pause.
      stop_bgm();
      bgm_delay_ = bgm_skip_ ? 0.3f : 2.0f;
      bgm_skip_ = false;
      return;
    }
    if (!bgm_fading_) Mix_VolumeMusic(MIX_MAX_VOLUME * std::clamp(cfg_.retro_bgm_volume, 1, 10) / 10);
    return;
  }
  bgm_skip_ = false;
  if (!want) {
    bgm_delay_ = std::max(bgm_delay_, 1.0f);
    return;
  }
  if (bgm_scanned_style_ != cfg_.retro_bgm_style) {  // another style was chosen
    bgm_scanned_ = false;
    bgm_last_ = -1;
    bgm_delay_ = std::min(bgm_delay_, 0.3f);
  }
  bgm_delay_ -= dt;
  if (bgm_delay_ > 0.0f) return;
  const bool custom = cfg_.retro_bgm_style == "custom";
  if (!bgm_scanned_ || custom) {  // the user's folder is read again for every track
    bgm_scanned_ = true;
    bgm_scanned_style_ = cfg_.retro_bgm_style;
    bgm_tracks_ = scan_bgm_tracks(cfg_.retro_bgm_style);
    if (bgm_tracks_.empty() && custom) bgm_tracks_ = scan_bgm_tracks("zen");  // empty /BGM: our own music
  }
  const int n = static_cast<int>(bgm_tracks_.size());
  if (n == 0) {
    bgm_delay_ = 1e9f;
    return;
  }
  static unsigned seed = static_cast<unsigned>(std::time(nullptr));
  seed = seed * 1103515245u + 12345u;
  int idx = static_cast<int>((seed >> 8) % static_cast<unsigned>(n));
  if (n > 1 && idx == bgm_last_) idx = (idx + 1 + static_cast<int>((seed >> 20) % (n - 1))) % n;
  Mix_Music* m = Mix_LoadMUS(bgm_tracks_[idx].c_str());
  if (!m) {
    std::fprintf(stderr, "[PortalOS] bgm: %s: %s\n", bgm_tracks_[idx].c_str(), Mix_GetError());
    bgm_delay_ = 5.0f;
    return;
  }
  Mix_VolumeMusic(MIX_MAX_VOLUME * std::clamp(cfg_.retro_bgm_volume, 1, 10) / 10);
  Mix_FadeInMusic(m, 1, 1200);
  bgm_handle_ = m;
  bgm_last_ = idx;
#else
  (void)dt;
#endif
}

// ---- Clock / time zone ----------------------------------------------------
// The stock firmware keeps local time in the system clock. time_sync.sh sets
// real UTC via NTP and leaves /mnt/UDISK/portal_clock_utc; only from then on
// is the configured zone applied, so an unsynced clock is shown unchanged.
namespace {
struct TimeZoneChoice {
  const char* id;
  const char* label;
  // POSIX rule, used when the firmware has no /usr/share/zoneinfo (TG5040).
  const char* posix;
};
constexpr std::array<TimeZoneChoice, 24> kTimeZones = {{
    {"Europe/Berlin", "Berlin / Wien / Zürich", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/London", "London / Lisboa", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Europe/Paris", "Paris / Madrid / Roma", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Amsterdam", "Amsterdam / Brussels", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Warsaw", "Warszawa / Praha", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Stockholm", "Stockholm / Oslo", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Helsinki", "Helsinki / Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Istanbul", "Istanbul", "<+03>-3"},
    {"Europe/Moscow", "Moscow", "MSK-3"},
    {"Asia/Dubai", "Dubai", "<+04>-4"},
    {"Asia/Kolkata", "India", "IST-5:30"},
    {"Asia/Bangkok", "Bangkok / Jakarta", "<+07>-7"},
    {"Asia/Shanghai", "China / Singapore", "CST-8"},
    {"Asia/Tokyo", "Tokyo / Seoul", "JST-9"},
    {"Australia/Sydney", "Sydney / Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Pacific/Auckland", "Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {"America/Sao_Paulo", "São Paulo", "<-03>3"},
    {"America/New_York", "New York / Toronto", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Chicago", "Chicago / Mexico City", "CST6CDT,M3.2.0,M11.1.0"},
    {"America/Denver", "Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"America/Los_Angeles", "Los Angeles / Vancouver", "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Anchorage", "Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"Pacific/Honolulu", "Honolulu", "HST10"},
    {"UTC", "UTC", "UTC0"},
}};

int timezone_index(const std::string& id) {
  for (std::size_t i = 0; i < kTimeZones.size(); ++i) {
    if (id == kTimeZones[i].id) return static_cast<int>(i);
  }
  return 0;
}

bool clock_is_utc() { return path_exists("/mnt/UDISK/portal_clock_utc"); }
}  // namespace

void XmbApp::apply_timezone() {
  clock_utc_ = clock_is_utc();
  if (clock_utc_) {
    const std::string zone_file = "/usr/share/zoneinfo/" + cfg_.timezone;
    if (path_exists(zone_file)) {
      setenv("TZ", (":" + zone_file).c_str(), 1);
    } else {
      setenv("TZ", kTimeZones[static_cast<std::size_t>(timezone_index(cfg_.timezone))].posix, 1);
    }
  } else {
    setenv("TZ", "UTC0", 1);
  }
  tzset();
}

void XmbApp::sync_time_now() {
  const std::string script = cfg_.data_root + "/PortalOS/time_sync.sh";
  if (!path_exists(script)) return;
  const std::string cmd =
      "(cd /tmp && sh " + shell_quote(script) + " once) </dev/null >/dev/null 2>&1 &";
  if (std::system(cmd.c_str()) == 0) show_toast(tr(cfg_.language, "toast.time_sync"));
}

static bool usb_mtp_active() { return path_exists("/tmp/portal_mtp_active"); }

// Starts or stops the MTP gadget (target/tg5050/usb_mtp.sh) in the
// background: setting up the USB gadget can take seconds, and running it
// synchronously froze the UI. The script's status word and exit code land in
// kMtpResult; poll_usb_mtp() picks them up.
constexpr const char* kMtpResult = "/tmp/portal_mtp_result";

void XmbApp::toggle_usb_mtp() {
  if (mtp_busy_) return;
  const std::string script = cfg_.data_root + "/PortalOS/usb_mtp.sh";
  if (!path_exists(script)) {
    show_toast(tr(cfg_.language, "toast.mtp_err"));
    return;
  }
  mtp_stopping_ = usb_mtp_active();
  std::error_code ec;
  std::filesystem::remove(kMtpResult, ec);
  const std::string cmd = "(cd /tmp && sh " + shell_quote(script) +
                          (mtp_stopping_ ? " stop" : " start") +
                          "; echo \"rc=$?\") </dev/null >" + kMtpResult + " 2>/dev/null &";
  if (std::system(cmd.c_str()) != 0) {
    show_toast(tr(cfg_.language, "toast.mtp_err"));
    return;
  }
  mtp_busy_ = true;
  mtp_poll_ = 0.0f;
  mtp_busy_time_ = 0.0f;
}

void XmbApp::poll_usb_mtp(float dt) {
  if (!mtp_busy_) return;
  mtp_busy_time_ += dt;
  if (mtp_busy_time_ > 25.0f) {
    // The script hangs (see PortalOS/usb_mtp.log); show the real state again.
    mtp_busy_ = false;
    show_toast(tr(cfg_.language, "toast.mtp_err"));
    return;
  }
  mtp_poll_ -= dt;
  if (mtp_poll_ > 0.0f) return;
  mtp_poll_ = 0.2f;
  std::ifstream f(kMtpResult);
  std::string line, status;
  bool done = false;
  while (std::getline(f, line)) {
    if (line.rfind("rc=", 0) == 0) {
      done = true;
    } else if (!line.empty()) {
      status = line;
    }
  }
  if (!done) return;
  mtp_busy_ = false;
  const char* key = "toast.mtp_err";
  if (mtp_stopping_) {
    key = "toast.mtp_off";
  } else if (status == "active") {
    key = "toast.mtp_on";
  } else if (status == "missing-binary") {
    key = "toast.mtp_missing";
  }
  show_toast(tr(cfg_.language, key));
}

void XmbApp::launch_video_player(const std::string& path) {
  stop_music();
  const std::string cmd = "mpv --fs --really-quiet " + shell_quote(path) + " >/dev/null 2>&1";
  const int rc = std::system(cmd.c_str());
  if (rc != 0) {
    show_toast(tr(cfg_.language, "toast.mpv_err"));
  }
}

void XmbApp::settle_play_session() {
  const char* kSessionFile = "/tmp/portal_play_session";
  if (!path_exists(kSessionFile)) return;
  std::ifstream in(kSessionFile);
  std::string key;
  int64_t start_ts = 0;
  if (std::getline(in, key) && (in >> start_ts) && !key.empty() && start_ts > 0) {
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    if (now > start_ts) {
      const int64_t delta = std::clamp<int64_t>(now - start_ts, 1, 86400 * 7);
      auto& st = game_stats_[key];
      st.playtime_sec += static_cast<uint64_t>(delta);
      st.last_played = now;
      save_game_stats(cfg_.data_root, game_stats_);
    }
  }
  std::error_code ec;
  std::filesystem::remove(kSessionFile, ec);
}

bool XmbApp::is_game_favorite(const PspGameEntry& g) const {
  auto it = game_stats_.find(game_stats_key(g));
  return it != game_stats_.end() && it->second.favorite;
}

uint64_t XmbApp::game_playtime(const PspGameEntry& g) const {
  auto it = game_stats_.find(game_stats_key(g));
  return it != game_stats_.end() ? it->second.playtime_sec : 0;
}

void XmbApp::rebuild_visible_games() {
  visible_game_indices_.clear();
  for (int i = 0; i < static_cast<int>(games_.size()); ++i) {
    const std::string key = game_stats_key(games_[i]);
    auto it = game_stats_.find(key);
    if (game_filter_ == GameFilter::All) {
      visible_game_indices_.push_back(i);
    } else if (game_filter_ == GameFilter::Favorites) {
      if (it != game_stats_.end() && it->second.favorite) {
        visible_game_indices_.push_back(i);
      }
    } else if (game_filter_ == GameFilter::Recent) {
      if (it != game_stats_.end() && it->second.last_played > 0) {
        visible_game_indices_.push_back(i);
      }
    }
  }
  if (game_filter_ == GameFilter::Recent) {
    std::sort(visible_game_indices_.begin(), visible_game_indices_.end(),
              [this](int a, int b) {
                const auto ia = game_stats_.find(game_stats_key(games_[a]));
                const auto ib = game_stats_.find(game_stats_key(games_[b]));
                const int64_t ta = ia != game_stats_.end() ? ia->second.last_played : 0;
                const int64_t tb = ib != game_stats_.end() ? ib->second.last_played : 0;
                return ta > tb;
              });
  }
  const int new_count = item_count_for_category(XmbCategory::Game);
  int& g_idx = item_index_[static_cast<int>(XmbCategory::Game)];
  g_idx = std::clamp(g_idx, 0, std::max(0, new_count - 1));
}

void XmbApp::rebuild_visible_music() {
  auto lower_str = [](const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
  };
  const std::string q = lower_str(music_search_query_);
  visible_music_indices_.clear();
  if (music_playlist_index_ >= 0 &&
      music_playlist_index_ < static_cast<int>(music_playlists_.size())) {
    const auto& pl = music_playlists_[music_playlist_index_];
    for (const auto& tpath : pl.tracks) {
      for (int i = 0; i < static_cast<int>(music_.size()); ++i) {
        if (music_[i].path != tpath) continue;
        const auto& m = music_[i];
        if (!q.empty()) {
          const bool hit = lower_str(m.display_name).find(q) != std::string::npos ||
                           lower_str(m.artist).find(q) != std::string::npos ||
                           lower_str(m.album).find(q) != std::string::npos;
          if (!hit) continue;
        }
        visible_music_indices_.push_back(i);
        break;
      }
    }
    const int new_count = item_count_for_category(XmbCategory::Music);
    int& m_idx = item_index_[static_cast<int>(XmbCategory::Music)];
    m_idx = std::clamp(m_idx, 0, std::max(0, new_count - 1));
    return;
  }
  for (int i = 0; i < static_cast<int>(music_.size()); ++i) {
    const auto& m = music_[i];
    if (!q.empty()) {
      const bool hit = lower_str(m.display_name).find(q) != std::string::npos ||
                       lower_str(m.artist).find(q) != std::string::npos ||
                       lower_str(m.album).find(q) != std::string::npos;
      if (!hit) continue;
    }
    visible_music_indices_.push_back(i);
  }
  std::sort(visible_music_indices_.begin(), visible_music_indices_.end(),
            [this, &lower_str](int a, int b) {
              const auto& ma = music_[a];
              const auto& mb = music_[b];
              const std::string ta = lower_str(ma.display_name);
              const std::string tb = lower_str(mb.display_name);
              if (music_sort_ == MusicSort::Artist) {
                const std::string aa = lower_str(ma.artist);
                const std::string ab = lower_str(mb.artist);
                if (aa.empty() != ab.empty()) return !aa.empty();
                if (aa != ab) return aa < ab;
              } else if (music_sort_ == MusicSort::Album) {
                const std::string la = lower_str(ma.album);
                const std::string lb = lower_str(mb.album);
                if (la.empty() != lb.empty()) return !la.empty();
                if (la != lb) return la < lb;
              }
              return ta < tb;
            });
  const int new_count = item_count_for_category(XmbCategory::Music);
  int& m_idx = item_index_[static_cast<int>(XmbCategory::Music)];
  m_idx = std::clamp(m_idx, 0, std::max(0, new_count - 1));
}

void XmbApp::handle_music_search_input(const InputState& input) {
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

  if (!input.text_input.empty()) {
    music_search_query_ += input.text_input;
    rebuild_visible_music();
  }
  if (input.backspace_pressed && !music_search_query_.empty()) {
    music_search_query_.pop_back();
    rebuild_visible_music();
  }

  if (input.is_pressed(Action::Options)) {
    music_search_query_.clear();
    rebuild_visible_music();
    play_sfx(sfx_back_);
    return;
  }

  if (input.is_pressed(Action::Start)) {
    music_search_open_ = false;
    rebuild_visible_music();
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
    music_search_open_ = false;
    play_sfx(sfx_back_);
    return;
  }

  if (input.is_pressed(Action::Confirm)) {
    if (osk_row_ == 3 && osk_col_ >= 7) {
      if (osk_col_ == 7) {
        osk_shift_ = !osk_shift_;
        play_sfx(sfx_scroll_);
      } else if (osk_col_ == 8) {
        music_search_query_.push_back(' ');
        rebuild_visible_music();
        play_sfx(sfx_select_);
      } else if (osk_col_ == 9) {
        if (!music_search_query_.empty()) {
          music_search_query_.pop_back();
          rebuild_visible_music();
        }
        play_sfx(sfx_back_);
      } else if (osk_col_ == 10) {
        music_search_open_ = false;
        rebuild_visible_music();
        play_sfx(sfx_select_);
      }
      return;
    }

    const char* row_str = osk_shift_ ? kRowsUpper[osk_row_] : kRowsLower[osk_row_];
    const int len = static_cast<int>(std::strlen(row_str));
    if (osk_col_ < len) {
      music_search_query_.push_back(row_str[osk_col_]);
      rebuild_visible_music();
      play_sfx(sfx_select_);
    }
  }
}

void XmbApp::trigger_gameboot(const PspGameEntry& game) {
  stop_music();
  play_sfx(brick_mode() && sfx_retro_launch_ ? sfx_retro_launch_ : sfx_launch_);
  pending_game_system_ = brick_mode() ? brick_system_name(game) : std::string();
  pending_game_path_ = game.path;
  pending_game_title_ = game.title;
  pending_game_icon_ = game.icon_path;
  pending_game_key_ = game_stats_key(game);
  pending_retro_core_ = game.retro_core;
  pending_retro_high_perf_ = game.retro_high_perf;
  state_timer_ = cfg_.skip_gameboot ? 1.55f : 0.0f;
  screen_ = AppScreen::Gameboot;
}

int XmbApp::item_count_for_category(XmbCategory cat) const {
  switch (cat) {
    case XmbCategory::Settings: return static_cast<int>(kSettingsEntries.size());
    case XmbCategory::Photo: return std::max(1, static_cast<int>(photos_.size()));
    case XmbCategory::Music:
      if (music_.empty()) return 1;
      return 1 + std::max(1, static_cast<int>(visible_music_indices_.size()));
    case XmbCategory::Video: return std::max(1, static_cast<int>(videos_.size()));
    case XmbCategory::Game:
      return std::max(1, static_cast<int>(visible_game_indices_.size()));
    case XmbCategory::Store: return static_cast<int>(kStoreKeys.size());
    default: return 1;
  }
}

std::string XmbApp::item_label(XmbCategory cat, int idx) const {
  switch (cat) {
    case XmbCategory::Settings: return tr(cfg_.language, kSettingsEntries[idx].key);
    case XmbCategory::Photo:
      if (photos_.empty() && library_loading_) return tr(cfg_.language, "empty.loading");
      return photos_.empty() ? tr(cfg_.language, "empty.photo") : photos_[idx].display_name;
    case XmbCategory::Music:
      if (music_.empty() && library_loading_) return tr(cfg_.language, "empty.loading");
      if (music_.empty()) return tr(cfg_.language, "empty.music");
      if (idx == 0) {
        return music_search_query_.empty()
                   ? std::string(tr(cfg_.language, "music.search"))
                   : (std::string(tr(cfg_.language, "music.search_active")) + music_search_query_);
      }
      if (visible_music_indices_.empty()) return tr(cfg_.language, "music.no_results");
      return music_[visible_music_indices_[idx - 1]].display_name;
    case XmbCategory::Video:
      if (videos_.empty() && library_loading_) return tr(cfg_.language, "empty.loading");
      return videos_.empty() ? tr(cfg_.language, "empty.video") : videos_[idx].display_name;
    case XmbCategory::Game: {
      if (games_.empty() && games_loading_) return tr(cfg_.language, "empty.loading");
      if (visible_game_indices_.empty()) {
        if (game_filter_ == GameFilter::Favorites) return tr(cfg_.language, "empty.game_fav");
        if (game_filter_ == GameFilter::Recent) return tr(cfg_.language, "empty.game_recent");
        return tr(cfg_.language, "empty.game");
      }
      const auto& g = games_[visible_game_indices_[idx]];
      return (is_game_favorite(g) ? "★ " : "") + g.title;
    }
    case XmbCategory::Store: return tr(cfg_.language, kStoreKeys[idx]);
    default: return "";
  }
}

std::string XmbApp::item_sublabel(XmbCategory cat, int idx) const {
  switch (cat) {
    case XmbCategory::Settings: return tr(cfg_.language, kSettingsEntries[idx].sub_key);
    case XmbCategory::Photo:
      return photos_.empty() ? tr(cfg_.language, "empty.photo_sub")
                             : format_size_mb(media_size(photos_[idx]));
    case XmbCategory::Music: {
      if (music_.empty()) return tr(cfg_.language, "empty.music_sub");
      if (idx == 0) {
        if (music_search_query_.empty()) return tr(cfg_.language, "music.search_sub");
        return std::to_string(visible_music_indices_.size()) + " " +
               tr(cfg_.language, "music.results") + "  •  X: " + tr(cfg_.language, "help.clear");
      }
      if (visible_music_indices_.empty()) return tr(cfg_.language, "music.no_results_sub");
      const auto& m = music_[visible_music_indices_[idx - 1]];
      std::string sub;
      if (!m.artist.empty()) sub += m.artist;
      if (!m.album.empty()) sub += (sub.empty() ? "" : "  •  ") + m.album;
      const std::string sz = format_size_mb(media_size(m));
      if (!sz.empty()) sub += (sub.empty() ? "" : "  •  ") + sz;
      return sub;
    }
    case XmbCategory::Video:
      return videos_.empty() ? tr(cfg_.language, "empty.video_sub")
                             : format_size_mb(media_size(videos_[idx]));
    case XmbCategory::Game: {
      if (visible_game_indices_.empty()) {
        if (game_filter_ == GameFilter::Favorites) return tr(cfg_.language, "empty.game_fav_sub");
        if (game_filter_ == GameFilter::Recent) return tr(cfg_.language, "empty.game_recent_sub");
        return tr(cfg_.language, "empty.game_sub");
      }
      const auto& g = games_[visible_game_indices_[idx]];
      std::string sub = (g.format == "Port")
                            ? std::string("PortMaster")
                            : (g.format + "  •  " +
                               (g.disc_id.empty() ? "PSP" : g.disc_id) + "  •  " +
                               format_size_mb(g.size_bytes));
      const std::string pt = format_playtime(game_playtime(g));
      if (!pt.empty()) sub += "  •  " + pt;
      return sub;
    }
    case XmbCategory::Store: return tr(cfg_.language, kStoreSubKeys[idx]);
    default: return "";
  }
}

std::string XmbApp::item_icon_path(XmbCategory cat, int idx, bool& is_wide_thumb) {
  is_wide_thumb = false;
  const std::string icons = cfg_.assets_root + "/icons/";
  switch (cat) {
    case XmbCategory::Settings: {
      const char* icon = kSettingsEntries[idx].icon;
      return icon[0] ? icons + icon : std::string();
    }
    case XmbCategory::Photo:
      if (!photos_.empty() && idx < static_cast<int>(photos_.size())) {
        is_wide_thumb = true;
        return photos_[idx].cover_path;
      }
      return icons + "cat_photo.png";
    case XmbCategory::Music:
      if (idx == 0) return icons + "cat_music.png";
      if (!visible_music_indices_.empty() && idx - 1 < static_cast<int>(visible_music_indices_.size()) &&
          !music_[visible_music_indices_[idx - 1]].cover_path.empty()) {
        return music_[visible_music_indices_[idx - 1]].cover_path;
      }
      return icons + "sub_music_note.png";
    case XmbCategory::Video:
      if (!videos_.empty() && idx < static_cast<int>(videos_.size()) &&
          !videos_[idx].cover_path.empty()) {
        is_wide_thumb = true;
        return videos_[idx].cover_path;
      }
      return icons + "sub_video.png";
    case XmbCategory::Game:
      if (idx < static_cast<int>(visible_game_indices_.size())) {
        is_wide_thumb = true;
        const int gi = visible_game_indices_[idx];
        std::string p;
        {
          std::lock_guard<std::mutex> lock(games_mutex_);
          if (gi >= 0 && gi < static_cast<int>(games_.size())) p = games_[gi].icon_path;
        }
        return p.empty() ? (icons + "default_game.png") : p;
      }
      return icons + "default_game.png";
    case XmbCategory::Store:
      if (idx == 1) return icons + "sub_app_store.png";
      if (idx == 2) return icons + "sub_app.png";
      return icons + "sub_theme_store.png";
    default:
      return {};
  }
}

bool XmbApp::exit_busy() const {
  return app_job_running_.load() || update_task_.load() == kUpdateDownloading || bg_busy_;
}

XmbUpdateResult XmbApp::update(float dt, const InputState& input) {
  if (quit_deferred_) {
    // Keep the workers polled; input is ignored until the exit happens.
    XmbUpdateResult r = update_frame(dt, InputState{});
    if (!r.should_quit && exit_busy() && !input.quit_requested) {
      deferred_toast_ -= dt;
      if (deferred_toast_ <= 0.0f) {
        deferred_toast_ = 2.5f;
        show_toast(tr(cfg_.language, update_task_.load() == kUpdateDownloading ? "upd.wait_dl"
                                                                               : "toast.app_wait"));
      }
      return {};
    }
    if (!r.should_quit) r = deferred_quit_;
    quit_deferred_ = false;
    save_config_if_dirty();
    return r;
  }
  XmbUpdateResult r = update_frame(dt, input);
  if (r.should_quit) {
    if (exit_busy() && !input.quit_requested) {
      quit_deferred_ = true;
      deferred_quit_ = r;
      deferred_toast_ = 0.0f;
      return {};
    }
    // _exit on the device skips ~XmbApp: settings changed in the VSH menu
    // or by FN keys must be written now.
    save_config_if_dirty();
  }
  return r;
}

XmbUpdateResult XmbApp::update_frame(float dt, const InputState& input) {
  XmbUpdateResult res;
  last_input_ = input;
  time_sec_ += dt;
  poll_library_scan();
  poll_cover_search();
  poll_wifi_scan();
  poll_background();
  if (toast_timer_ > 0.0f) {
    toast_timer_ = std::max(0.0f, toast_timer_ - dt);
  }
  poll_volume_indicator(dt);
  poll_brightness_indicator(dt);
  update_idle_sleep(dt, input);
  poll_usb_mtp(dt);
  poll_app_jobs();
  // DAP auto-advance when current track finishes
  if (music_playing_ && !music_paused_ && !music_.empty()) {
    bool finished = false;
    if (mp3_player_.is_active()) {
      finished = mp3_player_.is_eof();
    }
#ifdef PORTAL_HAS_SDL_MIXER
    else if (music_handle_ && !Mix_PlayingMusic()) {
      finished = true;
    }
#endif
    if (finished) {
      advance_music_track(0);
    }
  }
  // DAP Sleep-Timer countdown
  if (music_sleep_remaining_sec_ > 0.0f) {
    music_sleep_remaining_sec_ -= dt;
    if (music_sleep_remaining_sec_ <= 0.0f) {
      music_sleep_preset_ = 0;
      music_sleep_remaining_sec_ = 0.0f;
      stop_music();
      set_dap_hold(false);
      std::ofstream pf("/tmp/portal_power_cmd", std::ios::trunc);
      if (pf.is_open()) pf << "suspend\n";
      show_toast(cfg_.language == Language::German ? "Sleep-Timer abgelaufen"
                                                   : "Sleep timer reached");
    }
  }
  update_bgm(dt);
  if (poll_update_task(dt)) {
    save_config(config_path_, cfg_);
#ifdef PORTAL_TARGET_TRIMUI
    std::ofstream pf("/tmp/portal_power_action", std::ios::trunc);
    if (pf.is_open()) pf << "apply_ota\n";
    res.should_quit = true;
    res.exit_code = 0;
    return res;
#else
    show_toast("OTA package staged (installs on the device)");
#endif
  }
  // Switch to the time zone as soon as the first NTP sync has happened.
  clock_check_ -= dt;
  if (clock_check_ <= 0.0f) {
    clock_check_ = 2.0f;
    if (!clock_utc_ && clock_is_utc()) apply_timezone();
  }
  if (input.quit_requested) {
    res.should_quit = true;
    return res;
  }

  if (screen_ == AppScreen::Coldboot) {
    state_timer_ += dt;
    if (state_timer_ >= 3.0f || input.is_pressed(Action::Confirm) ||
        input.is_pressed(Action::Start)) {
      screen_ = cfg_.setup_completed ? home_screen() : AppScreen::SetupWizard;
    }
    return res;
  }

  if (screen_ == AppScreen::SetupWizard) {
    if (wifi_entering_pass_) {
      handle_wifi_osk_input(input);
      return res;
    }

    if (input.is_pressed(Action::Cancel) && setup_step_ > 0) {
      play_sfx(sfx_back_);
      --setup_step_;
      setup_cursor_ = 0;
      return res;
    }

    if (setup_step_ == 0) {
      const int n_langs = static_cast<int>(Language::Count);
      if (input.is_pressed(Action::Up) || input.is_pressed(Action::Left)) {
        setup_cursor_ = (setup_cursor_ - 1 + n_langs) % n_langs;
        cfg_.language = static_cast<Language>(setup_cursor_);
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Down) || input.is_pressed(Action::Right)) {
        setup_cursor_ = (setup_cursor_ + 1) % n_langs;
        cfg_.language = static_cast<Language>(setup_cursor_);
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Confirm)) {
        play_sfx(sfx_select_);
        setup_step_ = 1;
        setup_cursor_ = 0;
      }
    } else if (setup_step_ == 1) {
      const int n = static_cast<int>(wifi_list_.size());
      const int total = n + 2;
      if (input.is_pressed(Action::Up)) {
        setup_cursor_ = (setup_cursor_ - 1 + total) % total;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Down)) {
        setup_cursor_ = (setup_cursor_ + 1) % total;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Confirm)) {
        play_sfx(sfx_select_);
        if (setup_cursor_ < n) {
          wifi_target_ssid_ = wifi_list_[setup_cursor_].ssid;
          if (wifi_list_[setup_cursor_].secured) {
            wifi_password_.clear();
            wifi_entering_pass_ = true;
          } else {
            connect_wifi_async(wifi_target_ssid_, "");
          }
        } else if (setup_cursor_ == n) {
          start_wifi_scan(true);
        } else {
          setup_step_ = 2;
          setup_cursor_ = 0;
        }
      }
    } else if (setup_step_ == 2 && update_busy()) {
      // Wait for the check or download (see poll_update_task).
    } else if (setup_step_ == 2) {
      const int total = update_info_.available ? 3 : 2;
      if (input.is_pressed(Action::Up)) {
        setup_cursor_ = (setup_cursor_ - 1 + total) % total;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Down)) {
        setup_cursor_ = (setup_cursor_ + 1) % total;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Confirm)) {
        play_sfx(sfx_select_);
        if (setup_cursor_ == 0) {
          start_update_task(false);
        } else if (update_info_.available && !update_info_.download_url.empty() &&
                   setup_cursor_ == 1) {
          start_update_task(true);
        } else {
          setup_step_ = 3;
          setup_cursor_ = 0;
        }
      }
    } else if (setup_step_ == 3) {
      constexpr int kDateRows = 7;
      if (input.is_pressed(Action::Up)) {
        setup_cursor_ = (setup_cursor_ - 1 + kDateRows) % kDateRows;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Down)) {
        setup_cursor_ = (setup_cursor_ + 1) % kDateRows;
        play_sfx(sfx_scroll_);
      }
      int lr = 0;
      if (input.is_pressed(Action::Left)) lr = -1;
      if (input.is_pressed(Action::Right)) lr = 1;
      if (lr != 0) {
        play_sfx(sfx_scroll_);
        switch (setup_cursor_) {
          case 0: setup_year_ = std::clamp(setup_year_ + lr, 2024, 2035); break;
          case 1: setup_month_ = 1 + ((setup_month_ - 1 + lr + 12) % 12); break;
          case 2: {
            const int dim = days_in_month(setup_year_, setup_month_);
            setup_day_ = 1 + ((setup_day_ - 1 + lr + dim) % dim);
            break;
          }
          case 3: setup_hour_ = (setup_hour_ + lr + 24) % 24; break;
          case 4: setup_minute_ = (setup_minute_ + lr + 60) % 60; break;
          case 5: cfg_.clock_12h = !cfg_.clock_12h; break;
          default: break;
        }
        // Feb 30 and the like would make `date -s` fail.
        setup_day_ = std::min(setup_day_, days_in_month(setup_year_, setup_month_));
      }
      if (input.is_pressed(Action::Confirm)) {
        if (setup_cursor_ == 5) {
          cfg_.clock_12h = !cfg_.clock_12h;
          play_sfx(sfx_select_);
        } else {
          apply_system_datetime(setup_year_, setup_month_, setup_day_, setup_hour_, setup_minute_);
          play_sfx(sfx_select_);
          setup_step_ = 4;
          setup_cursor_ = 0;
          if (!store_catalog_.empty()) current_theme_ = store_catalog_[0];
          // Load the online app catalog while the theme is picked, so step 5
          // can offer the featured apps.
          if (!catalog_fetching_) {
            catalog_fetching_ = true;
            AppJob job;
            job.kind = AppJob::Kind::FetchCatalog;
            job.url = cfg_.app_store_url;
            queue_app_job(std::move(job));
          }
        }
      }
    } else if (setup_step_ == 4 && brick_mode()) {
      // PortalRetro: its own themes, each move shows the theme at once.
      const int n = static_cast<int>(brick_themes().size());
      int cur = brick_theme_index(cfg_.brick_theme);
      int d = 0;
      if (input.is_pressed(Action::Up)) d = -1;
      if (input.is_pressed(Action::Down)) d = 1;
      if (d != 0) {
        cur = (cur + d + n) % n;
        cfg_.brick_theme = brick_themes()[cur].id;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Confirm)) {
        config_dirty_ = true;
        play_sfx(sfx_select_);
        setup_step_ = 5;
        setup_cursor_ = 0;
      }
    } else if (setup_step_ == 4) {
      const int n = static_cast<int>(store_catalog_.size());
      if (n > 0) {
        if (input.is_pressed(Action::Up)) {
          setup_cursor_ = (setup_cursor_ - 1 + n) % n;
          current_theme_ = store_catalog_[setup_cursor_];
          play_sfx(sfx_scroll_);
        }
        if (input.is_pressed(Action::Down)) {
          setup_cursor_ = (setup_cursor_ + 1) % n;
          current_theme_ = store_catalog_[setup_cursor_];
          play_sfx(sfx_scroll_);
        }
        if (input.is_pressed(Action::Confirm)) {
          const ThemeSpec chosen = store_catalog_[setup_cursor_];
          cfg_.active_theme = chosen.id;
          // Download in the background; the preview (current_theme_) stays
          // until the installed theme is applied.
          const std::string root = cfg_.data_root;
          run_in_background([chosen, root]() { install_theme_from_catalog(chosen, root); },
                            [this]() {
                              installed_themes_ = discover_installed_themes(cfg_.data_root, cfg_.assets_root);
                              apply_active_theme();
                              apply_rgb_leds(cfg_, current_theme_);
                            });
          apply_rgb_leds(cfg_, current_theme_);
          play_sfx(sfx_select_);
          setup_step_ = 5;
          setup_cursor_ = 0;
        }
      } else if (input.is_pressed(Action::Confirm)) {
        setup_step_ = 5;
        setup_cursor_ = 0;
      }
    } else if (setup_step_ == 5) {
      const int n = static_cast<int>(setup_app_indices_.size());
      const int total_rows = n + 1;
      if (input.is_pressed(Action::Up)) {
        setup_cursor_ = (setup_cursor_ - 1 + total_rows) % total_rows;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Down)) {
        setup_cursor_ = (setup_cursor_ + 1) % total_rows;
        play_sfx(sfx_scroll_);
      }
      if (setup_cursor_ < n && (input.is_pressed(Action::Left) ||
                                input.is_pressed(Action::Right) ||
                                input.is_pressed(Action::Confirm))) {
        setup_app_selected_[setup_cursor_] = !setup_app_selected_[setup_cursor_];
        play_sfx(sfx_select_);
      } else if (setup_cursor_ == n && input.is_pressed(Action::Confirm)) {
        // Installs continue in the background after the wizard.
        for (int i = 0; i < n; ++i) {
          if (setup_app_selected_[i]) {
            const CatalogApp& entry = app_catalog_[setup_app_indices_[i]];
            AppJob job;
            job.kind = AppJob::Kind::Install;
            job.id = entry.manifest.id;
            job.name = entry.manifest.name.get(app_lang());
            job.catalog_app = entry;
            queue_app_job(std::move(job));
          }
        }
        play_sfx(sfx_select_);
        setup_step_ = 6;
        setup_cursor_ = 0;
      }
    } else if (setup_step_ == 6) {
      if (input.is_pressed(Action::Confirm) || input.is_pressed(Action::Start)) {
        cfg_.setup_completed = true;
        config_dirty_ = true;
        save_config(config_path_, cfg_);
        apply_rgb_leds(cfg_, current_theme_);
        play_sfx(sfx_select_);
#ifdef PORTAL_TARGET_TRIMUI
        if (!path_exists(cfg_.data_root + "/PortalOS/.sd_expanded")) {
          screen_ = AppScreen::ExpandingSdView;
          state_timer_ = 0.0f;
          return res;
        }
#endif
#ifdef PORTAL_TARGET_TG3040
        // Brick: JukaHub is the default boot UI. Go there right after the
        // wizard; later boots start it from runportal.sh. Not while the apps
        // picked in the wizard still install: then the next boot does it.
        if (cfg_.boot_ui == "jukahub" && !app_job_running_.load()) {
          const std::string juka = cfg_.data_root + "/PortalOS/apps/jukahub";
          if (path_exists(juka + "/launch.sh") && write_app_launch_request(juka, "launch.sh", app_lang())) {
            res.should_quit = true;
            res.exit_code = kAppLaunchExitCode;
            return res;
          }
        }
#endif
        screen_ = home_screen();
      }
    }
    return res;
  }

  if (screen_ == AppScreen::ExpandingSdView) {
    state_timer_ += dt;
    if (!resize_ui_mode_) {
      if (state_timer_ >= 0.35f) {
        std::ofstream f("/tmp/portal_power_action", std::ios::trunc);
        f << "expand_sd";
        res.should_quit = true;
      }
      return res;
    }

    resize_poll_timer_ += dt;
    if (resize_poll_timer_ >= 0.15f) {
      resize_poll_timer_ = 0.0f;
      std::ifstream pf(ota_ui_mode_ ? "/tmp/portal_ota_progress" : "/tmp/portal_sd_progress");
      std::string line;
      if (std::getline(pf, line) && !line.empty()) {
        const auto sep = line.find('|');
        if (sep != std::string::npos) {
          try {
            const int pct = std::stoi(line.substr(0, sep));
            resize_target_progress_ = std::max(
                resize_target_progress_, std::clamp(static_cast<float>(pct) / 100.0f, 0.05f, 1.0f));
          } catch (...) {
          }
          const std::string msg = line.substr(sep + 1);
          // "@key" is a translation key (runportal.sh cannot translate).
          if (msg.size() > 1 && msg[0] == '@') {
            resize_status_text_ = tr(cfg_.language, msg.c_str() + 1);
          } else if (!msg.empty()) {
            resize_status_text_ = msg;
          }
        }
      }
      if (resize_done_timer_ < 0.0f &&
          path_exists(ota_ui_mode_ ? "/tmp/portal_ota_done" : "/tmp/portal_sd_done")) {
        resize_target_progress_ = 1.0f;
        resize_done_timer_ = 0.0f;
        if (resize_status_text_.empty()) {
          resize_status_text_ = tr(cfg_.language, ota_ui_mode_ ? "ota.complete" : "sd.complete");
        }
      }
    }

    if (resize_done_timer_ < 0.0f) {
      // Gently creep forward while waiting between milestones so bar visibly moves
      if (resize_progress_ < resize_target_progress_) {
        resize_progress_ = std::min(resize_target_progress_, resize_progress_ + dt * 0.35f);
      } else if (resize_progress_ < 0.88f) {
        resize_progress_ = std::min(0.88f, resize_progress_ + dt * 0.008f);
      }
    } else {
      resize_done_timer_ += dt;
      resize_progress_ = std::min(1.0f, resize_progress_ + dt * 1.2f);
      // The SD screen stays at least 10 s so it can be read; an update only
      // needs the bar to fill.
      if (resize_done_timer_ >= (ota_ui_mode_ ? 1.2f : 2.5f) &&
          state_timer_ >= (ota_ui_mode_ ? 2.0f : 10.0f)) {
        res.should_quit = true;
      }
    }

    // No time limit: the screen stays until the resize script reports
    // completion (/tmp/portal_sd_done, also written by runportal.sh if the
    // script fails). fatresize can take many minutes on large cards, and a
    // blank screen would invite a power-off that corrupts the card.
    return res;
  }

  if (screen_ == AppScreen::InputTestView) {
    if (input.is_held(Action::VshMenu) && input.is_held(Action::Start)) {
      input_test_exit_hold_ += dt;
      if (input_test_exit_hold_ >= 0.7f) {
        play_sfx(sfx_back_);
        input_test_exit_hold_ = 0.0f;
        open_my_apps();
      }
    } else {
      input_test_exit_hold_ = 0.0f;
    }
    return res;
  }

  if (screen_ == AppScreen::KeyMapperView) {
#ifdef PORTAL_TARGET_A133P
    static constexpr std::array<Action, 9> kRemapActions = {{
        Action::Confirm,
        Action::Cancel,
        Action::Options,
        Action::Square,
        Action::L1,
        Action::R1,
        Action::VshMenu,
        Action::Start,
        Action::Menu,
    }};
#else
    static constexpr std::array<Action, 10> kRemapActions = {{
        Action::Confirm,
        Action::Cancel,
        Action::Options,
        Action::Square,
        Action::L1,
        Action::R1,
        Action::VshMenu,
        Action::Start,
        Action::Home,
        Action::Menu,
    }};
#endif
    const int total_rows = static_cast<int>(kRemapActions.size()) + 1;
    if (remap_waiting_) {
      if (input.last_raw_button >= 0 && input_mgr_) {
        input_mgr_->set_action_button(kRemapActions[remap_cursor_], input.last_raw_button);
        input_mgr_->save_keyremap(cfg_.data_root + "/PortalOS/keyremap.conf");
        remap_waiting_ = false;
        play_sfx(sfx_select_);
        show_toast(std::string(tr(cfg_.language, "toast.remap_saved")) +
                   std::to_string(input.last_raw_button) + ")");
      }
      return res;
    }
    if (input.is_pressed(Action::Cancel)) {
      play_sfx(sfx_back_);
      open_my_apps();
      return res;
    }
    if (input.is_pressed(Action::Up)) {
      play_sfx(sfx_scroll_);
      remap_cursor_ = (remap_cursor_ - 1 + total_rows) % total_rows;
    }
    if (input.is_pressed(Action::Down)) {
      play_sfx(sfx_scroll_);
      remap_cursor_ = (remap_cursor_ + 1) % total_rows;
    }
    if (input.is_pressed(Action::Confirm)) {
      play_sfx(sfx_select_);
      if (remap_cursor_ == static_cast<int>(kRemapActions.size())) {
        if (input_mgr_) {
          input_mgr_->reset_keyremap();
          std::error_code ec;
          std::filesystem::remove(cfg_.data_root + "/PortalOS/keyremap.conf", ec);
        }
        show_toast(tr(cfg_.language, "toast.remap_reset"));
      } else {
        remap_waiting_ = true;
      }
    }
    return res;
  }

  if (screen_ == AppScreen::Gameboot) {
    state_timer_ += dt;
    if (brick_preview_gameboot_t_ >= 0.0f) state_timer_ = brick_preview_gameboot_t_;  // PC preview
    if (state_timer_ >= 1.6f) {
#ifndef PORTAL_TARGET_TRIMUI
      // On desktop PC without wrapper runner, check if PPSSPP is installed before closing window
      if (!std::getenv("PORTAL_RUNNER")) {
        const bool has_ppsspp =
            (std::system("which PPSSPPSDL ppsspp >/dev/null 2>&1") == 0) ||
            (std::system("flatpak info org.ppsspp.PPSSPP >/dev/null 2>&1") == 0);
        if (!has_ppsspp) {
          screen_ = home_screen();
          show_toast(tr(cfg_.language, "toast.no_ppsspp"));
          return res;
        }
      }
#endif
      if (!pending_game_key_.empty()) {
        const int64_t now = static_cast<int64_t>(std::time(nullptr));
        game_stats_[pending_game_key_].last_played = now;
        save_game_stats(cfg_.data_root, game_stats_);
        std::ofstream sf("/tmp/portal_play_session", std::ios::trunc);
        if (sf.is_open()) sf << pending_game_key_ << "\n" << now << "\n";
      }
      if (!pending_retro_core_.empty()) {
        std::ofstream rout("/tmp/portal_launch_retro", std::ios::trunc);
        rout << pending_retro_core_ << "\n"
             << (pending_retro_high_perf_ ? "1" : "0") << "\n"
             << pending_game_path_ << "\n";
      } else {
        std::error_code rm_ec;
        fs::remove("/tmp/portal_launch_retro", rm_ec);
      }
      if (quick_resume_requested_) {
        std::ofstream qrout("/tmp/portal_quick_resume", std::ios::trunc);
        if (qrout.is_open()) qrout << "1\n";
        quick_resume_requested_ = false;
      } else {
        std::error_code qr_ec;
        fs::remove("/tmp/portal_quick_resume", qr_ec);
      }
      std::ofstream out("/tmp/portal_launch_game", std::ios::trunc);
      out << pending_game_path_;
      out.close();
      if (config_dirty_) save_config(config_path_, cfg_);
      res.should_quit = true;
      res.exit_code = 42;
    }
    return res;
  }

  if (home_confirm_open_) {
    if (input.is_pressed(Action::Left) || input.is_pressed(Action::Right)) {
      play_sfx(sfx_scroll_);
      home_confirm_cursor_ = 1 - home_confirm_cursor_;
    }
    if (input.is_pressed(Action::Cancel) || input.is_pressed(Action::Home)) {
      play_sfx(sfx_back_);
      home_confirm_open_ = false;
      return res;
    }
    if (input.is_pressed(Action::Confirm) || input.is_pressed(Action::Start)) {
      if (home_confirm_cursor_ == 0) {
        play_sfx(sfx_select_);
        home_confirm_open_ = false;
        game_options_open_ = false;
        game_options_confirm_ = false;
        music_search_open_ = false;
        music_delete_confirm_open_ = false;
        wifi_entering_pass_ = false;
        if (config_dirty_) {
          save_config(config_path_, cfg_);
          config_dirty_ = false;
        }
        screen_ = home_screen();
        active_cat_ = static_cast<int>(XmbCategory::Game);
      } else {
        play_sfx(sfx_back_);
        home_confirm_open_ = false;
      }
    }
    return res;
  }

  if (music_search_open_) {
    handle_music_search_input(input);
    return res;
  }

  if (music_delete_confirm_open_) {
    if (input.is_pressed(Action::Left) || input.is_pressed(Action::Right) || input.is_pressed(Action::Up) ||
        input.is_pressed(Action::Down)) {
      play_sfx(sfx_scroll_);
      music_delete_cursor_ = 1 - music_delete_cursor_;
    }
    if (input.is_pressed(Action::Cancel)) {
      play_sfx(sfx_back_);
      music_delete_confirm_open_ = false;
      return res;
    }
    if (input.is_pressed(Action::Confirm) || input.is_pressed(Action::Start)) {
      if (music_delete_cursor_ == 0 && music_delete_target_idx_ >= 0 &&
          music_delete_target_idx_ < static_cast<int>(music_.size())) {
        play_sfx(sfx_select_);
        const MediaEntry m = music_[music_delete_target_idx_];
        if (music_cursor_ == music_delete_target_idx_) {
          stop_music();
          music_cursor_ = -1;
        } else if (music_cursor_ > music_delete_target_idx_) {
          --music_cursor_;
        }
        if (delete_media_file(m, cfg_.data_root)) {
          music_.erase(music_.begin() + music_delete_target_idx_);
          rebuild_visible_music();
          show_toast(std::string(tr(cfg_.language, "toast.game_deleted")) + m.display_name);
        } else {
          show_toast(tr(cfg_.language, "toast.delete_failed"));
        }
      } else {
        play_sfx(sfx_back_);
      }
      music_delete_confirm_open_ = false;
    }
    return res;
  }

  if (game_options_open_) {
    if (!game_options_confirm_) {
      const int opt_count = game_options_is_port_ ? 2 : 3;
      if (input.is_pressed(Action::Up)) {
        play_sfx(sfx_scroll_);
        game_options_cursor_ = (game_options_cursor_ - 1 + opt_count) % opt_count;
      }
      if (input.is_pressed(Action::Down)) {
        play_sfx(sfx_scroll_);
        game_options_cursor_ = (game_options_cursor_ + 1) % opt_count;
      }
      if (input.is_pressed(Action::Cancel) || input.is_pressed(Action::Options)) {
        play_sfx(sfx_back_);
        game_options_open_ = false;
        return res;
      }
      if (input.is_pressed(Action::Confirm)) {
        play_sfx(sfx_select_);
        if (game_options_cursor_ == 0) {
          // Toggle favorite (works for both PSP games and PortMaster ports)
          PspGameEntry copy;
          bool valid = false;
          {
            std::lock_guard<std::mutex> lock(games_mutex_);
            if (game_options_target_idx_ >= 0 &&
                game_options_target_idx_ < static_cast<int>(games_.size())) {
              copy = games_[game_options_target_idx_];
              valid = true;
            }
          }
          game_options_open_ = false;
          if (valid) {
            const std::string key = game_stats_key(copy);
            const bool now_fav = !game_stats_[key].favorite;
            game_stats_[key].favorite = now_fav;
            save_game_stats(cfg_.data_root, game_stats_);
            rebuild_visible_games();
            rebuild_brick_systems();
            show_toast(std::string(tr(cfg_.language,
                                      now_fav ? "toast.fav_added" : "toast.fav_removed")) +
                       copy.title);
          }
        } else if (!game_options_is_port_ && game_options_cursor_ == 1) {
          // Reload / rescrape cover asynchronously on cover_thread_
          game_options_open_ = false;
          if (!cover_busy_) {
            if (cover_thread_.joinable()) cover_thread_.join();
            bool valid = false;
            {
              std::lock_guard<std::mutex> lock(games_mutex_);
              if (game_options_target_idx_ >= 0 &&
                  game_options_target_idx_ < static_cast<int>(games_.size())) {
                cover_result_ = games_[game_options_target_idx_];
                valid = true;
              }
            }
            if (valid) {
              cover_busy_ = true;
              cover_done_.store(false);
              const std::string root = cfg_.data_root;
              cover_thread_ = std::thread([this, root]() {
                cover_ok_ = cover_result_.retro_core.empty()
                                ? scrape_psp_boxart(cover_result_, root, true)
                                : scrape_retro_boxart(cover_result_, root, true);
                cover_done_.store(true);
              });
            }
          }
        } else {
          // Open Delete Game / Uninstall Port confirmation (default to Cancel = 1)
          game_options_confirm_ = true;
          game_options_cursor_ = 1;
        }
      }
    } else {
      if (input.is_pressed(Action::Left) || input.is_pressed(Action::Right)) {
        play_sfx(sfx_scroll_);
        game_options_cursor_ = 1 - game_options_cursor_;
      }
      if (input.is_pressed(Action::Cancel)) {
        play_sfx(sfx_back_);
        game_options_open_ = false;
        game_options_confirm_ = false;
        return res;
      }
      if (input.is_pressed(Action::Confirm) || input.is_pressed(Action::Start)) {
        if (game_options_cursor_ == 0) {
          play_sfx(sfx_select_);
          PspGameEntry copy;
          bool valid = false;
          {
            std::lock_guard<std::mutex> lock(games_mutex_);
            if (game_options_target_idx_ >= 0 &&
                game_options_target_idx_ < static_cast<int>(games_.size())) {
              copy = games_[game_options_target_idx_];
              valid = true;
            }
          }
          if (valid && delete_psp_game(copy, cfg_.data_root)) {
            {
              std::lock_guard<std::mutex> lock(games_mutex_);
              if (game_options_target_idx_ < static_cast<int>(games_.size()) &&
                  games_[game_options_target_idx_].path == copy.path) {
                games_.erase(games_.begin() + game_options_target_idx_);
              }
            }
            rebuild_visible_games();
            rebuild_brick_systems();
            show_toast(std::string(tr(cfg_.language,
                                      game_options_is_port_ ? "toast.app_uninstalled"
                                                            : "toast.game_deleted")) +
                       copy.title);
          } else {
            show_toast(tr(cfg_.language, "toast.delete_failed"));
          }
        } else {
          play_sfx(sfx_back_);
        }
        game_options_open_ = false;
        game_options_confirm_ = false;
      }
    }
    return res;
  }

  if (input.is_pressed(Action::Home)) {
    play_sfx(sfx_select_);
    home_confirm_open_ = true;
    home_confirm_cursor_ = 0;
    return res;
  }

  // MENU and SELECT both open/close the VSH menu from every screen.
  if (input.is_pressed(Action::Menu) || input.is_pressed(Action::VshMenu)) {
    play_sfx(sfx_scroll_);
    if (screen_ == AppScreen::VshOverlay) {
      if (config_dirty_) {
        save_config(config_path_, cfg_);
        config_dirty_ = false;
      }
      screen_ = home_screen();
    } else {
      wifi_entering_pass_ = false;
      screen_ = AppScreen::VshOverlay;
    }
    return res;
  }

  if (screen_ == AppScreen::VshOverlay) {
    const VshAction act = vsh_menu_.update(input, cfg_, config_dirty_);
    if (act == VshAction::Close) {
      if (config_dirty_) {
        save_config(config_path_, cfg_);
        config_dirty_ = false;
      }
      screen_ = home_screen();
    } else if (act == VshAction::TriggerUsbTransfer) {
      toggle_usb_mtp();
      screen_ = home_screen();
    } else if (act == VshAction::Reboot) {
      std::ofstream f("/tmp/portal_power_action", std::ios::trunc);
      f << "reboot";
      res.should_quit = true;
    } else if (act == VshAction::Shutdown) {
      std::ofstream f("/tmp/portal_power_action", std::ios::trunc);
      f << "shutdown";
      res.should_quit = true;
    }
    return res;
  }

  if (screen_ == AppScreen::PhotoViewer) {
    if (input.is_pressed(Action::Cancel)) {
      screen_ = home_screen();
      return res;
    }
    if (photo_zoom_ > 1.0f) {
      // Zoomed in: the D-pad moves the picture.
      const float step = 14.0f * photo_zoom_;
      if (input.is_held(Action::Left)) photo_pan_x_ += step;
      if (input.is_held(Action::Right)) photo_pan_x_ -= step;
      if (input.is_held(Action::Up)) photo_pan_y_ += step;
      if (input.is_held(Action::Down)) photo_pan_y_ -= step;
      const float lim_x = 640.0f * (photo_zoom_ - 1.0f), lim_y = 400.0f * (photo_zoom_ - 1.0f);
      photo_pan_x_ = std::clamp(photo_pan_x_, -lim_x, lim_x);
      photo_pan_y_ = std::clamp(photo_pan_y_, -lim_y, lim_y);
    } else if (input.is_pressed(Action::Left) && !photos_.empty()) {
      photo_cursor_ = (photo_cursor_ - 1 + static_cast<int>(photos_.size())) %
                      static_cast<int>(photos_.size());
      photo_zoom_ = 1.0f;
      photo_pan_x_ = photo_pan_y_ = 0.0f;
    }
    if (photo_zoom_ <= 1.0f && input.is_pressed(Action::Right) && !photos_.empty()) {
      photo_cursor_ = (photo_cursor_ + 1) % static_cast<int>(photos_.size());
      photo_zoom_ = 1.0f;
      photo_pan_x_ = photo_pan_y_ = 0.0f;
    }
    if (input.is_pressed(Action::R1)) photo_zoom_ = std::min(4.0f, photo_zoom_ + 0.5f);
    if (input.is_pressed(Action::L1)) {
      photo_zoom_ = std::max(1.0f, photo_zoom_ - 0.5f);
      if (photo_zoom_ <= 1.0f) photo_pan_x_ = photo_pan_y_ = 0.0f;
    }
    // PortalRetro has no wallpaper.
    if (!brick_mode() && input.is_pressed(Action::Options) && !photos_.empty()) {
      if (photo_cursor_ < static_cast<int>(photos_.size())) cfg_.custom_wallpaper = photos_[photo_cursor_].path;
      config_dirty_ = true;
      save_config(config_path_, cfg_);
      show_toast(tr(cfg_.language, "toast.wallpaper"));
    }
    return res;
  }

  if (screen_ == AppScreen::MusicPlayer) {
    // DAP Screen-Off / Pocket Hold Mode: lock all inputs except Select/Start to unlock.
    if (music_dap_hold_) {
      if (input.is_pressed(Action::VshMenu) || input.is_pressed(Action::Start)) {
        set_dap_hold(false);
        show_toast(cfg_.language == Language::German ? "DAP-Sperre aufgehoben" : "DAP Hold unlocked");
      }
      return res;
    }
    if (input.is_pressed(Action::VshMenu) || input.is_pressed(Action::Start)) {
      set_dap_hold(true);
      return res;
    }
    if (input.is_pressed(Action::Cancel)) {
      set_dap_hold(false);
      screen_ = home_screen();
      return res;
    }
    if (input.is_pressed(Action::Confirm)) {
#ifdef PORTAL_HAS_SDL_MIXER
      if (mp3_player_.is_active()) {
        music_paused_ = !music_paused_;
        mp3_player_.set_paused(music_paused_);
      } else if (music_paused_) {
        Mix_ResumeMusic();
        music_paused_ = false;
      } else if (music_playing_) {
        Mix_PauseMusic();
        music_paused_ = true;
      }
#else
      music_paused_ = !music_paused_;
#endif
    }
    if (input.is_pressed(Action::L1)) {
      advance_music_track(-1);
    }
    if (input.is_pressed(Action::R1)) {
      advance_music_track(1);
    }
    if (input.is_pressed(Action::Left)) {
      if (mp3_player_.is_active()) {
        mp3_player_.seek_relative(-10);
      } else {
        advance_music_track(-1);
      }
    }
    if (input.is_pressed(Action::Right)) {
      if (mp3_player_.is_active()) {
        mp3_player_.seek_relative(10);
      } else {
        advance_music_track(1);
      }
    }
    if (input.is_pressed(Action::Square)) {
      static constexpr const char* kEqNames[5] = {
          "EQ: Flat", "EQ: Bass Boost", "EQ: Vocal", "EQ: Warm", "EQ: Treble"};
      music_eq_mode_ = (music_eq_mode_ + 1) % 5;
      mp3_player_.set_eq_preset(static_cast<AudioEqPreset>(music_eq_mode_));
      show_toast(kEqNames[music_eq_mode_]);
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Options)) {
      static constexpr const char* kRepNames[4] = {
          "Repeat: Off", "Repeat: All", "Repeat: One", "Mode: Shuffle"};
      music_repeat_mode_ = (music_repeat_mode_ + 1) % 4;
      show_toast(kRepNames[music_repeat_mode_]);
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::R2)) {
      static constexpr int kSleepMinutes[4] = {0, 15, 30, 60};
      music_sleep_preset_ = (music_sleep_preset_ + 1) % 4;
      const int mins = kSleepMinutes[music_sleep_preset_];
      music_sleep_remaining_sec_ = static_cast<float>(mins * 60);
      if (mins == 0) {
        show_toast(tr(cfg_.language, "music.sleep_off"));
      } else {
        show_toast(std::string("Sleep: ") + std::to_string(mins) + " min");
      }
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Down)) {
      music_vis_mode_ = (music_vis_mode_ + 1) % 5;
      music_vis_peaks_.fill(0.0f);
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Up)) {
      music_vis_mode_ = (music_vis_mode_ + 4) % 5;
      music_vis_peaks_.fill(0.0f);
      play_sfx(sfx_scroll_);
    }
    return res;
  }

  if (screen_ == AppScreen::ThemeStoreView) {
    if (input.is_pressed(Action::Cancel)) {
      screen_ = home_screen();
      return res;
    }
    if (!store_catalog_.empty()) {
      if (input.is_pressed(Action::Up)) {
        store_cursor_ = (store_cursor_ - 1 + static_cast<int>(store_catalog_.size())) %
                        static_cast<int>(store_catalog_.size());
      }
      if (input.is_pressed(Action::Down)) {
        store_cursor_ = (store_cursor_ + 1) % static_cast<int>(store_catalog_.size());
      }
      if (input.is_pressed(Action::Confirm)) {
        const ThemeSpec item = store_catalog_[store_cursor_];
        const std::string root = cfg_.data_root;
        auto ok = std::make_shared<bool>(false);
        if (run_in_background(
                [item, root, ok]() { *ok = install_theme_from_catalog(item, root); },
                [this, item, ok]() {
                  if (!*ok) {
                    show_toast(tr(cfg_.language, "toast.theme_err"));
                    return;
                  }
                  for (auto& t : store_catalog_) {
                    if (t.id == item.id) t.installed = true;
                  }
                  cfg_.active_theme = item.id;
                  config_dirty_ = true;
                  save_config_if_dirty();
                  installed_themes_ = discover_installed_themes(cfg_.data_root, cfg_.assets_root);
                  apply_active_theme();
                  show_toast(std::string(tr(cfg_.language, "toast.theme_ok")) + item.name);
                })) {
          show_toast(tr(cfg_.language, "toast.busy"));
        }
      }
      if (input.is_pressed(Action::Options)) {
        auto list = std::make_shared<std::vector<ThemeSpec>>();
        const std::string root = cfg_.data_root, assets = cfg_.assets_root, url = cfg_.theme_store_url;
        if (run_in_background(
                [list, root, assets, url]() { *list = load_theme_store_catalog(root, assets, url, true); },
                [this, list]() {
                  store_catalog_ = std::move(*list);
                  store_cursor_ = store_catalog_.empty()
                                      ? 0
                                      : std::clamp(store_cursor_, 0, static_cast<int>(store_catalog_.size()) - 1);
                  show_toast(tr(cfg_.language, "toast.tstore_ref"));
                })) {
          show_toast(tr(cfg_.language, "toast.busy"));
        }
      }
    }
    return res;
  }

  if (screen_ == AppScreen::BootscreenStoreView) {
    if (input.is_pressed(Action::Cancel)) {
      screen_ = home_screen();
      return res;
    }
    const int n = static_cast<int>(bootscreen_ids_.size());
    if (n > 0) {
      if (input.is_pressed(Action::Up)) bootscreen_cursor_ = (bootscreen_cursor_ - 1 + n) % n;
      if (input.is_pressed(Action::Down)) bootscreen_cursor_ = (bootscreen_cursor_ + 1) % n;
      if (input.is_pressed(Action::Confirm)) {
        const std::string& id = bootscreen_ids_[bootscreen_cursor_];
        cfg_.bootscreen = id;
        save_config(config_path_, cfg_);
        play_sfx(sfx_select_);
        show_toast(std::string(tr(cfg_.language, "toast.boot_ok")) + bootscreen_name(id));
      }
    }
    return res;
  }

  if (screen_ == AppScreen::BrickHome) return update_brick_home(input);
  if (screen_ == AppScreen::AppStoreView) return update_app_store(input);
  if (screen_ == AppScreen::MyAppsView) return update_my_apps(input);

  if (screen_ == AppScreen::WifiSettingsView) {
    if (wifi_entering_pass_) {
      handle_wifi_osk_input(input);
      return res;
    }

    if (input.is_pressed(Action::Cancel)) {
      play_sfx(sfx_back_);
      screen_ = home_screen();
      return res;
    }
    const int n = static_cast<int>(wifi_list_.size());
    const int total = n + 1;
    if (input.is_pressed(Action::Up)) {
      wifi_cursor_ = (wifi_cursor_ - 1 + total) % total;
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Down)) {
      wifi_cursor_ = (wifi_cursor_ + 1) % total;
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Confirm)) {
      play_sfx(sfx_select_);
      if (wifi_cursor_ < n) {
        wifi_target_ssid_ = wifi_list_[wifi_cursor_].ssid;
        if (wifi_list_[wifi_cursor_].secured) {
          wifi_password_.clear();
          wifi_entering_pass_ = true;
        } else {
          connect_wifi_async(wifi_target_ssid_, "");
        }
      } else {
        start_wifi_scan(true);
      }
    }
    return res;
  }

  if (screen_ == AppScreen::BluetoothSettingsView) {
    if (input.is_pressed(Action::Cancel)) {
      play_sfx(sfx_back_);
      screen_ = home_screen();
      return res;
    }
    const int n = static_cast<int>(bt_list_.size());
    const int total = n + 2;
    if (input.is_pressed(Action::Up)) {
      bt_cursor_ = (bt_cursor_ - 1 + total) % total;
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Down)) {
      bt_cursor_ = (bt_cursor_ + 1) % total;
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Confirm)) {
      play_sfx(sfx_select_);
      if (bt_cursor_ == 0) {
        bt_power_ = !bt_power_;
        set_bluetooth_power(bt_power_);
      } else if (bt_cursor_ == 1) {
        scan_bluetooth_async(true);
      } else {
        const int idx = bt_cursor_ - 2;
        if (idx >= 0 && idx < n) {
          auto msg = std::make_shared<std::string>();
          const std::string mac = bt_list_[idx].mac;
          if (run_in_background(
                  [mac, msg]() { connect_bluetooth(mac, *msg); },
                  [this, msg]() {
                    show_toast(*msg);
                    scan_bluetooth_async(false);
                  })) {
            show_toast(tr(cfg_.language, "toast.busy"));
          }
        }
      }
    }
    return res;
  }

  if (screen_ == AppScreen::StorageView) {
    if (input.is_pressed(Action::Cancel)) {
      play_sfx(sfx_back_);
      screen_ = home_screen();
      return res;
    }
    if (input.is_pressed(Action::Left) || input.is_pressed(Action::Up)) {
      storage_cursor_ = (storage_cursor_ + 2) % 3;
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Right) || input.is_pressed(Action::Down)) {
      storage_cursor_ = (storage_cursor_ + 1) % 3;
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Confirm) && !storage_scanning_.load()) {
      play_sfx(sfx_select_);
      if (storage_cursor_ == 0) {
        start_storage_scan();
      } else if (storage_cursor_ == 1) {
        const uint64_t freed = clear_directory_contents(cfg_.data_root + "/cache");
        show_toast(std::string(tr(cfg_.language, "stor.freed")) + format_bytes_human(freed));
        start_storage_scan();
      } else {
        const uint64_t freed = clear_directory_contents(cfg_.data_root + "/PortalOS/updates");
        show_toast(std::string(tr(cfg_.language, "stor.freed")) + format_bytes_human(freed));
        start_storage_scan();
      }
    }
    if (input.is_pressed(Action::Square)) {
      play_sfx(sfx_select_);
      savedata_list_ = scan_psp_savedata(cfg_.data_root);
      savedata_cursor_ = 0;
      savedata_confirm_delete_ = false;
      savedata_confirm_cursor_ = 1;
      screen_ = AppScreen::SaveDataView;
      return res;
    }
    return res;
  }

  if (screen_ == AppScreen::SaveDataView) {
    if (savedata_confirm_delete_) {
      if (input.is_pressed(Action::Left) || input.is_pressed(Action::Right) ||
          input.is_pressed(Action::Up) || input.is_pressed(Action::Down)) {
        savedata_confirm_cursor_ = 1 - savedata_confirm_cursor_;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Cancel)) {
        savedata_confirm_delete_ = false;
        play_sfx(sfx_back_);
        return res;
      }
      if (input.is_pressed(Action::Confirm)) {
        if (savedata_confirm_cursor_ == 0 &&
            savedata_cursor_ >= 0 &&
            savedata_cursor_ < static_cast<int>(savedata_list_.size())) {
          const auto target = savedata_list_[savedata_cursor_];
          if (delete_psp_savedata(target, cfg_.data_root)) {
            show_toast(std::string(tr(cfg_.language, "savedata.deleted")) + target.title);
            savedata_list_ = scan_psp_savedata(cfg_.data_root);
            if (savedata_cursor_ >= static_cast<int>(savedata_list_.size())) {
              savedata_cursor_ = std::max(0, static_cast<int>(savedata_list_.size()) - 1);
            }
          }
        }
        savedata_confirm_delete_ = false;
        play_sfx(sfx_select_);
      }
      return res;
    }

    if (input.is_pressed(Action::Cancel)) {
      play_sfx(sfx_back_);
      screen_ = home_screen();
      return res;
    }
    const int n = static_cast<int>(savedata_list_.size());
    if (n > 0) {
      if (input.is_pressed(Action::Up)) {
        savedata_cursor_ = (savedata_cursor_ - 1 + n) % n;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Down)) {
        savedata_cursor_ = (savedata_cursor_ + 1) % n;
        play_sfx(sfx_scroll_);
      }
      if (input.is_pressed(Action::Confirm)) {
        std::string backup_path;
        const auto& entry = savedata_list_[savedata_cursor_];
        if (backup_psp_savedata(entry, cfg_.data_root, &backup_path)) {
          const auto pos = backup_path.find_last_of('/');
          const std::string name = (pos != std::string::npos) ? backup_path.substr(pos + 1)
                                                              : backup_path;
          show_toast(std::string(tr(cfg_.language, "savedata.backup_ok")) + name);
        } else {
          show_toast(tr(cfg_.language, "savedata.backup_fail"));
        }
        play_sfx(sfx_select_);
      }
      if (input.is_pressed(Action::Options)) {
        savedata_confirm_delete_ = true;
        savedata_confirm_cursor_ = 1;  // Default to No
        play_sfx(sfx_select_);
      }
    }
    return res;
  }

  if (screen_ == AppScreen::SystemInfoView) {
    if (input.is_pressed(Action::Cancel) || input.is_pressed(Action::Confirm)) {
      leave_settings_subscreen();
    }
    return res;
  }

  if (screen_ == AppScreen::UpdateSettingsView) {
    // The download cannot be stopped; leaving would allow a game launch
    // that ends PortalOS in the middle of it.
    if (update_task_.load() == kUpdateDownloading) return res;
    if (input.is_pressed(Action::Cancel)) {
      play_sfx(sfx_back_);
      screen_ = home_screen();
      return res;
    }
    const bool can_install = update_info_.available && !update_info_.download_url.empty();
    const int total = can_install ? 2 : 1;
    if (update_cursor_ >= total) update_cursor_ = 0;
    if (input.is_pressed(Action::Up) || input.is_pressed(Action::Down)) {
      update_cursor_ = (update_cursor_ + 1) % total;
      play_sfx(sfx_scroll_);
    }
    if (input.is_pressed(Action::Confirm) && !update_busy()) {
      play_sfx(sfx_select_);
      if (update_cursor_ == 0) {
        start_update_task(false);
      } else if (can_install) {
        start_update_task(true);
      }
    }
    return res;
  }

  if (screen_ == AppScreen::SettingsPageView) {
    settings_smooth_ = exp_approach(settings_smooth_, static_cast<float>(settings_cursor_), 14.0f, dt);
    return update_settings_page(input);
  }

  // Main XMB Navigation
  if (input.is_pressed(Action::FnSwitch)) {
    const std::string msg = execute_fn_action(cfg_, current_theme_, config_dirty_);
    if (!msg.empty()) show_toast("FN: " + msg);
  }
  if (input.is_pressed(Action::VshMenu)) {
    screen_ = AppScreen::VshOverlay;
    return res;
  }

  if (input.is_pressed(Action::Left) || input.is_pressed(Action::L1)) {
    if (active_cat_ > 0) {
      active_cat_--;
      play_sfx(sfx_scroll_);
    }
  }
  if (input.is_pressed(Action::Right) || input.is_pressed(Action::R1)) {
    if (active_cat_ < static_cast<int>(XmbCategory::Count) - 1) {
      active_cat_++;
      play_sfx(sfx_scroll_);
    }
  }

  const XmbCategory cat = static_cast<XmbCategory>(active_cat_);
  const int count = item_count_for_category(cat);
  int& idx = item_index_[active_cat_];
  idx = std::clamp(idx, 0, count - 1);

  if (input.is_pressed(Action::Up)) {
    idx = (idx - 1 + count) % count;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Down)) {
    idx = (idx + 1) % count;
    play_sfx(sfx_scroll_);
  }

  smooth_cat_ = exp_approach(smooth_cat_, static_cast<float>(active_cat_), 12.0f, dt);
  smooth_item_ = exp_approach(smooth_item_, static_cast<float>(idx), 14.0f, dt);

  if (cat == XmbCategory::Music && input.is_pressed(Action::Square) && !music_.empty()) {
    play_sfx(sfx_scroll_);
    const int next_s = (static_cast<int>(music_sort_) + 1) % 3;
    music_sort_ = static_cast<MusicSort>(next_s);
    rebuild_visible_music();
    const char* skey = (music_sort_ == MusicSort::Title)
                           ? "music.sort_title"
                           : (music_sort_ == MusicSort::Artist ? "music.sort_artist"
                                                               : "music.sort_album");
    show_toast(std::string(tr(cfg_.language, "music.sort_prefix")) + tr(cfg_.language, skey));
    return res;
  }

  if (cat == XmbCategory::Music && input.is_pressed(Action::Options) && !music_.empty()) {
    if (idx == 0) {
      if (!music_search_query_.empty()) {
        play_sfx(sfx_back_);
        music_search_query_.clear();
        rebuild_visible_music();
        show_toast(tr(cfg_.language, "toast.search_cleared"));
      }
    } else if (idx - 1 < static_cast<int>(visible_music_indices_.size())) {
      play_sfx(sfx_select_);
      music_delete_target_idx_ = visible_music_indices_[idx - 1];
      music_delete_cursor_ = 1;  // default to Cancel
      music_delete_confirm_open_ = true;
    }
    return res;
  }

  if (cat == XmbCategory::Game && input.is_pressed(Action::Square)) {
    play_sfx(sfx_scroll_);
    const int next_f = (static_cast<int>(game_filter_) + 1) % 3;
    game_filter_ = static_cast<GameFilter>(next_f);
    item_index_[static_cast<int>(XmbCategory::Game)] = 0;
    rebuild_visible_games();
    const char* fkey = (game_filter_ == GameFilter::All)
                           ? "game.filter_all"
                           : (game_filter_ == GameFilter::Favorites ? "game.filter_fav"
                                                                    : "game.filter_recent");
    show_toast(tr(cfg_.language, fkey));
    return res;
  }

  if (input.is_pressed(Action::Options) && cat == XmbCategory::Game &&
      idx < static_cast<int>(visible_game_indices_.size())) {
    const int gi = visible_game_indices_[idx];
    if (gi >= 0 && gi < static_cast<int>(games_.size())) {
      play_sfx(sfx_select_);
      game_options_open_ = true;
      game_options_is_port_ = (games_[gi].format == "Port");
      game_options_confirm_ = false;
      game_options_target_idx_ = gi;
      game_options_cursor_ = 0;
    }
  }

  if (input.is_pressed(Action::Confirm)) {
    play_sfx(sfx_select_);
    switch (cat) {
      case XmbCategory::Settings:
        open_settings_entry(kSettingsEntries[idx].id, res);
        break;
      case XmbCategory::Photo:
        if (!photos_.empty()) {
          photo_cursor_ = idx;
          photo_zoom_ = 1.0f;
          screen_ = AppScreen::PhotoViewer;
        }
        break;
      case XmbCategory::Music:
        if (!music_.empty()) {
          if (idx == 0) {
            osk_row_ = 1;
            osk_col_ = 0;
            osk_shift_ = false;
            music_search_open_ = true;
          } else if (idx - 1 < static_cast<int>(visible_music_indices_.size())) {
            play_music_index(visible_music_indices_[idx - 1]);
            screen_ = AppScreen::MusicPlayer;
          }
        }
        break;
      case XmbCategory::Video:
        if (!videos_.empty()) launch_video_player(videos_[idx].path);
        break;
      case XmbCategory::Game:
        if (idx < static_cast<int>(visible_game_indices_.size())) {
          const int gi = visible_game_indices_[idx];
          PspGameEntry game;
          {
            // The scraper thread may be setting icon_path right now.
            std::lock_guard<std::mutex> lock(games_mutex_);
            if (gi >= 0 && gi < static_cast<int>(games_.size())) game = games_[gi];
          }
          if (!game.path.empty()) trigger_gameboot(game);
        }
        break;
      case XmbCategory::Store:
        if (idx == 0) {
          store_catalog_ = load_theme_store_catalog(cfg_.data_root, cfg_.assets_root,
                                                    cfg_.theme_store_url, false);
          store_cursor_ = 0;
          screen_ = AppScreen::ThemeStoreView;
        } else if (idx == 3) {
          bootscreen_ids_ = discover_bootscreens(cfg_.assets_root);
          bootscreen_cursor_ = 0;
          for (std::size_t i = 0; i < bootscreen_ids_.size(); ++i) {
            if (bootscreen_ids_[i] == cfg_.bootscreen) bootscreen_cursor_ = static_cast<int>(i);
          }
          screen_ = AppScreen::BootscreenStoreView;
        } else if (idx == 1) {
          play_sfx(sfx_select_);
          open_app_store();
        } else if (idx == 2) {
          play_sfx(sfx_select_);
          open_my_apps();
        }
        break;
      default:
        break;
    }
  }

  return res;
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

void XmbApp::save_config_if_dirty() {
  if (config_dirty_) {
    save_config(config_path_, cfg_);
    config_dirty_ = false;
  }
}

void XmbApp::open_settings_page(SettingsEntry page) {
  settings_page_ = page;
  settings_cursor_ = 0;
  settings_smooth_ = 0.0f;
  screen_ = AppScreen::SettingsPageView;
}

void XmbApp::open_system_info() {
  sysinfo_ip_ = get_local_ip_address();
  sysinfo_mac_ = get_mac_address();
  wifi_status_ = get_wifi_status_text();
  std::error_code ec;
  const auto sp = std::filesystem::space(cfg_.data_root, ec);
  if (!ec && sp.capacity > 0) {
    const double free_gb = static_cast<double>(sp.available) / (1024.0 * 1024.0 * 1024.0);
    const double total_gb = static_cast<double>(sp.capacity) / (1024.0 * 1024.0 * 1024.0);
    char sbuf[48];
    std::snprintf(sbuf, sizeof(sbuf), "%.1f GB free / %.1f GB", free_gb, total_gb);
    sysinfo_storage_ = sbuf;
  } else {
    sysinfo_storage_ = "Unknown";
  }
  settings_return_to_page_ = (screen_ == AppScreen::SettingsPageView);
  screen_ = AppScreen::SystemInfoView;
}

void XmbApp::leave_settings_subscreen() {
  play_sfx(sfx_back_);
  screen_ = settings_return_to_page_ ? AppScreen::SettingsPageView : home_screen();
  settings_return_to_page_ = false;
}

void XmbApp::open_settings_entry(SettingsEntry entry, XmbUpdateResult& res) {
  settings_return_to_page_ = false;
  switch (entry) {
    case SettingsEntry::Display:
    case SettingsEntry::Controls:
    case SettingsEntry::Performance:
    case SettingsEntry::Lighting:
    case SettingsEntry::System:
    case SettingsEntry::Games:
    case SettingsEntry::Power:
      open_settings_page(entry);
      break;
    case SettingsEntry::Wifi:
      wifi_cursor_ = 0;
      wifi_entering_pass_ = false;
      start_wifi_scan(false);
      screen_ = AppScreen::WifiSettingsView;
      break;
    case SettingsEntry::Bluetooth:
      bt_cursor_ = 0;
      scan_bluetooth_async(false);
      screen_ = AppScreen::BluetoothSettingsView;
      break;
    case SettingsEntry::Update:
      update_cursor_ = 0;
      update_info_ = UpdateInfo{};
      screen_ = AppScreen::UpdateSettingsView;
      break;
    case SettingsEntry::Storage:
      storage_cursor_ = 0;
      screen_ = AppScreen::StorageView;
      start_storage_scan();
      break;
    case SettingsEntry::Restart:
    case SettingsEntry::Shutdown: {
      save_config_if_dirty();
      std::ofstream f("/tmp/portal_power_action", std::ios::trunc);
      f << (entry == SettingsEntry::Restart ? "reboot" : "shutdown");
      res.should_quit = true;
      break;
    }
  }
}

std::vector<SettingRow> XmbApp::build_settings_rows(SettingsEntry page) {
  const Language lang = cfg_.language;
  auto t = [lang](const char* key) { return std::string(tr(lang, key)); };
  auto on_off = [&](bool v) { return t(v ? "common.on" : "common.off"); };
  auto yes_no = [&](bool v) { return t(v ? "common.yes" : "common.no"); };
  auto toggle = [this](bool& flag) {
    return [this, &flag](int) {
      flag = !flag;
      config_dirty_ = true;
    };
  };
  // Steps an enum (or int) field through `n` values, wrapping in both directions.
  auto cycle = [this](auto& field, int n, std::function<void()> after = nullptr) {
    return [this, &field, n, after](int dir) {
      using E = std::remove_reference_t<decltype(field)>;
      field = static_cast<E>((static_cast<int>(field) + dir + n) % n);
      config_dirty_ = true;
      if (after) after();
    };
  };
  auto apply_leds = [this] { apply_rgb_leds(cfg_, current_theme_); };

  std::vector<SettingRow> rows;
  // Clock and time zone: on the Display page in the XMB, under System in PortalRetro.
  auto add_clock_rows = [&] {
    rows.push_back({t("status.clock"), t(cfg_.clock_12h ? "status.clock_12" : "status.clock_24"),
                    toggle(cfg_.clock_12h), {}});
    rows.push_back({t("set.timezone"), kTimeZones[timezone_index(cfg_.timezone)].label,
                    [this](int dir) {
                      const int n = static_cast<int>(kTimeZones.size());
                      const int i = (timezone_index(cfg_.timezone) + dir + n) % n;
                      cfg_.timezone = kTimeZones[i].id;
                      config_dirty_ = true;
                      apply_timezone();
                    },
                    {}});
    rows.push_back({t("set.time_sync"), "", {}, [this] { sync_time_now(); }});
  };
  auto scraper_row = [&] {
    rows.push_back({t("cfw.scraper"), on_off(cfg_.auto_scrape_boxart),
                    [this](int) {
                      cfg_.auto_scrape_boxart = !cfg_.auto_scrape_boxart;
                      config_dirty_ = true;
                      if (cfg_.auto_scrape_boxart) start_background_scraper();
                    },
                    {}});
  };
  switch (page) {
    case SettingsEntry::Display:
#ifndef PORTAL_TARGET_TG3040
      // Smart Pro: the XMB, or PortalRetro as a second interface. It is the
      // first row because the rows below change with it. Applies at once; B
      // leads to the chosen home screen.
      rows.push_back({t("cfw.boot_ui"), brick_mode() ? t("brick.ui_name") : std::string("XMB"),
                      [this](int) {
                        cfg_.boot_ui = brick_mode() ? "portalos" : "brick";
                        if (brick_mode()) rebuild_brick_systems();
                        config_dirty_ = true;
                        reload_libraries();  // retro consoles come and go with PortalRetro
                      },
                      {}});
#endif
      // XMB-only options (month colours, PIC1 backgrounds, the PSP gameboot)
      // mean nothing on the Brick's PortalRetro.
      if (!brick_mode()) {
        rows.push_back({t("cfw.monthly"), on_off(cfg_.monthly_colors), toggle(cfg_.monthly_colors), {}});
        rows.push_back({t("cfw.pic1"), on_off(cfg_.show_pic1), toggle(cfg_.show_pic1), {}});
        // PortalRetro always shows the bootscreen only briefly.
        rows.push_back({t("cfw.skip_cold"), yes_no(cfg_.skip_coldboot), toggle(cfg_.skip_coldboot), {}});
      }
      if (!brick_mode()) {
        rows.push_back({t("cfw.skip_game"), yes_no(cfg_.skip_gameboot), toggle(cfg_.skip_gameboot), {}});
      }
#ifdef PORTAL_TARGET_TG3040
      {
        const bool juka_installed =
            path_exists(fs::path(cfg_.data_root) / "PortalOS/apps/jukahub/launch.sh");
        // The Brick has no XMB: PortalRetro or JukaHub (if installed).
        const std::string boot_ui_val =
            (cfg_.boot_ui == "jukahub") ? (juka_installed ? "JukaHub" : "JukaHub (!)") : t("brick.ui_name");
        rows.push_back({t("cfw.boot_ui"), boot_ui_val,
                        [this, juka_installed](int dir) {
                          std::vector<std::string> opts = {"brick"};
                          if (juka_installed || cfg_.boot_ui == "jukahub") opts.push_back("jukahub");
                          int cur = 0;
                          for (int i = 0; i < static_cast<int>(opts.size()); ++i) {
                            if (opts[i] == cfg_.boot_ui) cur = i;
                          }
                          const int n = static_cast<int>(opts.size());
                          cfg_.boot_ui = opts[(cur + (dir < 0 ? n - 1 : 1)) % n];
                          config_dirty_ = true;
                        },
                        {}});
      }
#endif
      if (brick_mode()) {
        rows.push_back({t("brick.bgm"), on_off(cfg_.retro_bgm), toggle(cfg_.retro_bgm), {}});
        if (cfg_.retro_bgm) {
          {
            int cur = 0;
            for (int i = 0; i < kBgmStyleCount; ++i) {
              if (cfg_.retro_bgm_style == kBgmStyles[i].id) cur = i;
            }
            rows.push_back({t("brick.bgm_style"), t(kBgmStyles[cur].key),
                            [this, cur](int dir) {
                              const int n = kBgmStyleCount;
                              cfg_.retro_bgm_style = kBgmStyles[(cur + (dir < 0 ? n - 1 : 1)) % n].id;
                              config_dirty_ = true;
                              bgm_skip_ = true;  // the next track comes from the new style
                            },
                            {}});
          }
          rows.push_back({t("brick.bgm_volume"), std::to_string(cfg_.retro_bgm_volume * 10) + " %",
                          [this](int dir) {
                            cfg_.retro_bgm_volume = (cfg_.retro_bgm_volume - 1 + (dir < 0 ? 9 : 1)) % 10 + 1;
                            config_dirty_ = true;
                          },
                          {}});
          rows.push_back({t("brick.bgm_next"), "", {}, [this] { bgm_skip_ = true; }});
        }
        rows.push_back({t("brick.apps_view"),
                        t(cfg_.brick_apps_view == "carousel" ? "brick.apps_view_carousel" : "brick.apps_view_list"),
                        [this](int) {
                          cfg_.brick_apps_view = cfg_.brick_apps_view == "carousel" ? "list" : "carousel";
                          config_dirty_ = true;
                        },
                        {}});
      }
      if (!brick_mode()) add_clock_rows();
      rows.push_back({t("status.battery"), on_off(cfg_.show_battery_percent),
                      toggle(cfg_.show_battery_percent), {}});
      if (!brick_mode()) {
        rows.push_back({t("status.cpu"), on_off(cfg_.show_status_cpu), toggle(cfg_.show_status_cpu), {}});
      } else {
        // The Brick has no XMB store column: the bootscreen is picked here.
        if (bootscreen_ids_.empty()) bootscreen_ids_ = discover_bootscreens(cfg_.assets_root);
        rows.push_back({t("store.boot"), bootscreen_name(cfg_.bootscreen),
                        [this](int dir) {
                          const int n = static_cast<int>(bootscreen_ids_.size());
                          if (n == 0) return;
                          int cur = 0;
                          for (int i = 0; i < n; ++i) {
                            if (bootscreen_ids_[i] == cfg_.bootscreen) cur = i;
                          }
                          cfg_.bootscreen = bootscreen_ids_[(cur + (dir < 0 ? n - 1 : 1)) % n];
                          config_dirty_ = true;
                        },
                        {}});
      }
      break;

    case SettingsEntry::Controls: {
      const char* swap_key = cfg_.ps_button_icons
                                 ? (cfg_.swap_xo ? "cfw.swap_xo_o" : "cfw.swap_xo_x")
                                 : (cfg_.swap_xo ? "cfw.swap_ab_b" : "cfw.swap_ab_a");
      rows.push_back({t("cfw.swap_xo"), t(swap_key), toggle(cfg_.swap_xo), {}});
      rows.push_back({t("status.btn_style"),
                      t(cfg_.ps_button_icons ? "status.btn_ps" : "status.btn_abxy"),
                      toggle(cfg_.ps_button_icons), {}});
#ifdef PORTAL_TARGET_A133P
      if (cfg_.fn_action == FnAction::ToggleFanMax) cfg_.fn_action = FnAction::TogglePerformance;
      rows.push_back({t("rgb.fn"), t(fn_action_key(cfg_.fn_action)),
                      [this](int dir) {
                        int v = (static_cast<int>(cfg_.fn_action) + dir + 5) % 5;
                        if (static_cast<FnAction>(v) == FnAction::ToggleFanMax) {
                          v = (v + (dir >= 0 ? 1 : -1) + 5) % 5;
                        }
                        cfg_.fn_action = static_cast<FnAction>(v);
                        config_dirty_ = true;
                      },
                      {}});
#else
      rows.push_back({t("rgb.fn"), t(fn_action_key(cfg_.fn_action)), cycle(cfg_.fn_action, 5), {}});
#endif
      break;
    }

    case SettingsEntry::Performance:
#ifdef PORTAL_TARGET_TG3040
      if (brick_mode()) {
        // PortalRetro on the Brick: the CPU profile for games (PPSSPP is a
        // Store app here and keeps its own settings).
        static constexpr const char* kCpuKeys[4] = {"brick.cpu_save", "brick.cpu_auto",
                                                    "brick.cpu_perf", "brick.cpu_max"};
        rows.push_back({t("brick.cpu"), t(kCpuKeys[static_cast<int>(cfg_.cpu_profile) & 3]),
                        cycle(cfg_.cpu_profile, 4), {}});
        break;
      }
#endif
      rows.push_back({t("cfw.cpu"), to_string(cfg_.cpu_profile), cycle(cfg_.cpu_profile, 4), {}});
#ifndef PORTAL_TARGET_A133P
      rows.push_back({t("cfw.fan"), to_string(cfg_.fan_mode),
                      [this](int dir) {
                        const int v = (static_cast<int>(cfg_.fan_mode) + (dir < 0 ? -1 : 1) + 3) % 3;
                        cfg_.fan_mode = static_cast<FanMode>(v);
                        apply_fan_mode(cfg_.fan_mode);
                        config_dirty_ = true;
                      },
                      {}});
#endif
      rows.push_back({t("cfw.backend"), to_string(cfg_.ppsspp_backend), cycle(cfg_.ppsspp_backend, 2), {}});
      rows.push_back({t("cfw.res"), std::to_string(cfg_.ppsspp_resolution) + "x PSP (720p)",
                      [this](int dir) {
                        cfg_.ppsspp_resolution = 1 + ((cfg_.ppsspp_resolution - 1 + dir + 3) % 3);
                        config_dirty_ = true;
                      },
                      {}});
      rows.push_back({t("cfw.preset"), to_string(cfg_.ppsspp_preset), cycle(cfg_.ppsspp_preset, 3), {}});
      // The XMB keeps the scraper here; PortalRetro has it under Games.
      if (!brick_mode()) scraper_row();
      break;

    case SettingsEntry::Games: {
      // PortalRetro: how RetroArch shows and runs the retro games (launch_retro.sh).
      static constexpr const char* kScales[3] = {"core", "integer", "full"};
      int scale = 0;
      for (int k = 0; k < 3; ++k) {
        if (cfg_.ra_scaling == kScales[k]) scale = k;
      }
      rows.push_back({t("brick.ra_frames"), on_off(cfg_.ra_frames), toggle(cfg_.ra_frames), {}});
      rows.push_back({t("brick.ra_scaling"), t((std::string("brick.scale_") + kScales[scale]).c_str()),
                      [this, scale](int dir) {
                        cfg_.ra_scaling = kScales[(scale + (dir < 0 ? 2 : 1)) % 3];
                        config_dirty_ = true;
                      },
                      {}});
      rows.push_back({t("brick.ra_smooth"), t(cfg_.ra_smooth ? "brick.smooth_on" : "brick.smooth_off"),
                      toggle(cfg_.ra_smooth), {}});
      rows.push_back({t("brick.ra_hotkeys"), on_off(cfg_.ra_hotkeys), toggle(cfg_.ra_hotkeys), {}});
      rows.push_back({t("brick.ra_rewind"), on_off(cfg_.ra_rewind), toggle(cfg_.ra_rewind), {}});
      rows.push_back({t("brick.ra_autosave"), on_off(cfg_.ra_autosave), toggle(cfg_.ra_autosave), {}});
      rows.push_back({t("brick.ra_fps"), on_off(cfg_.ra_show_fps), toggle(cfg_.ra_show_fps), {}});
      scraper_row();
      break;
    }

    case SettingsEntry::Power:
      rows.push_back({t("set.reboot"), "", {}, [this] { power_pending_ = 1; }});
      rows.push_back({t("set.shutdown"), "", {}, [this] { power_pending_ = 2; }});
      break;

    case SettingsEntry::Lighting: {
#ifdef PORTAL_TARGET_TG3040
      // The Brick has no joystick rings: F1/F2, top and back LEDs.
      const char* kModeKey = "brick.led_mode";
      const char* kColorKey = "brick.led_color";
      const char* kBrightKey = "brick.led_bright";
#else
      const char* kModeKey = "rgb.mode";
      const char* kColorKey = "rgb.color";
      const char* kBrightKey = "rgb.brightness";
#endif
      rows.push_back({t(kModeKey), to_string(cfg_.rgb_mode), cycle(cfg_.rgb_mode, 4, apply_leds), {}});
      rows.push_back({t(kColorKey), to_string(cfg_.rgb_color), cycle(cfg_.rgb_color, 6, apply_leds), {}});
      rows.push_back({t(kBrightKey), std::to_string(cfg_.rgb_brightness) + "%",
                      [this, apply_leds](int dir) {
                        static constexpr int kLevels[4] = {20, 50, 80, 100};
                        int cur = 2;
                        for (int k = 0; k < 4; ++k) {
                          if (kLevels[k] == cfg_.rgb_brightness) cur = k;
                        }
                        cfg_.rgb_brightness = kLevels[(cur + dir + 4) % 4];
                        config_dirty_ = true;
                        apply_leds();
                      },
                      {}});
      break;
    }

    case SettingsEntry::System:
      rows.push_back({t("set.lang"), language_native_name(cfg_.language),
                      [this](int dir) {
                        const int n = static_cast<int>(Language::Count);
                        const int step = (dir < 0) ? -1 : 1;
                        cfg_.language = static_cast<Language>(
                            (static_cast<int>(cfg_.language) + step + n) % n);
                        config_dirty_ = true;
                        save_config_if_dirty();
                      },
                      {}});
      if (brick_mode()) add_clock_rows();
      rows.push_back({t("set.mtp"), mtp_busy_ ? t("mtp.busy") : on_off(usb_mtp_active()),
                      [this](int) { toggle_usb_mtp(); }, {}});
      rows.push_back({t("set.stock_ssh"), on_off(cfg_.stock_ssh),
                      [this](int) {
                        cfg_.stock_ssh = !cfg_.stock_ssh;
                        set_stock_ssh(cfg_.stock_ssh);
                        config_dirty_ = true;
                      },
                      {}});
      {
        auto dim_label = [&t](int sec) -> std::string {
          if (sec <= 0) return t("vsh.disabled");
          if (sec < 60) return std::to_string(sec) + " s";
          return std::to_string(sec / 60) + " min";
        };
        rows.push_back({t("set.screen_dim"), dim_label(cfg_.screen_dim_sec),
                        [this](int dir) {
                          static constexpr int kDims[] = {0, 30, 60, 120, 300};
                          int idx = 0;
                          for (int i = 0; i < 5; ++i) {
                            if (cfg_.screen_dim_sec == kDims[i]) { idx = i; break; }
                          }
                          idx = (idx + (dir < 0 ? -1 : 1) + 5) % 5;
                          cfg_.screen_dim_sec = kDims[idx];
                          config_dirty_ = true;
                          save_config_if_dirty();
                        },
                        {}});
        auto sleep_label = [&t](int min) -> std::string {
          if (min <= 0) return t("vsh.disabled");
          return std::to_string(min) + " min";
        };
        rows.push_back({t("set.auto_sleep"), sleep_label(cfg_.auto_sleep_min),
                        [this](int dir) {
                          static constexpr int kSleeps[] = {0, 3, 5, 10, 15, 30};
                          int idx = 0;
                          for (int i = 0; i < 6; ++i) {
                            if (cfg_.auto_sleep_min == kSleeps[i]) { idx = i; break; }
                          }
                          idx = (idx + (dir < 0 ? -1 : 1) + 6) % 6;
                          cfg_.auto_sleep_min = kSleeps[idx];
                          config_dirty_ = true;
                          save_config_if_dirty();
                        },
                        {}});
      }
      {
        const std::string st = bootlogo_state();
        const std::string val = st == "portalos" ? "PortalOS"
                                : st == "stock"  ? t("bootlogo.stock")
                                : st == "unknown" ? t("bootlogo.custom")
                                                  : std::string("—");
        // Rows with a value react to A through change(), not activate().
        rows.push_back({t("set.bootlogo"), val, [this](int) { toggle_device_bootlogo(); }, {}});
      }
      rows.push_back({t("set.sysinfo"), "", {}, [this] { open_system_info(); }});
      rows.push_back({t("set.savedata"), "", {}, [this] {
                        savedata_list_ = scan_psp_savedata(cfg_.data_root);
                        savedata_cursor_ = 0;
                        savedata_confirm_delete_ = false;
                        savedata_confirm_cursor_ = 1;
                        screen_ = AppScreen::SaveDataView;
                      }});
      rows.push_back({t("set.rescan"), "", {}, [this] {
                        reload_libraries();
                        show_toast(tr(cfg_.language, "toast.refreshed"));
                      }});
      rows.push_back({t("set.setup"), "", {}, [this] {
                        save_config_if_dirty();
                        init_setup_wizard();
                        screen_ = AppScreen::SetupWizard;
                      }});
      break;

    default:
      break;
  }
  return rows;
}

XmbUpdateResult XmbApp::update_settings_page(const InputState& input) {
  XmbUpdateResult res;
  if (input.is_pressed(Action::Cancel)) {
    play_sfx(sfx_back_);
    save_config_if_dirty();
    screen_ = home_screen();
    return res;
  }

  std::vector<SettingRow> rows = build_settings_rows(settings_page_);
  const int count = static_cast<int>(rows.size());
  if (count == 0) return res;
  if (input.is_pressed(Action::Up)) {
    settings_cursor_ = (settings_cursor_ - 1 + count) % count;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Down)) {
    settings_cursor_ = (settings_cursor_ + 1) % count;
    play_sfx(sfx_scroll_);
  }
  settings_cursor_ = std::clamp(settings_cursor_, 0, count - 1);

  const SettingRow& row = rows[settings_cursor_];
  if (row.value.empty()) {
    if (input.is_pressed(Action::Confirm) && row.activate) {
      play_sfx(sfx_select_);
      row.activate();
      if (power_pending_ != 0) {
        const SettingsEntry e = power_pending_ == 1 ? SettingsEntry::Restart : SettingsEntry::Shutdown;
        power_pending_ = 0;
        open_settings_entry(e, res);
      }
    }
  } else {
    int dir = 0;
    if (input.is_pressed(Action::Left)) dir = -1;
    if (input.is_pressed(Action::Right) || input.is_pressed(Action::Confirm)) dir = 1;
    if (dir != 0 && row.change) {
      play_sfx(sfx_select_);
      row.change(dir);
    }
  }
  return res;
}

void XmbApp::draw_bottom_bar(Renderer& r, const std::string& ok_label, const std::string& back_label,
                             const std::string& tri_label, const std::string& right_label,
                             const std::string& sq_label) {
  // Help prompts without a backing bar, 17 px from the bottom edge: button
  // glyphs and labels on the left, navigation hints right-aligned.
  if (suppress_help_bar_) return;
  constexpr float kGlyph = 24.0f;
  const float glyph_y = Renderer::kHeight - kEdge - kGlyph;
  const Color4 text_col{1.0f, 1.0f, 1.0f, 0.95f};

  auto draw_btn_glyph = [&](float bx, const char* letter, const char* ps_icon) {
    if (cfg_.ps_button_icons) {
      if (GLuint t = r.load_image_texture(cfg_.assets_root + "/icons/" + ps_icon)) {
        r.draw_texture(t, bx, glyph_y, kGlyph, kGlyph, 0.95f);
        return;
      }
    }
    r.draw_rounded_rect_outline(bx, glyph_y, kGlyph, kGlyph, kGlyph * 0.5f, 1.6f,
                                {1.0f, 1.0f, 1.0f, 0.95f});
    r.draw_glyph_centered(letter, bx + kGlyph * 0.5f, glyph_y + kGlyph * 0.5f, 15, text_col);
  };

  const char* ok_ps = cfg_.swap_xo ? "btn_circle.png" : "btn_cross.png";
  const char* back_ps = cfg_.swap_xo ? "btn_cross.png" : "btn_circle.png";
  const char* ok_abxy = cfg_.swap_xo ? "B" : "A";
  const char* back_abxy = cfg_.swap_xo ? "A" : "B";
  float x = kEdge + 3.0f;
  const float label_h = static_cast<float>(r.text_height(20));
  auto entry = [&](const std::string& label, const char* letter, const char* ps_icon) {
    if (label.empty()) return;
    draw_btn_glyph(x, letter, ps_icon);
    r.draw_text(label, x + kGlyph + 8.0f, glyph_y + (kGlyph - label_h) * 0.5f, 20, text_col);
    x += kGlyph + 8.0f + static_cast<float>(r.measure_text_width(label, 20)) + 17.0f;
  };
  entry(ok_label, ok_abxy, ok_ps);
  entry(back_label, back_abxy, back_ps);
  entry(tri_label, "X", "btn_triangle.png");
  entry(sq_label, cfg_.ps_button_icons ? "□" : "Y", "btn_square.png");

  if (!right_label.empty()) {
    const float hint_h = static_cast<float>(r.text_height(18));
    r.draw_text(right_label, Renderer::kWidth - kEdge - 3.0f, glyph_y + (kGlyph - hint_h) * 0.5f, 18,
                {1.0f, 1.0f, 1.0f, 0.85f}, false, true);
  }
}

void XmbApp::draw_icon_fit(Renderer& r, const std::string& path, float cx, float cy, float box_w,
                           float box_h, float alpha) {
  if (path.empty()) {
    // Drawn power glyph (no icon asset for it).
    const float d = std::min(box_w, box_h) * 0.62f;
    const float stroke = std::max(2.0f, d * 0.09f);
    r.draw_rounded_rect_outline(cx - d * 0.5f, cy - d * 0.44f, d, d, d * 0.5f, stroke,
                                {1.0f, 1.0f, 1.0f, alpha});
    r.draw_rounded_rect(cx - stroke * 0.5f, cy - d * 0.62f, stroke, d * 0.55f, stroke * 0.5f,
                        {1.0f, 1.0f, 1.0f, alpha});
    return;
  }
  int w = 0;
  int h = 0;
  const GLuint tex = r.load_image_texture(path, &w, &h);
  if (!tex) return;
  float dw = box_w;
  float dh = box_h;
  if (w > 0 && h > 0) {
    const float scale = std::min(box_w / static_cast<float>(w), box_h / static_cast<float>(h));
    dw = static_cast<float>(w) * scale;
    dh = static_cast<float>(h) * scale;
  }
  // Snap to whole pixels; drawn at its native size an icon stays 1:1 sharp.
  dw = std::round(dw);
  dh = std::round(dh);
  r.draw_texture(tex, std::round(cx - dw * 0.5f), std::round(cy - dh * 0.5f), dw, dh, alpha);
}

void XmbApp::draw_status_bar(Renderer& r) {
  // Clock top-left, system status top-right (xmb-menu-es-de placement).
  r.draw_text(current_clock_str(cfg_.clock_12h), kEdge + 3.0f, 12.0f, 24,
              {1.0f, 1.0f, 1.0f, 0.95f});

  const float cy = 27.0f;
  float rx = Renderer::kWidth - kEdge - 3.0f;
  // sysfs reads go through the kernel's power-supply driver; the value only
  // changes slowly, so poll it every 5 s instead of every frame.
  static int bat = -1;
  static bool charging = false;
  static Uint32 bat_ticks = 0;
  const Uint32 now_ticks = SDL_GetTicks();
  if (bat < 0 || now_ticks - bat_ticks > 5000) {
    bat = read_battery_percent();
    charging = battery_charging();
    bat_ticks = now_ticks;
  }
  if (cfg_.show_battery_percent) {
    const std::string bat_str = std::to_string(bat) + "%";
    // Green while the charger is connected and charging.
    const Color4 bat_color = charging ? Color4{0.45f, 0.95f, 0.45f, 0.95f} : Color4{1.0f, 1.0f, 1.0f, 0.95f};
    r.draw_text(bat_str, rx, 14.0f, 20, bat_color, false, true);
    rx -= static_cast<float>(r.measure_text_width(bat_str, 20)) + 10.0f;
  }
  // Pre-scaled *_sm icons drawn at their native pixel size stay sharp; the
  // 64 px originals blur when filtered down to ~20 px.
  const std::string icons = cfg_.assets_root + "/icons/";
  const char* bat_icon = (bat > 65) ? "status_bat_full_sm.png"
                                    : (bat > 25 ? "status_bat_med_sm.png" : "status_bat_low_sm.png");
  draw_icon_fit(r, icons + bat_icon, rx - 16.0f, cy, 32.0f, 15.0f, 0.95f);
  rx -= 32.0f + 16.0f;
  draw_icon_fit(r, icons + "status_bt_sm.png", rx - 8.0f, cy, 16.0f, 22.0f, 0.95f);
  rx -= 16.0f + 16.0f;
  draw_icon_fit(r, icons + "status_wifi_sm.png", rx - 12.0f, cy, 24.0f, 20.0f, 0.95f);
  rx -= 24.0f + 16.0f;
  if (cfg_.show_status_cpu) {
    r.draw_text(to_string(cfg_.cpu_profile), rx, 15.0f, 18, {1.0f, 1.0f, 1.0f, 0.85f}, false,
                true);
  }
}

void XmbApp::render_settings_page(Renderer& r) {
  const SettingsEntryInfo* entry = find_settings_entry(settings_page_);
  const std::vector<SettingRow> rows = build_settings_rows(settings_page_);
  const int count = static_cast<int>(rows.size());

  // Left: the Settings column collapsed onto the axis with the opened entry.
  r.draw_category_icon(CategoryIcon::Settings, kAxisX, kCatRowY, kCatIconSize * 1.2f,
                       {1.0f, 1.0f, 1.0f, 0.9f});
  if (entry) {
    const std::string icon = entry->icon[0] ? cfg_.assets_root + "/icons/" + entry->icon : "";
    draw_icon_fit(r, icon, kAxisX, kLineY, 120.0f, 120.0f, 0.9f);
  }

  // Right: page title, then the rows; the focused row sits on the hairline
  // with its value below it, like a focused XMB item.
  if (entry) {
    r.draw_text(tr(cfg_.language, entry->key), kInfoX, 96.0f, 18, {1.0f, 1.0f, 1.0f, 0.85f});
  }
  r.draw_rect(kInfoX, kLineY - 1.25f, Renderer::kWidth - kInfoX, 2.5f, kLineColor);

  constexpr float kFocusTop = 318.0f;
  constexpr float kFirstAbove = 270.0f;
  constexpr float kFirstBelow = 432.0f;
  constexpr float kPitch = 44.0f;
  auto row_y = [&](float d) {
    if (d >= 0.0f) {
      return d <= 1.0f ? lerp(kFocusTop, kFirstBelow, d) : kFirstBelow + (d - 1.0f) * kPitch;
    }
    return d >= -1.0f ? lerp(kFocusTop, kFirstAbove, -d) : kFirstAbove + (d + 1.0f) * kPitch;
  };
  const float value_right = Renderer::kWidth - 48.0f;

  for (int i = 0; i < count; ++i) {
    const float d = static_cast<float>(i) - settings_smooth_;
    const float y = row_y(d);
    if (y < 128.0f || y > Renderer::kHeight - 80.0f) continue;
    const SettingRow& row = rows[i];
    if (i == settings_cursor_) {
      r.draw_text(fit_text(r, row.label, 30, kInfoMaxW), kInfoX, y, 30, kWhite);
      const std::string value =
          row.value.empty() ? std::string(tr(cfg_.language, "help.open")) : "<  " + row.value + "  >";
      r.draw_text(fit_text(r, value, 24, kInfoMaxW), kInfoX, kLineY + 14.0f, 24,
                  {1.0f, 1.0f, 1.0f, 0.92f});
    } else {
      const float alpha = std::clamp(0.9f - (std::abs(d) - 1.0f) * 0.12f, 0.35f, 0.9f);
      r.draw_text(fit_text(r, row.label, 22, kInfoMaxW * 0.62f), kInfoX, y, 22,
                  {1.0f, 1.0f, 1.0f, alpha});
      if (!row.value.empty()) {
        r.draw_text(fit_text(r, row.value, 22, kInfoMaxW * 0.34f), value_right, y, 22,
                    {1.0f, 1.0f, 1.0f, alpha * 0.85f}, false, true);
      }
    }
  }

  const bool action_row = count > 0 && rows[std::clamp(settings_cursor_, 0, count - 1)].value.empty();
  draw_bottom_bar(r, tr(cfg_.language, action_row ? "help.open" : "help.select"),
                  tr(cfg_.language, "help.back"), "", tr(cfg_.language, "help.sub_right"));
}

void XmbApp::render_home_confirm(Renderer& r) {
  if (!home_confirm_open_) return;
  r.draw_rect(0.0f, 0.0f, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.62f});
  r.draw_rounded_rect(320.0f, 220.0f, 640.0f, 240.0f, style::kRadius, style::kSurface);
  r.draw_text(tr(cfg_.language, "home.title"), Renderer::kWidth * 0.5f, 256.0f, 24,
              {1.0f, 1.0f, 1.0f, 1.0f}, true);
  r.draw_text(fit_text(r, tr(cfg_.language, "home.desc"), 16, 600.0f), Renderer::kWidth * 0.5f,
              304.0f, 16, {0.80f, 0.80f, 0.80f, 0.90f}, true);

  draw_ui_button(r, 490.0f, 386.0f, 180.0f, 46.0f, tr(cfg_.language, "home.ok"),
                 home_confirm_cursor_ == 0);
  draw_ui_button(r, 790.0f, 386.0f, 180.0f, 46.0f, tr(cfg_.language, "home.cancel"),
                 home_confirm_cursor_ == 1);
  draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "", "");
}

void XmbApp::render_game_options(Renderer& r) {
  if (!game_options_open_) return;

  std::string target_title;
  bool is_fav = false;
  {
    std::lock_guard<std::mutex> lock(games_mutex_);
    if (game_options_target_idx_ >= 0 &&
        game_options_target_idx_ < static_cast<int>(games_.size())) {
      target_title = games_[game_options_target_idx_].title;
      is_fav = is_game_favorite(games_[game_options_target_idx_]);
    }
  }

  r.draw_rect(0.0f, 0.0f, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.62f});

  if (!game_options_confirm_) {
    const float pw = 540.0f;
    const float ph = game_options_is_port_ ? 256.0f : 312.0f;
    const float px = (Renderer::kWidth - pw) * 0.5f;
    const float py = (Renderer::kHeight - ph) * 0.5f - 12.0f;
    r.draw_rounded_rect(px, py, pw, ph, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "gameopt.title"), Renderer::kWidth * 0.5f, py + 24.0f, 22,
                {1.0f, 1.0f, 1.0f, 1.0f}, true);
    r.draw_text(fit_text(r, target_title, 16, pw - 48.0f), Renderer::kWidth * 0.5f, py + 58.0f, 16,
                {0.76f, 0.84f, 0.96f, 0.92f}, true);
    r.draw_rect(px + 28.0f, py + 88.0f, pw - 56.0f, 1.5f, {1.0f, 1.0f, 1.0f, 0.16f});

    draw_ui_button(r, Renderer::kWidth * 0.5f, py + 132.0f, pw - 72.0f, 44.0f,
                   tr(cfg_.language, is_fav ? "gameopt.fav_remove" : "gameopt.fav_add"),
                   game_options_cursor_ == 0);
    if (!game_options_is_port_) {
      draw_ui_button(r, Renderer::kWidth * 0.5f, py + 190.0f, pw - 72.0f, 44.0f,
                     tr(cfg_.language, "gameopt.rescrape"), game_options_cursor_ == 1);
      draw_ui_button(r, Renderer::kWidth * 0.5f, py + 248.0f, pw - 72.0f, 44.0f,
                     tr(cfg_.language, "gameopt.delete_game"), game_options_cursor_ == 2);
    } else {
      draw_ui_button(r, Renderer::kWidth * 0.5f, py + 190.0f, pw - 72.0f, 44.0f,
                     tr(cfg_.language, "gameopt.uninstall_port"), game_options_cursor_ == 1);
    }
    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "", "");
  } else {
    r.draw_rounded_rect(300.0f, 204.0f, 680.0f, 276.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language,
                   game_options_is_port_ ? "gameopt.confirm_uninstall_title"
                                         : "gameopt.confirm_delete_title"),
                Renderer::kWidth * 0.5f, 236.0f, 24, {1.0f, 0.55f, 0.55f, 1.0f}, true);
    r.draw_text(fit_text(r, target_title, 18, 620.0f), Renderer::kWidth * 0.5f, 280.0f, 18,
                {1.0f, 1.0f, 1.0f, 0.98f}, true);
    r.draw_text(fit_text(r,
                         tr(cfg_.language, game_options_is_port_ ? "gameopt.confirm_uninstall_port_desc"
                                                                 : "gameopt.confirm_delete_desc"),
                         15, 620.0f),
                Renderer::kWidth * 0.5f, 318.0f, 15, {0.80f, 0.80f, 0.80f, 0.90f}, true);

    draw_ui_button(r, 480.0f, 412.0f, 210.0f, 46.0f,
                   tr(cfg_.language,
                      game_options_is_port_ ? "gameopt.confirm_uninstall_btn"
                                            : "gameopt.confirm_delete_btn"),
                   game_options_cursor_ == 0);
    draw_ui_button(r, 800.0f, 412.0f, 210.0f, 46.0f, tr(cfg_.language, "home.cancel"),
                   game_options_cursor_ == 1);
    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "", "");
  }
}

void XmbApp::render_music_search_overlay(Renderer& r) {
  if (brick_mode()) {
    if (music_search_open_) render_brick_music_search(r);
    return;
  }
  if (!music_search_open_) return;
  r.draw_rect(0.0f, 0.0f, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.68f});
  r.draw_rounded_rect(140.0f, 84.0f, 1000.0f, 540.0f, style::kRadius, style::kSurface);
  r.draw_text(tr(cfg_.language, "music.search_title"), 180.0f, 112.0f, 24, {1.0f, 1.0f, 1.0f, 1.0f});
  const std::string res_str = std::to_string(visible_music_indices_.size()) + " " +
                              tr(cfg_.language, "music.results");
  r.draw_text(res_str, 1100.0f, 118.0f, 18, {0.72f, 0.86f, 1.0f, 0.92f}, false, true);

  r.draw_rounded_rect(180.0f, 158.0f, 920.0f, 46.0f, style::kRadius, {0.08f, 0.10f, 0.14f, 0.95f});
  const std::string shown = music_search_query_.empty()
                                ? std::string(tr(cfg_.language, "music.search_hint"))
                                : (music_search_query_ + "_");
  r.draw_text(fit_text(r, shown, 22, 880.0f), 198.0f, 169.0f, 22,
              music_search_query_.empty() ? Color4{0.65f, 0.70f, 0.78f, 0.75f}
                                          : Color4{1.0f, 1.0f, 1.0f, 1.0f});
  render_wifi_osk(r, 228.0f);
  draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"),
                  tr(cfg_.language, "help.clear"), tr(cfg_.language, "help.osk_right"));
}

void XmbApp::render_music_delete_confirm(Renderer& r) {
  if (!music_delete_confirm_open_) return;
  if (brick_mode()) {
    render_brick_music_delete(r);
    return;
  }
  std::string title;
  if (music_delete_target_idx_ >= 0 &&
      music_delete_target_idx_ < static_cast<int>(music_.size())) {
    title = music_[music_delete_target_idx_].display_name;
  }
  r.draw_rect(0.0f, 0.0f, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.62f});
  r.draw_rounded_rect(300.0f, 204.0f, 680.0f, 276.0f, style::kRadius, style::kSurface);
  r.draw_text(tr(cfg_.language, "music.confirm_delete_title"), Renderer::kWidth * 0.5f, 236.0f, 24,
              {1.0f, 0.55f, 0.55f, 1.0f}, true);
  r.draw_text(fit_text(r, title, 18, 620.0f), Renderer::kWidth * 0.5f, 280.0f, 18,
              {1.0f, 1.0f, 1.0f, 0.98f}, true);
  r.draw_text(fit_text(r, tr(cfg_.language, "music.confirm_delete_desc"), 15, 620.0f),
              Renderer::kWidth * 0.5f, 318.0f, 15, {0.80f, 0.80f, 0.80f, 0.90f}, true);
  draw_ui_button(r, 480.0f, 412.0f, 210.0f, 46.0f, tr(cfg_.language, "gameopt.confirm_delete_btn"),
                 music_delete_cursor_ == 0);
  draw_ui_button(r, 800.0f, 412.0f, 210.0f, 46.0f, tr(cfg_.language, "home.cancel"),
                 music_delete_cursor_ == 1);
  draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "", "");
}

void XmbApp::render(Renderer& r) {
  r.begin_frame();
  {
    // Pixel themes of PortalRetro use the pixel font everywhere.
    const bool pixel = brick_mode() && brick_theme(cfg_.brick_theme).pixel;
    const std::string pf = cfg_.assets_root + "/fonts/PixelifySans.ttf";
    r.set_ui_font(pixel ? pf : "", pixel ? pf : "", pixel);
  }
  suppress_help_bar_ =
      home_confirm_open_ || game_options_open_ || music_search_open_ || music_delete_confirm_open_;
  render_active_screen(r);
  suppress_help_bar_ = false;

  if (brick_mode()) {
    render_game_options(r);
    render_music_search_overlay(r);
    render_music_delete_confirm(r);
    render_brick_overlays(r);
    return;
  }
  if (toast_timer_ > 0.0f && !toast_msg_.empty()) {
    // One line per '\n' (app messages can have up to three); the box grows upwards.
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (lines.size() < 3) {
      const auto nl = toast_msg_.find('\n', start);
      lines.push_back(toast_msg_.substr(start, nl == std::string::npos ? std::string::npos : nl - start));
      if (nl == std::string::npos) break;
      start = nl + 1;
    }
    float w = 640.0f;
    for (const auto& l : lines) w = std::max(w, static_cast<float>(r.measure_text_width(l, 17)) + 48.0f);
    w = std::min(w, 1200.0f);
    const float extra = 24.0f * static_cast<float>(lines.size() - 1);
    const float top = Renderer::kHeight - 102.0f - extra;
    r.draw_rounded_rect((Renderer::kWidth - w) * 0.5f, top, w, 42.0f + extra, style::kRadius, style::kSurface);
    for (std::size_t i = 0; i < lines.size(); ++i) {
      r.draw_text(lines[i], Renderer::kWidth * 0.5f, top + 11.0f + 24.0f * static_cast<float>(i), 17,
                  {1.0f, 1.0f, 1.0f, 1.0f}, true);
    }
  }

  render_game_options(r);
  render_music_search_overlay(r);
  render_music_delete_confirm(r);
  render_home_confirm(r);
  render_volume_indicator(r);
  render_brightness_indicator(r);
}

namespace {
std::string read_volume_notify() {
  std::ifstream f("/tmp/portal_volume");
  std::string s;
  std::getline(f, s);
  return s;
}
}  // namespace

void XmbApp::poll_volume_indicator(float dt) {
  if (volume_osd_timer_ > 0.0f) volume_osd_timer_ = std::max(0.0f, volume_osd_timer_ - dt);
  volume_poll_ -= dt;
  if (volume_poll_ > 0.0f) return;
  volume_poll_ = 0.08f;
  const std::string s = read_volume_notify();
  if (s == volume_seen_) return;
  const bool first = volume_seen_.empty() && time_sec_ < 0.5f;
  volume_seen_ = s;
  if (s.empty() || first) return;  // no indicator for the state found at start
  volume_osd_level_ = std::clamp(std::atoi(s.c_str()), 0, 20);
  volume_osd_timer_ = 1.6f;
}

void XmbApp::render_volume_indicator(Renderer& r) {
  if (volume_osd_timer_ <= 0.0f) return;
  const float a = std::min(1.0f, volume_osd_timer_ / 0.25f);
  constexpr int kSteps = 20;
  constexpr float kW = 420.0f, kH = 54.0f;
  const float x = (Renderer::kWidth - kW) * 0.5f;
  const float y = 64.0f;
  Color4 bg = style::kSurface;
  bg.a *= a;
  r.draw_rounded_rect(x, y, kW, kH, style::kRadius, bg);
  r.draw_text(tr(cfg_.language, "vol.label"), x + 18.0f, y + 16.0f, 17, {1.0f, 1.0f, 1.0f, a});
  const float bar_x = x + 150.0f;
  const float seg_w = 9.0f, gap = 3.0f, seg_h = 18.0f;
  for (int i = 0; i < kSteps; ++i) {
    const bool on = i < volume_osd_level_;
    r.draw_rect(bar_x + i * (seg_w + gap), y + (kH - seg_h) * 0.5f, seg_w, seg_h,
                {1.0f, 1.0f, 1.0f, (on ? 0.95f : 0.18f) * a});
  }
}

void XmbApp::poll_brightness_indicator(float dt) {
  if (brightness_osd_timer_ > 0.0f) {
    brightness_osd_timer_ = std::max(0.0f, brightness_osd_timer_ - dt);
  }
  brightness_poll_ -= dt;
  if (brightness_poll_ > 0.0f) return;
  brightness_poll_ = 0.08f;
  std::ifstream f("/tmp/portal_brightness");
  std::string s;
  std::getline(f, s);
  if (s == brightness_seen_) return;
  const bool first = brightness_seen_.empty() && time_sec_ < 0.5f;
  brightness_seen_ = s;
  if (s.empty() || first) return;
  brightness_osd_level_ = std::clamp(std::atoi(s.c_str()), 1, 10);
  brightness_osd_timer_ = 1.6f;
  idle_sec_ = 0.0f;
  screen_dimmed_ = false;
}

void XmbApp::render_brightness_indicator(Renderer& r) {
  if (brightness_osd_timer_ <= 0.0f) return;
  const float a = std::min(1.0f, brightness_osd_timer_ / 0.25f);
  constexpr int kSteps = 10;
  constexpr float kW = 420.0f, kH = 54.0f;
  const float x = (Renderer::kWidth - kW) * 0.5f;
  const float y = (volume_osd_timer_ > 0.0f) ? 126.0f : 64.0f;
  Color4 bg = style::kSurface;
  bg.a *= a;
  r.draw_rounded_rect(x, y, kW, kH, style::kRadius, bg);
  r.draw_text(tr(cfg_.language, "bright.label"), x + 18.0f, y + 16.0f, 17, {1.0f, 1.0f, 1.0f, a});
  const float bar_x = x + 150.0f;
  const float seg_w = 21.0f, gap = 3.0f, seg_h = 18.0f;
  for (int i = 0; i < kSteps; ++i) {
    const bool on = i < brightness_osd_level_;
    r.draw_rect(bar_x + i * (seg_w + gap), y + (kH - seg_h) * 0.5f, seg_w, seg_h,
                {1.0f, 0.94f, 0.72f, (on ? 0.96f : 0.18f) * a});
  }
}

void XmbApp::update_idle_sleep(float dt, const InputState& input) {
  const bool busy =
      music_playing_ || usb_mtp_active() || resize_ui_mode_ || ota_ui_mode_ || update_busy() ||
      screen_ == AppScreen::Coldboot || screen_ == AppScreen::Gameboot ||
      screen_ == AppScreen::SetupWizard || screen_ == AppScreen::ExpandingSdView;

  bool any_input = false;
  for (int i = 0; i < static_cast<int>(Action::Count); ++i) {
    const auto act = static_cast<Action>(i);
    if (input.is_pressed(act) || input.is_held(act)) {
      any_input = true;
      break;
    }
  }

  if (any_input || busy) {
    idle_sec_ = 0.0f;
    if (screen_dimmed_) {
      screen_dimmed_ = false;
      std::ofstream f("/tmp/portal_brightness_cmd", std::ios::trunc);
      if (f.is_open()) f << "restore\n";
    }
    return;
  }

  idle_sec_ += dt;
  if (cfg_.screen_dim_sec > 0 && !screen_dimmed_ &&
      idle_sec_ >= static_cast<float>(cfg_.screen_dim_sec)) {
    screen_dimmed_ = true;
    std::ofstream f("/tmp/portal_brightness_cmd", std::ios::trunc);
    if (f.is_open()) f << "dim\n";
  }
  if (cfg_.auto_sleep_min > 0 &&
      idle_sec_ >= static_cast<float>(cfg_.auto_sleep_min) * 60.0f) {
    idle_sec_ = 0.0f;
    screen_dimmed_ = false;
    std::ofstream f("/tmp/portal_power_cmd", std::ios::trunc);
    if (f.is_open()) f << "suspend\n";
  }
}

// On-screen keyboard for Wi-Fi passwords in PortalRetro look (layout and
// input of handle_wifi_osk_input).
void XmbApp::render_brick_osk(Renderer& r, float y) {
  const std::string shown = osk_show_pass_ ? wifi_password_ : std::string(wifi_password_.size(), '*');
  render_brick_osk(r, y, tr(cfg_.language, "wifi.password") + wifi_target_ssid_, shown, tr(cfg_.language, "wifi.osk_hint"));
}

void XmbApp::render_brick_osk(Renderer& r, float y, const std::string& label, const std::string& text,
                              const std::string& hint) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  static const char* kLower[4] = {"1234567890-", "qwertyuiop_", "asdfghjkl.@", "zxcvbnm"};
  static const char* kUpper[4] = {"!@#$%^&*()_", "QWERTYUIOP+", "ASDFGHJKL:,", "ZXCVBNM"};
  const float x0 = brick::kMargin, w = brick::width() - 2.0f * brick::kMargin;
  r.draw_text(brick::fit(r, label, 19, w), x0, y, 19, th.sub);
  brick::card(r, th, x0, y + 32.0f, w, 50.0f, true);
  r.draw_text(brick::fit(r, text + "_", 22, w - 40.0f), x0 + 20.0f, y + 44.0f, 22, th.text);
  const float gap = 8.0f;
  const float key_w = (w - gap * 10.0f) / 11.0f, key_h = 58.0f;
  const float gy = y + 104.0f;
  for (int row = 0; row < 4; ++row) {
    const char* keys = osk_shift_ ? kUpper[row] : kLower[row];
    for (int col = 0; col < 11; ++col) {
      std::string label;
      if (row == 3 && col == 7) label = osk_shift_ ? "ABC" : "abc";
      else if (row == 3 && col == 8) label = "SPC";
      else if (row == 3 && col == 9) label = "DEL";
      else if (row == 3 && col == 10) label = "OK";
      else if (col < static_cast<int>(std::strlen(keys))) label = std::string(1, keys[col]);
      const float kx = x0 + col * (key_w + gap), ky = gy + row * (key_h + gap);
      const bool sel = row == osk_row_ && col == osk_col_;
      brick::card(r, th, kx, ky, key_w, key_h, sel);
      r.draw_text(label, kx + key_w * 0.5f, ky + 17.0f, label.size() > 1 ? 16 : 21, sel ? th.text : th.sub, true);
      if (sel) brick::focus(r, th, kx, ky, key_w, key_h, th.accent[3]);
    }
  }
  r.draw_text(brick::fit(r, hint, 16, w), x0, gy + 4 * (key_h + gap) + 8.0f, 16, th.dim);
}

// First-time setup in PortalRetro look (brick mode); the steps and their
// input are those of the XMB setup, except step 5 (index 4): PortalRetro
// themes instead of XMB themes.
void XmbApp::render_brick_setup(Renderer& r) {
  const Language lang = cfg_.language;
  auto t = [lang](const char* key) { return std::string(tr(lang, key)); };
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const char* step_keys[7] = {"setup.step1", "setup.step2", "setup.step3", "setup.step4",
                              "setup.step5", "setup.step6", "setup.step7"};
  char pos[16];
  std::snprintf(pos, sizeof(pos), "%d / 7", setup_step_ + 1);
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, t("setup.welcome"), pos, setup_step_ & 3);
  const float W = brick::width();
  const float x0 = brick::kMargin, w = W - 2.0f * brick::kMargin;
  r.draw_text(brick::fit(r, t(step_keys[setup_step_]), 18, w), x0, brick::kContentY - 6.0f, 18, th.sub);
  const float list_y = brick::kContentY + 30.0f;
  const int acc = setup_step_ & 3;
  auto next_row = [&](const char* key) {
    return brick::Row{"", t(key), "", "", ">", brick::Tone::Accent, true};
  };
  std::vector<brick::Row> rows;
  int cursor = setup_cursor_;

  switch (setup_step_) {
    case 0:
      for (int i = 0; i < static_cast<int>(Language::Count); ++i) {
        const auto l = static_cast<Language>(i);
        std::string label = language_native_name(l);
        if (l == Language::English) label += " (Default)";
        rows.push_back({"", label, "", "", "", brick::Tone::Dim, true});
      }
      break;
    case 1:
      if (wifi_entering_pass_) {
        render_brick_osk(r, list_y);
        brick::page_end(r, th, {{ok_button(), t("help.select")}, {back_button(), t("help.back")}}, "");
        return;
      }
      for (const auto& net : wifi_list_) {
        rows.push_back({"", net.ssid, net.connected ? t("wifi.connected") : "", "",
                        std::to_string(net.signal) + "%", net.connected ? brick::Tone::Good : brick::Tone::Dim,
                        true});
      }
      rows.push_back({"", t("wifi.rescan"), wifi_scanning_ ? t("wifi.scanning") : wifi_status_, "", "",
                      brick::Tone::Dim, true});
      rows.push_back(next_row("common.next"));
      break;
    case 2: {
      const std::string st =
          update_info_.checked
              ? (update_info_.available ? t("upd.available") + update_info_.latest_version : t("upd.uptodate"))
              : (update_info_.error.empty() ? t("upd.press_confirm") : update_info_.error);
      brick::card(r, th, x0, list_y, w, 84.0f, false);
      r.draw_text(brick::fit(r, st, 20, w - 40.0f), x0 + 22.0f, list_y + 14.0f, 20, th.text);
      r.draw_text(brick::fit(r, "v" + std::string(kPortalOsVersion) + "  •  " + cfg_.update_repo, 15, w - 40.0f),
                  x0 + 22.0f, list_y + 50.0f, 15, th.dim);
      if (update_busy()) {
        brick::card(r, th, x0, list_y + 104.0f, w, 130.0f, false);
        draw_update_task(r, x0 + 22.0f, list_y + 122.0f, w - 44.0f);
        brick::page_end(r, th, {}, "");
        return;
      }
      rows.push_back({"", t("upd.check"), "", "", "", brick::Tone::Dim, true});
      if (update_info_.available) rows.push_back({"", t("upd.download"), "", "", "", brick::Tone::Accent, true});
      rows.push_back(next_row("common.next"));
      brick::list(r, th, rows, cursor, list_y + 104.0f, 70.0f, acc);
      brick::page_end(r, th, {{ok_button(), t("help.next")}, {back_button(), t("help.back")}}, "");
      return;
    }
    case 3: {
      const std::pair<const char*, std::string> fields[6] = {
          {"setup.year", std::to_string(setup_year_)},   {"setup.month", std::to_string(setup_month_)},
          {"setup.day", std::to_string(setup_day_)},     {"setup.hour", std::to_string(setup_hour_)},
          {"setup.minute", std::to_string(setup_minute_)},
          {"setup.clockfmt", t(cfg_.clock_12h ? "status.clock_12" : "status.clock_24")},
      };
      for (int i = 0; i < 6; ++i) {
        const bool sel = i == setup_cursor_;
        rows.push_back({"", t(fields[i].first), "", "", sel ? "<  " + fields[i].second + "  >" : fields[i].second,
                        sel ? brick::Tone::Accent : brick::Tone::Text, true});
      }
      rows.push_back(next_row("common.next"));
      break;
    }
    case 4: {
      const bool german = lang == Language::German;
      for (const auto& bt : brick_themes()) {
        rows.push_back({"", brick_theme_name(bt, german), "", "", "", brick::Tone::Dim, true});
      }
      cursor = brick_theme_index(cfg_.brick_theme);
      break;
    }
    case 5: {
      r.draw_text(brick::fit(r, t("setup.step4_note"), 15, w), x0, list_y - 8.0f, 15, th.dim);
      const int n = static_cast<int>(setup_app_indices_.size());
      for (int i = 0; i < n; ++i) {
        const auto& app = app_catalog_[setup_app_indices_[i]];
        rows.push_back({"", std::string(setup_app_selected_[i] ? "[x]  " : "[ ]  ") + app.manifest.name.get(app_lang()),
                        app.manifest.description.get(app_lang()), "", "", brick::Tone::Dim, true});
      }
      if (n == 0) {
        r.draw_text(t("setup.no_apps"), W * 0.5f, 340.0f, 19, th.sub, true);
      }
      rows.push_back(next_row("common.next"));
      brick::list(r, th, rows, cursor, list_y + 20.0f, 80.0f, acc);
      brick::page_end(r, th, {{ok_button(), t("help.next")}, {back_button(), t("help.back")}}, "");
      return;
    }
    default: {
      const std::pair<const char*, const char*> controls[7] = {
          {"ctrl.dpad", "brick.ctrl_dpad_desc"}, {"ctrl.confirm", "ctrl.confirm_desc"},
          {"ctrl.cancel", "ctrl.cancel_desc"},   {"ctrl.options", "ctrl.options_desc"},
          {"ctrl.lr", "brick.ctrl_lr_desc"},     {"ctrl.vsh", "ctrl.vsh_desc"},
          {"ctrl.home", "ctrl.home_desc"},
      };
      for (const auto& [k, d] : controls) {
#ifdef PORTAL_TARGET_A133P
        if (std::string(k) == "ctrl.home") continue;  // no HOME button
#endif
        rows.push_back({"", t(k), "", "", t(d), brick::Tone::Text, false});
      }
      rows.push_back(next_row("common.finish"));
      cursor = static_cast<int>(rows.size()) - 1;
      brick::list(r, th, rows, cursor, list_y, 62.0f, acc);
      brick::page_end(r, th, {{ok_button(), t("common.finish")}, {back_button(), t("help.back")}}, "");
      return;
    }
  }
  brick::list(r, th, rows, cursor, list_y, 66.0f, acc);
  brick::page_end(r, th, {{ok_button(), t("help.next")}, {setup_step_ > 0 ? back_button() : "", setup_step_ > 0 ? t("help.back") : ""}},
                  "");
}

// Input test in PortalRetro look: the Brick's buttons (no sticks there).
void XmbApp::render_brick_input_test(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const std::string cname = input_mgr_ ? input_mgr_->controller_name() : "Unknown";
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, tr(cfg_.language, "inputtest.title"), cname, 1);
  const float W = brick::width(), cx = W * 0.5f;
  auto pad = [&](float x, float y, float w, float h, const char* label, bool on, int acc) {
    if (on) {
      r.draw_rounded_rect(x, y, w, h, th.pixel ? 0.0f : th.radius, th.accent[acc & 3]);
    } else {
      brick::card(r, th, x, y, w, h, false);
    }
    r.draw_text(label, x + w * 0.5f, y + h * 0.5f - 11.0f, 18, on ? th.on_accent : th.sub, true);
  };
  const InputState& in = last_input_;
  const float top = brick::kContentY + 4.0f;
  pad(brick::kMargin, top, 110.0f, 44.0f, "L2", in.is_held(Action::L2) || in.l2_axis > 8000, 0);
  pad(brick::kMargin + 122.0f, top, 110.0f, 44.0f, "L1", in.is_held(Action::L1), 0);
  pad(W - brick::kMargin - 232.0f, top, 110.0f, 44.0f, "R1", in.is_held(Action::R1), 0);
  pad(W - brick::kMargin - 110.0f, top, 110.0f, 44.0f, "R2", in.is_held(Action::R2) || in.r2_axis > 8000, 0);

  // D-pad left, face buttons right (north X, west Y, east A, south B).
  const float dy = top + 90.0f, k = 62.0f, g = 6.0f;
  const float dx = brick::kMargin + 40.0f;
  pad(dx + k + g, dy, k, k, "UP", in.is_held(Action::Up), 1);
  pad(dx, dy + k + g, k, k, "LT", in.is_held(Action::Left), 1);
  pad(dx + 2 * (k + g), dy + k + g, k, k, "RT", in.is_held(Action::Right), 1);
  pad(dx + k + g, dy + 2 * (k + g), k, k, "DN", in.is_held(Action::Down), 1);
  const bool north = in.is_held(Action::Options) || in.raw_btn_held[SDL_CONTROLLER_BUTTON_Y];
  const bool west = in.is_held(Action::Square) || in.raw_btn_held[SDL_CONTROLLER_BUTTON_X];
  const bool east = in.raw_btn_held[SDL_CONTROLLER_BUTTON_B] || (!cfg_.swap_xo && in.is_held(Action::Confirm));
  const bool south = in.raw_btn_held[SDL_CONTROLLER_BUTTON_A] || (!cfg_.swap_xo && in.is_held(Action::Cancel));
  const float fx = W - brick::kMargin - 40.0f - 3 * k - 2 * g;
  pad(fx + k + g, dy, k, k, "X", north, 2);
  pad(fx, dy + k + g, k, k, "Y", west, 2);
  pad(fx + 2 * (k + g), dy + k + g, k, k, "A", east, 2);
  pad(fx + k + g, dy + 2 * (k + g), k, k, "B", south, 2);

  // System buttons in the middle.
  const float bw = 150.0f;
  pad(cx - bw - 8.0f, dy + 20.0f, bw, 46.0f, "SELECT", in.is_held(Action::VshMenu), 3);
  pad(cx + 8.0f, dy + 20.0f, bw, 46.0f, "START", in.is_held(Action::Start), 3);
#ifdef PORTAL_TARGET_A133P
  pad(cx - bw * 0.5f, dy + 82.0f, bw, 46.0f, "MENU", in.is_held(Action::Menu), 3);
#else
  pad(cx - bw - 8.0f, dy + 82.0f, bw, 46.0f, "MENU", in.is_held(Action::Menu), 3);
  pad(cx + 8.0f, dy + 82.0f, bw, 46.0f, "HOME", in.is_held(Action::Home), 3);
#endif

  float ty = dy + 3 * (k + g) + 30.0f;
#ifndef PORTAL_TARGET_TG3040
  // Sticks: a box with the position as a dot (+ L3/R3).
  auto stick = [&](float x, int ax, int ay, const char* label, bool click) {
    const float s = 110.0f;
    brick::card(r, th, x, ty, s, s, false);
    const float px = x + s * 0.5f + ax / 32768.0f * (s * 0.5f - 14.0f);
    const float py = ty + s * 0.5f + ay / 32768.0f * (s * 0.5f - 14.0f);
    r.draw_rounded_rect(px - 10.0f, py - 10.0f, 20.0f, 20.0f, 10.0f, click ? th.accent[1] : th.text);
    r.draw_text(label, x + s * 0.5f, ty + s + 6.0f, 15, th.dim, true);
  };
  stick(brick::kMargin + 60.0f, in.analog_x, in.analog_y, "L3", in.is_held(Action::L3));
  stick(W - brick::kMargin - 170.0f, in.right_x, in.right_y, "R3", in.is_held(Action::R3));
  ty += 20.0f;
#endif
  std::string raw = "SDL: ";
  for (std::size_t b = 0; b < in.raw_btn_held.size(); ++b) {
    if (in.raw_btn_held[b]) raw += "[" + std::to_string(b) + "] ";
  }
  r.draw_text(raw, cx, ty + 10.0f, 16, th.dim, true);
  r.draw_text("L2 " + std::to_string(in.l2_axis) + "   R2 " + std::to_string(in.r2_axis), cx, ty + 36.0f, 16,
              th.dim, true);
  brick::page_end(r, th, {}, tr(cfg_.language, "inputtest.exit"));
}

// Toasts, volume and brightness and the HOME dialog in PortalRetro look.
void XmbApp::render_brick_overlays(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const float W = brick::width();
  r.set_logical_size(static_cast<int>(W), static_cast<int>(brick::kHeight));
  if (toast_timer_ > 0.0f && !toast_msg_.empty()) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (lines.size() < 3) {
      const auto nl = toast_msg_.find('\n', start);
      lines.push_back(toast_msg_.substr(start, nl == std::string::npos ? std::string::npos : nl - start));
      if (nl == std::string::npos) break;
      start = nl + 1;
    }
    float w = 480.0f;
    for (const auto& l : lines) w = std::max(w, static_cast<float>(r.measure_text_width(l, 18)) + 56.0f);
    w = std::min(w, W - 2.0f * brick::kMargin);
    const float h = 30.0f + 26.0f * lines.size();
    const float x = (W - w) * 0.5f, y = brick::kFooterY - 20.0f - h;
    brick::card(r, th, x, y, w, h, true);
    r.draw_rect(x, y, 6.0f, h, th.accent[3]);
    for (std::size_t i = 0; i < lines.size(); ++i) {
      r.draw_text(brick::fit(r, lines[i], 18, w - 40.0f), W * 0.5f + 3.0f, y + 15.0f + 26.0f * i, 18, th.text, true);
    }
  }
  auto level_bar = [&](float y, const std::string& label, int level, int steps, Color4 col, float timer) {
    const float a = std::min(1.0f, timer / 0.25f);
    const float w = 440.0f, h = 54.0f, x = (W - w) * 0.5f;
    brick::card(r, th, x, y, w, h, true, a);
    r.draw_text(label, x + 20.0f, y + 16.0f, 17, {th.text.r, th.text.g, th.text.b, a});
    const float bx = x + 150.0f, bw = w - 170.0f, gap = 3.0f;
    const float seg = (bw - gap * (steps - 1)) / steps;
    for (int i = 0; i < steps; ++i) {
      Color4 c = i < level ? col : th.dim;
      c.a = (i < level ? 1.0f : 0.25f) * a;
      r.draw_rect(bx + i * (seg + gap), y + 18.0f, seg, 18.0f, c);
    }
  };
  if (volume_osd_timer_ > 0.0f) {
    level_bar(82.0f, tr(cfg_.language, "vol.label"), volume_osd_level_, 20, th.accent[2], volume_osd_timer_);
  }
  if (brightness_osd_timer_ > 0.0f) {
    level_bar(volume_osd_timer_ > 0.0f ? 146.0f : 82.0f, tr(cfg_.language, "bright.label"), brightness_osd_level_, 10,
              th.accent[1], brightness_osd_timer_);
  }
  if (home_confirm_open_) {
    brick::dialog(r, th, tr(cfg_.language, "home.title"),
                  {tr(cfg_.language, "home.ok"), tr(cfg_.language, "home.cancel")}, home_confirm_cursor_);
  }
  r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
}

// Sub-pages of the System tab in PortalRetro look (brick mode). Input stays
// with the XMB handlers; only the drawing differs. False: not a sub-page.
bool XmbApp::render_brick_subpage(Renderer& r) {
  const Language lang = cfg_.language;
  auto t = [lang](const char* key) { return std::string(tr(lang, key)); };
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const float W = brick::width();
  const std::string help = t("brick.help_menu");

  switch (screen_) {
    case AppScreen::WifiSettingsView: {
      brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, t("wifi.title"),
                        wifi_scanning_ ? t("wifi.scanning") : wifi_status_);
      if (wifi_entering_pass_) {
        render_brick_osk(r, brick::kContentY);
        brick::page_end(r, th, {{ok_button(), t("help.select")}, {back_button(), t("help.back")}}, "");
        return true;
      }
      std::vector<brick::Row> rows;
      for (const auto& net : wifi_list_) {
        brick::Row row;
        row.title = net.ssid;
        if (net.connected) {
          row.sub = t("wifi.connected");
        }
        row.tag = std::to_string(net.signal) + "%";
        row.tone = net.connected ? brick::Tone::Good : brick::Tone::Dim;
        rows.push_back(std::move(row));
      }
      rows.push_back({cfg_.assets_root + "/icons/sub_refresh.png", t("wifi.rescan"), "", "", "", brick::Tone::Dim, true});
      brick::list(r, th, rows, wifi_cursor_, brick::kContentY, 72.0f);
      brick::page_end(r, th, {{ok_button(), t("help.confirm")}, {back_button(), t("help.back")}}, help);
      return true;
    }

    case AppScreen::BluetoothSettingsView: {
      brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, t("bt.title"));
      std::vector<brick::Row> rows;
      rows.push_back({"", t("bt.power"), "", "", t(bt_power_ ? "common.on" : "common.off"),
                      bt_power_ ? brick::Tone::Good : brick::Tone::Dim, true});
      rows.push_back({"", t("bt.scan"), "", "", "", brick::Tone::Dim, true});
      for (const auto& dev : bt_list_) {
        rows.push_back({"", dev.name, dev.connected ? t("wifi.connected") : "", "", "",
                        brick::Tone::Dim, true});
      }
      brick::list(r, th, rows, bt_cursor_, brick::kContentY, 72.0f);
      brick::page_end(r, th, {{ok_button(), t("help.confirm")}, {back_button(), t("help.back")}}, help);
      return true;
    }

    case AppScreen::SystemInfoView: {
      brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, t("set.sysinfo"));
      const std::string hw =
#ifdef PORTAL_TARGET_TG3040
          "Trimui Brick (TG3040) • A133P / PowerVR GE8300";
#elif defined(PORTAL_TARGET_TG5040)
          "Trimui Smart Pro (TG5040) • A133P / PowerVR GE8300";
#else
          "Trimui Smart Pro S (TG5050) • A523 / Mali-G57";
#endif
      const std::pair<std::string, std::string> info[] = {
          {t("sys.software"), std::string("PortalOS v") + kPortalOsVersion},
          {t("sys.hardware"), hw},
          {t("sys.mac"), sysinfo_mac_},
          {t("sys.ip"), sysinfo_ip_},
          {t("sys.wifi"), wifi_status_},
          {t("sys.storage"), sysinfo_storage_},
      };
      std::vector<brick::Row> rows;
      for (const auto& [k, v] : info) rows.push_back({"", k, "", "", v, brick::Tone::Text, false});
      brick::list(r, th, rows, -1, brick::kContentY, 72.0f);
      brick::page_end(r, th, {{back_button(), t("help.back")}}, help);
      return true;
    }

    case AppScreen::UpdateSettingsView: {
      brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, t("upd.title"),
                        "v" + std::string(kPortalOsVersion));
      const float x0 = brick::kMargin, w = W - 2.0f * brick::kMargin;
      float y = brick::kContentY;
      const std::string st =
          update_info_.checked
              ? (update_info_.available ? t("upd.available") + update_info_.latest_version : t("upd.uptodate"))
              : (update_info_.error.empty() ? t("upd.ready") : update_info_.error);
      brick::card(r, th, x0, y, w, 96.0f, false);
      r.draw_text(brick::fit(r, st, 21, w - 40.0f), x0 + 22.0f, y + 16.0f, 21, th.text);
      r.draw_text(brick::fit(r, update_info_.checked && !update_info_.error.empty() ? update_info_.error
                                                                                    : "Repo: " + cfg_.update_repo,
                             16, w - 40.0f),
                  x0 + 22.0f, y + 56.0f, 16, update_info_.error.empty() ? th.dim : th.accent[0]);
      y += 120.0f;
      if (update_busy()) {
        brick::card(r, th, x0, y, w, 130.0f, false);
        draw_update_task(r, x0 + 22.0f, y + 18.0f, w - 44.0f);
        if (update_task_.load() == kUpdateDownloading) {
          brick::page_end(r, th, {}, "");
        } else {
          brick::page_end(r, th, {{back_button(), t("help.back")}}, "");
        }
        return true;
      }
      std::vector<brick::Row> rows;
      rows.push_back({cfg_.assets_root + "/icons/sub_refresh.png", t("upd.check"), "", "", "", brick::Tone::Dim, true});
      if (update_info_.available && !update_info_.download_url.empty()) {
        rows.push_back({cfg_.assets_root + "/icons/sub_app.png", t("upd.download"), update_info_.asset_name, "", "",
                        brick::Tone::Accent, true});
      }
      brick::list(r, th, rows, update_cursor_, y, 80.0f);
      brick::page_end(r, th, {{ok_button(), t("help.confirm")}, {back_button(), t("help.back")}}, help);
      return true;
    }

    case AppScreen::StorageView: {
      StorageBreakdown sb;
      {
        std::lock_guard<std::mutex> lock(storage_mutex_);
        sb = storage_stats_;
      }
      std::string status;
      if (storage_scanning_.load()) {
        status = t("stor.scanning");
      } else if (sb.total_bytes > 0) {
        const int pct = static_cast<int>((static_cast<double>(sb.used_bytes) * 100.0) / sb.total_bytes + 0.5);
        status = format_bytes_human(sb.used_bytes) + " " + t("stor.used_of") + " " +
                 format_bytes_human(sb.total_bytes) + " (" + std::to_string(pct) + "%)";
      }
      brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, t("stor.title"), status);
      struct Seg {
        const char* key;
        uint64_t bytes;
        int files;
        Color4 color;
      };
      const Seg segs[8] = {
          {"stor.games", sb.games.bytes, sb.games.file_count, th.accent[1]},
          {"stor.music", sb.music.bytes, sb.music.file_count, th.accent[2]},
          {"stor.videos", sb.videos.bytes, sb.videos.file_count, th.accent[0]},
          {"stor.photos", sb.photos.bytes, sb.photos.file_count, th.accent[3]},
          {"stor.apps", sb.apps.bytes, sb.apps.file_count, {0.58f, 0.40f, 1.00f, 0.96f}},
          {"stor.system", sb.system.bytes, sb.system.file_count, {1.00f, 0.82f, 0.28f, 0.96f}},
          {"stor.cache", sb.cache.bytes, sb.cache.file_count, {0.98f, 0.36f, 0.44f, 0.96f}},
          {"stor.other", sb.other.bytes, 0, th.dim},
      };
      const float x0 = brick::kMargin, w = W - 2.0f * brick::kMargin;
      const float bar_y = brick::kContentY + 4.0f, bar_h = 30.0f;
      brick::card(r, th, x0, bar_y, w, bar_h, false);
      if (sb.total_bytes > 0) {
        float cx = x0 + 3.0f;
        const float inner = w - 6.0f, max_x = x0 + w - 3.0f;
        for (const auto& sg : segs) {
          if (sg.bytes == 0 || cx >= max_x) continue;
          float sw = std::max(4.0f, static_cast<float>(static_cast<double>(sg.bytes) / sb.total_bytes * inner));
          sw = std::min(sw, max_x - cx);
          r.draw_rect(cx, bar_y + 3.0f, sw, bar_h - 6.0f, sg.color);
          cx += sw + 2.0f;
        }
        r.draw_text(t("stor.free") + ": " + format_bytes_human(sb.free_bytes), x0 + w, bar_y + 38.0f, 16, th.dim,
                    false, true);
      }
      const float grid_y = bar_y + 70.0f, gap = 14.0f, col_w = (w - gap) * 0.5f, ch = 58.0f;
      for (int i = 0; i < 8; ++i) {
        const float cx = x0 + (i / 4) * (col_w + gap), cy = grid_y + (i % 4) * (ch + 10.0f);
        brick::card(r, th, cx, cy, col_w, ch, false);
        r.draw_rect(cx + 14.0f, cy + 14.0f, 8.0f, ch - 28.0f, segs[i].color);
        r.draw_text(t(segs[i].key), cx + 36.0f, cy + 8.0f, 19, th.text);
        if (segs[i].files > 0) {
          r.draw_text(std::to_string(segs[i].files) + " " + t("stor.files"), cx + 36.0f, cy + 33.0f, 14, th.dim);
        }
        r.draw_text(format_bytes_human(segs[i].bytes), cx + col_w - 16.0f, cy + 8.0f, 19, th.text, false, true);
        if (sb.total_bytes > 0) {
          char pbuf[16];
          std::snprintf(pbuf, sizeof(pbuf), "%.1f%%", static_cast<double>(segs[i].bytes) * 100.0 / sb.total_bytes);
          r.draw_text(pbuf, cx + col_w - 16.0f, cy + 33.0f, 14, th.dim, false, true);
        }
      }
      const char* actions[3] = {"stor.rescan", "stor.clear_cache", "stor.clear_ota"};
      const float bw = (w - 2.0f * gap) / 3.0f, by = grid_y + 4 * (ch + 10.0f) + 14.0f;
      for (int i = 0; i < 3; ++i) {
        const float bx = x0 + i * (bw + gap);
        const bool sel = storage_cursor_ == i;
        brick::card(r, th, bx, by, bw, 50.0f, sel);
        r.draw_text(brick::fit(r, t(actions[i]), 18, bw - 20.0f), bx + bw * 0.5f, by + 14.0f, 18,
                    sel ? th.text : th.sub, true);
        if (sel) brick::focus(r, th, bx, by, bw, 50.0f, th.accent[3]);
      }
      brick::page_end(r, th, {{ok_button(), t("help.confirm")}, {back_button(), t("help.back")}}, help);
      return true;
    }

    default:
      return false;
  }
}

void XmbApp::render_active_screen(Renderer& r) {

  if (screen_ == AppScreen::Coldboot) {
    // Classic PSP Coldboot: black -> sweeping waves -> central light flare -> PortalOS logo
    const float wave_in = std::clamp(state_timer_ / 1.1f, 0.0f, 1.0f);
    if (brick_mode()) {
      draw_brick_backdrop(r);
    } else {
      r.draw_xmb_wave(time_sec_ * 1.35f, current_theme_, cfg_.monthly_colors, wave_in);
    }

    // Sweeping horizontal PSP light flare
    const float flare_t = std::clamp((state_timer_ - 0.35f) / 1.0f, 0.0f, 1.0f);
    const float flare_alpha = std::sin(flare_t * 3.14159f) * 0.55f;
    if (flare_alpha > 0.01f) {
      const float fw = 220.0f + flare_t * 980.0f;
      r.draw_rounded_rect((Renderer::kWidth - fw) * 0.5f, 344.0f, fw, 32.0f, style::kRadius, style::kFocus);
    }

    const float fade_in = std::clamp((state_timer_ - 0.65f) / 0.75f, 0.0f, 1.0f);
    const float fade_out = (state_timer_ > 2.35f)
                               ? std::clamp(1.0f - (state_timer_ - 2.35f) / 0.65f, 0.0f, 1.0f)
                               : 1.0f;
    const float logo_alpha = fade_in * fade_out;
    // The chosen bootscreen (Store > Bootscreens) fades in over the waves.
    const GLuint boot = r.load_image_texture(cfg_.assets_root + "/boot/bootscreens/" + cfg_.bootscreen + ".png");
    if (boot) {
      r.draw_texture(boot, 0.0f, 0.0f, static_cast<float>(Renderer::kWidth),
                     static_cast<float>(Renderer::kHeight), logo_alpha);
      return;
    }
    r.draw_text("PortalOS", Renderer::kWidth * 0.5f, 304.0f, 66,
                {1.0f, 1.0f, 1.0f, logo_alpha}, true);
    r.draw_text("PORTABLE SYSTEM  •  " PORTAL_DEVICE_NAME_UC, Renderer::kWidth * 0.5f, 388.0f, 17,
                {0.75f, 0.90f, 1.0f, logo_alpha * 0.85f}, true);
    return;
  }

  if (screen_ == AppScreen::BrickHome || (screen_ == AppScreen::VshOverlay && brick_mode())) {
    render_brick_home(r);
    if (screen_ == AppScreen::VshOverlay) vsh_menu_.render(r, cfg_);
    return;
  }

  if (screen_ == AppScreen::SettingsPageView && brick_mode()) {
    render_brick_settings_page(r);
    return;
  }
  if (brick_mode() && render_brick_subpage(r)) return;
  if (brick_mode() && screen_ == AppScreen::SetupWizard) {
    render_brick_setup(r);
    return;
  }
  if (brick_mode() && screen_ == AppScreen::MusicPlayer && music_cursor_ >= 0 &&
      music_cursor_ < static_cast<int>(music_.size())) {
    render_brick_music_player(r);
    return;
  }
  if (brick_mode() && screen_ == AppScreen::PhotoViewer && !photos_.empty()) {
    render_brick_photo_viewer(r);
    return;
  }
  if (brick_mode() && screen_ == AppScreen::InputTestView) {
    render_brick_input_test(r);
    return;
  }
  if (brick_mode()) {
    draw_brick_backdrop(r);  // the Brick has no XMB waves
  } else {
    r.draw_xmb_wave(time_sec_, current_theme_, cfg_.monthly_colors, 1.0f);
  }

  if (screen_ == AppScreen::SetupWizard) {
    r.draw_rounded_rect(120.0f, 70.0f, 1040.0f, 580.0f, style::kRadius, style::kSurface);

    r.draw_text(tr(cfg_.language, "setup.welcome"), 160.0f, 96.0f, 28, {1.0f, 1.0f, 1.0f, 1.0f});
    const char* step_keys[7] = {"setup.step1", "setup.step2", "setup.step3", "setup.step4",
                                "setup.step5", "setup.step6", "setup.step7"};
    r.draw_text(tr(cfg_.language, step_keys[setup_step_]), 160.0f, 134.0f, 18,
                {0.80f, 0.80f, 0.80f, 0.95f});

    if (setup_step_ == 0) {
      const int n_langs = static_cast<int>(Language::Count);
      constexpr int kVis = 5;
      const int max_start = std::max(0, n_langs - kVis);
      const int start = std::clamp(setup_cursor_ - kVis / 2, 0, max_start);
      const int end = std::min(n_langs, start + kVis);
      r.draw_text(std::to_string(setup_cursor_ + 1) + " / " + std::to_string(n_langs),
                  1120.0f, 134.0f, 17, {0.72f, 0.78f, 0.86f, 0.90f}, false, true);
      for (int i = start; i < end; ++i) {
        const float ry = 200.0f + (i - start) * 66.0f;
        const bool sel = (i == setup_cursor_);
        if (sel) {
          r.draw_rounded_rect(160.0f, ry - 10.0f, 960.0f, 54.0f, style::kRadius, style::kFocus);
        }
        const auto l = static_cast<Language>(i);
        std::string label = language_native_name(l);
        if (l == Language::English) label += " (Default)";
        r.draw_text(label, 190.0f, ry + 4.0f, 22,
                    sel ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 0.90f});
      }
    } else if (setup_step_ == 1) {
      r.draw_text(wifi_scanning_ ? std::string(tr(cfg_.language, "wifi.scanning")) : "Status: " + wifi_status_, 160.0f, 170.0f, 17, {0.80f, 0.80f, 0.80f, 0.90f});
      if (wifi_entering_pass_) {
        render_wifi_osk(r, 208.0f);
      } else {
        const int n = std::min(5, static_cast<int>(wifi_list_.size()));
        for (int i = 0; i < n; ++i) {
          const float ry = 210.0f + i * 54.0f;
          const bool sel = (i == setup_cursor_);
          if (sel) {
            r.draw_rounded_rect(160.0f, ry - 6.0f, 960.0f, 44.0f, style::kRadius, style::kFocus);
          }
          r.draw_text(wifi_list_[i].ssid +
                          (wifi_list_[i].connected
                               ? (std::string("  ") + tr(cfg_.language, "wifi.connected"))
                               : ""),
                      186.0f, ry + 4.0f, 20, {1.0f, 1.0f, 1.0f, 1.0f});
          r.draw_text(std::to_string(wifi_list_[i].signal) + "%", 1090.0f, ry + 4.0f, 18,
                      {0.80f, 0.80f, 0.80f, 0.9f}, false, true);
        }
        const int real_n = static_cast<int>(wifi_list_.size());
        const float rescan_y = 210.0f + n * 54.0f + 12.0f;
        if (setup_cursor_ == real_n) {
          r.draw_rounded_rect(160.0f, rescan_y - 6.0f, 960.0f, 44.0f, style::kRadius, style::kFocus);
        }
        r.draw_text(tr(cfg_.language, "wifi.rescan"), 186.0f, rescan_y + 4.0f, 20,
                    {0.80f, 0.80f, 0.80f, 1.0f});
        const float next_y = rescan_y + 56.0f;
        draw_ui_button(r, Renderer::kWidth * 0.5f, next_y - 2.0f, 260.0f, 44.0f,
                       tr(cfg_.language, "common.next"), setup_cursor_ == real_n + 1);
      }
    } else if (setup_step_ == 2) {
      r.draw_text("v" + std::string(kPortalOsVersion) + "   •   Repo: " + cfg_.update_repo,
                  160.0f, 176.0f, 18, {0.80f, 0.80f, 0.80f, 0.90f});
      const std::string st =
          update_info_.checked
              ? (update_info_.available
                     ? (std::string(tr(cfg_.language, "upd.available")) + update_info_.latest_version)
                     : std::string(tr(cfg_.language, "upd.uptodate")))
              : (update_info_.error.empty() ? std::string(tr(cfg_.language, "upd.press_confirm"))
                                            : update_info_.error);
      r.draw_text(fit_text(r, st, 20, 940.0f), 160.0f, 216.0f, 20, {1.0f, 1.0f, 1.0f, 1.0f});
      if (update_busy()) {
        draw_update_task(r, 200.0f, 290.0f, 880.0f);
        return;
      }
      const float ry0 = 286.0f;
      draw_ui_button(r, 340.0f, ry0, 320.0f, 46.0f, tr(cfg_.language, "upd.check"),
                     setup_cursor_ == 0);
      if (update_info_.available) {
        draw_ui_button(r, 700.0f, ry0, 320.0f, 46.0f, tr(cfg_.language, "upd.download"),
                       setup_cursor_ == 1);
      }
      const int next_idx = update_info_.available ? 2 : 1;
      draw_ui_button(r, Renderer::kWidth * 0.5f, 560.0f, 240.0f, 46.0f,
                     tr(cfg_.language, "common.next"), setup_cursor_ == next_idx);
    } else if (setup_step_ == 3) {
      const std::array<std::pair<std::string, std::string>, 6> rows = {{
          {tr(cfg_.language, "setup.year"), std::to_string(setup_year_)},
          {tr(cfg_.language, "setup.month"), std::to_string(setup_month_)},
          {tr(cfg_.language, "setup.day"), std::to_string(setup_day_)},
          {tr(cfg_.language, "setup.hour"), std::to_string(setup_hour_)},
          {tr(cfg_.language, "setup.minute"), std::to_string(setup_minute_)},
          {tr(cfg_.language, "setup.clockfmt"),
           cfg_.clock_12h ? tr(cfg_.language, "status.clock_12")
                          : tr(cfg_.language, "status.clock_24")},
      }};
      for (int i = 0; i < 6; ++i) {
        const float ry = 192.0f + i * 54.0f;
        const bool sel = (i == setup_cursor_);
        if (sel) {
          r.draw_rounded_rect(160.0f, ry - 6.0f, 960.0f, 44.0f, style::kRadius, style::kFocus);
        }
        const Color4 col = sel ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 0.9f};
        r.draw_text(rows[i].first, 190.0f, ry + 4.0f, 20, col);
        r.draw_text("< " + rows[i].second + " >", 1090.0f, ry + 4.0f, 20, col, false, true);
      }
      draw_ui_button(r, Renderer::kWidth * 0.5f, 560.0f, 240.0f, 46.0f,
                     tr(cfg_.language, "common.next"), setup_cursor_ == 6);
    } else if (setup_step_ == 4) {
      // Five rows fit in the panel; scroll so the cursor stays visible.
      const int total = static_cast<int>(store_catalog_.size());
      constexpr int kVisible = 5;
      const int first = std::clamp(setup_cursor_ - kVisible + 1, 0, std::max(0, total - kVisible));
      const int last = std::min(total, first + kVisible);
      if (total > kVisible) {
        r.draw_text(std::to_string(setup_cursor_ + 1) + " / " + std::to_string(total), 1120.0f, 134.0f,
                    18, {0.80f, 0.80f, 0.80f, 0.95f}, false, true);
      }
      for (int i = first; i < last; ++i) {
        const float ry = 184.0f + static_cast<float>(i - first) * 88.0f;
        const bool sel = (i == setup_cursor_);
        if (sel) {
          r.draw_rounded_rect(160.0f, ry - 6.0f, 960.0f, 78.0f, style::kRadius, style::kFocus);
        }
        const auto& t = store_catalog_[i];
        r.draw_rounded_rect(180.0f, ry + 6.0f, 52.0f, 52.0f, 12.0f,
                            {t.wave_secondary.r, t.wave_secondary.g, t.wave_secondary.b, 1.0f});
        r.draw_text(t.name, 250.0f, ry + 6.0f, 22, {1.0f, 1.0f, 1.0f, 1.0f});
        r.draw_text(fit_text(r, t.description, 17, 840.0f), 250.0f, ry + 36.0f, 17,
                    {0.82f, 0.90f, 0.98f, 0.85f});
      }
    } else if (setup_step_ == 5) {
      r.draw_text(tr(cfg_.language, "setup.step4_note"), 160.0f, 170.0f, 17,
                  {0.80f, 0.80f, 0.80f, 0.88f});
      const int n = static_cast<int>(setup_app_indices_.size());
      if (n == 0) {
        r.draw_text(tr(cfg_.language, "setup.no_apps"), Renderer::kWidth * 0.5f, 330.0f, 19,
                    {1.0f, 1.0f, 1.0f, 0.92f}, true);
      }
      for (int i = 0; i < n; ++i) {
        const auto& app = app_catalog_[setup_app_indices_[i]];
        const float ry = 224.0f + i * 86.0f;
        const bool sel = (i == setup_cursor_);
        if (sel) {
          r.draw_rounded_rect(160.0f, ry - 6.0f, 960.0f, 68.0f, style::kRadius, style::kFocus);
        }
        const std::string check = setup_app_selected_[i] ? "[x]  " : "[ ]  ";
        r.draw_text(check + app.manifest.name.get(app_lang()), 184.0f, ry + 6.0f, 22,
                    {1.0f, 1.0f, 1.0f, 1.0f});
        r.draw_text(fit_text(r, app.manifest.description.get(app_lang()), 17, 860.0f), 232.0f,
                    ry + 36.0f, 17,
                    {0.80f, 0.90f, 0.98f, 0.85f});
      }
      draw_ui_button(r, Renderer::kWidth * 0.5f, 560.0f, 260.0f, 46.0f,
                     tr(cfg_.language, "common.next"), setup_cursor_ == n);
    } else if (setup_step_ == 6) {
      const std::array<std::pair<std::string, std::string>, 7> controls = {{
          {tr(cfg_.language, "ctrl.dpad"), tr(cfg_.language, "ctrl.dpad_desc")},
          {tr(cfg_.language, "ctrl.confirm"), tr(cfg_.language, "ctrl.confirm_desc")},
          {tr(cfg_.language, "ctrl.cancel"), tr(cfg_.language, "ctrl.cancel_desc")},
          {tr(cfg_.language, "ctrl.options"), tr(cfg_.language, "ctrl.options_desc")},
          {tr(cfg_.language, "ctrl.lr"), tr(cfg_.language, "ctrl.lr_desc")},
          {tr(cfg_.language, "ctrl.vsh"), tr(cfg_.language, "ctrl.vsh_desc")},
          {tr(cfg_.language, "ctrl.home"), tr(cfg_.language, "ctrl.home_desc")},
      }};
      for (int i = 0; i < 7; ++i) {
        const float ry = 196.0f + i * 48.0f;
        r.draw_text(controls[i].first, 180.0f, ry, 19, {0.80f, 0.80f, 0.80f, 1.0f});
        r.draw_text(controls[i].second, 1080.0f, ry, 19, {1.0f, 1.0f, 1.0f, 0.92f}, false,
                    true);
      }
      draw_ui_button(r, Renderer::kWidth * 0.5f, 560.0f, 360.0f, 48.0f,
                     tr(cfg_.language, "common.finish"), true);
    }
    draw_bottom_bar(r, tr(cfg_.language, "help.next"),
                    setup_step_ > 0 ? tr(cfg_.language, "help.back") : "", "",
                    wifi_entering_pass_ ? tr(cfg_.language, "help.osk_right") : "");
    return;
  }

  if (screen_ == AppScreen::InputTestView) {
    r.draw_rounded_rect(70.0f, 62.0f, 1140.0f, 586.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "inputtest.title"), 110.0f, 84.0f, 24, {1.0f, 1.0f, 1.0f, 1.0f});
    const std::string cname = input_mgr_ ? input_mgr_->controller_name() : "Unknown";
    r.draw_text("Controller: " + cname, 1170.0f, 90.0f, 17, {0.80f, 0.80f, 0.80f, 0.92f}, false,
                true);

    auto draw_pad_box = [&](float bx, float by, float bw, float bh, const char* lbl, bool active) {
      const Color4 bg = active ? Color4{0.18f, 0.74f, 0.98f, 0.95f}
                               : Color4{0.10f, 0.16f, 0.28f, 0.85f};
      const Color4 br = active ? Color4{1.0f, 1.0f, 1.0f, 1.0f}
                               : Color4{0.40f, 0.62f, 0.85f, 0.55f};
      r.draw_rounded_rect(bx, by, bw, bh, 10.0f, bg);
      r.draw_rounded_rect_outline(bx, by, bw, bh, 10.0f, 1.5f, br);
      r.draw_text(lbl, bx + bw * 0.5f, by + bh * 0.5f - 10.0f, 18, {1.0f, 1.0f, 1.0f, 1.0f}, true);
    };

    // Shoulders (L2/L1 left, R1/R2 right — Trimui Smart Pro S top edge)
    draw_pad_box(120.0f, 134.0f, 105.0f, 40.0f, "L2",
                 last_input_.is_held(Action::L2) || last_input_.l2_axis > 8000);
    draw_pad_box(238.0f, 134.0f, 105.0f, 40.0f, "L1", last_input_.is_held(Action::L1));
    draw_pad_box(937.0f, 134.0f, 105.0f, 40.0f, "R1", last_input_.is_held(Action::R1));
    draw_pad_box(1055.0f, 134.0f, 105.0f, 40.0f, "R2",
                 last_input_.is_held(Action::R2) || last_input_.r2_axis > 8000);

    // Left D-Pad
    draw_pad_box(204.0f, 200.0f, 54.0f, 48.0f, "UP", last_input_.is_held(Action::Up));
    draw_pad_box(204.0f, 304.0f, 54.0f, 48.0f, "DN", last_input_.is_held(Action::Down));
    draw_pad_box(144.0f, 252.0f, 54.0f, 48.0f, "LT", last_input_.is_held(Action::Left));
    draw_pad_box(264.0f, 252.0f, 54.0f, 48.0f, "RT", last_input_.is_held(Action::Right));

    // Right Face Buttons (TSPS Nintendo-style diamond: North=X, West=Y, East=A, South=B)
    // SDL uses Xbox positional IDs: North=Y(3), West=X(2), East=B(1), South=A(0)
    const bool north_held = last_input_.is_held(Action::Options) ||
                            last_input_.raw_btn_held[SDL_CONTROLLER_BUTTON_Y];
    const bool west_held = last_input_.is_held(Action::Square) ||
                           last_input_.raw_btn_held[SDL_CONTROLLER_BUTTON_X];
    const bool east_held = last_input_.raw_btn_held[SDL_CONTROLLER_BUTTON_B] ||
                           (!cfg_.swap_xo && last_input_.is_held(Action::Confirm));
    const bool south_held = last_input_.raw_btn_held[SDL_CONTROLLER_BUTTON_A] ||
                            (!cfg_.swap_xo && last_input_.is_held(Action::Cancel));
    draw_pad_box(1022.0f, 200.0f, 54.0f, 48.0f, "X", north_held);
    draw_pad_box(1022.0f, 304.0f, 54.0f, 48.0f, "B", south_held);
    draw_pad_box(962.0f, 252.0f, 54.0f, 48.0f, "Y", west_held);
    draw_pad_box(1082.0f, 252.0f, 54.0f, 48.0f, "A", east_held);

    // Center System Buttons (SELECT, START, MENU[, HOME])
    draw_pad_box(420.0f, 224.0f, 195.0f, 46.0f, "SELECT", last_input_.is_held(Action::VshMenu));
    draw_pad_box(665.0f, 224.0f, 195.0f, 46.0f, "START", last_input_.is_held(Action::Start));
#ifdef PORTAL_TARGET_A133P
    draw_pad_box(542.0f, 288.0f, 196.0f, 46.0f, "MENU", last_input_.is_held(Action::Menu));
#else
    draw_pad_box(420.0f, 288.0f, 195.0f, 46.0f, "MENU", last_input_.is_held(Action::Menu));
    draw_pad_box(665.0f, 288.0f, 195.0f, 46.0f, "HOME", last_input_.is_held(Action::Home));
#endif

    // Left Analog Stick (+ L3 on devices with clickable sticks)
    r.draw_rounded_rect(166.0f, 384.0f, 130.0f, 130.0f, style::kRadius, style::kSurface);
    const float lx = 231.0f + (static_cast<float>(last_input_.analog_x) / 32768.0f) * 46.0f;
    const float ly = 449.0f + (static_cast<float>(last_input_.analog_y) / 32768.0f) * 46.0f;
    r.draw_rounded_rect(lx - 11.0f, ly - 11.0f, 22.0f, 22.0f, 11.0f, {0.35f, 0.88f, 1.0f, 0.96f});
#ifndef PORTAL_TARGET_A133P
    draw_pad_box(186.0f, 526.0f, 90.0f, 36.0f, "L3", last_input_.is_held(Action::L3));
#endif

    // Right Analog Stick (+ R3 on devices with clickable sticks)
    r.draw_rounded_rect(984.0f, 384.0f, 130.0f, 130.0f, style::kRadius, style::kSurface);
    const float rx_pos = 1049.0f + (static_cast<float>(last_input_.right_x) / 32768.0f) * 46.0f;
    const float ry_pos = 449.0f + (static_cast<float>(last_input_.right_y) / 32768.0f) * 46.0f;
    r.draw_rounded_rect(rx_pos - 11.0f, ry_pos - 11.0f, 22.0f, 22.0f, 11.0f,
                        {0.35f, 0.88f, 1.0f, 0.96f});
#ifndef PORTAL_TARGET_A133P
    draw_pad_box(1004.0f, 526.0f, 90.0f, 36.0f, "R3", last_input_.is_held(Action::R3));
#endif

    // Telemetry in bottom-center
    r.draw_text("L-Stick: " + std::to_string(last_input_.analog_x) + ", " +
                    std::to_string(last_input_.analog_y) + "   |   R-Stick: " +
                    std::to_string(last_input_.right_x) + ", " +
                    std::to_string(last_input_.right_y),
                Renderer::kWidth * 0.5f, 416.0f, 17, {0.80f, 0.80f, 0.80f, 0.92f}, true);
    r.draw_text("L2: " + std::to_string(last_input_.l2_axis) +
                    "   |   R2: " + std::to_string(last_input_.r2_axis),
                Renderer::kWidth * 0.5f, 452.0f, 17, {0.80f, 0.80f, 0.80f, 0.92f}, true);

    std::string raw_str = "Raw SDL BTN held: ";
    for (std::size_t b = 0; b < last_input_.raw_btn_held.size(); ++b) {
      if (last_input_.raw_btn_held[b]) raw_str += "[" + std::to_string(b) + "] ";
    }
    r.draw_text(raw_str, Renderer::kWidth * 0.5f, 492.0f, 17, {1.0f, 0.92f, 0.55f, 0.95f}, true);

    draw_bottom_bar(r, "", "", "", tr(cfg_.language, "inputtest.exit"));
    return;
  }

  if (screen_ == AppScreen::KeyMapperView) {
    r.draw_rounded_rect(140.0f, 70.0f, 1000.0f, 570.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "remap.title"), 180.0f, 96.0f, 26, {1.0f, 1.0f, 1.0f, 1.0f});
    if (remap_waiting_) {
      r.draw_text(tr(cfg_.language, "remap.prompt"), 180.0f, 134.0f, 18,
                  {1.0f, 0.88f, 0.35f, 1.0f});
    }

    struct RemapRow {
      const char* label;
      Action action;
    };
#ifdef PORTAL_TARGET_A133P
    static constexpr std::array<RemapRow, 9> kRows = {{
        {"Confirm (OK)", Action::Confirm},
        {"Cancel (Back)", Action::Cancel},
        {"Options (X / Triangle)", Action::Options},
        {"Square (Y)", Action::Square},
        {"L1 Shoulder", Action::L1},
        {"R1 Shoulder", Action::R1},
        {"VSH Menu (Select)", Action::VshMenu},
        {"Start", Action::Start},
        {"Menu", Action::Menu},
    }};
#else
    static constexpr std::array<RemapRow, 10> kRows = {{
        {"Confirm (OK)", Action::Confirm},
        {"Cancel (Back)", Action::Cancel},
        {"Options (X / Triangle)", Action::Options},
        {"Square (Y)", Action::Square},
        {"L1 Shoulder", Action::L1},
        {"R1 Shoulder", Action::R1},
        {"VSH Menu (Select)", Action::VshMenu},
        {"Start", Action::Start},
        {"Home", Action::Home},
        {"Menu", Action::Menu},
    }};
#endif
    if (brick_mode()) {
      const BrickTheme& th = brick_theme(cfg_.brick_theme);
      brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, tr(cfg_.language, "remap.title"),
                        remap_waiting_ ? tr(cfg_.language, "remap.prompt") : "", 1);
      std::vector<brick::Row> rows;
      for (int i = 0; i < static_cast<int>(kRows.size()); ++i) {
        const int bound = input_mgr_ ? input_mgr_->get_action_button(kRows[i].action) : -1;
        const bool waiting = i == remap_cursor_ && remap_waiting_;
        rows.push_back({"", kRows[i].label, "", "",
                        waiting ? "..." : (bound >= 0 ? "SDL BTN " + std::to_string(bound) : tr(cfg_.language, "remap.default")),
                        waiting ? brick::Tone::Accent : brick::Tone::Text, true});
      }
      rows.push_back({"", tr(cfg_.language, "remap.reset"), "", "", "", brick::Tone::Warn, true});
      brick::list(r, th, rows, remap_cursor_, brick::kContentY, 58.0f, 1);
      brick::page_end(r, th, {{ok_button(), tr(cfg_.language, "help.confirm")}, {back_button(), tr(cfg_.language, "help.back")}},
                      tr(cfg_.language, "brick.help_menu"));
      return;
    }
    const int total = static_cast<int>(kRows.size()) + 1;
    const int max_vis = 9;
    const int win_start = std::max(0, std::min(remap_cursor_ - max_vis + 1, total - max_vis));
    const int win_end = std::min(total, win_start + max_vis);
    for (int i = win_start; i < win_end; ++i) {
      const float ry = 172.0f + static_cast<float>(i - win_start) * 48.0f;
      const bool sel = (i == remap_cursor_);
      if (sel) {
        r.draw_rounded_rect(168.0f, ry - 5.0f, 944.0f, 40.0f, style::kRadius, style::kFocus);
      }
      const Color4 col = sel ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{1.0f, 1.0f, 1.0f, 0.9f};
      if (i == static_cast<int>(kRows.size())) {
        r.draw_text(tr(cfg_.language, "remap.reset"), 190.0f, ry + 4.0f, 19,
                    {1.0f, 0.72f, 0.55f, 1.0f});
      } else {
        const int bound = input_mgr_ ? input_mgr_->get_action_button(kRows[i].action) : -1;
        const std::string val = (sel && remap_waiting_)
                                    ? "..."
                                    : (bound >= 0 ? ("SDL BTN " + std::to_string(bound))
                                                  : tr(cfg_.language, "remap.default"));
        r.draw_text(kRows[i].label, 190.0f, ry + 4.0f, 19, col);
        r.draw_text(val, 1090.0f, ry + 4.0f, 19, col, false, true);
      }
    }

    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "",
                    tr(cfg_.language, "help.sub_right"));
    return;
  }

  if (screen_ == AppScreen::ExpandingSdView) {
    // Same wallpaper as the XMB (runportal.sh copies it to RAM for the resize).
    if (!cfg_.custom_wallpaper.empty()) {
      if (GLuint bg_tex = r.load_image_texture(cfg_.custom_wallpaper)) {
        r.draw_texture(bg_tex, 0, 0, Renderer::kWidth, Renderer::kHeight, 0.45f);
        r.draw_rect(0, 0, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.02f, 0.06f, 0.30f});
      }
    }
    // The update screen has no "large cards" note below the bar.
    r.draw_rounded_rect(180.0f, 180.0f, 920.0f, ota_ui_mode_ ? 260.0f : 340.0f, style::kRadius,
                        style::kSurface);
    r.draw_text(tr(cfg_.language, ota_ui_mode_ ? "ota.title" : "sd.expanding_title"),
                Renderer::kWidth * 0.5f, 214.0f, 28, {1.0f, 1.0f, 1.0f, 1.0f}, true);
    r.draw_text(fit_text(r, tr(cfg_.language, ota_ui_mode_ ? "ota.desc" : "sd.expanding_desc"), 17, 840.0f),
                Renderer::kWidth * 0.5f, 256.0f, 17, {0.80f, 0.80f, 0.80f, 0.92f}, true);
    if (!ota_ui_mode_ && resize_done_timer_ < 0.0f && state_timer_ >= 60.0f) {
      r.draw_text(fit_text(r, tr(cfg_.language, "sd.long"), 17, 840.0f), Renderer::kWidth * 0.5f,
                  440.0f, 17, {1.0f, 0.85f, 0.55f, 0.95f}, true);
    }

    const float bar_x = 240.0f;
    const float bar_y = 328.0f;
    const float bar_w = 800.0f;
    const float bar_h = 28.0f;
    const float pct = std::clamp(resize_progress_, 0.02f, 1.0f);
    const std::string status_lbl =
        resize_status_text_.empty() ? tr(cfg_.language, ota_ui_mode_ ? "ota.preparing" : "sd.preparing")
                                    : resize_status_text_;
    r.draw_text(fit_text(r, status_lbl, 18, 680.0f), bar_x, bar_y - 32.0f, 18,
                {1.0f, 1.0f, 1.0f, 0.95f});
    r.draw_text(std::to_string(static_cast<int>(pct * 100.0f + 0.5f)) + "%", bar_x + bar_w,
                bar_y - 32.0f, 18, {0.80f, 0.80f, 0.80f, 0.98f}, false, true);

    r.draw_rounded_rect(bar_x, bar_y, bar_w, bar_h, style::kRadius, style::kSurface);
    const float fill_w = std::max(28.0f, bar_w * pct);
    const Color4 fill_col = theme_glow_color(current_theme_, cfg_.monthly_colors, 0.92f);
    r.draw_rounded_rect(bar_x, bar_y, fill_w, bar_h, 14.0f, fill_col);

    if (resize_done_timer_ < 0.0f && fill_w > 60.0f) {
      const float phase = std::fmod(time_sec_ * 0.65f, 1.0f);
      const float shim_x = bar_x + phase * std::max(0.0f, fill_w - 60.0f);
      r.draw_rounded_rect(shim_x, bar_y + 3.0f, 56.0f, bar_h - 6.0f, 11.0f,
                          {1.0f, 1.0f, 1.0f, 0.35f});
    }

    const int secs = static_cast<int>(state_timer_);
    char tbuf[32];
    std::snprintf(tbuf, sizeof(tbuf), "%02d:%02d", secs / 60, secs % 60);
    r.draw_text(std::string(tr(cfg_.language, "sd.elapsed")) + tbuf, bar_x, bar_y + 46.0f, 17,
                {0.80f, 0.80f, 0.80f, 0.90f});
    r.draw_text(tr(cfg_.language, "sd.wait"), bar_x + bar_w, bar_y + 46.0f, 17,
                {1.0f, 0.85f, 0.55f, 0.95f}, false, true);
    return;
  }

  if (screen_ == AppScreen::Gameboot && brick_mode()) {
    draw_brick_gameboot(r);
    return;
  }
  if (screen_ == AppScreen::Gameboot) {
    // Classic PSP Gameboot: bright flash + sweeping wave + centered ICON0/Title -> white fade
    const float flash = std::max(0.0f, 1.0f - state_timer_ * 2.2f);
    if (flash > 0.01f) {
      r.draw_rect(0, 0, Renderer::kWidth, Renderer::kHeight, {0.85f, 0.94f, 1.0f, flash * 0.65f});
    }
    const float white_out =
        (state_timer_ > 1.15f) ? std::clamp((state_timer_ - 1.15f) / 0.45f, 0.0f, 1.0f) : 0.0f;
    const float content_a = std::clamp(state_timer_ / 0.35f, 0.0f, 1.0f) * (1.0f - white_out);

    if (!pending_game_icon_.empty()) {
      GLuint ic = r.load_image_texture(pending_game_icon_);
      if (ic) {
        r.draw_texture(ic, (Renderer::kWidth - 220.0f) * 0.5f, 220.0f, 220.0f, 122.0f, content_a);
      }
    }
    r.draw_text("PortalOS", Renderer::kWidth * 0.5f, pending_game_icon_.empty() ? 290.0f : 362.0f,
                52, {1.0f, 1.0f, 1.0f, content_a}, true);
    r.draw_text(pending_game_title_, Renderer::kWidth * 0.5f,
                pending_game_icon_.empty() ? 366.0f : 430.0f, 22,
                {0.75f, 0.90f, 1.0f, content_a}, true);
    if (white_out > 0.01f) {
      r.draw_rect(0, 0, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, white_out});
    }
    return;
  }

  // Optional custom wallpaper or active PSP PIC1.PNG background
  const XmbCategory cur_cat = static_cast<XmbCategory>(active_cat_);
  std::string bg_path = cfg_.custom_wallpaper;
  if (cur_cat == XmbCategory::Game && cfg_.show_pic1 && !visible_game_indices_.empty()) {
    const int idx = std::clamp(item_index_[active_cat_], 0,
                               static_cast<int>(visible_game_indices_.size()) - 1);
    if (idx < static_cast<int>(visible_game_indices_.size())) {
      const int gi = visible_game_indices_[idx];
      if (gi >= 0 && gi < static_cast<int>(games_.size()) && !games_[gi].pic1_path.empty()) {
        bg_path = games_[gi].pic1_path;
      }
    }
  }
  if (!bg_path.empty()) {
    GLuint bg_tex = r.load_image_texture(bg_path);
    if (bg_tex) {
      r.draw_texture(bg_tex, 0, 0, Renderer::kWidth, Renderer::kHeight, 0.45f);
      r.draw_rect(0, 0, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.02f, 0.06f, 0.30f});
    }
  }

  draw_status_bar(r);

  if (screen_ == AppScreen::PhotoViewer && !photos_.empty()) {
    int iw = 0, ih = 0;
    GLuint tex = r.load_image_texture(photos_[photo_cursor_].path, &iw, &ih);
    r.draw_rect(0, 0, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.88f});
    if (tex) {
      const float max_w = Renderer::kWidth * 0.92f * photo_zoom_;
      const float max_h = Renderer::kHeight * 0.84f * photo_zoom_;
      float dw = max_w, dh = max_h;
      if (iw > 0 && ih > 0) {
        const float s = std::min(max_w / iw, max_h / ih);
        dw = iw * s;
        dh = ih * s;
      }
      r.draw_texture(tex, (Renderer::kWidth - dw) * 0.5f + photo_pan_x_,
                     (Renderer::kHeight - dh) * 0.5f + photo_pan_y_, dw, dh, 1.0f);
    }
    r.draw_text(photos_[photo_cursor_].display_name, Renderer::kWidth * 0.5f,
                Renderer::kHeight - 80.0f, 18, {1.0f, 1.0f, 1.0f, 0.92f}, true);
    draw_bottom_bar(r, "", tr(cfg_.language, "help.back"), tr(cfg_.language, "help.wallpaper"),
                    tr(cfg_.language, "help.photo_right"));
    return;
  }

  if (screen_ == AppScreen::MusicPlayer && music_cursor_ >= 0 &&
      music_cursor_ < static_cast<int>(music_.size())) {
    static const char* const kVisNames[5] = {
        "1/5  Spectrum",
        "2/5  Mirror EQ",
        "3/5  Waveform",
        "4/5  Radial Pulse",
        "5/5  Aurora",
    };
    const auto& track = music_[music_cursor_];
    r.draw_rounded_rect(120.0f, 100.0f, 1040.0f, 528.0f, style::kRadius, style::kSurface);

    // Header: optional album art + title + artist/album + visualizer badge
    const bool has_cover = !track.cover_path.empty();
    const float text_cx = has_cover ? 680.0f : Renderer::kWidth * 0.5f;
    if (has_cover) {
      GLuint ctex = r.load_image_texture(track.cover_path);
      if (ctex) {
        r.draw_rounded_rect(152.0f, 124.0f, 116.0f, 116.0f, 10.0f, {0.0f, 0.0f, 0.0f, 0.35f});
        r.draw_texture(ctex, 156.0f, 128.0f, 108.0f, 108.0f, 1.0f);
      }
    }
    r.draw_text(tr(cfg_.language, "music.title"), text_cx, 128.0f, 16,
                {0.75f, 0.85f, 0.98f, 0.92f}, true);
    r.draw_text(kVisNames[music_vis_mode_ % 5], 1128.0f, 128.0f, 15,
                {0.62f, 0.84f, 1.0f, 0.92f}, false, true);
    r.draw_text(track.display_name, text_cx, 164.0f, 28,
                {1.0f, 1.0f, 1.0f, 1.0f}, true);
    std::string sub = music_paused_ ? tr(cfg_.language, "music.paused")
                                    : tr(cfg_.language, "music.playing");
    if (!track.artist.empty()) sub += "  •  " + track.artist;
    if (!track.album.empty()) sub += "  •  " + track.album;
    r.draw_text(sub, text_cx, 208.0f, 16, {0.80f, 0.84f, 0.90f, 0.92f}, true);

    // Real-time audio analysis (falls back to gentle idle wave when paused)
    AudioVisData vis{};
    mp3_player_.get_vis_data(vis);
    const Color4 accent = {
        std::clamp(current_theme_.wave_secondary.r * 0.7f + 0.30f, 0.25f, 1.0f),
        std::clamp(current_theme_.wave_secondary.g * 0.7f + 0.30f, 0.45f, 1.0f),
        std::clamp(current_theme_.wave_secondary.b * 0.7f + 0.30f, 0.55f, 1.0f),
        0.92f,
    };

    // Visualizer viewport: x = 156..1124 (w=968), y = 256..532 (h=276)
    const float vx = 156.0f, vy = 256.0f, vw = 968.0f, vh = 276.0f;
    r.draw_rounded_rect(vx, vy, vw, vh, 12.0f, {0.02f, 0.04f, 0.09f, 0.42f});

    const int mode = music_vis_mode_ % 5;
    if (mode == 0) {
      // 1. Spectrum Bars + falling peak-hold caps
      const float pad_x = 34.0f;
      const float step = (vw - pad_x * 2.0f) / 24.0f;
      const float bw = step * 0.68f;
      const float base_y = vy + vh - 24.0f;
      const float max_h = vh - 56.0f;
      for (int b = 0; b < 24; ++b) {
        const float raw = music_paused_ ? 0.06f : std::max(0.05f, vis.bands[b]);
        if (raw >= music_vis_peaks_[b]) {
          music_vis_peaks_[b] = raw;
        } else {
          music_vis_peaks_[b] = std::max(raw, music_vis_peaks_[b] - 0.012f);
        }
        const float bh = max_h * raw;
        const float bx = vx + pad_x + b * step;
        const float t = static_cast<float>(b) / 23.0f;
        const Color4 col = {
            std::clamp(accent.r * (1.0f - 0.35f * t) + 0.25f * t, 0.0f, 1.0f),
            std::clamp(accent.g * (0.85f + 0.15f * raw), 0.0f, 1.0f),
            std::clamp(accent.b, 0.0f, 1.0f),
            0.88f,
        };
        r.draw_rounded_rect(bx, base_y - bh, bw, bh, 5.0f, col);
        const float py = base_y - max_h * music_vis_peaks_[b] - 6.0f;
        r.draw_rounded_rect(bx, py, bw, 4.0f, 2.0f, {0.95f, 0.98f, 1.0f, 0.92f});
      }
    } else if (mode == 1) {
      // 2. Mirror Equalizer (symmetrical around center horizon)
      const float pad_x = 34.0f;
      const float step = (vw - pad_x * 2.0f) / 24.0f;
      const float bw = step * 0.66f;
      const float mid_y = vy + vh * 0.5f;
      const float half_h = vh * 0.43f;
      r.draw_rect(vx + 20.0f, mid_y - 1.0f, vw - 40.0f, 2.0f,
                  {accent.r, accent.g, accent.b, 0.28f + 0.35f * vis.bass});
      for (int b = 0; b < 24; ++b) {
        const float amp = music_paused_ ? 0.05f : std::max(0.05f, vis.bands[b]);
        const float bh = half_h * amp;
        const float bx = vx + pad_x + b * step;
        r.draw_rounded_rect(bx, mid_y - bh, bw, bh, 5.0f,
                            {accent.r, accent.g, accent.b, 0.90f});
        r.draw_rounded_rect(bx, mid_y + 2.0f, bw, bh * 0.85f, 5.0f,
                            {accent.r * 0.75f, accent.g * 0.85f, accent.b, 0.45f});
      }
    } else if (mode == 2) {
      // 3. Real-time Oscilloscope Waveform
      const float pad_x = 28.0f;
      const float span_w = vw - pad_x * 2.0f;
      const float mid_y = vy + vh * 0.5f;
      const float amp_y = vh * 0.40f;
      r.draw_rect(vx + 20.0f, mid_y - 0.5f, vw - 40.0f, 1.0f, {1.0f, 1.0f, 1.0f, 0.14f});
      const float seg_w = span_w / 63.0f;
      for (int i = 0; i < 64; ++i) {
        const float s = music_paused_ ? 0.0f : vis.wave[i];
        const float x = vx + pad_x + i * seg_w;
        const float y = mid_y - s * amp_y;
        const float h = std::max(6.0f, std::abs(s) * amp_y * 1.15f);
        // Vertical glow pillar + bright wave node
        r.draw_rounded_rect(x - 3.0f, std::min(y, mid_y), 6.0f, h, 3.0f,
                            {accent.r, accent.g, accent.b, 0.26f});
        r.draw_rounded_rect(x - 4.5f, y - 4.5f, 9.0f, 9.0f, 4.5f,
                            {0.85f + 0.15f * vis.energy, 0.95f, 1.0f, 0.95f});
      }
    } else if (mode == 3) {
      // 4. Radial Pulse (concentric bass rings + 24 orbiting frequency spokes)
      const float cx = vx + vw * 0.5f;
      const float cy = vy + vh * 0.5f;
      const float pulse = music_paused_ ? 0.1f : vis.bass;
      const float core_r = 26.0f + pulse * 28.0f;
      r.draw_rounded_rect(cx - core_r - 22.0f, cy - core_r - 22.0f,
                          (core_r + 22.0f) * 2.0f, (core_r + 22.0f) * 2.0f,
                          core_r + 22.0f, {accent.r, accent.g, accent.b, 0.14f + 0.18f * pulse});
      r.draw_rounded_rect(cx - core_r, cy - core_r, core_r * 2.0f, core_r * 2.0f,
                          core_r, {accent.r, accent.g, accent.b, 0.45f + 0.40f * pulse});
      const float spin = time_sec_ * 0.45f;
      for (int b = 0; b < 24; ++b) {
        const float ang = spin + static_cast<float>(b) * (6.2831853f / 24.0f);
        const float amp = music_paused_ ? 0.12f : std::max(0.10f, vis.bands[b]);
        const float r_in = core_r + 12.0f;
        const float r_out = r_in + amp * 82.0f;
        for (int step = 0; step < 5; ++step) {
          const float frac = static_cast<float>(step) / 4.0f;
          const float rad = r_in + (r_out - r_in) * frac;
          const float px = cx + std::cos(ang) * rad;
          const float py = cy + std::sin(ang) * rad;
          const float sz = 7.0f + (1.0f - frac) * 4.0f;
          r.draw_rounded_rect(px - sz * 0.5f, py - sz * 0.5f, sz, sz, sz * 0.5f,
                              {0.65f + 0.35f * frac, accent.g, 1.0f, 0.45f + 0.50f * frac});
        }
      }
    } else {
      // 5. Aurora Ribbons (audio-reactive drifting light ribbons + beat particles)
      for (int row = 0; row < 6; ++row) {
        const float band_val = music_paused_ ? 0.12f : vis.bands[row * 3 + 1];
        const float ry = vy + 36.0f + row * 44.0f +
                         std::sin(time_sec_ * (1.2f + row * 0.3f) + row) * (8.0f + band_val * 16.0f);
        const float rw = (vw - 80.0f) * (0.28f + 0.72f * band_val);
        const float rx = vx + (vw - rw) * 0.5f +
                         std::cos(time_sec_ * (0.9f + row * 0.25f) + row * 1.3f) * 38.0f;
        const float rh = 14.0f + band_val * 18.0f;
        const float tint = static_cast<float>(row) / 5.0f;
        r.draw_rounded_rect(rx, ry, rw, rh, rh * 0.5f,
                            {std::clamp(accent.r * (1.0f - 0.3f * tint) + 0.35f * tint, 0.0f, 1.0f),
                             std::clamp(accent.g * (0.8f + 0.2f * band_val), 0.0f, 1.0f),
                             1.0f, 0.32f + 0.52f * band_val});
      }
      for (int p = 0; p < 16; ++p) {
        const float b = music_paused_ ? 0.1f : vis.bands[p];
        const float px = vx + 40.0f + std::fmod(p * 63.0f + time_sec_ * (28.0f + p * 4.0f), vw - 80.0f);
        const float py = vy + 30.0f + (vh - 60.0f) * (0.5f + 0.42f * std::sin(time_sec_ * 1.8f + p * 0.9f));
        const float sz = 6.0f + b * 14.0f;
        r.draw_rounded_rect(px - sz * 0.5f, py - sz * 0.5f, sz, sz, sz * 0.5f,
                            {0.85f, 0.95f, 1.0f, 0.35f + 0.60f * b});
      }
    }

    // DAP status strip: progress bar + MM:SS + EQ & Repeat/Shuffle badges
    static constexpr const char* kEqShort[5] = {"EQ: Flat", "EQ: Bass", "EQ: Vocal", "EQ: Warm", "EQ: Treble"};
    static constexpr const char* kRepShort[4] = {"Off", "Repeat All", "Repeat 1", "Shuffle"};
    auto fmt_mmss = [](double sec) -> std::string {
      if (sec < 0.0) sec = 0.0;
      const int s = static_cast<int>(sec);
      char buf[16];
      std::snprintf(buf, sizeof(buf), "%d:%02d", s / 60, s % 60);
      return buf;
    };
    const double pos_s = mp3_player_.is_active() ? mp3_player_.position_sec() : 0.0;
    const double dur_s = mp3_player_.is_active() ? mp3_player_.duration_sec() : 0.0;
    const float bar_x = vx;
    const float bar_y = vy + vh + 14.0f;
    const float bar_w = vw;
    r.draw_rounded_rect(bar_x, bar_y, bar_w, 6.0f, 3.0f, {1.0f, 1.0f, 1.0f, 0.14f});
    if (dur_s > 0.5) {
      const float frac = static_cast<float>(std::clamp(pos_s / dur_s, 0.0, 1.0));
      r.draw_rounded_rect(bar_x, bar_y, std::max(6.0f, bar_w * frac), 6.0f, 3.0f, accent);
      r.draw_text(fmt_mmss(pos_s) + " / " + fmt_mmss(dur_s), bar_x, bar_y + 12.0f, 14,
                  {0.82f, 0.88f, 0.96f, 0.88f});
    }
    std::string sleep_badge;
    if (music_sleep_remaining_sec_ > 0.0f) {
      sleep_badge = "  •  Sleep " + fmt_mmss(music_sleep_remaining_sec_);
    }
    const std::string dap_badges = std::string(kEqShort[music_eq_mode_ % 5]) + "  •  " +
                                   kRepShort[music_repeat_mode_ % 4] + sleep_badge +
                                   "  •  SELECT: Hold";
    r.draw_text(dap_badges, bar_x + bar_w, bar_y + 12.0f, 14,
                {0.68f, 0.86f, 1.0f, 0.90f}, false, true);

    // Clear in-card key legend for X (Repeat/Shuffle), Y (Software EQ), R2 (Sleep), Visualizer & Hold
    const std::string key_legend = cfg_.ps_button_icons
        ? "△ Repeat/Shuffle   •   □ EQ   •   R2 Sleep   •   ↑/↓ Visualizer   •   SELECT Hold"
        : "X Repeat/Shuffle   •   Y EQ   •   R2 Sleep   •   ↑/↓ Visualizer   •   SELECT Hold";
    r.draw_text(key_legend, Renderer::kWidth * 0.5f, bar_y + 38.0f, 14,
                {0.72f, 0.78f, 0.88f, 0.85f}, true);

    if (music_dap_hold_) {
      r.draw_rect(0.0f, 0.0f, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.94f});
      r.draw_text("DAP HOLD", Renderer::kWidth * 0.5f, Renderer::kHeight * 0.44f, 30,
                  {0.65f, 0.84f, 1.0f, 0.90f}, true);
      r.draw_text(track.display_name, Renderer::kWidth * 0.5f, Renderer::kHeight * 0.52f, 18,
                  {0.85f, 0.88f, 0.92f, 0.80f}, true);
      r.draw_text(cfg_.language == Language::German ? "SELECT zum Entsperren" : "Press SELECT to unlock",
                  Renderer::kWidth * 0.5f, Renderer::kHeight * 0.58f, 15,
                  {0.55f, 0.62f, 0.72f, 0.80f}, true);
      return;
    }

    draw_bottom_bar(r, tr(cfg_.language, "help.play_pause"), tr(cfg_.language, "help.back"),
                    "Repeat/Shuffle",
                    cfg_.ps_button_icons ? "□ EQ • L1/R1 Track • ←/→ ±10s"
                                         : "Y EQ • L1/R1 Track • ←/→ ±10s");
    return;
  }

  if (screen_ == AppScreen::ThemeStoreView) {
    r.draw_rounded_rect(110.0f, 86.0f, 1060.0f, 560.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "tstore.title"), 150.0f, 114.0f, 28, {1.0f, 1.0f, 1.0f, 1.0f});
    r.draw_text(tr(cfg_.language, "tstore.hint"), 150.0f, 152.0f, 17, {0.80f, 0.80f, 0.80f, 0.9f});

    // Four rows fit in the panel; scroll so the cursor stays visible.
    const int total = static_cast<int>(store_catalog_.size());
    constexpr int kMaxVisible = 4;
    const int win_start = std::clamp(store_cursor_ - kMaxVisible + 1, 0, std::max(0, total - kMaxVisible));
    const int win_end = std::min(total, win_start + kMaxVisible);
    if (total > kMaxVisible) {
      r.draw_text(std::to_string(store_cursor_ + 1) + " / " + std::to_string(total), 1130.0f, 114.0f,
                  17, {0.80f, 0.80f, 0.80f, 0.9f}, false, true);
    }
    for (int i = win_start; i < win_end; ++i) {
      const float ry = 200.0f + static_cast<float>(i - win_start) * 94.0f;
      const bool sel = (i == store_cursor_);
      if (sel) {
        r.draw_rounded_rect(142.0f, ry - 6.0f, 996.0f, 82.0f, style::kRadius, style::kFocus);
      }
      const auto& t = store_catalog_[i];
      r.draw_rounded_rect(164.0f, ry + 6.0f, 56.0f, 56.0f, 12.0f,
                          {t.wave_secondary.r, t.wave_secondary.g, t.wave_secondary.b, 1.0f});
      const std::string t_status =
          (t.id == cfg_.active_theme)
              ? (std::string("  [") + tr(cfg_.language, "common.active") + "]")
              : (t.installed ? (std::string("  [") + tr(cfg_.language, "common.installed") + "]")
                             : "");
      r.draw_text(t.name + t_status, 238.0f, ry + 6.0f, 22, {1.0f, 1.0f, 1.0f, 1.0f});
      r.draw_text(t.description + "  —  " + t.author, 238.0f, ry + 38.0f, 17,
                  {0.82f, 0.90f, 0.98f, 0.85f});
    }
    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"),
                    tr(cfg_.language, "help.options"), tr(cfg_.language, "help.sub_right"));
    return;
  }

  if (screen_ == AppScreen::BootscreenStoreView) {
    r.draw_rounded_rect(110.0f, 86.0f, 1060.0f, 560.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "bstore.title"), 150.0f, 114.0f, 28, {1.0f, 1.0f, 1.0f, 1.0f});
    r.draw_text(tr(cfg_.language, "bstore.hint"), 150.0f, 152.0f, 17, {0.80f, 0.80f, 0.80f, 0.9f});
    const int total = static_cast<int>(bootscreen_ids_.size());
    constexpr int kMaxVisible = 4;
    const int win_start =
        std::clamp(bootscreen_cursor_ - kMaxVisible + 1, 0, std::max(0, total - kMaxVisible));
    const int win_end = std::min(total, win_start + kMaxVisible);
    if (total > kMaxVisible) {
      r.draw_text(std::to_string(bootscreen_cursor_ + 1) + " / " + std::to_string(total), 1130.0f,
                  114.0f, 17, {0.80f, 0.80f, 0.80f, 0.9f}, false, true);
    }
    const std::string dir = cfg_.assets_root + "/boot/bootscreens/";
    for (int i = win_start; i < win_end; ++i) {
      const float ry = 200.0f + static_cast<float>(i - win_start) * 94.0f;
      if (i == bootscreen_cursor_) {
        r.draw_rounded_rect(142.0f, ry - 6.0f, 996.0f, 82.0f, style::kRadius, style::kFocus);
      }
      const std::string& id = bootscreen_ids_[i];
      GLuint thumb = r.load_image_texture(dir + id + "_thumb.png");
      if (!thumb) thumb = r.load_image_texture(dir + id + ".png");
      if (thumb) {
        r.draw_texture(thumb, 160.0f, ry, 124.0f, 70.0f);
      } else {
        r.draw_rounded_rect(160.0f, ry, 124.0f, 70.0f, 6.0f, {0.0f, 0.0f, 0.0f, 1.0f});
      }
      const std::string status = (id == cfg_.bootscreen)
                                     ? (std::string("  [") + tr(cfg_.language, "common.active") + "]")
                                     : "";
      r.draw_text(bootscreen_name(id) + status, 304.0f, ry + 6.0f, 22, {1.0f, 1.0f, 1.0f, 1.0f});
      r.draw_text(fit_text(r, bootscreen_desc(id), 17, 820.0f), 304.0f, ry + 38.0f, 17,
                  {0.82f, 0.90f, 0.98f, 0.85f});
    }
    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "",
                    tr(cfg_.language, "help.sub_right"));
    return;
  }

  if (screen_ == AppScreen::AppStoreView) {
    render_app_store(r);
    return;
  }
  if (screen_ == AppScreen::MyAppsView) {
    render_my_apps(r);
    return;
  }

  if (screen_ == AppScreen::WifiSettingsView) {
    r.draw_rounded_rect(140.0f, 95.0f, 1000.0f, 520.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "wifi.title"), 180.0f, 124.0f, 24, {1.0f, 1.0f, 1.0f, 1.0f});
    r.draw_text(wifi_scanning_ ? std::string(tr(cfg_.language, "wifi.scanning")) : wifi_status_, 180.0f, 160.0f, 17, {0.80f, 0.80f, 0.80f, 0.92f});

    if (wifi_entering_pass_) {
      render_wifi_osk(r, 198.0f);
    } else {
      const int n = std::min(6, static_cast<int>(wifi_list_.size()));
      for (int i = 0; i < n; ++i) {
        const float ry = 204.0f + i * 52.0f;
        const bool sel = (i == wifi_cursor_);
        if (sel) {
          r.draw_rounded_rect(166.0f, ry - 6.0f, 948.0f, 42.0f, style::kRadius, style::kFocus);
        }
        r.draw_text(wifi_list_[i].ssid +
                        (wifi_list_[i].connected
                             ? (std::string("  ") + tr(cfg_.language, "wifi.connected"))
                             : ""),
                    188.0f, ry + 4.0f, 20, {1.0f, 1.0f, 1.0f, 1.0f});
        r.draw_text(std::to_string(wifi_list_[i].signal) + "%", 1094.0f, ry + 4.0f, 18,
                    {0.80f, 0.80f, 0.80f, 0.9f}, false, true);
      }
      const int real_n = static_cast<int>(wifi_list_.size());
      const float ry_scan = 204.0f + n * 52.0f + 12.0f;
      if (wifi_cursor_ == real_n) {
        r.draw_rounded_rect(166.0f, ry_scan - 6.0f, 948.0f, 44.0f, style::kRadius, style::kFocus);
      }
      r.draw_text(tr(cfg_.language, "wifi.rescan"), 188.0f, ry_scan + 4.0f, 20,
                  {1.0f, 1.0f, 1.0f, 1.0f});
    }
    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "",
                    wifi_entering_pass_ ? tr(cfg_.language, "help.osk_right")
                                        : tr(cfg_.language, "help.sub_right"));
    return;
  }

  if (screen_ == AppScreen::BluetoothSettingsView) {
    r.draw_rounded_rect(140.0f, 95.0f, 1000.0f, 520.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "bt.title"), 180.0f, 124.0f, 24, {1.0f, 1.0f, 1.0f, 1.0f});

    if (bt_cursor_ == 0) {
      r.draw_rounded_rect(166.0f, 174.0f, 948.0f, 44.0f, style::kRadius, style::kFocus);
    }
    r.draw_text(tr(cfg_.language, "bt.power"), 188.0f, 184.0f, 20, {1.0f, 1.0f, 1.0f, 1.0f});
    r.draw_text(bt_power_ ? tr(cfg_.language, "common.on") : tr(cfg_.language, "common.off"),
                1094.0f, 184.0f, 20, {0.80f, 0.80f, 0.80f, 1.0f}, false, true);

    if (bt_cursor_ == 1) {
      r.draw_rounded_rect(166.0f, 228.0f, 948.0f, 44.0f, style::kRadius, style::kFocus);
    }
    r.draw_text(tr(cfg_.language, "bt.scan"), 188.0f, 238.0f, 20, {1.0f, 1.0f, 1.0f, 1.0f});

    const int n = std::min(5, static_cast<int>(bt_list_.size()));
    for (int i = 0; i < n; ++i) {
      const float ry = 294.0f + i * 52.0f;
      if (bt_cursor_ == i + 2) {
        r.draw_rounded_rect(166.0f, ry - 6.0f, 948.0f, 44.0f, style::kRadius, style::kFocus);
      }
      r.draw_text(bt_list_[i].name +
                      (bt_list_[i].connected
                           ? (std::string("  ") + tr(cfg_.language, "wifi.connected"))
                           : ""),
                  188.0f, ry + 4.0f, 20, {1.0f, 1.0f, 1.0f, 1.0f});
    }
    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "",
                    tr(cfg_.language, "help.sub_right"));
    return;
  }

  if (screen_ == AppScreen::StorageView) {
    StorageBreakdown sb;
    {
      std::lock_guard<std::mutex> lock(storage_mutex_);
      sb = storage_stats_;
    }
    const bool scanning = storage_scanning_.load();

    r.draw_rounded_rect(100.0f, 84.0f, 1080.0f, 558.0f, style::kRadius, style::kSurface);

    r.draw_text(tr(cfg_.language, "stor.title"), 140.0f, 110.0f, 24, {1.0f, 1.0f, 1.0f, 1.0f});

    if (scanning) {
      r.draw_text(tr(cfg_.language, "stor.scanning"), 1140.0f, 114.0f, 18,
                  {0.80f, 0.80f, 0.80f, 0.95f}, false, true);
    } else if (sb.total_bytes > 0) {
      const int used_pct =
          static_cast<int>((static_cast<double>(sb.used_bytes) * 100.0) / sb.total_bytes + 0.5);
      const std::string summary = format_bytes_human(sb.used_bytes) + " " +
                                  tr(cfg_.language, "stor.used_of") + " " +
                                  format_bytes_human(sb.total_bytes) + " (" +
                                  std::to_string(used_pct) + "%)";
      r.draw_text(summary, 1140.0f, 114.0f, 18, {0.80f, 0.80f, 0.80f, 0.95f}, false, true);
    }

    struct Seg {
      const char* label_key;
      uint64_t bytes;
      int files;
      Color4 color;
    };
    const std::array<Seg, 8> segs = {{
        {"stor.games", sb.games.bytes, sb.games.file_count, {0.18f, 0.86f, 1.00f, 0.96f}},
        {"stor.music", sb.music.bytes, sb.music.file_count, {0.17f, 0.88f, 0.55f, 0.96f}},
        {"stor.videos", sb.videos.bytes, sb.videos.file_count, {1.00f, 0.55f, 0.20f, 0.96f}},
        {"stor.photos", sb.photos.bytes, sb.photos.file_count, {0.92f, 0.30f, 0.84f, 0.96f}},
        {"stor.apps", sb.apps.bytes, sb.apps.file_count, {0.58f, 0.40f, 1.00f, 0.96f}},
        {"stor.system", sb.system.bytes, sb.system.file_count, {1.00f, 0.82f, 0.28f, 0.96f}},
        {"stor.cache", sb.cache.bytes, sb.cache.file_count, {0.98f, 0.36f, 0.44f, 0.96f}},
        {"stor.other", sb.other.bytes, 0, {0.56f, 0.64f, 0.74f, 0.90f}},
    }};

    // Segmented Android/PSP-style horizontal storage bar
    const float bar_x = 140.0f;
    const float bar_y = 160.0f;
    const float bar_w = 1000.0f;
    const float bar_h = 34.0f;
    r.draw_rounded_rect(bar_x, bar_y, bar_w, bar_h, style::kRadius, style::kSurface);

    if (sb.total_bytes > 0) {
      float cur_x = bar_x + 2.0f;
      const float inner_w = bar_w - 4.0f;
      const float max_x = bar_x + bar_w - 2.0f;
      for (const auto& s : segs) {
        if (s.bytes == 0 || cur_x >= max_x) continue;
        float w = static_cast<float>((static_cast<double>(s.bytes) / sb.total_bytes) * inner_w);
        if (w < 4.0f) w = 4.0f;  // Ensure non-empty categories remain visible
        if (cur_x + w > max_x) w = max_x - cur_x;
        if (w > 1.0f) {
          r.draw_rounded_rect(cur_x, bar_y + 2.0f, w, bar_h - 4.0f, 4.0f, s.color);
          cur_x += w + 2.0f;
        }
      }
    }

    // Free space sub-line right below bar
    if (sb.total_bytes > 0) {
      const std::string free_str =
          std::string(tr(cfg_.language, "stor.free")) + ": " + format_bytes_human(sb.free_bytes);
      r.draw_text(free_str, bar_x + bar_w, bar_y + 42.0f, 16, {0.80f, 0.80f, 0.80f, 0.85f}, false,
                  true);
    }

    // 2-column category breakdown cards (4 left, 4 right)
    const float grid_y = 232.0f;
    const float col_w = 486.0f;
    const float row_h = 74.0f;
    for (int i = 0; i < static_cast<int>(segs.size()); ++i) {
      const int col = i / 4;
      const int row = i % 4;
      const float cx = 140.0f + col * (col_w + 28.0f);
      const float cy = grid_y + row * row_h;

      r.draw_rounded_rect(cx, cy, col_w, 60.0f, style::kRadius, style::kSurface);

      // Color swatch pill
      r.draw_rounded_rect(cx + 16.0f, cy + 16.0f, 14.0f, 28.0f, 5.0f, segs[i].color);

      // Category label + optional file count
      r.draw_text(tr(cfg_.language, segs[i].label_key), cx + 44.0f, cy + 12.0f, 19,
                  {1.0f, 1.0f, 1.0f, 0.98f});
      if (segs[i].files > 0) {
        const std::string ftxt =
            std::to_string(segs[i].files) + " " + tr(cfg_.language, "stor.files");
        r.draw_text(ftxt, cx + 44.0f, cy + 36.0f, 14, {0.66f, 0.80f, 0.96f, 0.78f});
      }

      // Right-aligned size + percentage
      r.draw_text(format_bytes_human(segs[i].bytes), cx + col_w - 16.0f, cy + 12.0f, 19,
                  {1.0f, 1.0f, 1.0f, 0.98f}, false, true);
      if (sb.total_bytes > 0) {
        char pbuf[16];
        const double pct = (static_cast<double>(segs[i].bytes) * 100.0) / sb.total_bytes;
        std::snprintf(pbuf, sizeof(pbuf), "%.1f%%", pct);
        r.draw_text(pbuf, cx + col_w - 16.0f, cy + 36.0f, 14, {0.66f, 0.80f, 0.96f, 0.78f}, false,
                    true);
      }
    }

    // 3 interactive action buttons along the bottom of the panel
    draw_ui_button(r, 310.0f, 566.0f, 300.0f, 44.0f, tr(cfg_.language, "stor.rescan"),
                   storage_cursor_ == 0);
    draw_ui_button(r, 640.0f, 566.0f, 300.0f, 44.0f, tr(cfg_.language, "stor.clear_cache"),
                   storage_cursor_ == 1);
    draw_ui_button(r, 970.0f, 566.0f, 300.0f, 44.0f, tr(cfg_.language, "stor.clear_ota"),
                   storage_cursor_ == 2);

    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "",
                    tr(cfg_.language, "set.savedata"));
    return;
  }

  if (screen_ == AppScreen::SaveDataView) {
    r.draw_rounded_rect(100.0f, 84.0f, 1080.0f, 558.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "savedata.title"), 140.0f, 110.0f, 24,
                {1.0f, 1.0f, 1.0f, 1.0f});
    const int total = static_cast<int>(savedata_list_.size());
    r.draw_text(std::to_string(total), 1140.0f, 114.0f, 18,
                {0.80f, 0.80f, 0.80f, 0.90f}, false, true);

    if (total == 0) {
      r.draw_text(tr(cfg_.language, "savedata.empty"), Renderer::kWidth * 0.5f, 340.0f, 20,
                  {0.78f, 0.82f, 0.88f, 0.88f}, true);
    } else {
      constexpr int kMaxVis = 5;
      const int win_start =
          std::clamp(savedata_cursor_ - kMaxVis + 1, 0, std::max(0, total - kMaxVis));
      const int win_end = std::min(total, win_start + kMaxVis);
      for (int i = win_start; i < win_end; ++i) {
        const auto& sv = savedata_list_[i];
        const float ry = 166.0f + static_cast<float>(i - win_start) * 86.0f;
        const bool sel = (i == savedata_cursor_);
        r.draw_rounded_rect(136.0f, ry, 1008.0f, 76.0f, style::kRadius,
                            sel ? style::kFocus : Color4{1.0f, 1.0f, 1.0f, 0.05f});
        if (!sv.icon_path.empty()) {
          GLuint itex = r.load_image_texture(sv.icon_path);
          if (itex) {
            r.draw_texture(itex, 150.0f, ry + 10.0f, 104.0f, 56.0f, 1.0f);
          }
        }
        const float tx = sv.icon_path.empty() ? 160.0f : 274.0f;
        r.draw_text(sv.title, tx, ry + 14.0f, 20, {1.0f, 1.0f, 1.0f, 0.98f});
        std::string sub = sv.subtitle.empty() ? sv.dir_name : (sv.subtitle + "  •  " + sv.dir_name);
        r.draw_text(sub, tx, ry + 42.0f, 15, {0.72f, 0.80f, 0.90f, 0.84f});
        r.draw_text(format_bytes_human(sv.size_bytes), 1120.0f, ry + 26.0f, 18,
                    {0.84f, 0.90f, 0.98f, 0.92f}, false, true);
      }
    }

    if (savedata_confirm_delete_) {
      r.draw_rect(0.0f, 0.0f, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.62f});
      r.draw_rounded_rect(340.0f, 240.0f, 600.0f, 220.0f, style::kRadius, style::kSurface);
      r.draw_text(tr(cfg_.language, "savedata.confirm_title"), 640.0f, 274.0f, 24,
                  {1.0f, 1.0f, 1.0f, 1.0f}, true);
      r.draw_text(tr(cfg_.language, "savedata.confirm_desc"), 640.0f, 322.0f, 16,
                  {0.82f, 0.86f, 0.92f, 0.90f}, true);
      draw_ui_button(r, 500.0f, 396.0f, 180.0f, 44.0f, tr(cfg_.language, "common.yes"),
                     savedata_confirm_cursor_ == 0);
      draw_ui_button(r, 780.0f, 396.0f, 180.0f, 44.0f, tr(cfg_.language, "common.no"),
                     savedata_confirm_cursor_ == 1);
    }

    draw_bottom_bar(r, tr(cfg_.language, "savedata.backup"), tr(cfg_.language, "help.back"),
                    tr(cfg_.language, "common.delete"), "");
    return;
  }

  if (screen_ == AppScreen::SystemInfoView) {
    r.draw_rounded_rect(180.0f, 120.0f, 920.0f, 440.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "set.sysinfo"), 220.0f, 150.0f, 24, {1.0f, 1.0f, 1.0f, 1.0f});

    const std::array<std::pair<std::string, std::string>, 6> rows = {{
        {tr(cfg_.language, "sys.software"), std::string("PortalOS v") + kPortalOsVersion},
#ifdef PORTAL_TARGET_RG40XXV
        {tr(cfg_.language, "sys.hardware"), "Anbernic RG40XXV (H700) • Mali-G31 MP2 / 640×480"},
#elif defined(PORTAL_TARGET_TG3040)
        {tr(cfg_.language, "sys.hardware"), "Trimui Brick (TG3040) • A133P / PowerVR GE8300"},
#elif defined(PORTAL_TARGET_TG5040)
        {tr(cfg_.language, "sys.hardware"), "Trimui Smart Pro (TG5040) • A133P / PowerVR GE8300"},
#else
        {tr(cfg_.language, "sys.hardware"), "Trimui Smart Pro S (TG5050) • A523 / Mali-G57"},
#endif
        {tr(cfg_.language, "sys.mac"), sysinfo_mac_},
        {tr(cfg_.language, "sys.ip"), sysinfo_ip_},
        {tr(cfg_.language, "sys.wifi"), wifi_status_},
        {tr(cfg_.language, "sys.storage"), sysinfo_storage_},
    }};
    for (int i = 0; i < 6; ++i) {
      const float ry = 216.0f + i * 50.0f;
      r.draw_text(rows[i].first, 220.0f, ry, 19, {0.80f, 0.80f, 0.80f, 0.95f});
      r.draw_text(rows[i].second, 1060.0f, ry, 19, {1.0f, 1.0f, 1.0f, 0.95f}, false, true);
    }
    draw_bottom_bar(r, "", tr(cfg_.language, "help.back"), "", tr(cfg_.language, "help.sub_right"));
    return;
  }

  if (screen_ == AppScreen::UpdateSettingsView) {
    r.draw_rounded_rect(180.0f, 130.0f, 920.0f, 380.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg_.language, "upd.title"), 220.0f, 160.0f, 24, {1.0f, 1.0f, 1.0f, 1.0f});
    r.draw_text("Current: v" + std::string(kPortalOsVersion) + "  •  Repo: " + cfg_.update_repo,
                220.0f, 202.0f, 18, {0.80f, 0.80f, 0.80f, 0.92f});

    const std::string st =
        update_info_.checked
            ? (update_info_.available
                   ? (std::string(tr(cfg_.language, "upd.available")) + update_info_.latest_version +
                      (update_info_.asset_name.empty() ? "" : ("  (" + update_info_.asset_name + ")")))
                   : std::string(tr(cfg_.language, "upd.uptodate")))
            : (update_info_.error.empty() ? std::string(tr(cfg_.language, "upd.ready"))
                                          : update_info_.error);
    r.draw_text(fit_text(r, st, 20, 840.0f), 220.0f, 244.0f, 20, {1.0f, 1.0f, 1.0f, 1.0f});
    if (update_info_.checked && !update_info_.error.empty()) {
      r.draw_text(fit_text(r, update_info_.error, 16, 840.0f), 220.0f, 274.0f, 16,
                  {1.0f, 0.78f, 0.45f, 0.95f});
    }

    if (update_busy()) {
      draw_update_task(r, 220.0f, 316.0f, 840.0f);
      if (update_task_.load() == kUpdateDownloading) return;
      draw_bottom_bar(r, "", tr(cfg_.language, "help.back"), "", "");
      return;
    }
    if (update_cursor_ == 0) {
      r.draw_rounded_rect(206.0f, 304.0f, 868.0f, 48.0f, style::kRadius, style::kFocus);
    }
    r.draw_text(tr(cfg_.language, "upd.check"), 230.0f, 316.0f, 21, {1.0f, 1.0f, 1.0f, 1.0f});
    if (update_info_.available && !update_info_.download_url.empty()) {
      if (update_cursor_ == 1) {
        r.draw_rounded_rect(206.0f, 366.0f, 868.0f, 48.0f, style::kRadius, style::kFocus);
      }
      r.draw_text(tr(cfg_.language, "upd.download"), 230.0f, 378.0f, 21, {1.0f, 1.0f, 1.0f, 1.0f});
    }
    draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"), "",
                    tr(cfg_.language, "help.sub_right"));
    return;
  }

  if (screen_ == AppScreen::SettingsPageView) {
    render_settings_page(r);
    return;
  }

  // Category row: flat white icons, focused one scaled x1.2, others at 0.9.
  for (int c = 0; c < static_cast<int>(XmbCategory::Count); ++c) {
    const float d = static_cast<float>(c) - smooth_cat_;
    const float cx = kAxisX + d * kCatSpacing;
    if (cx < -kCatIconSize || cx > Renderer::kWidth + kCatIconSize) continue;
    const float focus = std::clamp(1.0f - std::abs(d), 0.0f, 1.0f);
    const float size = kCatIconSize * (1.0f + 0.2f * focus);
    const float alpha = (c == active_cat_)
                            ? 1.0f
                            : 0.9f * std::clamp(1.6f - std::abs(d) * 0.25f, 0.0f, 1.0f);
    r.draw_category_icon(static_cast<CategoryIcon>(c), cx, kCatRowY, size,
                         {1.0f, 1.0f, 1.0f, alpha});
  }

  // Item column on the axis. The focused item sits on the hairline; the one
  // before it moves up above the category row, the rest follow below.
  const int count = item_count_for_category(cur_cat);
  const int cur_idx = std::clamp(item_index_[active_cat_], 0, count - 1);
  bool wide_col = false;
  (void)item_icon_path(cur_cat, cur_idx, wide_col);
  const float big_w = wide_col ? 288.0f : 120.0f;
  const float big_h = wide_col ? 160.0f : 120.0f;
  const float small_w = wide_col ? 120.0f : 60.0f;
  const float small_h = wide_col ? 67.0f : 60.0f;
  const float pitch = wide_col ? 88.0f : 72.0f;
  const float first_below = big_h * 0.5f + 26.0f + small_h * 0.5f;
  const float first_above = kLineY - 64.0f;
  auto item_y = [&](float d) {
    if (d >= 0.0f) {
      return d <= 1.0f ? kLineY + d * first_below : kLineY + first_below + (d - 1.0f) * pitch;
    }
    return d >= -1.0f ? kLineY + d * first_above : kLineY - first_above + (d + 1.0f) * pitch;
  };

  for (int i = 0; i < count; ++i) {
    const float d = static_cast<float>(i) - smooth_item_;
    if (d < -1.6f || d > 7.0f) continue;
    const float y = item_y(d);
    if (y + small_h * 0.5f > Renderer::kHeight - 56.0f) continue;  // keep clear of the help bar
    const float focus = std::clamp(1.0f - std::abs(d), 0.0f, 1.0f);
    const float w = lerp(small_w, big_w, focus);
    const float h = lerp(small_h, big_h, focus);
    const float alpha = lerp(d < 0.0f ? 0.7f : 0.9f, 1.0f, focus);

    bool is_wide = false;
    const std::string icon_path = item_icon_path(cur_cat, i, is_wide);
    draw_icon_fit(r, icon_path, kAxisX, y, w, h, alpha);

    if (focus < 0.5f) {
      const float tx = kAxisX + small_w * 0.5f + 22.0f;
      const float label_a = alpha * (1.0f - focus * 2.0f);
      r.draw_text(fit_text(r, item_label(cur_cat, i), 22, Renderer::kWidth - tx - 40.0f), tx,
                  y - 14.0f, 22, {1.0f, 1.0f, 1.0f, label_a});
    }
  }

  // Info column: category (small), title above the hairline, details below.
  std::string cat_header = tr(cfg_.language, kCategoryKeys[active_cat_]);
  if (cur_cat == XmbCategory::Game) {
    const char* fkey = (game_filter_ == GameFilter::All)
                           ? "game.filter_all"
                           : (game_filter_ == GameFilter::Favorites ? "game.filter_fav"
                                                                    : "game.filter_recent");
    cat_header += "  •  " + std::string(tr(cfg_.language, fkey)) +
                  (cfg_.ps_button_icons ? "  (□)" : "  (Y)");
  } else if (cur_cat == XmbCategory::Music && !music_.empty()) {
    const char* skey = (music_sort_ == MusicSort::Title)
                           ? "music.sort_title"
                           : (music_sort_ == MusicSort::Artist ? "music.sort_artist"
                                                               : "music.sort_album");
    cat_header += "  •  " + std::string(tr(cfg_.language, "music.sort_prefix")) +
                  tr(cfg_.language, skey) + (cfg_.ps_button_icons ? "  (□)" : "  (Y)");
  }
  r.draw_text(cat_header, kInfoX, 262.0f, 18, {1.0f, 1.0f, 1.0f, 0.85f});
  r.draw_text(fit_text(r, item_label(cur_cat, cur_idx), 36, kInfoMaxW), kInfoX, 300.0f, 36, kWhite);
  r.draw_rect(kInfoX, kLineY - 1.25f, Renderer::kWidth - kInfoX, 2.5f, kLineColor);
  r.draw_text(fit_text(r, item_sublabel(cur_cat, cur_idx), 24, kInfoMaxW), kInfoX, 374.0f, 24,
              {1.0f, 1.0f, 1.0f, 0.92f});

  std::string tri_lbl = tr(cfg_.language, "help.options");
  std::string sq_lbl;
  if (cur_cat == XmbCategory::Game) {
    sq_lbl = tr(cfg_.language, "help.filter");
  } else if (cur_cat == XmbCategory::Music && !music_.empty()) {
    sq_lbl = tr(cfg_.language, "help.sort");
    if (cur_idx == 0) {
      tri_lbl = music_search_query_.empty() ? "" : tr(cfg_.language, "help.clear");
    } else if (cur_idx - 1 < static_cast<int>(visible_music_indices_.size())) {
      tri_lbl = tr(cfg_.language, "help.delete");
    } else {
      tri_lbl.clear();
    }
  }
  draw_bottom_bar(r, tr(cfg_.language, "help.open"), tr(cfg_.language, "help.back"),
                  tri_lbl, tr(cfg_.language, "help.right"), sq_lbl);

  if (screen_ == AppScreen::VshOverlay) {
    vsh_menu_.render(r, cfg_);
  }
}

}  // namespace portal
