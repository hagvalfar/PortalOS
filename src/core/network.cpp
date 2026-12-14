#include "core/network.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace portal {
namespace {

std::string shell_quote(const std::string& s) {
  std::string out = "'";
  for (char c : s) {
    if (c == '\'') out += "'\\''";
    else out.push_back(c);
  }
  out.push_back('\'');
  return out;
}

std::string run_capture(const std::string& cmd, int* exit_code = nullptr) {
  std::string result;
  FILE* pipe = popen(cmd.c_str(), "r");
  if (!pipe) {
    if (exit_code) *exit_code = -1;
    return result;
  }
  char buf[512];
  while (std::fgets(buf, sizeof(buf), pipe) != nullptr) {
    result += buf;
  }
  const int rc = pclose(pipe);
  if (exit_code) *exit_code = rc;
  return result;
}

bool has_cmd(const char* name) {
  const std::string c = std::string("command -v ") + name + " >/dev/null 2>&1";
  return std::system(c.c_str()) == 0;
}

void run_quiet(const std::string& cmd) {
  if (std::system(cmd.c_str()) != 0) {
    // Best-effort system helper
  }
}

std::string strip_v(std::string v) {
  while (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(v.begin());
  return v;
}

std::string extract_json_field(const std::string& json, const std::string& key) {
  const std::string needle = "\"" + key + "\"";
  const auto pos = json.find(needle);
  if (pos == std::string::npos) return {};
  const auto colon = json.find(':', pos + needle.size());
  if (colon == std::string::npos) return {};
  const auto q1 = json.find('"', colon + 1);
  if (q1 == std::string::npos) return {};
  const auto q2 = json.find('"', q1 + 1);
  if (q2 == std::string::npos) return {};
  return json.substr(q1 + 1, q2 - q1 - 1);
}

}  // namespace

std::string get_wifi_status_text() {
  if (has_cmd("nmcli")) {
    const std::string out = run_capture(
        "nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | grep '^yes:' | head -n 1");
    if (out.rfind("yes:", 0) == 0) {
      std::string ssid = out.substr(4);
      while (!ssid.empty() && (ssid.back() == '\n' || ssid.back() == '\r')) ssid.pop_back();
      if (!ssid.empty()) return "Connected: " + ssid;
    }
    return "Disconnected";
  }
  if (has_cmd("wpa_cli")) {
    const std::string out = run_capture("wpa_cli -i wlan0 status 2>/dev/null | grep '^ssid='");
    if (out.rfind("ssid=", 0) == 0) {
      std::string ssid = out.substr(5);
      while (!ssid.empty() && (ssid.back() == '\n' || ssid.back() == '\r')) ssid.pop_back();
      if (!ssid.empty()) return "Connected: " + ssid;
    }
  }
  return "Disconnected";
}

std::string get_local_ip_address() {
  std::string out = run_capture(
      "ip -4 -o addr show scope global 2>/dev/null | awk '{print $4}' | cut -d/ -f1 | head -n 1");
  while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == ' ')) {
    out.pop_back();
  }
  if (!out.empty()) return out;

  out = run_capture("hostname -I 2>/dev/null | awk '{print $1}'");
  while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == ' ')) {
    out.pop_back();
  }
  return out.empty() ? "Not connected" : out;
}

std::string get_mac_address() {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path net_dir("/sys/class/net");
  if (!fs::exists(net_dir, ec)) return "Unavailable";

  auto read_mac = [&](const fs::path& iface) -> std::string {
    std::ifstream in(iface / "address");
    std::string mac;
    if (in.is_open() && std::getline(in, mac)) {
      while (!mac.empty() && (mac.back() == '\n' || mac.back() == '\r')) mac.pop_back();
      if (!mac.empty() && mac != "00:00:00:00:00:00") return mac;
    }
    return {};
  };

  // Prefer wireless interfaces first (wlan0, wlp*, etc.)
  for (const auto& entry : fs::directory_iterator(net_dir, ec)) {
    const std::string name = entry.path().filename().string();
    if (name == "lo") continue;
    if (name.rfind("wl", 0) == 0) {
      const std::string mac = read_mac(entry.path());
      if (!mac.empty()) return mac;
    }
  }
  for (const auto& entry : fs::directory_iterator(net_dir, ec)) {
    const std::string name = entry.path().filename().string();
    if (name == "lo") continue;
    const std::string mac = read_mac(entry.path());
    if (!mac.empty()) return mac;
  }
  return "Unavailable";
}

std::vector<WifiNetwork> scan_wifi_networks() {
  std::vector<WifiNetwork> list;
  if (has_cmd("nmcli")) {
    const std::string out = run_capture(
        "nmcli -t -f IN-USE,SSID,SIGNAL,SECURITY dev wifi list --rescan auto 2>/dev/null");
    std::istringstream ss(out);
    std::string line;
    while (std::getline(ss, line)) {
      std::vector<std::string> parts;
      std::string cur;
      for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == ':') {
          cur.push_back(':');
          ++i;
        } else if (line[i] == ':') {
          parts.push_back(cur);
          cur.clear();
        } else {
          cur.push_back(line[i]);
        }
      }
      parts.push_back(cur);
      if (parts.size() < 4 || parts[1].empty()) continue;

      WifiNetwork w;
      w.connected = (parts[0] == "*");
      w.ssid = parts[1];
      try {
        w.signal = std::stoi(parts[2]);
      } catch (...) {
        w.signal = 0;
      }
      w.secured = !parts[3].empty() && parts[3] != "--";
      // Deduplicate by SSID
      auto it = std::find_if(list.begin(), list.end(),
                             [&](const WifiNetwork& x) { return x.ssid == w.ssid; });
      if (it == list.end()) {
        list.push_back(std::move(w));
      } else if (w.connected) {
        it->connected = true;
      }
    }
    return list;
  }

  if (has_cmd("wpa_cli")) {
    // Ensure wlan0 interface and wpa_supplicant daemon are up on embedded Linux (TG5050)
    run_quiet("rfkill unblock wifi >/dev/null 2>&1 || true");
    run_quiet("mkdir -p /var/run/wpa_supplicant >/dev/null 2>&1 || true");
    run_quiet("ifconfig wlan0 up >/dev/null 2>&1 || ip link set wlan0 up >/dev/null 2>&1");
    if (std::system("wpa_cli -i wlan0 ping >/dev/null 2>&1") != 0) {
      if (std::filesystem::exists("/etc/wpa_supplicant.conf")) {
        run_quiet(
            "wpa_supplicant -B -i wlan0 -c /etc/wpa_supplicant.conf >/dev/null 2>&1 || "
            "wpa_supplicant -B -D nl80211 -i wlan0 -c /etc/wpa_supplicant.conf >/dev/null 2>&1");
      } else {
        run_quiet(
            "printf 'ctrl_interface=/var/run/wpa_supplicant\\nupdate_config=1\\n' > "
            "/tmp/wpa_supplicant.conf && (wpa_supplicant -B -i wlan0 -c /tmp/wpa_supplicant.conf "
            ">/dev/null 2>&1 || wpa_supplicant -B -D nl80211 -i wlan0 -c "
            "/tmp/wpa_supplicant.conf >/dev/null 2>&1)");
      }
      run_quiet("sleep 1");
    }
    run_quiet("wpa_cli -i wlan0 scan >/dev/null 2>&1");
    run_quiet("sleep 2");
    const std::string out = run_capture("wpa_cli -i wlan0 scan_results 2>/dev/null | tail -n +2");
    std::istringstream ss(out);
    std::string line;
    while (std::getline(ss, line)) {
      std::istringstream ls(line);
      std::string bssid, freq, sig, flags, ssid;
      if (!(ls >> bssid >> freq >> sig >> flags)) continue;
      std::getline(ls, ssid);
      while (!ssid.empty() && (ssid[0] == '\t' || ssid[0] == ' ')) ssid.erase(ssid.begin());
      if (ssid.empty()) continue;
      WifiNetwork w;
      w.ssid = ssid;
      try {
        w.signal = std::clamp((std::stoi(sig) + 100) * 2, 0, 100);
      } catch (...) {
      }
      w.secured = (flags.find("WPA") != std::string::npos || flags.find("WEP") != std::string::npos);
      auto it = std::find_if(list.begin(), list.end(),
                             [&](const WifiNetwork& x) { return x.ssid == w.ssid; });
      if (it == list.end()) {
        list.push_back(std::move(w));
      }
    }
  }
  return list;
}

bool connect_wifi(const std::string& ssid, const std::string& password, std::string& out_msg) {
  if (ssid.empty()) {
    out_msg = "Empty SSID";
    return false;
  }
  if (has_cmd("nmcli")) {
    std::string cmd = "nmcli dev wifi connect " + shell_quote(ssid);
    if (!password.empty()) {
      cmd += " password " + shell_quote(password);
    }
    cmd += " 2>&1";
    int rc = 0;
    const std::string out = run_capture(cmd, &rc);
    if (rc == 0) {
      out_msg = "Connected: " + ssid;
      return true;
    }
    out_msg = out.empty() ? "Wi-Fi connection failed" : out.substr(0, 64);
    return false;
  }
  if (has_cmd("wpa_cli")) {
    const std::string id_str = run_capture("wpa_cli -i wlan0 add_network 2>/dev/null");
    int net_id = -1;
    try {
      net_id = std::stoi(id_str);
    } catch (...) {
      out_msg = "wpa_cli add_network failed";
      return false;
    }
    const std::string sid = std::to_string(net_id);
    run_quiet("wpa_cli -i wlan0 set_network " + sid + " ssid '\"" + ssid + "\"' >/dev/null 2>&1");
    if (!password.empty()) {
      run_quiet("wpa_cli -i wlan0 set_network " + sid + " psk '\"" + password + "\"' >/dev/null 2>&1");
    } else {
      run_quiet("wpa_cli -i wlan0 set_network " + sid + " key_mgmt NONE >/dev/null 2>&1");
    }
    run_quiet("wpa_cli -i wlan0 enable_network " + sid + " >/dev/null 2>&1");
    run_quiet("wpa_cli -i wlan0 select_network " + sid + " >/dev/null 2>&1");
    run_quiet("wpa_cli -i wlan0 save_config >/dev/null 2>&1");
    run_quiet("udhcpc -i wlan0 -n -q >/dev/null 2>&1 &");
    out_msg = "Connecting to " + ssid;
    return true;
  }
  out_msg = "No Wi-Fi backend (nmcli/wpa_cli)";
  return false;
}

bool set_bluetooth_power(bool on) {
  if (!has_cmd("bluetoothctl")) return false;
  const std::string cmd =
      std::string("bluetoothctl power ") + (on ? "on" : "off") + " >/dev/null 2>&1";
  return std::system(cmd.c_str()) == 0;
}

std::vector<BluetoothDevice> scan_bluetooth_devices() {
  std::vector<BluetoothDevice> list;
  if (!has_cmd("bluetoothctl")) return list;
  run_quiet("bluetoothctl --timeout 4 scan on >/dev/null 2>&1");
  const std::string out = run_capture("bluetoothctl devices 2>/dev/null");
  std::istringstream ss(out);
  std::string line;
  while (std::getline(ss, line)) {
    // Format: Device XX:XX:XX:XX:XX:XX Name
    if (line.rfind("Device ", 0) != 0 || line.size() < 25) continue;
    BluetoothDevice d;
    d.mac = line.substr(7, 17);
    d.name = line.substr(25);
    const std::string info = run_capture("bluetoothctl info " + shell_quote(d.mac) + " 2>/dev/null");
    d.paired = (info.find("Paired: yes") != std::string::npos);
    d.connected = (info.find("Connected: yes") != std::string::npos);
    list.push_back(std::move(d));
  }
  return list;
}

bool connect_bluetooth(const std::string& mac, std::string& out_msg) {
  if (!has_cmd("bluetoothctl")) {
    out_msg = "bluetoothctl not found";
    return false;
  }
  run_quiet("bluetoothctl pair " + shell_quote(mac) + " >/dev/null 2>&1");
  run_quiet("bluetoothctl trust " + shell_quote(mac) + " >/dev/null 2>&1");
  const int rc =
      std::system(("bluetoothctl connect " + shell_quote(mac) + " >/dev/null 2>&1").c_str());
  if (rc == 0) {
    out_msg = "Connected: " + mac;
    return true;
  }
  out_msg = "Bluetooth connect failed";
  return false;
}

UpdateInfo check_github_update(const std::string& repo_slug, const std::string& current_ver) {
  UpdateInfo info;
  info.current_version = current_ver;
  if (repo_slug.empty()) {
    info.error = "No update repository configured";
    return info;
  }

  const std::string url = "https://api.github.com/repos/" + repo_slug + "/releases/latest";
  int rc = 0;
  const std::string json = run_capture(
      "curl -fsSL --connect-timeout 5 -H 'User-Agent: PortalOS-Updater' " + shell_quote(url) +
          " 2>/dev/null",
      &rc);
  if (rc != 0 || json.empty()) {
    info.error = "Could not reach GitHub releases (offline or repo not pushed yet)";
    return info;
  }

  info.checked = true;
  info.latest_version = strip_v(extract_json_field(json, "tag_name"));
  info.download_url = extract_json_field(json, "browser_download_url");
  if (info.latest_version.empty()) {
    info.error = "No published release found";
    return info;
  }
  info.available = (info.latest_version != strip_v(current_ver));
  return info;
}

bool download_and_stage_update(const UpdateInfo& info,
                               const std::string& data_root,
                               std::string& out_msg) {
  if (!info.available || info.download_url.empty()) {
    out_msg = "No update package available";
    return false;
  }
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path upd_dir = fs::path(data_root) / "PortalOS" / "updates";
  fs::create_directories(upd_dir, ec);
  const fs::path pkg = upd_dir / ("portalos_" + info.latest_version + ".tar.gz");
  const std::string cmd = "curl -fsSL --connect-timeout 15 -o " + shell_quote(pkg.string()) + " " +
                          shell_quote(info.download_url) + " >/dev/null 2>&1";
  if (std::system(cmd.c_str()) != 0) {
    out_msg = "Update download failed";
    return false;
  }
  out_msg = "Update staged: " + info.latest_version;
  return true;
}

}  // namespace portal
