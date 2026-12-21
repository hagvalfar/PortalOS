#pragma once

#include <string>

namespace portal {

enum class Language {
  English = 0,
  German = 1,
  Spanish = 2,
  French = 3,
  Italian = 4,
  Portuguese = 5,
  Polish = 6,
  Japanese = 7,
  Count = 8,
};

enum class CpuProfile {
  Powersave = 0,
  Balanced = 1,
  Performance = 2,
  Max = 3,
};

enum class FanMode {
  Auto = 0,
  Quiet = 1,
  Performance = 2,
};

enum class PpssppBackend {
  Vulkan = 0,
  OpenGLES = 1,
};

enum class PpssppPreset {
  Quality = 0,
  Balanced = 1,
  MaxSpeed = 2,
};

enum class RgbMode {
  Off = 0,
  ThemeSync = 1,
  Static = 2,
  Pulse = 3,
};

enum class RgbColorPreset {
  CyanBlue = 0,
  White = 1,
  Red = 2,
  Green = 3,
  Purple = 4,
  Orange = 5,
};

enum class FnAction {
  TogglePerformance = 0,
  ToggleRgb = 1,
  ToggleFanMax = 2,
  MuteAudio = 3,
  Disabled = 4,
};

struct PortalConfig {
  Language language = Language::English;
  bool setup_completed = false;

#if defined(PORTAL_TARGET_TG3040)
  // Brick: "Balanced" is Auto (launch_retro.sh: full clock only for the
  // systems that need it).
  CpuProfile cpu_profile = CpuProfile::Balanced;
#elif defined(PORTAL_TARGET_A133P)
  CpuProfile cpu_profile = CpuProfile::Performance;  // A133P needs performance clocks for PSP
#else
  CpuProfile cpu_profile = CpuProfile::Balanced;
#endif
  FanMode fan_mode = FanMode::Auto;
  PpssppBackend ppsspp_backend = PpssppBackend::Vulkan;
#ifdef PORTAL_TARGET_A133P
  int ppsspp_resolution = 1;  // 1x native default on TG5040/TG3040 (A133P / PowerVR GE8300)
#else
  int ppsspp_resolution = 2;  // 1x, 2x, 3x
#endif
  PpssppPreset ppsspp_preset = PpssppPreset::Balanced;

  RgbMode rgb_mode = RgbMode::ThemeSync;
  RgbColorPreset rgb_color = RgbColorPreset::CyanBlue;
  int rgb_brightness = 80;  // 20, 50, 80, 100
  FnAction fn_action = FnAction::TogglePerformance;

  bool swap_xo = false;        // false: A/Cross=confirm, true: B/Circle=confirm
  bool ps_button_icons = false;  // false: A/B/X/Y badges, true: PlayStation symbols
  bool skip_coldboot = false;
  bool skip_gameboot = false;
  bool show_pic1 = true;
  bool monthly_colors = false;
  bool auto_resume = false;
  bool auto_scrape_boxart = true;
  bool show_battery_percent = true;
  // SSH server of the stock firmware (sshd). Off: stopped now and at every
  // boot (some apps, e.g. OldBits Hub, refuse to run while it listens).
  bool stock_ssh = true;
  bool clock_12h = false;
  std::string timezone = "Europe/Berlin";  // IANA name, used once the clock was synced
  bool show_status_cpu = false;
  int screen_dim_sec = 60;  // 0 = Off, 30, 60, 120, 300
  int auto_sleep_min = 5;   // 0 = Off, 3, 5, 10, 15, 30

  std::string active_theme = "default";
  // Bootscreen shown during the coldboot (assets/boot/bootscreens/<id>.png).
  std::string bootscreen = "emblem";
  // Boot frontend: "portalos" (the XMB), "brick" (the tabbed home screen of
  // src/ui/xmb_brick.cpp, inside portal-xmb) or "jukahub" (if installed). The
  // Brick (TG3040) has no XMB: it always uses PortalRetro, or JukaHub when
  // boot_ui=jukahub (runportal.sh starts it after the setup wizard).
#if defined(PORTAL_TARGET_TG3040) || defined(PORTAL_TARGET_RG40XXV)
  std::string boot_ui = "brick";
#else
  std::string boot_ui = "portalos";
#endif
  // Theme of the Brick home screen (src/ui/brick_theme.cpp).
  std::string brick_theme = "portal";
  // Apps tab of PortalRetro: "list" (like My Apps, with services and their
  // state) or "carousel" (big icons).
  std::string brick_apps_view = "list";
  // RetroArch options of the Brick (Settings > Performance & RetroArch).
  // launch_retro.sh appends them to RetroArch's config for every game.
  bool ra_show_fps = false;
  std::string ra_scaling = "core";  // core (aspect of the core), integer, full
  bool ra_smooth = false;           // bilinear filter
  bool ra_rewind = false;
  bool ra_autosave = false;         // save state on exit, load it on start
  bool ra_frames = true;            // PortalOS frames for the old consoles
  bool ra_hotkeys = true;           // SELECT + button hotkeys in RetroArch
  bool retro_bgm = true;            // PortalRetro background music (assets/retro_bgm)
  int retro_bgm_volume = 5;         // 1..10
  // zen, snes, gb, psx (assets/retro_bgm/<style>), mix (all four) or custom (<SD>/BGM)
  std::string retro_bgm_style = "zen";
  std::string custom_wallpaper;
  std::string data_root = "./portal_data";
  std::string assets_root = "./assets";
  std::string theme_store_url =
      "https://raw.githubusercontent.com/hagvalfar/PortalOS/main/assets/theme_store/catalog.json";
  std::string app_store_url =
      "https://raw.githubusercontent.com/hagvalfar/PortalOS-Apps/main/catalog.json";
  std::string update_repo = "hagvalfar/PortalOS";
};

const char* to_string(Language lang);
const char* language_code(Language lang);
const char* language_native_name(Language lang);
const char* to_string(CpuProfile profile);
const char* to_string(FanMode mode);
const char* to_string(PpssppBackend backend);
const char* to_string(PpssppPreset preset);
const char* to_string(RgbMode mode);
const char* to_string(RgbColorPreset color);
const char* to_string(FnAction action);

Language language_from_string(const std::string& s);
CpuProfile cpu_profile_from_string(const std::string& s);
FanMode fan_mode_from_string(const std::string& s);
PpssppBackend ppsspp_backend_from_string(const std::string& s);
PpssppPreset ppsspp_preset_from_string(const std::string& s);
RgbMode rgb_mode_from_string(const std::string& s);
RgbColorPreset rgb_color_from_string(const std::string& s);
FnAction fn_action_from_string(const std::string& s);

bool load_config(const std::string& path, PortalConfig& out);
bool save_config(const std::string& path, const PortalConfig& cfg);

}  // namespace portal
