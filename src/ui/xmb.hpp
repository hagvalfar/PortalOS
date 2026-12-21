#pragma once

#include <array>
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "apps/apps.hpp"
#include "core/config.hpp"
#include "core/hardware.hpp"
#include "core/input.hpp"
#include "core/network.hpp"
#include "media/media_scanner.hpp"
#include "media/mp3_player.hpp"
#include "media/psp_scanner.hpp"
#include "ui/renderer.hpp"
#include "ui/theme_store.hpp"
#include "ui/vsh_menu.hpp"

namespace portal {

enum class XmbCategory : int {
  Settings = 0,
  Photo = 1,
  Music = 2,
  Video = 3,
  Game = 4,
  Store = 5,
  Count = 6,
};

enum class AppScreen {
  Coldboot,
  SetupWizard,
  MainXmb,
  VshOverlay,
  PhotoViewer,
  MusicPlayer,
  ThemeStoreView,
  BootscreenStoreView,
  AppStoreView,
  MyAppsView,
  SettingsPageView,
  WifiSettingsView,
  BluetoothSettingsView,
  UpdateSettingsView,
  StorageView,
  SaveDataView,
  SystemInfoView,
  ExpandingSdView,
  InputTestView,
  KeyMapperView,
  Gameboot,
  BrickHome,  // tabbed home screen (boot_ui=brick), src/ui/xmb_brick.cpp
};

// Entries of the Settings column, top to bottom. Pages are edited in the
// generic SettingsPageView; the other entries open their own screen or act
// directly.
enum class SettingsEntry {
  Display,
  Controls,
  Performance,
  Lighting,
  Wifi,
  Bluetooth,
  Update,
  Storage,
  System,
  Restart,
  Shutdown,
  Games,  // PortalRetro: RetroArch options and cover scraper
  Power,  // PortalRetro: restart or shut down
};

// One line of a settings page. Value rows show `value` and are changed with
// Left/Right (Confirm = Right); action rows have an empty value and run
// `activate` on Confirm.
struct SettingRow {
  std::string label;
  std::string value;
  std::function<void(int dir)> change;
  std::function<void()> activate;
};

struct XmbUpdateResult {
  bool should_quit = false;
  int exit_code = 0;
  std::string status_message;
};

// Accent colour of the theme (wave colour, or the month colour), lifted
// toward white; used for glows and progress bars.
Color4 theme_glow_color(const ThemeSpec& theme, bool use_monthly, float alpha);

// Status values shared by the XmbApp source files (xmb.cpp).
int ui_battery_percent();
bool ui_battery_charging();
std::string ui_clock_string(bool use_12h);

class XmbApp {
 public:
  XmbApp(PortalConfig& cfg, const std::string& config_path);
  ~XmbApp();

  void init();
  void set_input_manager(InputManager* mgr) { input_mgr_ = mgr; }
  void set_resize_ui_mode(bool enabled) { resize_ui_mode_ = enabled; }
  // Progress screen for an OTA update (runportal.sh --ota-ui): same screen as
  // the SD resize, fed by /tmp/portal_ota_progress and /tmp/portal_ota_done.
  void set_ota_ui_mode(bool enabled) { resize_ui_mode_ = enabled; ota_ui_mode_ = enabled; }
  void set_fast_start(bool enabled) { fast_start_ = enabled; }
  // Development aid for the PC build (see main.cpp): open a screen directly.
  void open_preview_screen(const std::string& name);
  XmbUpdateResult update(float dt, const InputState& input);
  void render(Renderer& r);
  // PortalRetro has no idle animations: main.cpp may then draw fewer frames
  // (less GPU load and heat on the Brick). Not during coldboot or the
  // resize/OTA progress screen.
  bool can_idle() const {
    return brick_mode() && screen_ != AppScreen::Coldboot && screen_ != AppScreen::MusicPlayer && !resize_ui_mode_;
  }

 private:
  XmbUpdateResult update_frame(float dt, const InputState& input);
  // An exit (game, reboot, shutdown, SD expansion) requested while an app
  // install or the OTA download runs is held here until they are done:
  // the process ends with _exit and would cut them off.
  bool exit_busy() const;
  bool quit_deferred_ = false;
  XmbUpdateResult deferred_quit_;
  float deferred_toast_ = 0.0f;
  PortalConfig& cfg_;
  std::string config_path_;
  bool config_dirty_ = false;

  AppScreen screen_ = AppScreen::Coldboot;
  float time_sec_ = 0.0f;
  float state_timer_ = 0.0f;

  int active_cat_ = static_cast<int>(XmbCategory::Game);
  float smooth_cat_ = static_cast<float>(XmbCategory::Game);
  std::array<int, static_cast<int>(XmbCategory::Count)> item_index_{};
  float smooth_item_ = 0.0f;

  ThemeSpec current_theme_;
  std::vector<ThemeSpec> installed_themes_;
  std::vector<ThemeSpec> store_catalog_;
  int store_cursor_ = 0;

  // Bootscreens: assets/boot/bootscreens/<id>.png, shown during the coldboot.
  std::vector<std::string> bootscreen_ids_;
  int bootscreen_cursor_ = 0;

  // App Store & My Apps (src/ui/xmb_apps.cpp). Installs, updates, service
  // start/stop and the catalog download run one after another on a worker
  // thread; results come back as toasts through poll_app_jobs().
  struct AppJob {
    enum class Kind { FetchCatalog, Install, Uninstall, ServiceStart, ServiceStop, RemoveLegacy };
    Kind kind = Kind::Install;
    std::string id;
    std::string name;       // for toasts
    std::string data_root;  // captured on the UI thread
    std::string assets_root;
    std::string lang;
    std::string url;        // FetchCatalog
    CatalogApp catalog_app;
    InstalledApp installed;
    bool was_running = false;  // Install of a running service: restart after
    bool remove_data = false;  // Uninstall: also delete appdata/<id>
  };
  // One line of My Apps: a built-in tool or an installed app.
  struct MyAppRow {
    enum class Kind { Installed, InputTester, KeyMapper };
    Kind kind = Kind::Installed;
    int index = -1;  // into installed_apps_
  };
  struct AppMenuItem {
    std::string label;
    std::function<void()> action;
    bool needs_confirm = false;
  };
  std::vector<CatalogApp> app_catalog_;
  std::vector<InstalledApp> installed_apps_;
  std::set<std::string> autostart_ids_;
  std::map<std::string, bool> service_running_;
  std::map<std::string, std::string> service_info_;  // running services: info line, {ip} kept
  int app_store_cursor_ = 0;
  int my_apps_cursor_ = 0;
  bool catalog_fetched_ = false;
  bool catalog_fetching_ = false;
  bool catalog_offline_ = false;
  std::thread app_job_thread_;
  std::mutex app_job_mutex_;
  std::deque<AppJob> app_job_queue_;           // guarded by app_job_mutex_
  std::string app_job_active_id_;              // guarded by app_job_mutex_
  std::vector<std::string> app_job_messages_;  // guarded by app_job_mutex_
  bool app_job_catalog_done_ = false;          // guarded by app_job_mutex_
  bool app_job_catalog_ok_ = false;            // guarded by app_job_mutex_
  bool app_job_apps_changed_ = false;          // guarded by app_job_mutex_
  std::atomic<bool> app_job_running_{false};
  bool app_menu_open_ = false;
  int app_menu_cursor_ = 0;
  int app_menu_confirm_ = -1;  // item waiting for its second press
  std::vector<AppMenuItem> app_menu_items_;
  std::string app_menu_title_;

  void queue_app_job(AppJob job);
  void run_app_jobs();
  void poll_app_jobs();
  void refresh_installed_apps();
  void rebuild_setup_app_list();
  void open_app_store();
  void open_my_apps();
  bool app_job_pending(const std::string& id);
  // "12.3 / 42.0 MB  29%" while this app's zip downloads, else empty.
  std::string app_download_progress(const CatalogApp& app);
  const CatalogApp* catalog_entry(const std::string& id) const;
  const InstalledApp* installed_package(const std::string& id) const;
  bool update_available(const InstalledApp& app) const;
  std::vector<MyAppRow> my_app_rows() const;
  void activate_my_app(const MyAppRow& row, XmbUpdateResult& res);
  void launch_installed_app(const InstalledApp& app, XmbUpdateResult& res);
  void open_app_menu(const MyAppRow& row);
  std::string app_lang() const;
  std::string category_label(const std::string& category) const;
  int store_tag(const CatalogApp& a, std::string& tag);
  std::string store_meta(const CatalogApp& a) const;
  std::string store_icon(const CatalogApp& a) const;
  int my_app_text(const MyAppRow& row, std::string& name, std::string& sub, std::string& tag, std::string& icon);
  // PortalRetro look of the sub-pages (brick mode): src/ui/xmb_apps.cpp and
  // render_brick_subpage() in src/ui/xmb.cpp.
  void render_brick_app_store(Renderer& r);
  void render_brick_my_apps(Renderer& r);
  bool render_brick_subpage(Renderer& r);
  void render_brick_osk(Renderer& r, float y);
  // The keyboard with another label and text (music search).
  void render_brick_osk(Renderer& r, float y, const std::string& label, const std::string& text,
                        const std::string& hint);
  void render_brick_setup(Renderer& r);
  void render_brick_input_test(Renderer& r);
  void render_brick_overlays(Renderer& r);
  const char* ok_button() const { return cfg_.swap_xo ? "B" : "A"; }
  const char* back_button() const { return cfg_.swap_xo ? "A" : "B"; }

  // Brick home screen (src/ui/xmb_brick.cpp): tabs Recent / Games / Apps /
  // System, drawn in the panel's native 1024x768. Used instead of the XMB
  // when boot_ui is "brick"; every screen that would go back to the XMB goes
  // to home_screen() instead.
  enum class BrickTab : int { Recent = 0, Games = 1, Music = 2, Photos = 3, Apps = 4, System = 5, Count = 6 };
  struct BrickItem {
    // App: index into my_app_rows() (apps, services, input tester, key mapper).
    // Search: the music search row; Track: index into music_; Photo: into photos_.
    enum class Kind { Game, App, Store, Setting, Themes, Search, Track, Photo } kind = Kind::Game;
    int index = -1;  // games_ / my_app_rows() / kSettingsEntries / music_ / photos_
    std::string title;
    std::string sub;
    std::string icon;
    std::string tag;  // apps: state (running, update, ...)
    int tone = 0;     // apps: colour of the tag (see my_app_text)
  };
  struct BrickSystem {
    std::string id;     // retro system id, "PSP", ...
    std::string name;   // "Game Boy Advance"
    std::string short_name;
    std::vector<int> games;  // into games_, sorted by title
  };
  // The Brick has no XMB: always PortalRetro there. Elsewhere only for
  // the PC preview (boot_ui=brick).
#ifdef PORTAL_TARGET_TG3040
  bool brick_mode() const { return true; }
#else
  bool brick_mode() const { return cfg_.boot_ui == "brick"; }
#endif
  AppScreen home_screen() const { return brick_mode() ? AppScreen::BrickHome : AppScreen::MainXmb; }
  // Theme picker (System > Themes): every move applies the theme at once;
  // Cancel goes back to brick_picker_orig_.
  bool brick_psp_app_ = false;  // PPSSPP app installed (at the last library scan)
  bool brick_picker_open_ = false;
  int brick_picker_cursor_ = 0;
  std::string brick_picker_orig_;
  float brick_preview_gameboot_t_ = -1.0f;  // PC preview "brick-gameboot": frozen timer
  bool brick_preview_list_ = false;  // PC preview "brick-list": open the first console
  BrickTab brick_tab_ = BrickTab::Recent;
  std::array<int, static_cast<int>(BrickTab::Count)> brick_cursor_{};
  int brick_system_ = -1;      // Games tab: open system (index into brick_systems_), -1 = grid
  int brick_game_cursor_ = 0;
  float brick_smooth_ = 0.0f;  // eased cursor for the active list
  float brick_tab_anim_ = 1.0f;
  std::vector<BrickSystem> brick_systems_;
  void rebuild_brick_systems();
  std::vector<BrickItem> brick_items(BrickTab tab);
  bool brick_apps_list() const { return cfg_.brick_apps_view != "carousel"; }
  // Music and Pictures tabs, the music player and the photo viewer of
  // PortalRetro (src/ui/xmb_brick_media.cpp). Input of the player and the
  // viewer is the XMB's (update_frame); only their look differs.
  XmbUpdateResult update_brick_media_tab(const InputState& input);
  void render_brick_music_tab(Renderer& r, float slide);
  void render_brick_photo_tab(Renderer& r, float slide);
  void render_brick_music_player(Renderer& r);
  void render_brick_photo_viewer(Renderer& r);
  void render_brick_music_search(Renderer& r);
  void render_brick_music_delete(Renderer& r);
  void handle_brick_game_search_input(const InputState& input);
  void render_brick_game_search(Renderer& r);
  void open_music_player_at(int music_index);
  int brick_photo_cols() const;
  // The menu of an app (X in the Apps tab / My Apps): input of the open menu.
  void update_app_menu(const InputState& input);
  void save_brick_state() const;
  void load_brick_state();
  XmbUpdateResult update_brick_home(const InputState& input);
  void render_brick_home(Renderer& r);
  void render_brick_settings_page(Renderer& r);
  // Draws the theme's background in the XMB's 1280x720 space (the Brick's
  // settings sub-screens, coldboot and setup wizard).
  void draw_brick_backdrop(Renderer& r);
  // PortalRetro's own start screen for a game (instead of the PSP gameboot):
  // cover card, title, system and a block loading bar, then a fade to black.
  void draw_brick_gameboot(Renderer& r);
  // "Game Boy Advance", "PlayStation Portable", "RPG Maker", ...
  std::string brick_system_name(const PspGameEntry& g) const;
  XmbUpdateResult update_app_store(const InputState& input);
  XmbUpdateResult update_my_apps(const InputState& input);
  void render_app_store(Renderer& r);
  void render_my_apps(Renderer& r);
  void render_app_menu(Renderer& r);

  // Settings pages
  SettingsEntry settings_page_ = SettingsEntry::Display;
  int settings_cursor_ = 0;
  float settings_smooth_ = 0.0f;
  bool settings_return_to_page_ = false;  // sub-screen opened from a page
  std::vector<SettingRow> build_settings_rows(SettingsEntry page);
  void open_settings_entry(SettingsEntry entry, XmbUpdateResult& res);
  void open_settings_page(SettingsEntry page);
  void open_system_info();
  void toggle_usb_mtp();
  void apply_timezone();
  void sync_time_now();
  bool clock_utc_ = false;
  float clock_check_ = 0.0f;
  void poll_usb_mtp(float dt);
  bool mtp_busy_ = false;
  bool mtp_stopping_ = false;
  float mtp_poll_ = 0.0f;
  float mtp_busy_time_ = 0.0f;
  void leave_settings_subscreen();
  void save_config_if_dirty();
  XmbUpdateResult update_settings_page(const InputState& input);
  void render_settings_page(Renderer& r);
  void draw_status_bar(Renderer& r);
  void draw_icon_fit(Renderer& r, const std::string& path, float cx, float cy, float box_w,
                     float box_h, float alpha);

  // Wi-Fi, Bluetooth & Update state
  std::vector<WifiNetwork> wifi_list_;
  int wifi_cursor_ = 0;
  std::string wifi_status_;
  bool wifi_entering_pass_ = false;
  std::string wifi_target_ssid_;
  std::string wifi_password_;
  int osk_row_ = 1;
  int osk_col_ = 0;
  bool osk_shift_ = false;
  bool osk_show_pass_ = false;

  void handle_wifi_osk_input(const InputState& input);
  void render_wifi_osk(Renderer& r, float top_y) const;

  std::vector<BluetoothDevice> bt_list_;
  int bt_cursor_ = 0;
  bool bt_power_ = true;

  UpdateInfo update_info_;
  int update_cursor_ = 0;

  // System update worker (xmb_update.cpp): check or download in the
  // background, results picked up by poll_update_task().
  static constexpr int kUpdateIdle = 0;
  static constexpr int kUpdateChecking = 1;
  static constexpr int kUpdateDownloading = 2;
  std::thread update_thread_;
  std::atomic<int> update_task_{kUpdateIdle};
  std::atomic<bool> update_task_done_{false};
  std::mutex update_mutex_;
  UpdateInfo update_result_;    // guarded by update_mutex_
  std::string update_msg_;      // guarded by update_mutex_
  bool update_staged_ = false;  // guarded by update_mutex_
  long long update_dl_bytes_ = 0;
  float update_poll_timer_ = 0.0f;
  void start_update_task(bool download);
  // True once a downloaded package is staged and PortalOS should exit to
  // install it.
  bool poll_update_task(float dt);
  bool update_busy() const { return update_task_.load() != kUpdateIdle; }
  void draw_update_task(Renderer& r, float x, float y, float w);

  // Storage Management state (async scan)
  StorageBreakdown storage_stats_;
  std::mutex storage_mutex_;
  std::thread storage_thread_;
  std::atomic<bool> storage_scanning_{false};
  int storage_cursor_ = 0;
  void start_storage_scan();

  std::string sysinfo_ip_;
  std::string sysinfo_mac_;
  std::string sysinfo_storage_;

  InputManager* input_mgr_ = nullptr;
  float input_test_exit_hold_ = 0.0f;
  int remap_cursor_ = 0;
  bool remap_waiting_ = false;
  InputState last_input_;

  // First-run Setup Wizard state
  int setup_step_ = 0;
  int setup_cursor_ = 0;
  int setup_year_ = 2026;
  int setup_month_ = 12;
  int setup_day_ = 13;
  int setup_hour_ = 21;
  int setup_minute_ = 30;
  std::vector<int> setup_app_indices_;  // featured, downloadable catalog apps
  std::vector<bool> setup_app_selected_;

  std::vector<PspGameEntry> games_;
  GameStatsMap game_stats_;
  enum class GameFilter { All = 0, Favorites = 1, Recent = 2 };
  GameFilter game_filter_ = GameFilter::All;
  std::vector<int> visible_game_indices_;
  std::string pending_game_key_;
  std::vector<MediaEntry> photos_;
  std::vector<MediaEntry> music_;
  enum class MusicSort { Title = 0, Artist = 1, Album = 2 };
  MusicSort music_sort_ = MusicSort::Title;
  std::string music_search_query_;
  std::vector<int> visible_music_indices_;
  bool music_search_open_ = false;
  bool music_delete_confirm_open_ = false;
  int music_delete_target_idx_ = -1;
  int music_delete_cursor_ = 1;
  std::vector<MediaEntry> videos_;

  VshMenu vsh_menu_;

  // Photo viewer state
  int photo_cursor_ = 0;
  float photo_zoom_ = 1.0f;
  float photo_pan_x_ = 0.0f;
  float photo_pan_y_ = 0.0f;

  // Music player / DAP state
  int music_cursor_ = -1;
  bool music_playing_ = false;
  bool music_paused_ = false;
  void* music_handle_ = nullptr;
  void* bgm_handle_ = nullptr;
  bool bgm_fading_ = false;
  bool bgm_skip_ = false;
  float bgm_delay_ = 1.5f;
  int bgm_last_ = -1;
  bool bgm_scanned_ = false;
  std::string bgm_scanned_style_;
  int power_pending_ = 0;  // PortalRetro Power page: 1 restart, 2 shut down
  std::vector<std::string> bgm_tracks_;
  Mp3Player mp3_player_;
  int music_vis_mode_ = 0;
  int music_eq_mode_ = 0;      // 0=Flat, 1=Bass, 2=Vocal, 3=Warm, 4=Treble
  int music_repeat_mode_ = 1;  // 0=Off, 1=Repeat All, 2=Repeat One, 3=Shuffle
  int music_sleep_preset_ = 0;  // 0=Off, 1=15m, 2=30m, 3=60m
  float music_sleep_remaining_sec_ = 0.0f;
  std::string brick_game_search_query_;
  bool brick_game_search_open_ = false;
  std::vector<MusicPlaylist> music_playlists_;
  int music_playlist_index_ = -1;  // -1 = All songs, >=0 = active .m3u playlist
  bool quick_resume_requested_ = false;
  std::vector<PspSaveEntry> savedata_list_;
  int savedata_cursor_ = 0;
  bool savedata_confirm_delete_ = false;
  int savedata_confirm_cursor_ = 1;
  bool music_dap_hold_ = false;
  std::string dap_saved_backlight_;
  std::array<float, 24> music_vis_peaks_{};
  void set_dap_hold(bool hold);
  void advance_music_track(int dir);

  // Pending game launch
  std::string pending_game_path_;
  std::string pending_game_title_;
  std::string pending_game_icon_;
  std::string pending_game_system_;  // PortalRetro start screen
  std::string pending_retro_core_;
  bool pending_retro_high_perf_ = false;
  std::string toast_msg_;
  float toast_timer_ = 0.0f;
  // Volume indicator, fed by portal-powerd through /tmp/portal_volume.
  std::string volume_seen_;
  float volume_poll_ = 0.0f;
  float volume_osd_timer_ = 0.0f;
  int volume_osd_level_ = 0;
  void poll_volume_indicator(float dt);
  void render_volume_indicator(Renderer& r);
  // Brightness indicator, fed by portal-powerd through /tmp/portal_brightness.
  std::string brightness_seen_;
  float brightness_poll_ = 0.0f;
  float brightness_osd_timer_ = 0.0f;
  int brightness_osd_level_ = 7;
  void poll_brightness_indicator(float dt);
  void render_brightness_indicator(Renderer& r);
  // Idle dim & auto-sleep tracker.
  float idle_sec_ = 0.0f;
  bool screen_dimmed_ = false;
  void update_idle_sleep(float dt, const InputState& input);

  bool home_confirm_open_ = false;
  bool game_options_open_ = false;
  bool game_options_is_port_ = false;
  bool game_options_confirm_ = false;
  int game_options_target_idx_ = 0;
  int game_options_cursor_ = 0;
  bool suppress_help_bar_ = false;  // a modal draws its own help bar
  int home_confirm_cursor_ = 0;

  bool resize_ui_mode_ = false;
  bool ota_ui_mode_ = false;
  bool fast_start_ = false;  // --skip-coldboot: no coldboot, no bootscreen
  // Device boot logo (internal boot-resource partition): "portalos", "stock",
  // "unknown"; empty until first asked. Changing it needs a second press.
  std::string bootlogo_state_;
  float bootlogo_confirm_until_ = -1.0f;
  float resize_progress_ = 0.05f;
  float resize_target_progress_ = 0.05f;
  float resize_poll_timer_ = 0.0f;
  float resize_done_timer_ = -1.0f;
  std::string resize_status_text_;

  void reload_libraries();
  void rebuild_visible_games();
  void rebuild_visible_music();
  void handle_music_search_input(const InputState& input);
  void render_music_search_overlay(Renderer& r);
  void render_music_delete_confirm(Renderer& r);
  void settle_play_session();
  bool is_game_favorite(const PspGameEntry& g) const;
  uint64_t game_playtime(const PspGameEntry& g) const;
  void start_background_scraper();
  void stop_background_scraper();
  void apply_active_theme();
  void init_setup_wizard();
  void show_toast(const std::string& msg, float seconds = 2.8f);
  std::string bootscreen_name(const std::string& id) const;
  std::string bootlogo_state();
  void toggle_device_bootlogo();
  std::string bootscreen_desc(const std::string& id) const;
  void draw_bottom_bar(Renderer& r, const std::string& ok_label, const std::string& back_label,
                       const std::string& tri_label, const std::string& right_label,
                       const std::string& sq_label = "");
  void render_home_confirm(Renderer& r);
  void render_game_options(Renderer& r);
  void render_active_screen(Renderer& r);

  std::mutex games_mutex_;
  std::thread scrape_thread_;
  std::atomic<bool> scrape_stop_{false};
  std::atomic<bool> scrape_running_{false};
  bool scrape_restart_ = false;  // start the scraper once the old one has finished

  // Library scan (games, photos, music, videos, installed apps) on
  // library_thread_, so the XMB draws from the first frame instead of after
  // reading every game image. poll_library_scan() applies the result on the
  // UI thread.
  struct LibraryScan {
    std::vector<MediaEntry> photos, music, videos;
    long long music_ms = 0;
    std::vector<InstalledApp> apps;
    std::set<std::string> autostart;
    std::map<std::string, bool> running;
    std::map<std::string, std::string> info;
  };
  std::thread library_thread_;
  std::atomic<bool> library_done_{false};
  bool library_loading_ = false;
  bool library_rescan_ = false;
  LibraryScan library_result_;  // written by library_thread_ before library_done_
  // Games are published as soon as they are scanned (before music, photos,
  // videos and apps): written by library_thread_ before library_games_ready_.
  std::vector<PspGameEntry> library_games_;
  std::atomic<bool> library_games_ready_{false};
  bool games_loading_ = false;
  void apply_scanned_games(std::vector<PspGameEntry>&& games);
  static LibraryScan scan_library(const std::string& data_root);
  void poll_library_scan();

  // Cover search for one game (Options in the Game list) on cover_thread_.
  std::thread cover_thread_;
  std::atomic<bool> cover_done_{false};
  bool cover_busy_ = false;
  bool cover_ok_ = false;          // written by cover_thread_ before cover_done_
  PspGameEntry cover_result_;      // in: the game, out: with icon_path
  void poll_cover_search();

  // Wi-Fi scan (wpa_cli scan plus a 2 s wait) on wifi_thread_, so opening
  // the Wi-Fi pages does not freeze the UI.
  std::thread wifi_thread_;
  std::atomic<bool> wifi_scan_done_{false};
  bool wifi_scanning_ = false;
  bool wifi_scan_toast_ = false;
  std::vector<WifiNetwork> wifi_scan_result_;  // written by wifi_thread_ before wifi_scan_done_
  std::string wifi_scan_status_;
  void start_wifi_scan(bool toast_when_done);

  // One slow system call at a time (Wi-Fi/Bluetooth connect, Bluetooth scan,
  // theme download) on bg_thread_; `finish` runs on the UI thread afterwards.
  std::thread bg_thread_;
  std::atomic<bool> bg_done_{false};
  bool bg_busy_ = false;
  std::function<void()> bg_finish_;
  bool run_in_background(std::function<void()> work, std::function<void()> finish);
  void poll_background();
  void connect_wifi_async(const std::string& ssid, const std::string& password);
  void scan_bluetooth_async(bool toast_when_done);
  void poll_wifi_scan();

  void play_music_index(int idx);
  void stop_music();
  // PortalRetro background music (assets/retro_bgm/<style> or <SD>/BGM, random order).
  void update_bgm(float dt);
  std::vector<std::string> scan_bgm_tracks(const std::string& style) const;
  void stop_bgm();
  void launch_video_player(const std::string& path);
  void trigger_gameboot(const PspGameEntry& game);
  void play_sfx(void* chunk) const;

  void* sfx_scroll_ = nullptr;
  void* sfx_select_ = nullptr;
  void* sfx_back_ = nullptr;
  void* sfx_launch_ = nullptr;
  void* sfx_retro_launch_ = nullptr;  // PortalRetro: game and app starts

  int item_count_for_category(XmbCategory cat) const;
  std::string item_label(XmbCategory cat, int idx) const;
  std::string item_sublabel(XmbCategory cat, int idx) const;
  std::string item_icon_path(XmbCategory cat, int idx, bool& is_wide_thumb);
};

}  // namespace portal
