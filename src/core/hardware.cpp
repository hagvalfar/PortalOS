#include "core/hardware.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>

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
  if (!path_exists("/sys/class/led_anim")) return;

  if (cfg.rgb_mode == RgbMode::Off) {
    write_sysfs("/sys/class/led_anim/max_scale", "0");
#ifdef PORTAL_TARGET_TG3040
    write_sysfs("/sys/class/led_anim/max_scale_lr", "0");
    write_sysfs("/sys/class/led_anim/max_scale_f1f2", "0");
#endif
    write_sysfs("/sys/class/led_anim/effect_enable", "0");
    return;
  }

  const int scale = std::clamp((cfg.rgb_brightness * 60) / 100, 1, 60);
  write_sysfs("/sys/class/led_anim/max_scale", std::to_string(scale));
  write_sysfs("/sys/class/led_anim/effect_enable", "1");

  const std::string hex = (cfg.rgb_mode == RgbMode::ThemeSync)
                              ? rgb_hex_from_theme(active_theme)
                              : rgb_hex_for_preset(cfg.rgb_color);
#ifdef PORTAL_TARGET_TG3040
  // The Brick has no joystick rings: its LEDs are the F1/F2 keys (f1, f2,
  // brightness max_scale_f1f2), the top bar (m, max_scale) and the back
  // (lr, max_scale_lr). Zones the firmware lacks are skipped.
  static constexpr const char* kZones[] = {"lr", "m", "f1", "f2"};
  const std::string s = std::to_string(scale);
  write_sysfs("/sys/class/led_anim/max_scale_lr", s);
  write_sysfs("/sys/class/led_anim/max_scale_f1f2", s);
#else
  static constexpr const char* kZones[] = {"lr", "m"};
#endif
  const char* duration = (cfg.rgb_mode == RgbMode::Pulse) ? "1200" : "10";
  for (const char* z : kZones) {
    const std::string base = std::string("/sys/class/led_anim/effect_");
    write_sysfs((base + "rgb_hex_" + z).c_str(), hex);
    write_sysfs((base + "cycles_" + z).c_str(), "1");
    write_sysfs((base + "duration_" + z).c_str(), duration);
    write_sysfs((base + z).c_str(), "1");
  }
}

void set_stock_ssh(bool on) {
#ifdef PORTAL_TARGET_TRIMUI
  // procd restarts a killed sshd: stop the service first, then the process.
  const char* cmd = on ? "( [ -x /etc/init.d/sshd ] && /etc/init.d/sshd start || /usr/sbin/sshd ) >/dev/null 2>&1 &"
                       : "( [ -x /etc/init.d/sshd ] && /etc/init.d/sshd stop; killall sshd ) >/dev/null 2>&1 &";
  if (std::system(cmd) != 0) {
    // not fatal
  }
#else
  (void)on;
#endif
}

bool apply_system_datetime(int year, int month, int day, int hour, int minute) {
#ifdef PORTAL_TARGET_TRIMUI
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

void apply_fan_mode(FanMode mode) {
#ifdef PORTAL_TARGET_TG5050
  const std::string pwm_val = (mode == FanMode::Performance) ? "255"
                              : (mode == FanMode::Quiet)     ? "80"
                                                             : "150";
  for (int i = 0; i < 8; ++i) {
    const std::string p = "/sys/class/hwmon/hwmon" + std::to_string(i) + "/pwm1";
    if (path_exists(p)) write_sysfs(p.c_str(), pwm_val);
  }
  std::error_code ec;
  if (std::filesystem::is_directory("/sys/devices/platform", ec)) {
    for (const auto& entry : std::filesystem::directory_iterator("/sys/devices/platform", ec)) {
      const std::string name = entry.path().filename().string();
      if (name.find("fan") == std::string::npos) continue;
      const std::string pwm = (entry.path() / "pwm1").string();
      if (path_exists(pwm)) write_sysfs(pwm.c_str(), pwm_val);
    }
  }
#else
  (void)mode;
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
      apply_fan_mode(cfg.fan_mode);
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

bool write_file_atomic(const std::string& path, const std::string& data) {
  const std::string tmp = path + ".tmp";
  const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
  if (fd < 0) return false;
  const char* p = data.data();
  std::size_t left = data.size();
  bool ok = true;
  while (left > 0) {
    const ssize_t n = ::write(fd, p, left);
    if (n < 0) {
      if (errno == EINTR) continue;
      ok = false;
      break;
    }
    p += n;
    left -= static_cast<std::size_t>(n);
  }
  if (ok && ::fsync(fd) != 0) ok = false;
  if (::close(fd) != 0) ok = false;
  if (!ok || std::rename(tmp.c_str(), path.c_str()) != 0) {
    std::remove(tmp.c_str());
    return false;
  }
  // Make the rename itself durable.
  std::string dir = path;
  const auto slash = dir.find_last_of('/');
  dir = slash == std::string::npos ? "." : (slash == 0 ? "/" : dir.substr(0, slash));
  const int dfd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (dfd >= 0) {
    ::fsync(dfd);
    ::close(dfd);
  }
  return true;
}

namespace {

void accumulate_dir(const std::filesystem::path& dir, StorageCategoryStats& out) {
  namespace fs = std::filesystem;
  std::error_code ec;
  if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return;
  // Explicit increment(ec): operator++ throws when a folder vanishes mid-walk
  // (an app install cleaning up, MTP deletes), which would end the program.
  for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
       it != end; it.increment(ec)) {
    const auto& entry = *it;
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

  for (fs::directory_iterator it_entry(dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
    const auto& entry = *it_entry;
    std::error_code rec;
    fs::remove_all(entry.path(), rec);
  }
  return before.bytes;
}

void boot_mark(const std::string& data_root, const std::string& step) {
  static std::mutex mutex;
  std::lock_guard<std::mutex> lock(mutex);
  char uptime[32] = "?";
  if (FILE* u = std::fopen("/proc/uptime", "r")) {
    if (std::fscanf(u, "%31s", uptime) != 1) std::snprintf(uptime, sizeof(uptime), "?");
    std::fclose(u);
  }
  // runportal.sh points this to RAM (/tmp) on the Brick, whose firmware
  // mounts the card with "sync": each line on the card cost up to 200 ms.
  const char* env_path = std::getenv("PORTAL_BOOT_LOG");
  const std::string path =
      (env_path && *env_path) ? std::string(env_path) : data_root + "/PortalOS/logs/boot.log";
  if (FILE* f = std::fopen(path.c_str(), "a")) {
    std::fprintf(f, "%s xmb: %s\n", uptime, step.c_str());
    std::fclose(f);
  }
}

}  // namespace portal
