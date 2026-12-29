#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

#include "core/config.hpp"
#include "ui/theme_store.hpp"

namespace portal {

// std::filesystem::exists without the throwing overload: an I/O error on the
// card (EIO, ELOOP, ...) counts as "does not exist" instead of an exception.
inline bool path_exists(const std::filesystem::path& p) noexcept {
  std::error_code ec;
  return std::filesystem::exists(p, ec);
}

struct StorageCategoryStats {
  uint64_t bytes = 0;
  int file_count = 0;
};

struct StorageBreakdown {
  uint64_t total_bytes = 0;
  uint64_t used_bytes = 0;
  uint64_t free_bytes = 0;
  StorageCategoryStats games;
  StorageCategoryStats music;
  StorageCategoryStats videos;
  StorageCategoryStats photos;
  StorageCategoryStats apps;
  StorageCategoryStats system;
  StorageCategoryStats cache;
  StorageCategoryStats other;
};

// Scans SD card capacity and per-category disk usage under data_root.
StorageBreakdown scan_storage_breakdown(const std::string& data_root);

// Formats a byte size into a compact human-readable string (e.g. "1.42 GB", "320.5 MB").
std::string format_bytes_human(uint64_t bytes);

// Removes all files/subdirectories inside dir_path (keeping dir_path itself) and returns freed bytes.
uint64_t clear_directory_contents(const std::string& dir_path);

// Applies fan PWM mode immediately on TG5050 hardware (no-op on fanless/PC targets).
void apply_fan_mode(FanMode mode);

// Applies RGB LED ring settings to /sys/class/led_anim/ on Trimui Smart Pro S (no-op on PC).
void apply_rgb_leds(const PortalConfig& cfg, const ThemeSpec& active_theme);
// Starts or stops the stock firmware's SSH server (runs in the background).
void set_stock_ssh(bool on);

// Applies system date/time on device (no-op on PC unless running as root on TSPS).
bool apply_system_datetime(int year, int month, int day, int hour, int minute);

// Executes the configured FN-switch action (e.g. toggle performance, RGB, fan, mute).
std::string execute_fn_action(PortalConfig& cfg, const ThemeSpec& active_theme, bool& config_dirty);

// Appends "<seconds since power-on> xmb: <step>" to PortalOS/logs/boot.log
// and syncs it, so the boot timeline survives a hang and a forced power-off
// (see runportal.sh). Thread-safe.
void boot_mark(const std::string& data_root, const std::string& step);

// Writes path.tmp, fsyncs it and renames it over path, so a power cut leaves
// either the old or the new file, never a truncated one.
bool write_file_atomic(const std::string& path, const std::string& data);

}  // namespace portal
