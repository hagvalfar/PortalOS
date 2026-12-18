// App Store and My Apps screens of the XMB (Store category).
//
// The store lists the PortalOS app catalog (cached online copy, else the one
// bundled in assets/app_store/catalog.json). Installs, updates, uninstalls,
// service start/stop and the catalog download run on one worker thread, one
// job after the other, so the UI never blocks on curl or unzip.

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "core/i18n.hpp"
#include "ui/brick_theme.hpp"
#include "ui/brick_draw.hpp"
#include "ui/style.hpp"
#include "ui/xmb.hpp"

namespace portal {
namespace {

std::string fit_text(Renderer& r, const std::string& text, int size_px, float max_w) {
  return r.fit_text(text, size_px, max_w);
}

std::string format_size(uint64_t bytes) {
  if (bytes == 0) return {};
  char buf[32];
  if (bytes >= 1024ULL * 1024ULL) {
    std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
  } else {
    std::snprintf(buf, sizeof(buf), "%llu KB", static_cast<unsigned long long>((bytes + 1023) / 1024));
  }
  return buf;
}

constexpr Color4 kWhite{1.0f, 1.0f, 1.0f, 1.0f};
constexpr Color4 kSubText{0.82f, 0.90f, 0.98f, 0.85f};
constexpr Color4 kDimText{0.80f, 0.80f, 0.80f, 0.9f};
constexpr Color4 kGoodText{0.55f, 0.90f, 0.60f, 1.0f};
constexpr Color4 kAccentText{1.0f, 0.82f, 0.40f, 1.0f};

// Panel geometry shared by both screens: five rows of three text lines
// (name, description, details) inside the 86..646 panel.
constexpr float kRowTop = 196.0f;
constexpr float kRowStep = 88.0f;
constexpr float kFocusTop = -6.0f;     // focus bar relative to the row
constexpr float kFocusHeight = 82.0f;  // covers all three lines
constexpr float kIconY = 7.0f;         // 56 px icon, centred in the bar
constexpr int kVisibleRows = 5;

int window_start(int cursor, int total) {
  return std::clamp(cursor - kVisibleRows + 1, 0, std::max(0, total - kVisibleRows));
}

}  // namespace

std::string XmbApp::app_lang() const { return language_code(cfg_.language); }

// Known catalog categories are translated ("File Transfer" -> appcat.file-transfer).
std::string XmbApp::category_label(const std::string& category) const {
  std::string key = "appcat.";
  for (char c : category) key.push_back(c == ' ' ? '-' : static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  const std::string t = tr(cfg_.language, key.c_str());
  return t == key ? category : t;
}

// ---------------------------------------------------------------------------
// Worker thread
// ---------------------------------------------------------------------------

void XmbApp::queue_app_job(AppJob job) {
  job.data_root = cfg_.data_root;
  job.assets_root = cfg_.assets_root;
  job.lang = app_lang();
  bool start_thread = false;
  {
    std::lock_guard<std::mutex> lock(app_job_mutex_);
    app_job_queue_.push_back(std::move(job));
    if (!app_job_running_.load()) {
      app_job_running_.store(true);
      start_thread = true;
    }
  }
  if (start_thread) {
    // The previous worker has already marked itself finished.
    if (app_job_thread_.joinable()) app_job_thread_.join();
    app_job_thread_ = std::thread([this]() { run_app_jobs(); });
  }
}

void XmbApp::run_app_jobs() {
  while (true) {
    AppJob job;
    {
      std::lock_guard<std::mutex> lock(app_job_mutex_);
      if (app_job_queue_.empty()) {
        app_job_active_id_.clear();
        app_job_running_.store(false);
        return;
      }
      job = std::move(app_job_queue_.front());
      app_job_queue_.pop_front();
      app_job_active_id_ = job.id;
    }

    const Language lang = language_from_string(job.lang);
    std::string message;
    std::string err;
    bool apps_changed = false;
    bool catalog_done = false;
    bool catalog_ok = false;

    switch (job.kind) {
      case AppJob::Kind::FetchCatalog: {
        catalog_done = true;
        catalog_ok = fetch_app_catalog(job.url, job.data_root, err);
        if (catalog_ok) {
          for (const auto& app : load_app_catalog(job.data_root, job.assets_root)) {
            fetch_app_icon(app, job.data_root);
          }
        }
        break;
      }
      case AppJob::Kind::Install: {
        const bool update = !job.installed.id.empty();
        if (job.was_running) service_stop(job.installed, job.data_root, job.lang);
        if (install_catalog_app(job.catalog_app, job.data_root, err)) {
          message = std::string(tr(lang, update ? "toast.app_updated" : "toast.app_installed")) + job.name;
          if (job.was_running) {
            for (const auto& a : discover_installed_apps(job.data_root)) {
              if (a.id == job.id && a.is_service()) {
                std::string serr;
                service_start(a, job.data_root, job.lang, serr);
              }
            }
          }
        } else {
          message = std::string(tr(lang, "toast.app_failed")) + job.name + ": " + err;
        }
        apps_changed = true;
        break;
      }
      case AppJob::Kind::Uninstall: {
        if (job.installed.is_service()) service_stop(job.installed, job.data_root, job.lang);
        if (uninstall_app(job.id, job.data_root, job.remove_data, err)) {
          message = std::string(tr(lang, "toast.app_removed")) + job.name;
        } else {
          message = std::string(tr(lang, "toast.app_failed")) + job.name + ": " + err;
        }
        apps_changed = true;
        break;
      }
      case AppJob::Kind::ServiceStart: {
        if (service_start(job.installed, job.data_root, job.lang, err)) {
          message = std::string(tr(lang, "toast.svc_started")) + job.name;
        } else {
          message = std::string(tr(lang, "toast.app_failed")) + job.name + ": " + err;
        }
        apps_changed = true;
        break;
      }
      case AppJob::Kind::ServiceStop: {
        service_stop(job.installed, job.data_root, job.lang);
        message = std::string(tr(lang, "toast.svc_stopped")) + job.name;
        apps_changed = true;
        break;
      }
      case AppJob::Kind::RemoveLegacy: {
        std::error_code ec;
        std::filesystem::remove_all(job.installed.dir, ec);
        message = ec ? std::string(tr(lang, "toast.app_failed")) + job.name
                     : std::string(tr(lang, "toast.app_removed")) + job.name;
        app_log(job.data_root, "removed old app " + job.installed.dir);
        apps_changed = true;
        break;
      }
    }

    std::lock_guard<std::mutex> lock(app_job_mutex_);
    if (!message.empty()) app_job_messages_.push_back(message);
    if (apps_changed) app_job_apps_changed_ = true;
    if (catalog_done) {
      app_job_catalog_done_ = true;
      app_job_catalog_ok_ = catalog_ok;
    }
  }
}

void XmbApp::poll_app_jobs() {
  std::vector<std::string> messages;
  bool apps_changed = false;
  bool catalog_done = false;
  bool catalog_ok = false;
  {
    std::lock_guard<std::mutex> lock(app_job_mutex_);
    messages.swap(app_job_messages_);
    apps_changed = app_job_apps_changed_;
    catalog_done = app_job_catalog_done_;
    catalog_ok = app_job_catalog_ok_;
    app_job_apps_changed_ = false;
    app_job_catalog_done_ = false;
  }
  if (catalog_done) {
    catalog_fetching_ = false;
    catalog_fetched_ = catalog_ok;
    catalog_offline_ = !catalog_ok;
    // The setup wizard keeps indices into the catalog while it shows them.
    if (!(screen_ == AppScreen::SetupWizard && setup_step_ == 5)) {
      app_catalog_ = load_app_catalog(cfg_.data_root, cfg_.assets_root);
      if (screen_ == AppScreen::SetupWizard) rebuild_setup_app_list();
    }
    const int n = static_cast<int>(app_catalog_.size());
    app_store_cursor_ = n > 0 ? std::clamp(app_store_cursor_, 0, n - 1) : 0;
  }
  if (apps_changed) {
    refresh_installed_apps();
    sysinfo_ip_ = get_local_ip_address();
#ifdef PORTAL_TARGET_TG3040
    // PSP games are listed only while the PPSSPP app is installed.
    const bool has_psp = path_exists(cfg_.data_root + "/PortalOS/apps/ppsspp-powervr");
    if (has_psp != brick_psp_app_) {
      brick_psp_app_ = has_psp;
      reload_libraries();
    }
#endif
  }
  if (!messages.empty()) show_toast(messages.back());
}

bool XmbApp::app_job_pending(const std::string& id) {
  std::lock_guard<std::mutex> lock(app_job_mutex_);
  if (app_job_active_id_ == id && !id.empty()) return true;
  return std::any_of(app_job_queue_.begin(), app_job_queue_.end(),
                     [&](const AppJob& j) { return j.id == id; });
}

// The worker downloads into PortalOS/cache/apps/<id>.zip with curl; its size
// against the catalog's size is the progress. Once complete, the zip is
// verified and unpacked, and the row shows "Please wait..." again.
std::string XmbApp::app_download_progress(const CatalogApp& app) {
  if (app.size == 0) return {};
  {
    std::lock_guard<std::mutex> lock(app_job_mutex_);
    if (app_job_active_id_ != app.manifest.id) return {};
  }
  std::error_code ec;
  const std::filesystem::path zip =
      std::filesystem::path(AppPaths::for_root(cfg_.data_root).cache_dir) / (app.manifest.id + ".zip");
  const auto got = std::filesystem::file_size(zip, ec);
  if (ec || got >= app.size) return {};
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.1f / %.1f MB  %d%%", static_cast<double>(got) / 1048576.0,
                static_cast<double>(app.size) / 1048576.0, static_cast<int>(got * 100 / app.size));
  return buf;
}

// ---------------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------------

void XmbApp::refresh_installed_apps() {
  installed_apps_ = discover_installed_apps(cfg_.data_root);
  autostart_ids_ = load_autostart(cfg_.data_root);
  service_running_.clear();
  service_info_.clear();
  for (const auto& a : installed_apps_) {
    if (a.is_service()) {
      const bool running = service_running(a, cfg_.data_root);
      service_running_[a.id] = running;
      // The service may have written its own line (generated password).
      if (running) service_info_[a.id] = service_info_text(a, "{ip}", cfg_.data_root);
    }
  }
}

void XmbApp::rebuild_setup_app_list() {
  setup_app_indices_.clear();
  for (int i = 0; i < static_cast<int>(app_catalog_.size()); ++i) {
    const auto& a = app_catalog_[i];
    if (a.featured && a.downloadable() && app_is_compatible(a.manifest)) {
      setup_app_indices_.push_back(i);
    }
  }
  setup_app_selected_.assign(setup_app_indices_.size(), false);
}

const CatalogApp* XmbApp::catalog_entry(const std::string& id) const {
  for (const auto& a : app_catalog_) {
    if (a.manifest.id == id) return &a;
  }
  return nullptr;
}

const InstalledApp* XmbApp::installed_package(const std::string& id) const {
  for (const auto& a : installed_apps_) {
    if (a.kind == InstalledKind::Package && a.id == id) return &a;
  }
  return nullptr;
}

bool XmbApp::update_available(const InstalledApp& app) const {
  if (app.kind != InstalledKind::Package) return false;
  const CatalogApp* c = catalog_entry(app.id);
  return c && c->downloadable() && app_is_compatible(c->manifest) &&
         is_newer_version(c->manifest.version, app.manifest.version);
}

std::vector<XmbApp::MyAppRow> XmbApp::my_app_rows() const {
  std::vector<MyAppRow> rows;
  for (int i = 0; i < static_cast<int>(installed_apps_.size()); ++i) {
    if (installed_apps_[i].kind == InstalledKind::Package) rows.push_back({MyAppRow::Kind::Installed, i});
  }
  rows.push_back({MyAppRow::Kind::InputTester, -1});
  rows.push_back({MyAppRow::Kind::KeyMapper, -1});
  for (int i = 0; i < static_cast<int>(installed_apps_.size()); ++i) {
    if (installed_apps_[i].kind == InstalledKind::Legacy) rows.push_back({MyAppRow::Kind::Installed, i});
  }
  return rows;
}

void XmbApp::open_app_store() {
  app_catalog_ = load_app_catalog(cfg_.data_root, cfg_.assets_root);
  refresh_installed_apps();
  const int n = static_cast<int>(app_catalog_.size());
  app_store_cursor_ = n > 0 ? std::clamp(app_store_cursor_, 0, n - 1) : 0;
  app_menu_open_ = false;
  screen_ = AppScreen::AppStoreView;
  if (!catalog_fetched_ && !catalog_fetching_) {
    catalog_fetching_ = true;
    AppJob job;
    job.kind = AppJob::Kind::FetchCatalog;
    job.url = cfg_.app_store_url;
    queue_app_job(std::move(job));
  }
}

void XmbApp::open_my_apps() {
  refresh_installed_apps();
  if (app_catalog_.empty()) app_catalog_ = load_app_catalog(cfg_.data_root, cfg_.assets_root);
  sysinfo_ip_ = get_local_ip_address();
  const int n = static_cast<int>(my_app_rows().size());
  my_apps_cursor_ = std::clamp(my_apps_cursor_, 0, std::max(0, n - 1));
  app_menu_open_ = false;
  if (brick_mode()) {
    // PortalRetro has no My Apps: its Apps tab lists the same (App Store first).
    screen_ = AppScreen::BrickHome;
    brick_tab_ = BrickTab::Apps;
    brick_cursor_[static_cast<int>(BrickTab::Apps)] = my_apps_cursor_ + 1;
    brick_smooth_ = static_cast<float>(my_apps_cursor_ + 1);
    return;
  }
  screen_ = AppScreen::MyAppsView;
}

void XmbApp::open_preview_screen(const std::string& name) {
  screen_ = home_screen();
  active_cat_ = static_cast<int>(XmbCategory::Store);
  smooth_cat_ = static_cast<float>(active_cat_);
  if (name == "appstore") {
    open_app_store();
  } else if (name == "store") {
    item_index_[active_cat_] = 1;  // App Store
    smooth_item_ = 1.0f;
  } else if (name == "myapps" || name == "myapps-menu") {
    open_my_apps();
    // Neutral address for screenshots instead of the PC's own.
    if (const char* ip = std::getenv("PORTAL_PREVIEW_IP")) sysinfo_ip_ = ip;
    if (name == "myapps-menu") {
      const auto rows = my_app_rows();
      if (!rows.empty()) open_app_menu(rows[std::clamp(my_apps_cursor_, 0, static_cast<int>(rows.size()) - 1)]);
    }
  } else if (name.rfind("brick", 0) == 0) {
    // brick, brick-games, brick-list (first console opened), brick-apps, brick-system,
    // brick-themes (theme picker), brick-settings (Display page), brick-perf (Performance page)
    cfg_.boot_ui = "brick";
    screen_ = AppScreen::BrickHome;
    if (name == "brick-games" || name == "brick-list") brick_tab_ = BrickTab::Games;
    if (name == "brick-apps" || name == "brick-apps-menu" || name == "brick-apps-carousel") {
      brick_tab_ = BrickTab::Apps;
      refresh_installed_apps();
      if (name == "brick-apps-carousel") cfg_.brick_apps_view = "carousel";
      if (name == "brick-apps-menu") {
        const auto rows = my_app_rows();
        brick_cursor_[static_cast<int>(BrickTab::Apps)] = 1;
        if (!rows.empty()) open_app_menu(rows[0]);
      }
    }
    if (name == "brick-system") brick_tab_ = BrickTab::System;
    // brick-music, brick-music-search, brick-music-delete, brick-photos,
    // brick-player (PORTAL_PREVIEW_VIS=N picks the visualizer), brick-photo.
    // They need the media scan, which runs in the background: wait for it.
    if (name.rfind("brick-music", 0) == 0 || name.rfind("brick-player", 0) == 0 || name.rfind("brick-photo", 0) == 0) {
      for (int i = 0; i < 500 && library_loading_; ++i) {
        SDL_Delay(10);
        poll_library_scan();
      }
    }
    if (name.rfind("brick-music", 0) == 0) brick_tab_ = BrickTab::Music;
    if (name == "brick-music-search") {
      music_search_open_ = true;
      music_search_query_ = "pix";
      osk_row_ = 1;
    }
    if (name == "brick-music-delete" && !music_.empty()) {
      music_delete_target_idx_ = 0;
      music_delete_cursor_ = 1;
      music_delete_confirm_open_ = true;
    }
    if (name.rfind("brick-player", 0) == 0 && !music_.empty()) {
      music_cursor_ = visible_music_indices_.empty() ? 0 : visible_music_indices_[0];
      music_playing_ = true;
      screen_ = AppScreen::MusicPlayer;
      if (const char* v = std::getenv("PORTAL_PREVIEW_VIS")) music_vis_mode_ = std::atoi(v);
      if (name == "brick-player-hold") music_dap_hold_ = true;
    }
    if (name == "brick-photos") brick_tab_ = BrickTab::Photos;
    if (name == "brick-photo" && !photos_.empty()) {
      photo_cursor_ = 0;
      screen_ = AppScreen::PhotoViewer;
    }
    brick_preview_list_ = name == "brick-list";
    // brick-gameboot: the retro loading screen for the first game, frozen at
    // PORTAL_PREVIEW_T seconds (default 0.9).
    if (name == "brick-gameboot") {
      for (int i = 0; i < 500 && games_loading_; ++i) {
        SDL_Delay(10);
        poll_library_scan();
      }
    }
    if (name == "brick-gameboot" && !games_.empty()) {
      trigger_gameboot(games_[0]);
      const char* t = std::getenv("PORTAL_PREVIEW_T");
      brick_preview_gameboot_t_ = t ? static_cast<float>(std::atof(t)) : 0.9f;
    }
    if (name == "brick-themes") {
      brick_tab_ = BrickTab::System;
      brick_picker_open_ = true;
      brick_picker_orig_ = cfg_.brick_theme;
      brick_picker_cursor_ = brick_theme_index(cfg_.brick_theme);
    }
    if (name == "brick-settings") open_settings_page(SettingsEntry::Display);
    if (name == "brick-perf") open_settings_page(SettingsEntry::Performance);
    if (name == "brick-lights") open_settings_page(SettingsEntry::Lighting);
    if (name == "brick-retroarch") open_settings_page(SettingsEntry::Games);
    if (name == "brick-power") open_settings_page(SettingsEntry::Power);
    if (name == "brick-syspage") open_settings_page(SettingsEntry::System);
    // Sub-pages: brick-store, brick-myapps(-menu), brick-wifi, brick-osk,
    // brick-bt, brick-storage, brick-info, brick-update, brick-vsh.
    if (name == "brick-store") open_app_store();
    if (name == "brick-myapps" || name == "brick-myapps-menu") {
      open_my_apps();
      const auto rows = my_app_rows();
      if (name == "brick-myapps-menu" && !rows.empty()) open_app_menu(rows[0]);
    }
    if (name == "brick-wifi" || name == "brick-osk") {
      screen_ = AppScreen::WifiSettingsView;
      wifi_list_ = {{"PortalNet", 82, true, true}, {"Retro-Cafe", 64, true, false},
                    {"Guest", 41, false, false}};
      wifi_status_ = "PortalNet";
      wifi_entering_pass_ = name == "brick-osk";
      wifi_target_ssid_ = "Retro-Cafe";
      wifi_password_ = "pixel";
    }
    if (name == "brick-bt") screen_ = AppScreen::BluetoothSettingsView;
    if (name == "brick-storage") screen_ = AppScreen::StorageView;
    if (name == "brick-info") screen_ = AppScreen::SystemInfoView;
    if (name == "brick-update") screen_ = AppScreen::UpdateSettingsView;
    if (name.rfind("brick-setup", 0) == 0) {
      // brick-setup0 .. brick-setup6
      screen_ = AppScreen::SetupWizard;
      setup_step_ = std::clamp(name.size() > 11 ? name[11] - '0' : 0, 0, 6);
      setup_cursor_ = 0;
    }
    if (name == "brick-input") screen_ = AppScreen::InputTestView;
    if (name == "brick-keymap") screen_ = AppScreen::KeyMapperView;
    if (name == "brick-toast") show_toast("OldBits Hub: keine Verbindung zu oldbits.net.\nWLAN einschalten und erneut versuchen.");
    if (name == "brick-vsh") {
      screen_ = AppScreen::VshOverlay;
    }
  } else if (name == "update-dl") {
    // Download screen without a download: progress is the size of an
    // existing PortalOS/updates/pending_ota.tar.gz.tmp.
    screen_ = AppScreen::UpdateSettingsView;
    update_info_.checked = true;
    update_info_.available = true;
    update_info_.latest_version = "0.45.0";
    update_info_.asset_name = "PortalOS-TG5050-OTA.tar.gz";
    update_info_.asset_size = 31LL * 1024 * 1024;
    update_task_.store(kUpdateDownloading);
  }
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

void XmbApp::launch_installed_app(const InstalledApp& app, XmbUpdateResult& res) {
  if (app_job_running_.load()) {
    // Leaving the XMB would cut an install in half.
    show_toast(tr(cfg_.language, "toast.app_wait"));
    return;
  }
  const std::string script =
      app.kind == InstalledKind::Package ? app.manifest.launch : app.legacy_launch;
  play_sfx(brick_mode() && sfx_retro_launch_ ? sfx_retro_launch_ : sfx_launch_);
#ifndef PORTAL_TARGET_TRIMUI
  if (!std::getenv("PORTAL_RUNNER")) {
    // Desktop without scripts/build-pc.sh: run it right here.
    const int rc = std::system(app_runner_command(cfg_.data_root, "run", app.dir, script, app_lang()).c_str());
    if (rc != 0) show_toast(std::string(tr(cfg_.language, "toast.app_failed")) + app.display_name(app_lang()));
    return;
  }
#endif
  if (!write_app_launch_request(app.dir, script, app_lang())) {
    show_toast(std::string(tr(cfg_.language, "toast.app_failed")) + app.display_name(app_lang()));
    return;
  }
  if (config_dirty_) save_config(config_path_, cfg_);
  res.should_quit = true;
  res.exit_code = kAppLaunchExitCode;
}

void XmbApp::activate_my_app(const MyAppRow& row, XmbUpdateResult& res) {
  switch (row.kind) {
    case MyAppRow::Kind::InputTester:
      play_sfx(sfx_select_);
      input_test_exit_hold_ = 0.0f;
      screen_ = AppScreen::InputTestView;
      return;
    case MyAppRow::Kind::KeyMapper:
      play_sfx(sfx_select_);
      remap_cursor_ = 0;
      remap_waiting_ = false;
      screen_ = AppScreen::KeyMapperView;
      return;
    case MyAppRow::Kind::Installed:
      break;
  }
  const InstalledApp& app = installed_apps_[row.index];
  if (app_job_pending(app.id)) {
    show_toast(tr(cfg_.language, "toast.app_wait"));
    return;
  }
  if (app.is_service()) {
    play_sfx(sfx_select_);
    AppJob job;
    job.kind = service_running_[app.id] ? AppJob::Kind::ServiceStop : AppJob::Kind::ServiceStart;
    job.id = app.id;
    job.name = app.display_name(app_lang());
    job.installed = app;
    queue_app_job(std::move(job));
    return;
  }
  launch_installed_app(app, res);
}

void XmbApp::open_app_menu(const MyAppRow& row) {
  if (row.kind != MyAppRow::Kind::Installed) return;
  const InstalledApp app = installed_apps_[row.index];
  const std::string lang = app_lang();
  app_menu_items_.clear();
  app_menu_cursor_ = 0;
  app_menu_confirm_ = -1;
  app_menu_title_ = app.display_name(lang);

  auto queue = [this, app, lang](AppJob::Kind kind) {
    AppJob job;
    job.kind = kind;
    job.id = app.id;
    job.name = app.display_name(lang);
    job.installed = app;
    queue_app_job(std::move(job));
  };

  if (app.kind == InstalledKind::Package) {
    app_menu_title_ += "  v" + app.manifest.version;
    if (update_available(app)) {
      const CatalogApp* c = catalog_entry(app.id);
      const CatalogApp entry = *c;
      const bool running = app.is_service() && service_running_[app.id];
      app_menu_items_.push_back({std::string(tr(cfg_.language, "apps.menu_update")) + entry.manifest.version,
                                 [this, app, entry, running, lang]() {
                                   AppJob job;
                                   job.kind = AppJob::Kind::Install;
                                   job.id = app.id;
                                   job.name = app.display_name(lang);
                                   job.catalog_app = entry;
                                   job.installed = app;
                                   job.was_running = running;
                                   queue_app_job(std::move(job));
                                   show_toast(std::string(tr(cfg_.language, "toast.app_queued")) + job.name);
                                 },
                                 false});
    }
    if (app.is_service()) {
      const bool running = service_running_[app.id];
      app_menu_items_.push_back({tr(cfg_.language, running ? "apps.menu_stop" : "apps.menu_start"),
                                 [queue, running]() {
                                   queue(running ? AppJob::Kind::ServiceStop : AppJob::Kind::ServiceStart);
                                 },
                                 false});
      const bool autostart = autostart_ids_.count(app.id) > 0;
      app_menu_items_.push_back(
          {std::string(tr(cfg_.language, "apps.menu_autostart")) + ": " +
               tr(cfg_.language, autostart ? "common.on" : "common.off"),
           [this, app, autostart]() {
             set_autostart(app, cfg_.data_root, !autostart);
             autostart_ids_ = load_autostart(cfg_.data_root);
             show_toast(std::string(tr(cfg_.language, "apps.menu_autostart")) + ": " +
                        tr(cfg_.language, autostart ? "common.off" : "common.on"));
           },
           false});
    }
    app_menu_items_.push_back({tr(cfg_.language, "apps.menu_uninstall"),
                               [queue]() { queue(AppJob::Kind::Uninstall); }, true});
    app_menu_items_.push_back({tr(cfg_.language, "apps.menu_uninstall_data"),
                               [this, app, lang]() {
                                 AppJob job;
                                 job.kind = AppJob::Kind::Uninstall;
                                 job.id = app.id;
                                 job.name = app.display_name(lang);
                                 job.installed = app;
                                 job.remove_data = true;
                                 queue_app_job(std::move(job));
                               },
                               true});
  } else {
    // An app in /Apps (old NextUI-based store or copied by hand). Ones the
    // PortalOS catalog replaces point to the new package.
    if (const CatalogApp* c = app.replaced_by.empty() ? nullptr : catalog_entry(app.replaced_by)) {
      const std::string target = c->manifest.id;
      app_menu_items_.push_back({tr(cfg_.language, "apps.menu_show_store"),
                                 [this, target]() {
                                   open_app_store();
                                   for (int i = 0; i < static_cast<int>(app_catalog_.size()); ++i) {
                                     if (app_catalog_[i].manifest.id == target) app_store_cursor_ = i;
                                   }
                                 },
                                 false});
    }
    app_menu_items_.push_back({tr(cfg_.language, app.replaced_by.empty() ? "apps.menu_uninstall"
                                                                           : "apps.menu_remove_old"),
                               [queue]() { queue(AppJob::Kind::RemoveLegacy); }, true});
  }

  if (app_menu_items_.empty()) {
    show_toast(tr(cfg_.language, "apps.no_options"));
    return;
  }
  play_sfx(sfx_select_);
  app_menu_open_ = true;
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

XmbUpdateResult XmbApp::update_app_store(const InputState& input) {
  XmbUpdateResult res;
  if (input.is_pressed(Action::Cancel)) {
    play_sfx(sfx_back_);
    screen_ = home_screen();
    return res;
  }
  if (input.is_pressed(Action::Options) && !catalog_fetching_) {
    play_sfx(sfx_select_);
    catalog_fetching_ = true;
    AppJob job;
    job.kind = AppJob::Kind::FetchCatalog;
    job.url = cfg_.app_store_url;
    queue_app_job(std::move(job));
  }
  const int n = static_cast<int>(app_catalog_.size());
  if (n == 0) return res;
  if (input.is_pressed(Action::Up)) {
    app_store_cursor_ = (app_store_cursor_ - 1 + n) % n;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Down)) {
    app_store_cursor_ = (app_store_cursor_ + 1) % n;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Confirm)) {
    const CatalogApp entry = app_catalog_[app_store_cursor_];
    const std::string& id = entry.manifest.id;
    const std::string name = entry.manifest.name.get(app_lang());
    if (app_job_pending(id)) {
      show_toast(tr(cfg_.language, "toast.app_wait"));
      return res;
    }
    if (!app_is_compatible(entry.manifest)) {
      show_toast(std::string(tr(cfg_.language, "astore.needs")) + entry.manifest.min_portalos);
      return res;
    }
    if (!entry.downloadable()) {
      show_toast(tr(cfg_.language, "toast.app_soon"));
      return res;
    }
    const InstalledApp* inst = installed_package(id);
    if (inst && !update_available(*inst)) {
      // Already up to date: jump to it in My Apps.
      play_sfx(sfx_select_);
      open_my_apps();
      const auto rows = my_app_rows();
      for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        if (rows[i].kind == MyAppRow::Kind::Installed && installed_apps_[rows[i].index].id == id) {
          my_apps_cursor_ = i;
        }
      }
      if (brick_mode()) {
        brick_cursor_[static_cast<int>(BrickTab::Apps)] = my_apps_cursor_ + 1;
        brick_smooth_ = static_cast<float>(my_apps_cursor_ + 1);
      }
      return res;
    }
    play_sfx(sfx_select_);
    AppJob job;
    job.kind = AppJob::Kind::Install;
    job.id = id;
    job.name = name;
    job.catalog_app = entry;
    if (inst) {
      job.installed = *inst;
      job.was_running = inst->is_service() && service_running_[id];
    }
    queue_app_job(std::move(job));
    show_toast(std::string(tr(cfg_.language, "toast.app_queued")) + name);
  }
  return res;
}

void XmbApp::update_app_menu(const InputState& input) {
  const int n = static_cast<int>(app_menu_items_.size());
  if (n == 0 || input.is_pressed(Action::Cancel) || input.is_pressed(Action::Options)) {
    play_sfx(sfx_back_);
    app_menu_open_ = false;
    return;
  }
  if (input.is_pressed(Action::Up)) {
    app_menu_cursor_ = (app_menu_cursor_ - 1 + n) % n;
    app_menu_confirm_ = -1;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Down)) {
    app_menu_cursor_ = (app_menu_cursor_ + 1) % n;
    app_menu_confirm_ = -1;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Confirm)) {
    AppMenuItem& item = app_menu_items_[app_menu_cursor_];
    if (item.needs_confirm && app_menu_confirm_ != app_menu_cursor_) {
      app_menu_confirm_ = app_menu_cursor_;
      play_sfx(sfx_select_);
      return;
    }
    play_sfx(sfx_select_);
    app_menu_open_ = false;
    const auto action = item.action;  // may rebuild the menu or leave the screen
    action();
  }
}

XmbUpdateResult XmbApp::update_my_apps(const InputState& input) {
  XmbUpdateResult res;
  if (app_menu_open_) {
    update_app_menu(input);
    return res;
  }
  if (input.is_pressed(Action::Cancel)) {
    play_sfx(sfx_back_);
    screen_ = home_screen();
    return res;
  }
  const auto rows = my_app_rows();
  const int n = static_cast<int>(rows.size());
  if (n == 0) return res;
  my_apps_cursor_ = std::clamp(my_apps_cursor_, 0, n - 1);
  if (input.is_pressed(Action::Up)) {
    my_apps_cursor_ = (my_apps_cursor_ - 1 + n) % n;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Down)) {
    my_apps_cursor_ = (my_apps_cursor_ + 1) % n;
    play_sfx(sfx_scroll_);
  }
  if (input.is_pressed(Action::Confirm)) {
    activate_my_app(rows[my_apps_cursor_], res);
  } else if (input.is_pressed(Action::Options)) {
    open_app_menu(rows[my_apps_cursor_]);
  }
  return res;
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

// Tag of a catalogue app (installed, update, ...): 0 dim, 1 good, 2 accent.
int XmbApp::store_tag(const CatalogApp& a, std::string& tag) {
  const InstalledApp* inst = installed_package(a.manifest.id);
  if (app_job_pending(a.manifest.id)) {
    tag = app_download_progress(a);
    if (tag.empty()) tag = tr(cfg_.language, "astore.working");
    return 2;
  }
  if (!app_is_compatible(a.manifest)) {
    tag = std::string(tr(cfg_.language, "astore.needs")) + a.manifest.min_portalos;
    return 0;
  }
  if (inst && update_available(*inst)) {
    tag = std::string(tr(cfg_.language, "astore.update")) + a.manifest.version;
    return 2;
  }
  if (inst) {
    tag = tr(cfg_.language, "common.installed");
    return 1;
  }
  tag = tr(cfg_.language, a.downloadable() ? "common.available" : "astore.soon");
  return 0;
}

std::string XmbApp::store_meta(const CatalogApp& a) const {
  std::string meta = category_label(a.manifest.category);
  if (a.downloadable()) meta += "  •  v" + a.manifest.version;
  if (!a.manifest.author.empty()) meta += "  •  " + a.manifest.author;
  const std::string size = format_size(a.size);
  if (!size.empty()) meta += "  •  " + size;
  return meta;
}

std::string XmbApp::store_icon(const CatalogApp& a) const {
  const InstalledApp* inst = installed_package(a.manifest.id);
  std::string icon = inst && !inst->icon_path.empty() ? inst->icon_path : cached_icon_path(a, cfg_.data_root);
  return icon.empty() ? cfg_.assets_root + "/icons/sub_app.png" : icon;
}

// Name, description, tag and icon of a My Apps row: 0 dim, 1 good, 2 accent.
int XmbApp::my_app_text(const MyAppRow& row, std::string& name, std::string& sub, std::string& tag,
                        std::string& icon) {
  const std::string lang = app_lang();
  const bool online = !sysinfo_ip_.empty() && sysinfo_ip_ != "Not connected";
  icon = cfg_.assets_root + "/icons/sub_app.png";
  int tone = 0;
  if (row.kind == MyAppRow::Kind::InputTester) {
    name = tr(cfg_.language, "apps.input_tester");
    sub = tr(cfg_.language, "apps.input_tester_sub");
    tag = tr(cfg_.language, "apps.builtin");
  } else if (row.kind == MyAppRow::Kind::KeyMapper) {
    name = tr(cfg_.language, "apps.keymapper");
    sub = tr(cfg_.language, "apps.keymapper_sub");
    tag = tr(cfg_.language, "apps.builtin");
  } else {
    const InstalledApp& a = installed_apps_[row.index];
    name = a.display_name(lang);
    if (!a.icon_path.empty()) icon = a.icon_path;
    if (a.kind == InstalledKind::Package) {
      sub = a.manifest.description.get(lang);
      if (a.is_service()) {
        const bool running = service_running_[a.id];
        tag = tr(cfg_.language, running ? "apps.running" : "apps.stopped");
        tone = running ? 1 : 0;
        const auto info = service_info_.find(a.id);
        if (running && info != service_info_.end() && !info->second.empty()) {
          std::string text = info->second;
          for (auto p = text.find("{ip}"); p != std::string::npos; p = text.find("{ip}", p)) {
            text.replace(p, 4, sysinfo_ip_);
          }
          sub = online ? text : tr(cfg_.language, "apps.no_network");
        }
      }
      if (update_available(a)) {
        tag = std::string(tr(cfg_.language, "astore.update")) + catalog_entry(a.id)->manifest.version;
        tone = 2;
      }
    } else if (!a.replaced_by.empty()) {
      sub = tr(cfg_.language, "apps.legacy_hint");
      tag = tr(cfg_.language, "apps.legacy");
      tone = 2;
    } else {
      sub = "/Apps/" + a.id;
      tag = tr(cfg_.language, "apps.external");
    }
    if (app_job_pending(a.id)) {
      tag = tr(cfg_.language, "astore.working");
      tone = 2;
    }
  }
  return tone;
}

void XmbApp::render_brick_app_store(Renderer& r) {
  const std::string lang = app_lang();
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  std::string status;
  if (catalog_fetching_) status = tr(cfg_.language, "astore.loading");
  else if (catalog_offline_) status = tr(cfg_.language, "astore.offline");
  else status = std::to_string(app_catalog_.size()) + " " + tr(cfg_.language, "astore.count");
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, tr(cfg_.language, "astore.title"), status, 2);
  std::vector<brick::Row> rows;
  for (const CatalogApp& a : app_catalog_) {
    brick::Row row;
    row.icon = store_icon(a);
    row.title = a.manifest.name.get(lang);
    row.sub = a.manifest.description.get(lang);
    row.meta = store_meta(a);
    row.tone = static_cast<brick::Tone>(store_tag(a, row.tag));
    rows.push_back(std::move(row));
  }
  if (rows.empty()) {
    r.draw_text(tr(cfg_.language, "astore.empty"), brick::width() * 0.5f, 360.0f, 22, th.sub, true);
  }
  brick::list(r, th, rows, app_store_cursor_, brick::kContentY, 96.0f, 2);
  brick::page_end(r, th,
                  {{ok_button(), tr(cfg_.language, "help.install")},
                   {back_button(), tr(cfg_.language, "help.back")},
                   {"X", tr(cfg_.language, "help.refresh")}},
                  tr(cfg_.language, "brick.help_menu"));
}

void XmbApp::render_brick_my_apps(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, tr(cfg_.language, "apps.title"), "", 2);
  std::vector<brick::Row> rows;
  for (const MyAppRow& mr : my_app_rows()) {
    brick::Row row;
    row.tone = static_cast<brick::Tone>(my_app_text(mr, row.title, row.sub, row.tag, row.icon));
    rows.push_back(std::move(row));
  }
  brick::list(r, th, rows, my_apps_cursor_, brick::kContentY, 84.0f, 2);
  if (app_menu_open_) {
    std::vector<std::string> items;
    for (int i = 0; i < static_cast<int>(app_menu_items_.size()); ++i) {
      items.push_back(i == app_menu_confirm_ ? std::string(tr(cfg_.language, "apps.menu_confirm"))
                                             : app_menu_items_[i].label);
    }
    brick::dialog(r, th, app_menu_title_, items, app_menu_cursor_, 2);
    brick::page_end(r, th,
                    {{ok_button(), tr(cfg_.language, "help.confirm")},
                     {back_button(), tr(cfg_.language, "help.back")},
                     {"X", tr(cfg_.language, "help.close")}},
                    "");
    return;
  }
  brick::page_end(r, th,
                  {{ok_button(), tr(cfg_.language, "help.open")},
                   {back_button(), tr(cfg_.language, "help.back")},
                   {"X", tr(cfg_.language, "help.app_options")}},
                  tr(cfg_.language, "brick.help_menu"));
}

void XmbApp::render_app_store(Renderer& r) {
  if (brick_mode()) {
    render_brick_app_store(r);
    return;
  }
  const std::string lang = app_lang();
  r.draw_rounded_rect(110.0f, 86.0f, 1060.0f, 560.0f, style::kRadius, style::kSurface);
  r.draw_text(tr(cfg_.language, "astore.title"), 150.0f, 114.0f, 28, kWhite);
  std::string status;
  if (catalog_fetching_) status = tr(cfg_.language, "astore.loading");
  else if (catalog_offline_) status = tr(cfg_.language, "astore.offline");
  else status = std::to_string(app_catalog_.size()) + " " + tr(cfg_.language, "astore.count");
  r.draw_text(status, 150.0f, 152.0f, 17, kDimText);

  const int total = static_cast<int>(app_catalog_.size());
  if (total == 0) {
    r.draw_text(tr(cfg_.language, "astore.empty"), 640.0f, 360.0f, 20, kDimText, true);
  }
  const int first = window_start(app_store_cursor_, total);
  const int last = std::min(total, first + kVisibleRows);
  if (total > kVisibleRows) {
    r.draw_text(std::to_string(app_store_cursor_ + 1) + " / " + std::to_string(total), 1130.0f, 114.0f,
                17, kDimText, false, true);
  }
  for (int i = first; i < last; ++i) {
    const CatalogApp& a = app_catalog_[i];
    const float ry = kRowTop + static_cast<float>(i - first) * kRowStep;
    if (i == app_store_cursor_) {
      r.draw_rounded_rect(142.0f, ry + kFocusTop, 996.0f, kFocusHeight, style::kRadius, style::kFocus);
    }
    const std::string icon = store_icon(a);
    if (GLuint tex = r.load_image_texture(icon)) r.draw_texture(tex, 164.0f, ry + kIconY, 56.0f, 56.0f);

    std::string tag;
    const int tone = store_tag(a, tag);
    const Color4 tag_color = tone == 1 ? kGoodText : (tone == 2 ? kAccentText : kDimText);
    const float tag_w = static_cast<float>(r.measure_text_width(tag, 17));
    r.draw_text(tag, 1116.0f, ry + 6.0f, 17, tag_color, false, true);
    r.draw_text(fit_text(r, a.manifest.name.get(lang), 22, 1116.0f - 238.0f - tag_w - 24.0f), 238.0f,
                ry + 1.0f, 22, kWhite);

    const std::string meta = store_meta(a);
    r.draw_text(fit_text(r, a.manifest.description.get(lang), 17, 860.0f), 238.0f, ry + 30.0f, 17, kSubText);
    r.draw_text(fit_text(r, meta, 15, 860.0f), 238.0f, ry + 52.0f, 15, kDimText);
  }
  draw_bottom_bar(r, tr(cfg_.language, "help.install"), tr(cfg_.language, "help.back"),
                  tr(cfg_.language, "help.refresh"), tr(cfg_.language, "help.sub_right"));
}

void XmbApp::render_my_apps(Renderer& r) {
  if (brick_mode()) {
    render_brick_my_apps(r);
    return;
  }
  const std::string lang = app_lang();
  r.draw_rounded_rect(110.0f, 86.0f, 1060.0f, 560.0f, style::kRadius, style::kSurface);
  r.draw_text(tr(cfg_.language, "apps.title"), 150.0f, 114.0f, 28, kWhite);
  r.draw_text(tr(cfg_.language, "apps.hint"), 150.0f, 152.0f, 17, kDimText);

  const auto rows = my_app_rows();
  const int total = static_cast<int>(rows.size());
  const int first = window_start(my_apps_cursor_, total);
  const int last = std::min(total, first + kVisibleRows);
  if (total > kVisibleRows) {
    r.draw_text(std::to_string(my_apps_cursor_ + 1) + " / " + std::to_string(total), 1130.0f, 114.0f, 17,
                kDimText, false, true);
  }
  for (int i = first; i < last; ++i) {
    const MyAppRow& row = rows[i];
    const float ry = kRowTop + static_cast<float>(i - first) * kRowStep;
    if (i == my_apps_cursor_) {
      r.draw_rounded_rect(142.0f, ry + kFocusTop, 996.0f, kFocusHeight, style::kRadius, style::kFocus);
    }
    std::string name, sub, tag, icon;
    const int tone = my_app_text(row, name, sub, tag, icon);
    const Color4 tag_color = tone == 1 ? kGoodText : (tone == 2 ? kAccentText : kDimText);
    if (GLuint tex = r.load_image_texture(icon)) r.draw_texture(tex, 164.0f, ry + kIconY, 56.0f, 56.0f);
    const float tag_w = tag.empty() ? 0.0f : static_cast<float>(r.measure_text_width(tag, 17));
    if (!tag.empty()) r.draw_text(tag, 1116.0f, ry + 12.0f, 17, tag_color, false, true);
    r.draw_text(fit_text(r, name, 22, 1116.0f - 238.0f - tag_w - 24.0f), 238.0f, ry + 8.0f, 22, kWhite);
    r.draw_text(fit_text(r, sub, 17, 860.0f), 238.0f, ry + 40.0f, 17, kSubText);
  }
  if (app_menu_open_) {
    render_app_menu(r);
    return;
  }
  draw_bottom_bar(r, tr(cfg_.language, "help.open"), tr(cfg_.language, "help.back"),
                  tr(cfg_.language, "help.app_options"), tr(cfg_.language, "help.sub_right"));
}

void XmbApp::render_app_menu(Renderer& r) {
  const int n = static_cast<int>(app_menu_items_.size());
  const float w = 520.0f;
  const float h = 92.0f + static_cast<float>(n) * 50.0f;
  const float x = (Renderer::kWidth - w) * 0.5f;
  const float y = (Renderer::kHeight - h) * 0.5f;
  r.draw_rounded_rect(0.0f, 0.0f, Renderer::kWidth, Renderer::kHeight, 0.0f, {0.0f, 0.0f, 0.0f, 0.45f});
  r.draw_rounded_rect(x, y, w, h, style::kRadius, style::kSurfaceRaised);
  r.draw_text(fit_text(r, app_menu_title_, 22, w - 60.0f), x + 30.0f, y + 24.0f, 22, kWhite);
  for (int i = 0; i < n; ++i) {
    const float ry = y + 72.0f + static_cast<float>(i) * 50.0f;
    if (i == app_menu_cursor_) {
      r.draw_rounded_rect(x + 16.0f, ry - 6.0f, w - 32.0f, 42.0f, style::kRadius, style::kFocus);
    }
    const bool confirming = (i == app_menu_confirm_);
    r.draw_text(confirming ? std::string(tr(cfg_.language, "apps.menu_confirm")) : app_menu_items_[i].label,
                x + 34.0f, ry + 2.0f, 20, confirming ? kAccentText : kWhite);
  }
  draw_bottom_bar(r, tr(cfg_.language, "help.confirm"), tr(cfg_.language, "help.back"),
                  tr(cfg_.language, "help.close"), "");
}

}  // namespace portal
