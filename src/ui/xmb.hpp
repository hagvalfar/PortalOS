#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/config.hpp"
#include "core/hardware.hpp"
#include "core/input.hpp"
#include "core/network.hpp"
#include "media/media_scanner.hpp"
#include "media/psp_scanner.hpp"
#include "ui/app_store.hpp"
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
  SettingsPageView,
  WifiSettingsView,
  BluetoothSettingsView,
  UpdateSettingsView,
  StorageView,
  SystemInfoView,
  ExpandingSdView,
  InputTestView,
  KeyMapperView,
  Gameboot,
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

class XmbApp {
 public:
  XmbApp(PortalConfig& cfg, const std::string& config_path);
  ~XmbApp();

  void init();
  void set_input_manager(InputManager* mgr) { input_mgr_ = mgr; }
  void set_resize_ui_mode(bool enabled) { resize_ui_mode_ = enabled; }
  void set_fast_start(bool enabled) { fast_start_ = enabled; }
  XmbUpdateResult update(float dt, const InputState& input);
  void render(Renderer& r);

 private:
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

  std::vector<AppEntry> app_catalog_;
  std::vector<AppEntry> installed_apps_;
  int app_store_cursor_ = 0;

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
  std::vector<int> setup_app_indices_;
  std::vector<bool> setup_app_selected_;

  std::vector<PspGameEntry> games_;
  std::vector<MediaEntry> photos_;
  std::vector<MediaEntry> music_;
  std::vector<MediaEntry> videos_;

  VshMenu vsh_menu_;

  // Photo viewer state
  int photo_cursor_ = 0;
  float photo_zoom_ = 1.0f;
  float photo_pan_x_ = 0.0f;
  float photo_pan_y_ = 0.0f;

  // Music player state
  int music_cursor_ = -1;
  bool music_playing_ = false;
  bool music_paused_ = false;
  void* music_handle_ = nullptr;

  // Pending game launch
  std::string pending_game_path_;
  std::string pending_game_title_;
  std::string pending_game_icon_;
  std::string toast_msg_;
  float toast_timer_ = 0.0f;
  // Volume indicator, fed by portal-powerd through /tmp/portal_volume.
  std::string volume_seen_;
  float volume_poll_ = 0.0f;
  float volume_osd_timer_ = 0.0f;
  int volume_osd_level_ = 0;
  void poll_volume_indicator(float dt);
  void render_volume_indicator(Renderer& r);

  bool home_confirm_open_ = false;
  bool suppress_help_bar_ = false;  // a modal draws its own help bar
  int home_confirm_cursor_ = 0;
  bool pending_library_reload_ = false;

  bool resize_ui_mode_ = false;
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
  void start_background_scraper();
  void stop_background_scraper();
  void apply_active_theme();
  void init_setup_wizard();
  void show_toast(const std::string& msg);
  std::string bootscreen_name(const std::string& id) const;
  std::string bootlogo_state();
  void toggle_device_bootlogo();
  std::string bootscreen_desc(const std::string& id) const;
  void draw_bottom_bar(Renderer& r, const std::string& ok_label, const std::string& back_label,
                       const std::string& tri_label, const std::string& right_label);
  void render_home_confirm(Renderer& r);
  void render_active_screen(Renderer& r);

  std::mutex games_mutex_;
  std::thread scrape_thread_;
  std::atomic<bool> scrape_stop_{false};

  void play_music_index(int idx);
  void stop_music();
  void launch_video_player(const std::string& path);
  void trigger_gameboot(const PspGameEntry& game);
  void play_sfx(void* chunk) const;

  void* sfx_scroll_ = nullptr;
  void* sfx_select_ = nullptr;
  void* sfx_back_ = nullptr;
  void* sfx_launch_ = nullptr;

  int item_count_for_category(XmbCategory cat) const;
  std::string item_label(XmbCategory cat, int idx) const;
  std::string item_sublabel(XmbCategory cat, int idx) const;
  std::string item_icon_path(XmbCategory cat, int idx, bool& is_wide_thumb);
};

}  // namespace portal
