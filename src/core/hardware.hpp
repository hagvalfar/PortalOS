#pragma once

#include <string>

#include "core/config.hpp"
#include "ui/theme_store.hpp"

namespace portal {

// Applies RGB LED ring settings to /sys/class/led_anim/ on Trimui Smart Pro S (no-op on PC).
void apply_rgb_leds(const PortalConfig& cfg, const ThemeSpec& active_theme);

// Applies system date/time on device (no-op on PC unless running as root on TSPS).
bool apply_system_datetime(int year, int month, int day, int hour, int minute);

// Executes the configured FN-switch action (e.g. toggle performance, RGB, fan, mute).
std::string execute_fn_action(PortalConfig& cfg, const ThemeSpec& active_theme, bool& config_dirty);

}  // namespace portal
