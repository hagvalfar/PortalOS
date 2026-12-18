#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <ctime>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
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

bool test_bit(const unsigned char* bits, int bit) {
  return (bits[bit / 8] & (1 << (bit % 8))) != 0;
}

bool is_home_key(int code) {
  return code == KEY_HOME || code == KEY_HOMEPAGE || code == BTN_MODE;
}

// Opens every input device that reports the power key, the volume keys,
// the MENU (home/guide) key or the headphone jack switch.
std::vector<int> open_input_devices() {
  std::vector<int> fds;
  for (int i = 0; i < 16; ++i) {
    const std::string dev = "/dev/input/event" + std::to_string(i);
    int fd = open(dev.c_str(), O_RDONLY | O_NONBLOCK);
    if (fd < 0) continue;
    unsigned char keys[(KEY_MAX + 7) / 8] = {};
    unsigned char sws[(SW_MAX + 7) / 8] = {};
    const bool has_keys = ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) >= 0;
    const bool has_sws = ioctl(fd, EVIOCGBIT(EV_SW, sizeof(sws)), sws) >= 0;
    const bool wanted =
        (has_keys && (test_bit(keys, KEY_POWER) || test_bit(keys, KEY_VOLUMEUP) ||
                      test_bit(keys, KEY_VOLUMEDOWN) || test_bit(keys, KEY_HOME) ||
                      test_bit(keys, KEY_HOMEPAGE) || test_bit(keys, BTN_MODE) ||
                      test_bit(keys, KEY_MENU) ||
                      test_bit(keys, BTN_START))) ||
        (has_sws && test_bit(sws, SW_HEADPHONE_INSERT));
    if (wanted) {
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

// ---- Audio ---------------------------------------------------------------
// PortalOS replaces the stock launcher, so the stock key monitor (keymon),
// which owns volume and the speaker amplifier there, does not run. Volume
// uses the same scale and mixer control as keymon: level 0..20 on ALSA card
// 0, control 12, value 0 or 24 + level * 39 / 20 (max 63).
constexpr int kVolumeMax = 20;
constexpr int kVolumeDefault = 12;
constexpr long kVolumeRepeatMs = 90;
const char* const kVolumeStore = "/mnt/UDISK/portal_volume";
const char* const kVolumeNotify = "/tmp/portal_volume";
const char* const kSpeakerMute = "/sys/class/speaker/mute";
// While this file exists the speaker amplifier stays off: runportal.sh
// creates it while portal-xmb starts, whose opening of the audio device
// (codec power-up) popped in the speaker.
const char* const kSpeakerHold = "/tmp/portal_speaker_hold";

// ---- Brightness ----------------------------------------------------------
// Level 1..10 (10%..100%), controlled via START + Vol+/Vol- anywhere (XMB or in-game).
constexpr int kBrightnessMin = 1;
constexpr int kBrightnessMax = 10;
constexpr int kBrightnessDefault = 7;
const char* const kBrightnessStore = "/mnt/UDISK/portal_brightness";
const char* const kBrightnessNotify = "/tmp/portal_brightness";

void run_quiet(const std::vector<std::string>& args) {
  const pid_t pid = fork();
  if (pid == 0) {
    const int devnull = open("/dev/null", O_RDWR);
    if (devnull >= 0) {
      dup2(devnull, STDOUT_FILENO);
      dup2(devnull, STDERR_FILENO);
    }
    std::vector<char*> argv;
    for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    execvp(argv[0], argv.data());
    _exit(127);
  }
  if (pid > 0) {
    int status = 0;
    waitpid(pid, &status, 0);
  }
}

int parse_volume(const std::string& s) {
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str()) return -1;
  return static_cast<int>(v);
}

int load_volume() {
  int v = parse_volume(read_trimmed(kVolumeStore));
  if (v < 0) {
    // First start: take the level the stock firmware last used.
    std::ifstream f("/mnt/UDISK/system.json");
    const std::string json((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    const auto pos = json.find("\"vol\"");
    if (pos != std::string::npos) {
      const auto colon = json.find(':', pos);
      if (colon != std::string::npos) v = parse_volume(json.substr(colon + 1));
    }
  }
  if (v < 0) v = kVolumeDefault;
  return v > kVolumeMax ? kVolumeMax : v;
}

void apply_volume(int level) {
#ifdef PORTAL_TARGET_A133P
  // Allwinner A133P (TG5040) ALSA 'digital volume' is an inverted attenuation
  // control: 0 = 0 dB (100% max volume), 63 = max attenuation (muted).
  const int atten = level <= 0 ? 63 : std::max(0, 40 - level * 2);
  run_quiet({"amixer", "-q", "sset", "Headphone", "0"});
  run_quiet({"amixer", "-q", "sset", "digital volume", std::to_string(atten)});
#else
  const int value = level <= 0 ? 0 : 24 + level * 39 / kVolumeMax;
  run_quiet({"tinymix", "-D", "0", "set", "12", std::to_string(value)});
#endif
}

// Persists the level and tells portal-xmb (which shows an indicator).
void publish_volume(int level) {
  write_str(kVolumeStore, std::to_string(level));
  const std::string tmp = std::string(kVolumeNotify) + ".tmp";
  if (write_str(tmp, std::to_string(level) + " " + std::to_string(monotonic_ms()))) {
    std::rename(tmp.c_str(), kVolumeNotify);
  }
}

// portal-xmb draws its own volume bar. While it is not running (a game is),
// the stock OSD daemon (trimui_osdd) shows it on its overlay plane instead.
// It gets a toast whose background is a pre-rendered copy of the XMB bar
// (assets/osd, made by scripts/gen-volume-osd.sh); osdd loads it by its
// absolute path. Without those images the stock volume toast is used.
const char* const kPortalDir = "/mnt/SDCARD/PortalOS";

bool xmb_running() {
  namespace fs = std::filesystem;
  std::error_code ec;
  for (fs::directory_iterator it_e("/proc", ec), end_e; it_e != end_e; it_e.increment(ec)) {
    const auto& e = *it_e;
    const std::string name = e.path().filename().string();
    if (name.empty() || name.find_first_not_of("0123456789") != std::string::npos) continue;
    if (read_trimmed(e.path() / "comm") == "portal-xmb") return true;
  }
  return false;
}

std::string osd_language() {
  std::ifstream f(std::string(kPortalDir) + "/portal.conf");
  std::string line;
  while (std::getline(f, line)) {
    if (line.rfind("language=", 0) != 0) continue;
    const std::string v = line.substr(9);
    return (v.rfind("German", 0) == 0 || v.rfind("german", 0) == 0 || v.rfind("de", 0) == 0) ? "de" : "en";
  }
  return "en";
}

void show_volume_osd(int level) {
  if (xmb_running()) return;
  char name[64];
  std::snprintf(name, sizeof(name), "/assets/osd/vol_%s_%02d.png", osd_language().c_str(), level);
  const std::string image = std::string(kPortalDir) + name;
  if (access(image.c_str(), R_OK) != 0) {
    const char* script = "/usr/trimui/osd/show_volume_msg.sh";
    if (access(script, R_OK) == 0) run_quiet({"sh", script, std::to_string(level)});
    return;
  }
  // Same id as the stock volume toast, so a new level replaces the old one.
  // Centered at the top like the XMB bar: x = (1280 - 420) / 2, y = 64.
  const std::string json =
      "{\n"
      "  \"type\":\"default\",\n"
      "  \"id\":\"com.trimui.osd.msg.volumeglobal\",\n"
      "  \"duration\":1500,\n"
      "  \"size\":0,\n"
      "  \"x\":430,\n"
      "  \"y\":64,\n"
      "  \"w\":420,\n"
      "  \"h\":54,\n"
      "  \"message\":\" \",\n"
      "  \"font\":\"\",\n"
      "  \"bg\":\"" + image + "\",\n"
      "  \"icon\":\"\",\n"
      "  \"fontsize\":17,\n"
      "  \"fontcolor\":\"FFFFFFFF\"\n"
      "}\n";
  mkdir("/tmp/trimui_osd", 0755);
  write_str("/tmp/trimui_osd/osd_toast_msg", json);
}

int load_brightness() {
  int b = parse_volume(read_trimmed(kBrightnessStore));
  if (b < kBrightnessMin || b > kBrightnessMax) b = kBrightnessDefault;
  return b;
}

void apply_brightness(int level, bool dimmed = false) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path bl_dir("/sys/class/backlight");
  if (!fs::exists(bl_dir, ec)) return;
  for (const auto& entry : fs::directory_iterator(bl_dir, ec)) {
    const fs::path bp = entry.path() / "brightness";
    const fs::path mp = entry.path() / "max_brightness";
    if (!fs::exists(bp, ec)) continue;
    int max_b = parse_volume(read_trimmed(mp));
    if (max_b <= 0) max_b = 255;
    int raw = dimmed ? std::max(8, max_b / 16)
                     : std::max(16, (level * max_b) / kBrightnessMax);
    if (raw > max_b) raw = max_b;
    write_str(bp, std::to_string(raw));
  }
}

void publish_brightness(int level) {
  write_str(kBrightnessStore, std::to_string(level));
  const std::string tmp = std::string(kBrightnessNotify) + ".tmp";
  if (write_str(tmp, std::to_string(level) + " " + std::to_string(monotonic_ms()))) {
    std::rename(tmp.c_str(), kBrightnessNotify);
  }
}

void show_brightness_osd(int level) {
  if (xmb_running()) return;
  const int pct = level * 10;
  const std::string label = (osd_language() == "de") ? "Helligkeit" : "Brightness";
  const std::string msg = label + ": " + std::to_string(pct) + "%";
  const std::string json =
      "{\n"
      "  \"type\":\"default\",\n"
      "  \"id\":\"com.trimui.osd.msg.brightnessglobal\",\n"
      "  \"duration\":1500,\n"
      "  \"size\":0,\n"
      "  \"x\":480,\n"
      "  \"y\":64,\n"
      "  \"w\":320,\n"
      "  \"h\":54,\n"
      "  \"message\":\"" + msg + "\",\n"
      "  \"font\":\"\",\n"
      "  \"bg\":\"\",\n"
      "  \"icon\":\"\",\n"
      "  \"fontsize\":20,\n"
      "  \"fontcolor\":\"FFFFFFFF\"\n"
      "}\n";
  mkdir("/tmp/trimui_osd", 0755);
  write_str("/tmp/trimui_osd/osd_toast_msg", json);
}

bool headphones_inserted(const std::vector<int>& fds) {
  for (int fd : fds) {
    unsigned char sws[(SW_MAX + 7) / 8] = {};
    unsigned char state[(SW_MAX + 7) / 8] = {};
    if (ioctl(fd, EVIOCGBIT(EV_SW, sizeof(sws)), sws) < 0) continue;
    if (!test_bit(sws, SW_HEADPHONE_INSERT)) continue;
    if (ioctl(fd, EVIOCGSW(sizeof(state)), state) < 0) continue;
    if (test_bit(state, SW_HEADPHONE_INSERT)) return true;
  }
  return false;
}

void set_speaker_muted(bool muted) {
  write_str(kSpeakerMute, muted ? "1" : "0");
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

  for (fs::directory_iterator it_entry(bl_dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
    const auto& entry = *it_entry;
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
  std::string scale_lr;    // Brick: back LEDs
  std::string scale_f1f2;  // Brick: F1/F2 key LEDs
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
  b.scale_lr = read_trimmed(dir / "max_scale_lr");
  b.scale_f1f2 = read_trimmed(dir / "max_scale_f1f2");
  write_str(dir / "max_scale", "0");
  if (!b.scale_lr.empty()) write_str(dir / "max_scale_lr", "0");
  if (!b.scale_f1f2.empty()) write_str(dir / "max_scale_f1f2", "0");
  write_str(dir / "effect_enable", "0");
  return b;
}

void restore_led_rings(const LedBackup& b) {
  if (!b.present) return;
  const std::filesystem::path dir("/sys/class/led_anim");
  if (!b.rgb_lr.empty()) write_str(dir / "effect_rgb_hex_lr", b.rgb_lr);
  if (!b.rgb_m.empty()) write_str(dir / "effect_rgb_hex_m", b.rgb_m);
  if (!b.max_scale.empty()) write_str(dir / "max_scale", b.max_scale);
  if (!b.scale_lr.empty()) write_str(dir / "max_scale_lr", b.scale_lr);
  if (!b.scale_f1f2.empty()) write_str(dir / "max_scale_f1f2", b.scale_f1f2);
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
  // Run reconnect in a background subshell so wake-up is instant (display & input
  // resume immediately) while Wi-Fi re-associates and renews DHCP cleanly.
  const int rc = std::system(
      "(ip link set wlan0 up >/dev/null 2>&1 || ifconfig wlan0 up >/dev/null 2>&1; "
      "iw dev wlan0 set power_save off >/dev/null 2>&1 || true; "
      "sleep 1; "
      "wpa_cli -p /var/run/wpa_supplicant -i wlan0 reconnect >/dev/null 2>&1 || "
      "wpa_cli -i wlan0 reconnect >/dev/null 2>&1 || true; "
      "wpa_cli -p /var/run/wpa_supplicant -i wlan0 reassociate >/dev/null 2>&1 || "
      "wpa_cli -i wlan0 reassociate >/dev/null 2>&1 || true; "
      "sleep 2; "
      "if pidof udhcpc >/dev/null 2>&1; then killall -USR1 udhcpc >/dev/null 2>&1 || true; "
      "elif [ -x /tmp/portal_udhcpc.sh ]; then "
      "cd /tmp && udhcpc -i wlan0 -s /tmp/portal_udhcpc.sh -b -t 5 -T 3 -A 10 -p /var/run/udhcpc.wlan0.pid </dev/null >/dev/null 2>&1 & "
      "else cd /tmp && udhcpc -i wlan0 -b -t 5 -T 3 -A 10 -p /var/run/udhcpc.wlan0.pid </dev/null >/dev/null 2>&1 & fi"
      ") </dev/null >/dev/null 2>&1 &");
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
// `speaker_on`: whether the speaker amplifier is on now (no headphones, no
// hold). Returns the monotonic time until which power key events must be ignored.
long enter_standby(const std::vector<int>& fds, bool speaker_on) {
  drain_events(fds);
  // The amplifier stays off across suspend: with it on, the audio codec's
  // power-down and power-up on resume popped in the speaker.
  if (speaker_on) set_speaker_muted(true);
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
  if (speaker_on) {
    usleep(250000);  // the codec plays silence again before the amplifier comes on
    set_speaker_muted(false);
  }
  drain_events(fds);
  return monotonic_ms() + kResumeGraceMs;
}

void turn_off_all_leds() {
  namespace fs = std::filesystem;
  write_str("/sys/class/led_anim/max_scale", "0");
  write_str("/sys/class/led_anim/max_scale_lr", "0");
  write_str("/sys/class/led_anim/max_scale_f1f2", "0");
  write_str("/sys/class/led_anim/effect_enable", "0");
  write_str("/sys/class/led_anim/effect_rgb_hex_lr", "000000");
  write_str("/sys/class/led_anim/effect_rgb_hex_m", "000000");
  write_str("/sys/class/led_anim/effect_lr", "1");

  std::error_code ec;
  const fs::path leds_dir("/sys/class/leds");
  if (fs::exists(leds_dir, ec)) {
    for (fs::directory_iterator it_entry(leds_dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
      const auto& entry = *it_entry;
      const fs::path br = entry.path() / "brightness";
      if (fs::exists(br, ec)) write_str(br, "0");
    }
  }
}

// Hold-to-poweroff is the way out of a hung UI or game, which may still be
// writing to the card: ask them to end, flush, and switch the card to
// read-only so the FAT is clean (best effort: a busy card stays rw).
void quiesce_sdcard() {
  int rc = std::system("killall -TERM PPSSPPSDL portal-xmb >/dev/null 2>&1");
  (void)rc;
  usleep(500000);
  sync();
  rc = std::system("mount -o remount,ro /mnt/SDCARD >/dev/null 2>&1");
  (void)rc;
}

void trigger_poweroff() {
  blank_backlights();
  turn_off_all_leds();
  quiesce_sdcard();
  sync();
  usleep(200000);
  reboot(RB_POWER_OFF);
  const int rc = std::system("poweroff -f >/dev/null 2>&1 || poweroff >/dev/null 2>&1");
  (void)rc;
}

void trigger_reboot() {
  blank_backlights();
  turn_off_all_leds();
  quiesce_sdcard();
  sync();
  usleep(200000);
  reboot(RB_AUTOBOOT);
  const int rc = std::system("reboot -f >/dev/null 2>&1 || reboot >/dev/null 2>&1");
  (void)rc;
}

// A running PortMaster port: runportal.sh writes its process group to this
// file. Ports have no menu of their own, so MENU ends them (the stock
// firmware does the same); TERM first, KILL if it is still there.
constexpr const char* kPortPgidFile = "/tmp/portal_port_pgid";
constexpr long kPortKillGraceMs = 2000;

pid_t running_port_group() {
  const std::string s = read_trimmed(kPortPgidFile);
  if (s.empty()) return 0;
  char* end = nullptr;
  const long v = std::strtol(s.c_str(), &end, 10);
  if (end == s.c_str() || v <= 1) return 0;
  return static_cast<pid_t>(v);
}


#ifdef PORTAL_TARGET_TRIMUI
// ---- Logs (all TrimUI devices) --------------------------------------------
const char* const kLogDir = "/mnt/SDCARD/PortalOS/logs";

void append_log(const char* name, const std::string& line, std::uintmax_t max_bytes = 256 * 1024) {
  const std::string path = std::string(kLogDir) + "/" + name;
  std::error_code ec;
  if (std::filesystem::file_size(path, ec) > max_bytes && !ec) {
    std::filesystem::rename(path, path + ".old", ec);
  }
  std::ofstream f(path, std::ios::app);
  if (!f.is_open()) return;
  char ts[32];
  const std::time_t t = std::time(nullptr);
  std::tm tm_now{};
  localtime_r(&t, &tm_now);
  std::strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tm_now);
  f << ts << " " << line << "\n";
}
#endif

#ifdef PORTAL_TARGET_A133P
// ---- TG5040 / TG3040 diagnostics & in-game MENU fallback ------------------
std::string device_name(int fd) {
  char name[128] = {};
  if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) < 0) return "?";
  return name;
}

// Battery / charger state: one line per power supply. The first call also
// lists every attribute, so the available charger controls are on record.
void log_power_supplies(bool full) {
  std::error_code ec;
  for (const auto& e : std::filesystem::directory_iterator("/sys/class/power_supply", ec)) {
    const auto dir = e.path();
    std::string line = dir.filename().string() + ":";
    const char* keys[] = {"type", "online", "present", "status", "health", "capacity",
                          "voltage_now", "current_now", "input_current_limit",
                          "constant_charge_current", "constant_charge_current_max",
                          "charge_full", "charge_now", "temp", "usb_type"};
    for (const char* k : keys) {
      const auto p = dir / k;
      if (!std::filesystem::exists(p, ec)) continue;
      line += std::string(" ") + k + "=" + read_trimmed(p);
    }
    append_log("battery.log", line);
    if (full) {
      std::string attrs = dir.filename().string() + " attrs:";
      for (const auto& a : std::filesystem::directory_iterator(dir, ec)) {
        if (a.is_regular_file(ec)) attrs += " " + a.path().filename().string();
      }
      append_log("battery.log", attrs);
    }
  }
}

// PID of a running standalone emulator (PPSSPP), 0 if none.
pid_t running_emulator() {
  std::error_code ec;
  for (const auto& e : std::filesystem::directory_iterator("/proc", ec)) {
    const std::string n = e.path().filename().string();
    if (n.empty() || n[0] < '1' || n[0] > '9') continue;
    const std::string comm = read_trimmed(e.path() / "comm");
    if (comm.rfind("PPSSPP", 0) == 0) return static_cast<pid_t>(std::atoi(n.c_str()));
  }
  return 0;
}

// MENU in PPSSPP: the TrimUI PPSSPP build (spruceOS patches) ignores the
// Guide button on purpose and instead opens its pause menu on SIGUSR2 and
// saves a state and quits on SIGUSR1 (spruceOS menubutton_watchdog does the
// same).
#endif

#ifdef PORTAL_TARGET_TRIMUI
// ---- Wi-Fi reconnect (all TrimUI devices) ---------------------------------
// The stock firmware starts its own wpa_supplicant (/etc/wifi/sockets,
// /etc/wifi/wpa_supplicant.conf) shortly after PortalOS started its own; two
// supplicants on wlan0 fight over the association and the connection keeps
// dropping. While PortalOS's supplicant runs, any other one is ended.
void stop_foreign_wpa_supplicant() {
  std::error_code ec;
  std::vector<pid_t> foreign;
  bool ours = false;
  for (const auto& e : std::filesystem::directory_iterator("/proc", ec)) {
    const std::string n = e.path().filename().string();
    if (n.empty() || n[0] < '1' || n[0] > '9') continue;
    if (read_trimmed(e.path() / "comm") != "wpa_supplicant") continue;
    std::ifstream f(e.path() / "cmdline", std::ios::binary);
    std::string cmd((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (cmd.find("portal_wpa.conf") != std::string::npos ||
        cmd.find("/tmp/wpa_supplicant.conf") != std::string::npos) {
      ours = true;
    } else {
      foreign.push_back(static_cast<pid_t>(std::atoi(n.c_str())));
    }
  }
  if (!ours) return;
  bool stopped = false;
  for (pid_t pid : foreign) {
    // SIGKILL: on SIGTERM wpa_supplicant's nl80211 cleanup takes wlan0 down,
    // and PortalOS's supplicant then never reconnected on its own (the saved
    // network seemed forgotten until its password was entered again).
    if (kill(pid, SIGKILL) == 0) {
      stopped = true;
      append_log("wifi.log", "[powerd] stopped second (stock) wpa_supplicant pid " + std::to_string(pid));
    }
  }
  if (stopped) {
    wifi_link_up();
    append_log("wifi.log", "[powerd] wlan0 up + reconnect");
  }
}

// wlan0 is only taken down around suspend: if it is down while awake (a
// supplicant's cleanup, a driver hiccup), bring it back and reconnect.
void ensure_wifi_up() {
  std::error_code ec;
  if (!std::filesystem::exists("/sys/class/net/wlan0", ec)) return;
  const std::string flags = read_trimmed("/sys/class/net/wlan0/flags");
  if (flags.empty()) return;
  const unsigned long f = std::strtoul(flags.c_str(), nullptr, 16);
  if (f & 0x1) return;  // IFF_UP
  append_log("wifi.log", "[powerd] wlan0 was down: up + reconnect");
  wifi_link_up();
}
#endif

#ifdef PORTAL_TARGET_A133P
constexpr long kEmuQuitHoldMs = 1500;
constexpr long kEmuTermAfterMs = 6000;   // SIGUSR1 save-and-quit, then TERM
constexpr long kEmuKillGraceMs = 9000;   // and finally KILL
#endif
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

  std::vector<int> fds = open_input_devices();
  if (fds.empty()) {
    return 0;
  }

  int volume = load_volume();
  int pre_mute_volume = (volume > 0) ? volume : 12;
  apply_volume(volume);
  int brightness = load_brightness();
  apply_brightness(brightness);
  bool speaker_held = access(kSpeakerHold, F_OK) == 0;
  bool headphones = headphones_inserted(fds);
  set_speaker_muted(speaker_held || headphones);
  long volume_changed_at = 0;
  long brightness_changed_at = 0;
  bool start_held = false;

  std::vector<pollfd> pfds;
  pfds.reserve(fds.size());
  for (int fd : fds) {
    pfds.push_back({fd, POLLIN, 0});
  }

  bool key_down = false;
  long key_down_since = 0;
  long ignore_until = 0;
  pid_t port_group = 0;  // a port that got TERM after MENU
  long port_kill_at = 0;
#ifdef PORTAL_TARGET_TRIMUI
  {
    std::error_code ec;
    std::filesystem::create_directories(kLogDir, ec);
  }
  long wpa_checked_at = 0;
  long wifi_checked_at = monotonic_ms();
#endif
#ifdef PORTAL_TARGET_A133P
  bool menu_down = false;
  long menu_down_since = 0;
  pid_t emu_pid = 0;  // emulator that got TERM after a long MENU press
  long emu_kill_at = 0;
  {
    std::string devs = "powerd input devices:";
    for (int fd : fds) devs += " [" + device_name(fd) + "]";
    append_log("input.log", devs);
  }
  log_power_supplies(true);
  long battery_logged_at = monotonic_ms();
  bool menu_quit_sent = false;
  bool emu_term_sent = false;
#endif

  while (g_running) {
#ifdef PORTAL_TARGET_A133P
    const int timeout_ms = (key_down || menu_down) ? 100 : 250;
#else
    const int timeout_ms = key_down ? 100 : 250;
#endif
    const int ret = poll(pfds.data(), pfds.size(), timeout_ms);
    if (ret < 0) continue;

    const bool hold_now = access(kSpeakerHold, F_OK) == 0;
    if (hold_now != speaker_held) {
      speaker_held = hold_now;
      set_speaker_muted(speaker_held || headphones);
    }

    // Handle external volume commands (e.g. FN Mute toggle from portal-xmb).
    if (access("/tmp/portal_volume_cmd", F_OK) == 0) {
      const std::string cmd = read_trimmed("/tmp/portal_volume_cmd");
      unlink("/tmp/portal_volume_cmd");
      if (cmd == "toggle_mute") {
        if (volume > 0) {
          pre_mute_volume = volume;
          volume = 0;
        } else {
          volume = (pre_mute_volume > 0) ? pre_mute_volume : 12;
        }
        apply_volume(volume);
        publish_volume(volume);
        show_volume_osd(volume);
      }
    }

    // Handle external brightness commands (dim / restore / set from portal-xmb auto-sleep).
    if (access("/tmp/portal_brightness_cmd", F_OK) == 0) {
      const std::string cmd = read_trimmed("/tmp/portal_brightness_cmd");
      unlink("/tmp/portal_brightness_cmd");
      if (cmd == "dim") {
        apply_brightness(brightness, true);
      } else if (cmd == "restore") {
        apply_brightness(brightness, false);
      } else if (cmd.rfind("set ", 0) == 0) {
        int nb = parse_volume(cmd.substr(4));
        if (nb >= kBrightnessMin && nb <= kBrightnessMax) {
          brightness = nb;
          apply_brightness(brightness, false);
          publish_brightness(brightness);
        }
      }
    }

    // Handle external power commands (e.g. auto-sleep standby from portal-xmb).
    if (access("/tmp/portal_power_cmd", F_OK) == 0) {
      const std::string cmd = read_trimmed("/tmp/portal_power_cmd");
      unlink("/tmp/portal_power_cmd");
      if (cmd == "suspend" && access("/tmp/portal_mtp_active", F_OK) != 0) {
        ignore_until = enter_standby(fds, !(speaker_held || headphones));
        apply_brightness(brightness, false);
      } else if (cmd == "poweroff") {
        trigger_poweroff();
        break;
      }
    }

    const long now = monotonic_ms();
    if (port_group > 0 && now >= port_kill_at) {
      if (kill(-port_group, 0) == 0) kill(-port_group, SIGKILL);
      port_group = 0;
    }
#ifdef PORTAL_TARGET_TRIMUI
    if (now - wpa_checked_at >= 5000) {
      wpa_checked_at = now;
      stop_foreign_wpa_supplicant();
    }
    if (now - wifi_checked_at >= 30000) {
      wifi_checked_at = now;
      ensure_wifi_up();
    }
#endif
#ifdef PORTAL_TARGET_A133P
    if (now - battery_logged_at >= 60000) {
      battery_logged_at = now;
      log_power_supplies(false);
    }
    // Hold MENU in a standalone emulator: quit back to PortalOS (in case the
    // emulator's own menu binding does not react). SDL turns TERM into a
    // clean quit; KILL if it is still running after the grace period.
    if (menu_down && emu_pid == 0 && now - menu_down_since >= kEmuQuitHoldMs) {
      const pid_t pid = running_emulator();
      if (pid > 0 && kill(pid, SIGUSR1) == 0) {
        emu_pid = pid;
        emu_term_sent = false;
        emu_kill_at = now + kEmuKillGraceMs;
        append_log("input.log", "MENU held: SIGUSR1 (save state + quit) to emulator pid " +
                                    std::to_string(pid));
      }
      menu_down = false;
      menu_quit_sent = true;
    }
    if (emu_pid > 0 && !emu_term_sent && now >= emu_kill_at - (kEmuKillGraceMs - kEmuTermAfterMs)) {
      emu_term_sent = true;
      if (kill(emu_pid, 0) == 0) {
        kill(emu_pid, SIGTERM);
        append_log("input.log", "emulator still running: TERM pid " + std::to_string(emu_pid));
      }
    }
    if (emu_pid > 0 && now >= emu_kill_at) {
      if (kill(emu_pid, 0) == 0) {
        kill(emu_pid, SIGKILL);
        append_log("input.log", "emulator still running: KILL pid " + std::to_string(emu_pid));
      }
      emu_pid = 0;
    }
#endif
    if (key_down && now - key_down_since >= kPoweroffHoldMs) {
      trigger_poweroff();
      break;
    }
    if (ret == 0) continue;

    for (std::size_t i = 0; i < pfds.size(); ++i) {
      if (!(pfds[i].revents & POLLIN)) continue;
      struct input_event ev {};
      while (read(pfds[i].fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
        if (ev.type == EV_SW && ev.code == SW_HEADPHONE_INSERT) {
          // Headphones in: speaker amplifier off, like the stock firmware.
          headphones = ev.value != 0;
          set_speaker_muted(speaker_held || headphones);
          continue;
        }
        if (ev.type == EV_KEY && ev.code == BTN_START) {
          start_held = (ev.value != 0);
          continue;
        }
        if (ev.type == EV_KEY && (ev.code == KEY_VOLUMEUP || ev.code == KEY_VOLUMEDOWN) &&
            ev.value != 0) {
          if (start_held) {
            if (now - brightness_changed_at < kVolumeRepeatMs) continue;
            const int next = brightness + (ev.code == KEY_VOLUMEUP ? 1 : -1);
            if (next >= kBrightnessMin && next <= kBrightnessMax) {
              brightness = next;
              apply_brightness(brightness, false);
            }
            brightness_changed_at = now;
            publish_brightness(brightness);
            show_brightness_osd(brightness);
            continue;
          }
          // value 1 = press, 2 = auto-repeat while held. The rate limit also
          // drops the duplicate when two devices report the same press.
          if (now - volume_changed_at < kVolumeRepeatMs) continue;
          const int next = volume + (ev.code == KEY_VOLUMEUP ? 1 : -1);
          if (next < 0 || next > kVolumeMax) {
            publish_volume(volume);  // still show the indicator at the limit
            show_volume_osd(volume);
            volume_changed_at = now;
            continue;
          }
          volume = next;
          if (volume > 0) pre_mute_volume = volume;
          volume_changed_at = now;
          apply_volume(volume);
          publish_volume(volume);
          show_volume_osd(volume);
          continue;
        }
#ifdef PORTAL_TARGET_A133P
        if (ev.type == EV_KEY && (is_home_key(ev.code) || ev.code == KEY_MENU) && ev.value != 2) {
          append_log("input.log", "MENU code=" + std::to_string(ev.code) + " value=" +
                                      std::to_string(ev.value) + " dev=[" +
                                      device_name(pfds[i].fd) + "]");
          if (ev.value == 1 && !menu_down) {
            menu_down = true;
            menu_down_since = now;
            menu_quit_sent = false;
          } else if (ev.value == 0) {
            // Short press in an emulator: Escape opens its menu.
            if (menu_down && !menu_quit_sent && now - menu_down_since < kEmuQuitHoldMs) {
              const pid_t pid = running_emulator();
              if (pid > 0 && kill(pid, SIGUSR2) == 0) {
                append_log("input.log", "MENU short press: SIGUSR2 (pause menu) to emulator pid " +
                                            std::to_string(pid));
              }
            }
            menu_down = false;
          }
        }
#endif
        if (ev.type == EV_KEY && is_home_key(ev.code) && ev.value == 1) {
          const pid_t group = running_port_group();
          if (group > 0 && port_group == 0 && kill(-group, SIGTERM) == 0) {
            port_group = group;
            port_kill_at = now + kPortKillGraceMs;
          }
          continue;
        }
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
            ignore_until = enter_standby(fds, !(speaker_held || headphones));
          }
        }
      }
    }
  }

  for (int fd : fds) close(fd);
  return 0;
}
