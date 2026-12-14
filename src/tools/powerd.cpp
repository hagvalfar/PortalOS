#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/reboot.h>
#include <unistd.h>

#include <csignal>
#include <cstdio>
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

void enter_standby(const std::vector<int>& fds) {
  const auto saved_bl = blank_backlights();
  sync();
  if (!write_str("/sys/power/state", "mem")) {
    if (!write_str("/sys/power/state", "standby")) {
      write_str("/sys/power/state", "freeze");
    }
  }
  restore_backlights(saved_bl);
  usleep(250000);
  drain_events(fds);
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
  int held_ms = 0;

  while (g_running) {
    const int timeout_ms = key_down ? 100 : 1000;
    const int ret = poll(pfds.data(), pfds.size(), timeout_ms);
    if (ret < 0) continue;

    if (key_down && ret == 0) {
      held_ms += 100;
      if (held_ms >= 2500) {
        trigger_poweroff();
        break;
      }
      continue;
    }

    for (std::size_t i = 0; i < pfds.size(); ++i) {
      if (!(pfds[i].revents & POLLIN)) continue;
      struct input_event ev {};
      while (read(pfds[i].fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
        if (ev.type == EV_KEY && ev.code == KEY_POWER) {
          if (ev.value == 1) {
            key_down = true;
            held_ms = 0;
          } else if (ev.value == 0 && key_down) {
            key_down = false;
            if (held_ms < 2500) {
              enter_standby(fds);
            }
          }
        }
      }
    }
  }

  for (int fd : fds) close(fd);
  return 0;
}
