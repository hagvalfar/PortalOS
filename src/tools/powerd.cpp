#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/reboot.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

volatile std::sig_atomic_t g_running = 1;

void handle_sig(int) {
  g_running = 0;
}

// Power key events that arrive this long after resume belong to the wake-up
// press itself and must not trigger another standby (or a hold-to-poweroff).
constexpr long kResumeGraceMs = 1200;
constexpr int kPoweroffHoldMs = 2500;

long monotonic_ms() {
  timespec ts {};
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<long>(ts.tv_sec) * 1000L + ts.tv_nsec / 1000000L;
}

bool has_key_power(int fd) {
  unsigned char key_bits[(KEY_MAX + 7) / 8] = {};
  if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(key_bits)), key_bits) < 0) return false;
  return (key_bits[KEY_POWER / 8] & (1 << (KEY_POWER % 8))) != 0;
}

std::vector<int> open_power_key_devices() {
  std::vector<int> fds;
  for (int i = 0; i < 16; ++i) {
    const std::string dev = "/dev/input/event" + std::to_string(i);
    int fd = open(dev.c_str(), O_RDONLY | O_NONBLOCK);
    if (fd < 0) continue;
    if (has_key_power(fd)) {
      fds.push_back(fd);
    } else {
      close(fd);
    }
  }
  return fds;
}

std::string read_trimmed(const std::filesystem::path& p) {
  std::ifstream f(p);
  std::string s;
  if (std::getline(f, s)) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) {
      s.pop_back();
    }
  }
  return s;
}

bool write_str(const std::filesystem::path& p, const std::string& v) {
  std::ofstream f(p);
  if (!f.is_open()) return false;
  f << v;
  f.flush();
  return !f.fail();
}

struct BacklightBackup {
  std::filesystem::path brightness_path;
  std::string saved_brightness;
  std::filesystem::path bl_power_path;
};

std::vector<BacklightBackup> blank_backlights() {
  namespace fs = std::filesystem;
  std::vector<BacklightBackup> saved;
  std::error_code ec;
  const fs::path bl_dir("/sys/class/backlight");
  if (!fs::exists(bl_dir, ec)) return saved;

  for (const auto& entry : fs::directory_iterator(bl_dir, ec)) {
    BacklightBackup b;
    const fs::path bp = entry.path() / "brightness";
    const fs::path pp = entry.path() / "bl_power";
    if (fs::exists(bp, ec)) {
      b.brightness_path = bp;
      b.saved_brightness = read_trimmed(bp);
      write_str(bp, "0");
    }
    if (fs::exists(pp, ec)) {
      b.bl_power_path = pp;
      write_str(pp, "4");
    }
    saved.push_back(std::move(b));
  }
  return saved;
}

void restore_backlights(const std::vector<BacklightBackup>& saved) {
  for (const auto& b : saved) {
    if (!b.bl_power_path.empty()) {
      write_str(b.bl_power_path, "0");
    }
    if (!b.brightness_path.empty()) {
      const std::string val =
          (!b.saved_brightness.empty() && b.saved_brightness != "0") ? b.saved_brightness : "120";
      write_str(b.brightness_path, val);
    }
  }
}

void drain_events(const std::vector<int>& fds) {
  struct input_event ev {};
  for (int fd : fds) {
    while (read(fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
    }
  }
}

// Writes a sysfs value with a raw write() so the kernel's error code survives
// (std::ofstream hides EBUSY from an aborted suspend).
bool write_sysfs_raw(const char* path, const char* value, int* err_out = nullptr) {
  const int fd = open(path, O_WRONLY | O_CLOEXEC);
  if (fd < 0) {
    if (err_out) *err_out = errno;
    return false;
  }
  const ssize_t len = static_cast<ssize_t>(std::strlen(value));
  const ssize_t n = write(fd, value, static_cast<std::size_t>(len));
  const int err = errno;
  close(fd);
  if (n != len) {
    if (err_out) *err_out = err;
    return false;
  }
  return true;
}

// The RGB joystick rings stay lit during suspend unless they are switched off.
struct LedBackup {
  bool present = false;
  std::string max_scale;
  std::string effect_enable;
  std::string rgb_lr;
  std::string rgb_m;
};

LedBackup blank_led_rings() {
  LedBackup b;
  const std::filesystem::path dir("/sys/class/led_anim");
  std::error_code ec;
  if (!std::filesystem::exists(dir, ec)) return b;
  b.present = true;
  b.max_scale = read_trimmed(dir / "max_scale");
  b.effect_enable = read_trimmed(dir / "effect_enable");
  b.rgb_lr = read_trimmed(dir / "effect_rgb_hex_lr");
  b.rgb_m = read_trimmed(dir / "effect_rgb_hex_m");
  write_str(dir / "max_scale", "0");
  write_str(dir / "effect_enable", "0");
  return b;
}

void restore_led_rings(const LedBackup& b) {
  if (!b.present) return;
  const std::filesystem::path dir("/sys/class/led_anim");
  if (!b.rgb_lr.empty()) write_str(dir / "effect_rgb_hex_lr", b.rgb_lr);
  if (!b.rgb_m.empty()) write_str(dir / "effect_rgb_hex_m", b.rgb_m);
  if (!b.max_scale.empty()) write_str(dir / "max_scale", b.max_scale);
  if (!b.effect_enable.empty()) write_str(dir / "effect_enable", b.effect_enable);
  if (b.effect_enable == "1") write_str(dir / "effect_lr", "1");
}

// Wi-Fi drivers on this SoC often do not survive suspend with the link up.
// Take the interface down before suspend and bring it back afterwards;
// wpa_supplicant reconnects on its own.
bool wifi_link_down() {
  std::error_code ec;
  if (!std::filesystem::exists("/sys/class/net/wlan0", ec)) return false;
  if (read_trimmed("/sys/class/net/wlan0/operstate") == "down") return false;
  const int rc = std::system("ip link set wlan0 down >/dev/null 2>&1 || ifconfig wlan0 down >/dev/null 2>&1");
  return rc == 0;
}

void wifi_link_up() {
  const int rc = std::system("ip link set wlan0 up >/dev/null 2>&1 || ifconfig wlan0 up >/dev/null 2>&1");
  (void)rc;
}

bool state_supported(const char* state) {
  const std::string states = read_trimmed("/sys/power/state");
  return states.find(state) != std::string::npos;
}

// Suspends to RAM. A suspend that the kernel aborts with EBUSY (a wakeup event
// such as the power key release is still being processed) is retried instead
// of falling back to "freeze": from s2idle the power key often cannot wake the
// device cleanly. Returns true once the system has actually been suspended and
// resumed.
bool suspend_to_ram() {
  const char* state = state_supported("mem") ? "mem" : (state_supported("standby") ? "standby" : nullptr);
  if (!state) {
    std::fprintf(stderr, "[powerd] no supported suspend state in /sys/power/state\n");
    return false;
  }
  for (int attempt = 0; attempt < 5; ++attempt) {
    int err = 0;
    if (write_sysfs_raw("/sys/power/state", state, &err)) return true;
    std::fprintf(stderr, "[powerd] suspend '%s' failed (attempt %d): %s\n", state, attempt + 1,
                 std::strerror(err));
    if (err != EBUSY && err != EAGAIN) return false;
    usleep(300000);
  }
  return false;
}

// Blanks screen, LEDs and Wi-Fi, suspends, and restores everything on resume.
// Returns the monotonic time until which power key events must be ignored.
long enter_standby(const std::vector<int>& fds) {
  drain_events(fds);
  const auto saved_bl = blank_backlights();
  const LedBackup saved_leds = blank_led_rings();
  const bool wifi_was_up = wifi_link_down();
  sync();

  suspend_to_ram();

  // Give the display pipeline a moment to come back before lighting it.
  usleep(150000);
  restore_backlights(saved_bl);
  restore_led_rings(saved_leds);
  if (wifi_was_up) wifi_link_up();
  drain_events(fds);
  return monotonic_ms() + kResumeGraceMs;
}

void turn_off_all_leds() {
  namespace fs = std::filesystem;
  write_str("/sys/class/led_anim/max_scale", "0");
  write_str("/sys/class/led_anim/effect_enable", "0");
  write_str("/sys/class/led_anim/effect_rgb_hex_lr", "000000");
  write_str("/sys/class/led_anim/effect_rgb_hex_m", "000000");
  write_str("/sys/class/led_anim/effect_lr", "1");

  std::error_code ec;
  const fs::path leds_dir("/sys/class/leds");
  if (fs::exists(leds_dir, ec)) {
    for (const auto& entry : fs::directory_iterator(leds_dir, ec)) {
      const fs::path br = entry.path() / "brightness";
      if (fs::exists(br, ec)) write_str(br, "0");
    }
  }
}

void trigger_poweroff() {
  blank_backlights();
  turn_off_all_leds();
  sync();
  usleep(200000);
  reboot(RB_POWER_OFF);
  const int rc = std::system("poweroff -f >/dev/null 2>&1 || poweroff >/dev/null 2>&1");
  (void)rc;
}

void trigger_reboot() {
  blank_backlights();
  turn_off_all_leds();
  sync();
  usleep(200000);
  reboot(RB_AUTOBOOT);
  const int rc = std::system("reboot -f >/dev/null 2>&1 || reboot >/dev/null 2>&1");
  (void)rc;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) {
    const std::string arg = argv[1];
    if (arg == "--poweroff") {
      trigger_poweroff();
      return 0;
    }
    if (arg == "--reboot") {
      trigger_reboot();
      return 0;
    }
  }

  std::signal(SIGTERM, handle_sig);
  std::signal(SIGINT, handle_sig);

  std::vector<int> fds = open_power_key_devices();
  if (fds.empty()) {
    return 0;
  }

  std::vector<pollfd> pfds;
  pfds.reserve(fds.size());
  for (int fd : fds) {
    pfds.push_back({fd, POLLIN, 0});
  }

  bool key_down = false;
  long key_down_since = 0;
  long ignore_until = 0;

  while (g_running) {
    const int timeout_ms = key_down ? 100 : 1000;
    const int ret = poll(pfds.data(), pfds.size(), timeout_ms);
    if (ret < 0) continue;

    const long now = monotonic_ms();
    if (key_down && now - key_down_since >= kPoweroffHoldMs) {
      trigger_poweroff();
      break;
    }
    if (ret == 0) continue;

    for (std::size_t i = 0; i < pfds.size(); ++i) {
      if (!(pfds[i].revents & POLLIN)) continue;
      struct input_event ev {};
      while (read(pfds[i].fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
        if (ev.type != EV_KEY || ev.code != KEY_POWER) continue;
        if (now < ignore_until) {
          // Belongs to the press that woke the device up.
          key_down = false;
          continue;
        }
        if (ev.value == 1) {
          key_down = true;
          key_down_since = now;
        } else if (ev.value == 0 && key_down) {
          // Only a press that started after resume can put the device to sleep.
          key_down = false;
          // Suspending would drop the USB link mid-transfer and could
          // corrupt files the PC is writing over MTP.
          if (now - key_down_since < kPoweroffHoldMs &&
              access("/tmp/portal_mtp_active", F_OK) != 0) {
            ignore_until = enter_standby(fds);
          }
        }
      }
    }
  }

  for (int fd : fds) close(fd);
  return 0;
}
