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
    case FnAction::MuteAudio: {
      std::ofstream cmd("/tmp/portal_volume_cmd", std::ios::trunc);
      if (cmd.is_open()) cmd << "toggle_mute\n";
      return "Audio Mute Toggle";
    }
    case FnAction::Disabled:
      return "";
  }
  return "";
}

namespace {

void accumulate_dir(const std::filesystem::path& dir, StorageCategoryStats& out) {
  namespace fs = std::filesystem;
  std::error_code ec;
  if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return;
  for (const auto& entry :
       fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
    if (ec) {
      ec.clear();
      continue;
    }
    std::error_code fec;
    if (entry.is_regular_file(fec) && !fec) {
      const uint64_t sz = entry.file_size(fec);
      if (!fec) {
        out.bytes += sz;
        out.file_count += 1;
      }
    }
  }
}

}  // namespace

StorageBreakdown scan_storage_breakdown(const std::string& data_root) {
  namespace fs = std::filesystem;
  StorageBreakdown sb;
  std::error_code ec;
  const fs::path root(data_root);

  const fs::space_info sp = fs::space(root, ec);
  if (!ec && sp.capacity > 0) {
    sb.total_bytes = sp.capacity;
    sb.free_bytes = sp.available;
    sb.used_bytes = (sp.capacity >= sp.available) ? (sp.capacity - sp.available) : 0;
  }

  accumulate_dir(root / "ISO", sb.games);
  accumulate_dir(root / "Roms", sb.games);
  accumulate_dir(root / "PSP", sb.games);

  accumulate_dir(root / "Music", sb.music);
  accumulate_dir(root / "Videos", sb.videos);
  accumulate_dir(root / "Pictures", sb.photos);

  accumulate_dir(root / "Apps", sb.apps);
  accumulate_dir(root / "Emus", sb.apps);

  accumulate_dir(root / "PortalOS", sb.system);
  accumulate_dir(root / "Themes", sb.system);
  accumulate_dir(root / "trimui", sb.system);
  accumulate_dir(root / ".config", sb.system);
  accumulate_dir(root / ".tmp_update", sb.system);

  accumulate_dir(root / "cache", sb.cache);

  const uint64_t known = sb.games.bytes + sb.music.bytes + sb.videos.bytes + sb.photos.bytes +
                         sb.apps.bytes + sb.system.bytes + sb.cache.bytes;
  if (sb.used_bytes > known) {
    sb.other.bytes = sb.used_bytes - known;
  } else if (sb.total_bytes == 0) {
    sb.used_bytes = known;
    sb.total_bytes = known;
  }
  return sb;
}

std::string format_bytes_human(uint64_t bytes) {
  char buf[32];
  constexpr double kKB = 1024.0;
  constexpr double kMB = 1024.0 * 1024.0;
  constexpr double kGB = 1024.0 * 1024.0 * 1024.0;
  if (bytes >= static_cast<uint64_t>(kGB)) {
    std::snprintf(buf, sizeof(buf), "%.2f GB", static_cast<double>(bytes) / kGB);
  } else if (bytes >= static_cast<uint64_t>(kMB)) {
    std::snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / kMB);
  } else if (bytes >= static_cast<uint64_t>(kKB)) {
    std::snprintf(buf, sizeof(buf), "%.1f KB", static_cast<double>(bytes) / kKB);
  } else {
    std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
  }
  return buf;
}

uint64_t clear_directory_contents(const std::string& dir_path) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir(dir_path);
  if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return 0;

  StorageCategoryStats before;
  accumulate_dir(dir, before);

  for (const auto& entry : fs::directory_iterator(dir, ec)) {
    std::error_code rec;
    fs::remove_all(entry.path(), rec);
  }
  return before.bytes;
}

}  // namespace portal
