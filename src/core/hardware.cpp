#include "core/hardware.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace portal {
namespace {

bool write_sysfs(const char* path, const std::string& val) {
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) return false;
  std::ofstream out(path);
  if (!out.is_open()) return false;
  out << val;
  return out.good();
}

std::string rgb_hex_for_preset(RgbColorPreset p) {
  switch (p) {
    case RgbColorPreset::CyanBlue: return "2FE0FE";
    case RgbColorPreset::White: return "FFFFFF";
    case RgbColorPreset::Red: return "FF2244";
    case RgbColorPreset::Green: return "00E676";
    case RgbColorPreset::Purple: return "B84DFF";
    case RgbColorPreset::Orange: return "FF8022";
  }
  return "2FE0FE";
}

std::string rgb_hex_from_theme(const ThemeSpec& t) {
  auto c = [](float v) { return static_cast<int>(std::clamp(v * 255.0f, 0.0f, 255.0f)); };
  char buf[8];
  std::snprintf(buf, sizeof(buf), "%02X%02X%02X", c(t.wave_secondary.r), c(t.wave_secondary.g),
                c(t.wave_secondary.b));
  return buf;
}

}  // namespace

void apply_rgb_leds(const PortalConfig& cfg, const ThemeSpec& active_theme) {
  if (!std::filesystem::exists("/sys/class/led_anim")) return;

  if (cfg.rgb_mode == RgbMode::Off) {
    write_sysfs("/sys/class/led_anim/max_scale", "0");
    write_sysfs("/sys/class/led_anim/effect_enable", "0");
    return;
  }

  const int scale = std::clamp((cfg.rgb_brightness * 60) / 100, 1, 60);
  write_sysfs("/sys/class/led_anim/max_scale", std::to_string(scale));
  write_sysfs("/sys/class/led_anim/effect_enable", "1");

  const std::string hex = (cfg.rgb_mode == RgbMode::ThemeSync)
                              ? rgb_hex_from_theme(active_theme)
                              : rgb_hex_for_preset(cfg.rgb_color);
  write_sysfs("/sys/class/led_anim/effect_rgb_hex_lr", hex);
  write_sysfs("/sys/class/led_anim/effect_rgb_hex_m", hex);
  write_sysfs("/sys/class/led_anim/effect_cycles_lr", "1");
  write_sysfs("/sys/class/led_anim/effect_duration_lr",
              (cfg.rgb_mode == RgbMode::Pulse) ? "1200" : "10");
  write_sysfs("/sys/class/led_anim/effect_lr", "1");
}

bool apply_system_datetime(int year, int month, int day, int hour, int minute) {
#ifdef PORTAL_TARGET_TG5050
  char cmd[128];
  std::snprintf(cmd, sizeof(cmd),
                "date -s '%04d-%02d-%02d %02d:%02d:00' >/dev/null 2>&1 && hwclock -w >/dev/null 2>&1",
                year, month, day, hour, minute);
  return std::system(cmd) == 0;
#else
  (void)year;
  (void)month;
  (void)day;
  (void)hour;
  (void)minute;
  return true;
#endif
}

std::string execute_fn_action(PortalConfig& cfg, const ThemeSpec& active_theme, bool& config_dirty) {
  switch (cfg.fn_action) {
    case FnAction::TogglePerformance:
      cfg.cpu_profile = (cfg.cpu_profile == CpuProfile::Performance) ? CpuProfile::Balanced
                                                                     : CpuProfile::Performance;
      config_dirty = true;
      return std::string("CPU: ") + to_string(cfg.cpu_profile);
    case FnAction::ToggleRgb:
      cfg.rgb_mode = (cfg.rgb_mode == RgbMode::Off) ? RgbMode::ThemeSync : RgbMode::Off;
      apply_rgb_leds(cfg, active_theme);
      config_dirty = true;
      return std::string("RGB: ") + to_string(cfg.rgb_mode);
    case FnAction::ToggleFanMax:
      cfg.fan_mode = (cfg.fan_mode == FanMode::Performance) ? FanMode::Auto : FanMode::Performance;
      config_dirty = true;
      return std::string("Fan: ") + to_string(cfg.fan_mode);
    case FnAction::MuteAudio:
      return "Audio Toggle";
    case FnAction::Disabled:
      return "";
  }
  return "";
}

}  // namespace portal
