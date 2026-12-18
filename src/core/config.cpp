#include "core/config.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/hardware.hpp"

namespace portal {
namespace {

std::string trim(const std::string& s) {
  std::size_t start = 0;
  while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
  std::size_t end = s.size();
  while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
  return s.substr(start, end - start);
}

std::string lower_copy(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

bool parse_bool(const std::string& v, bool fallback) {
  const std::string l = lower_copy(trim(v));
  if (l == "1" || l == "true" || l == "yes" || l == "on") return true;
  if (l == "0" || l == "false" || l == "no" || l == "off") return false;
  return fallback;
}

}  // namespace

const char* to_string(Language lang) {
  switch (lang) {
    case Language::English: return "English";
    case Language::German: return "German";
    case Language::Spanish: return "Spanish";
    case Language::French: return "French";
    case Language::Italian: return "Italian";
    case Language::Portuguese: return "Portuguese";
    case Language::Polish: return "Polish";
    case Language::Japanese: return "Japanese";
    case Language::Count: break;
  }
  return "English";
}

const char* language_code(Language lang) {
  switch (lang) {
    case Language::English: return "en";
    case Language::German: return "de";
    case Language::Spanish: return "es";
    case Language::French: return "fr";
    case Language::Italian: return "it";
    case Language::Portuguese: return "pt";
    case Language::Polish: return "pl";
    case Language::Japanese: return "ja";
    case Language::Count: break;
  }
  return "en";
}

const char* language_native_name(Language lang) {
  switch (lang) {
    case Language::English: return "English";
    case Language::German: return "Deutsch";
    case Language::Spanish: return "Español";
    case Language::French: return "Français";
    case Language::Italian: return "Italiano";
    case Language::Portuguese: return "Português";
    case Language::Polish: return "Polski";
    case Language::Japanese: return "日本語";
    case Language::Count: break;
  }
  return "English";
}

const char* to_string(CpuProfile profile) {
  switch (profile) {
    case CpuProfile::Powersave: return "Powersave";
    case CpuProfile::Balanced: return "Balanced";
    case CpuProfile::Performance: return "Performance";
    case CpuProfile::Max: return "Max";
  }
  return "Balanced";
}

const char* to_string(FanMode mode) {
  switch (mode) {
    case FanMode::Auto: return "Auto";
    case FanMode::Quiet: return "Quiet";
    case FanMode::Performance: return "Performance";
  }
  return "Auto";
}

const char* to_string(PpssppBackend backend) {
  switch (backend) {
    case PpssppBackend::Vulkan: return "Vulkan";
    case PpssppBackend::OpenGLES: return "OpenGL ES";
  }
  return "Vulkan";
}

const char* to_string(PpssppPreset preset) {
  switch (preset) {
    case PpssppPreset::Quality: return "Quality";
    case PpssppPreset::Balanced: return "Balanced";
    case PpssppPreset::MaxSpeed: return "Max Speed";
  }
  return "Balanced";
}

const char* to_string(RgbMode mode) {
  switch (mode) {
    case RgbMode::Off: return "Off";
    case RgbMode::ThemeSync: return "ThemeSync";
    case RgbMode::Static: return "Static";
    case RgbMode::Pulse: return "Pulse";
  }
  return "ThemeSync";
}

const char* to_string(RgbColorPreset color) {
  switch (color) {
    case RgbColorPreset::CyanBlue: return "CyanBlue";
    case RgbColorPreset::White: return "White";
    case RgbColorPreset::Red: return "Red";
    case RgbColorPreset::Green: return "Green";
    case RgbColorPreset::Purple: return "Purple";
    case RgbColorPreset::Orange: return "Orange";
  }
  return "CyanBlue";
}

const char* to_string(FnAction action) {
  switch (action) {
    case FnAction::TogglePerformance: return "TogglePerformance";
    case FnAction::ToggleRgb: return "ToggleRgb";
    case FnAction::ToggleFanMax: return "ToggleFanMax";
    case FnAction::MuteAudio: return "MuteAudio";
    case FnAction::Disabled: return "Disabled";
  }
  return "TogglePerformance";
}

Language language_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "german" || l == "de" || l == "deutsch") return Language::German;
  if (l == "spanish" || l == "es" || l == "español" || l == "espanol") return Language::Spanish;
  if (l == "french" || l == "fr" || l == "français" || l == "francais") return Language::French;
  if (l == "italian" || l == "it" || l == "italiano") return Language::Italian;
  if (l == "portuguese" || l == "pt" || l == "português" || l == "portugues") {
    return Language::Portuguese;
  }
  if (l == "polish" || l == "pl" || l == "polski") return Language::Polish;
  if (l == "japanese" || l == "ja" || l == "jp" || l == "日本語") return Language::Japanese;
  return Language::English;
}

CpuProfile cpu_profile_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "powersave") return CpuProfile::Powersave;
  if (l == "performance") return CpuProfile::Performance;
  if (l == "max") return CpuProfile::Max;
  return CpuProfile::Balanced;
}

FanMode fan_mode_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "quiet") return FanMode::Quiet;
  if (l == "performance") return FanMode::Performance;
  return FanMode::Auto;
}

PpssppBackend ppsspp_backend_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "opengles" || l == "opengl es" || l == "gles") return PpssppBackend::OpenGLES;
  return PpssppBackend::Vulkan;
}

PpssppPreset ppsspp_preset_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "quality") return PpssppPreset::Quality;
  if (l == "max speed" || l == "maxspeed" || l == "max") return PpssppPreset::MaxSpeed;
  return PpssppPreset::Balanced;
}

RgbMode rgb_mode_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "off") return RgbMode::Off;
  if (l == "static") return RgbMode::Static;
  if (l == "pulse") return RgbMode::Pulse;
  return RgbMode::ThemeSync;
}

RgbColorPreset rgb_color_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "white") return RgbColorPreset::White;
  if (l == "red") return RgbColorPreset::Red;
  if (l == "green") return RgbColorPreset::Green;
  if (l == "purple") return RgbColorPreset::Purple;
  if (l == "orange") return RgbColorPreset::Orange;
  return RgbColorPreset::CyanBlue;
}

FnAction fn_action_from_string(const std::string& s) {
  const std::string l = lower_copy(trim(s));
  if (l == "togglergb") return FnAction::ToggleRgb;
  if (l == "togglefanmax") return FnAction::ToggleFanMax;
  if (l == "muteaudio") return FnAction::MuteAudio;
  if (l == "disabled") return FnAction::Disabled;
  return FnAction::TogglePerformance;
}

bool load_config(const std::string& path, PortalConfig& out) {
  std::ifstream in(path);
  if (!in.is_open()) return false;

  std::string line;
  while (std::getline(in, line)) {
    const std::string cleaned = trim(line);
    if (cleaned.empty() || cleaned[0] == '#' || cleaned[0] == ';') continue;
    const auto eq = cleaned.find('=');
    if (eq == std::string::npos) continue;

    const std::string key = lower_copy(trim(cleaned.substr(0, eq)));
    const std::string val = trim(cleaned.substr(eq + 1));

    if (key == "language") out.language = language_from_string(val);
    else if (key == "setup_completed") out.setup_completed = parse_bool(val, out.setup_completed);
    else if (key == "cpu_profile") out.cpu_profile = cpu_profile_from_string(val);
    else if (key == "fan_mode") out.fan_mode = fan_mode_from_string(val);
    else if (key == "ppsspp_backend") out.ppsspp_backend = ppsspp_backend_from_string(val);
    else if (key == "ppsspp_resolution") {
      try {
        out.ppsspp_resolution = std::clamp(std::stoi(val), 1, 3);
      } catch (...) {
      }
    } else if (key == "ppsspp_preset") out.ppsspp_preset = ppsspp_preset_from_string(val); else if (key == "rgb_mode") out.rgb_mode = rgb_mode_from_string(val);
    else if (key == "rgb_color") out.rgb_color = rgb_color_from_string(val);
    else if (key == "rgb_brightness") {
      try {
        out.rgb_brightness = std::clamp(std::stoi(val), 0, 100);
      } catch (...) {
      }
    } else if (key == "fn_action") out.fn_action = fn_action_from_string(val);
    else if (key == "swap_xo") out.swap_xo = parse_bool(val, out.swap_xo);
    else if (key == "ps_button_icons") {
      out.ps_button_icons = parse_bool(val, out.ps_button_icons);
    }
    else if (key == "skip_coldboot") out.skip_coldboot = parse_bool(val, out.skip_coldboot);
    else if (key == "skip_gameboot") out.skip_gameboot = parse_bool(val, out.skip_gameboot);
    else if (key == "show_pic1") out.show_pic1 = parse_bool(val, out.show_pic1);
    else if (key == "monthly_colors") out.monthly_colors = parse_bool(val, out.monthly_colors);
    else if (key == "auto_resume") out.auto_resume = parse_bool(val, out.auto_resume);
    else if (key == "auto_scrape_boxart") {
      out.auto_scrape_boxart = parse_bool(val, out.auto_scrape_boxart);
    } else if (key == "stock_ssh") {
      out.stock_ssh = parse_bool(val, out.stock_ssh);
    } else if (key == "show_battery_percent") {
      out.show_battery_percent = parse_bool(val, out.show_battery_percent);
    } else if (key == "clock_12h") out.clock_12h = parse_bool(val, out.clock_12h);
    else if (key == "timezone" && !val.empty()) out.timezone = val;
    else if (key == "show_status_cpu") out.show_status_cpu = parse_bool(val, out.show_status_cpu);
    else if (key == "screen_dim_sec") {
      try {
        out.screen_dim_sec = std::clamp(std::stoi(val), 0, 3600);
      } catch (...) {
      }
    } else if (key == "auto_sleep_min") {
      try {
        out.auto_sleep_min = std::clamp(std::stoi(val), 0, 120);
      } catch (...) {
      }
    }
    else if (key == "active_theme") out.active_theme = val;
    else if (key == "bootscreen") out.bootscreen = val;
    else if (key == "brick_theme" && !val.empty()) out.brick_theme = val;
    else if (key == "brick_apps_view" && !val.empty()) out.brick_apps_view = val;
    else if (key == "ra_show_fps") out.ra_show_fps = parse_bool(val, out.ra_show_fps);
    else if (key == "ra_scaling" && (val == "core" || val == "integer" || val == "full")) out.ra_scaling = val;
    else if (key == "ra_smooth") out.ra_smooth = parse_bool(val, out.ra_smooth);
    else if (key == "ra_rewind") out.ra_rewind = parse_bool(val, out.ra_rewind);
    else if (key == "ra_autosave") out.ra_autosave = parse_bool(val, out.ra_autosave);
    else if (key == "ra_frames") out.ra_frames = parse_bool(val, out.ra_frames);
    else if (key == "ra_hotkeys") out.ra_hotkeys = parse_bool(val, out.ra_hotkeys);
    else if (key == "retro_bgm") out.retro_bgm = parse_bool(val, out.retro_bgm);
    else if (key == "retro_bgm_volume") {
      try {
        out.retro_bgm_volume = std::clamp(std::stoi(val), 1, 10);
      } catch (...) {
      }
    }
    else if (key == "retro_bgm_style" && (val == "zen" || val == "snes" || val == "gb" || val == "psx" ||
                                          val == "mix" || val == "custom"))
      out.retro_bgm_style = val;
    else if (key == "boot_ui" && (val == "portalos" || val == "jukahub" || val == "brick")) out.boot_ui = val;
    else if (key == "custom_wallpaper") out.custom_wallpaper = val;
    else if (key == "data_root") out.data_root = val;
    else if (key == "assets_root") out.assets_root = val;
    else if (key == "theme_store_url") {
      // The old default pointed to a repository that never existed; keep
      // the new default for configs that still carry it.
      if (val != "https://raw.githubusercontent.com/PortalOS-Handheld/PortalOS-Themes/main/catalog.json")
        out.theme_store_url = val;
    }
    else if (key == "app_store_url") {
      // Catalogs of the old NextUI-based store: keep the new default.
      if (val != "https://raw.githubusercontent.com/PortalOS-Handheld/PortalOS-Apps/main/catalog.json" &&
          val != "https://raw.githubusercontent.com/hagvalfar/PortalOS/main/assets/app_store/catalog.json")
        out.app_store_url = val;
    }
    else if (key == "update_repo") out.update_repo = val;
  }
  return true;
}

bool save_config(const std::string& path, const PortalConfig& cfg) {
  std::error_code ec;
  const std::filesystem::path p(path);
  if (p.has_parent_path()) {
    std::filesystem::create_directories(p.parent_path(), ec);
  }

  std::ostringstream out;

  out << "# PortalOS Configuration\n";
  out << "language=" << to_string(cfg.language) << "\n";
  out << "setup_completed=" << (cfg.setup_completed ? "true" : "false") << "\n";
  out << "cpu_profile=" << to_string(cfg.cpu_profile) << "\n";
  out << "fan_mode=" << to_string(cfg.fan_mode) << "\n";
  out << "ppsspp_backend=" << to_string(cfg.ppsspp_backend) << "\n";
  out << "ppsspp_resolution=" << cfg.ppsspp_resolution << "\n";
  out << "ppsspp_preset=" << to_string(cfg.ppsspp_preset) << "\n";
  out << "rgb_mode=" << to_string(cfg.rgb_mode) << "\n";
  out << "rgb_color=" << to_string(cfg.rgb_color) << "\n";
  out << "rgb_brightness=" << cfg.rgb_brightness << "\n";
  out << "fn_action=" << to_string(cfg.fn_action) << "\n";
  out << "swap_xo=" << (cfg.swap_xo ? "true" : "false") << "\n";
  out << "ps_button_icons=" << (cfg.ps_button_icons ? "true" : "false") << "\n";
  out << "skip_coldboot=" << (cfg.skip_coldboot ? "true" : "false") << "\n";
  out << "skip_gameboot=" << (cfg.skip_gameboot ? "true" : "false") << "\n";
  out << "show_pic1=" << (cfg.show_pic1 ? "true" : "false") << "\n";
  out << "monthly_colors=" << (cfg.monthly_colors ? "true" : "false") << "\n";
  out << "auto_resume=" << (cfg.auto_resume ? "true" : "false") << "\n";
  out << "auto_scrape_boxart=" << (cfg.auto_scrape_boxart ? "true" : "false") << "\n";
  out << "show_battery_percent=" << (cfg.show_battery_percent ? "true" : "false") << "\n";
  out << "stock_ssh=" << (cfg.stock_ssh ? "true" : "false") << "\n";
  out << "clock_12h=" << (cfg.clock_12h ? "true" : "false") << "\n";
  out << "timezone=" << cfg.timezone << "\n";
  out << "show_status_cpu=" << (cfg.show_status_cpu ? "true" : "false") << "\n";
  out << "screen_dim_sec=" << cfg.screen_dim_sec << "\n";
  out << "auto_sleep_min=" << cfg.auto_sleep_min << "\n";
  out << "active_theme=" << cfg.active_theme << "\n";
  out << "bootscreen=" << cfg.bootscreen << "\n";
  out << "boot_ui=" << cfg.boot_ui << "\n";
  out << "brick_theme=" << cfg.brick_theme << "\n";
  out << "brick_apps_view=" << cfg.brick_apps_view << "\n";
  out << "ra_show_fps=" << (cfg.ra_show_fps ? "true" : "false") << "\n";
  out << "ra_scaling=" << cfg.ra_scaling << "\n";
  out << "ra_smooth=" << (cfg.ra_smooth ? "true" : "false") << "\n";
  out << "ra_rewind=" << (cfg.ra_rewind ? "true" : "false") << "\n";
  out << "ra_autosave=" << (cfg.ra_autosave ? "true" : "false") << "\n";
  out << "ra_frames=" << (cfg.ra_frames ? "true" : "false") << "\n";
  out << "ra_hotkeys=" << (cfg.ra_hotkeys ? "true" : "false") << "\n";
  out << "retro_bgm=" << (cfg.retro_bgm ? "true" : "false") << "\n";
  out << "retro_bgm_volume=" << cfg.retro_bgm_volume << "\n";
  out << "retro_bgm_style=" << cfg.retro_bgm_style << "\n";
  out << "custom_wallpaper=" << cfg.custom_wallpaper << "\n";
  out << "data_root=" << cfg.data_root << "\n";
  out << "assets_root=" << cfg.assets_root << "\n";
  out << "theme_store_url=" << cfg.theme_store_url << "\n";
  out << "app_store_url=" << cfg.app_store_url << "\n";
  out << "update_repo=" << cfg.update_repo << "\n";
  return write_file_atomic(path, out.str());
}

}  // namespace portal
