#include "core/network.hpp"
#include "core/hardware.hpp"
#include "core/json.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ctime>
#include <iterator>
#include <sstream>
#include <thread>

#include <sys/wait.h>

namespace portal {
namespace {

// Update diagnostics: appended to PortalOS/ota.log on the SD card, so a
// failure can be read over USB file transfer.
const char* const kOtaLog = "/mnt/SDCARD/PortalOS/ota.log";
const char* const kCurlErr = "/tmp/portal_ota_curl.err";

void ota_log(const std::string& line) {
  std::error_code ec;
  if (!std::filesystem::is_directory("/mnt/SDCARD/PortalOS", ec)) return;
  std::ofstream f(kOtaLog, std::ios::app);
  if (!f.is_open()) return;
  char stamp[32] = {};
  const std::time_t now = std::time(nullptr);
  std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
  f << stamp << "  " << line << "\n";
}

std::string read_curl_err() {
  std::ifstream f(kCurlErr);
  std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  while (!all.empty() && (all.back() == '\n' || all.back() == '\r')) all.pop_back();
  return all;
}

int exit_code_of(int status) { return (status >= 0 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1; }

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

std::string wpa_cli_prefix() {
  static const char* const kSockDirs[] = {
      "/var/run/wpa_supplicant",
      "/etc/wifi/sockets",
      "/run/wpa_supplicant",
      "/tmp/wpa_supplicant",
  };
  for (const char* dir : kSockDirs) {
    if (path_exists(std::string(dir) + "/wlan0")) {
      return std::string("wpa_cli -p ") + dir + " -i wlan0";
    }
  }
  return "wpa_cli -p /var/run/wpa_supplicant -i wlan0";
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
    // "Connected" only once associated (COMPLETED) and with an address; an
    // ssid= line alone also shows up while still associating.
    const std::string st = run_capture(wpa_cli_prefix() + " status 2>/dev/null");
    std::string ssid, state, ip;
    std::istringstream ls(st);
    std::string line;
    while (std::getline(ls, line)) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
      if (line.rfind("ssid=", 0) == 0) ssid = line.substr(5);
      else if (line.rfind("wpa_state=", 0) == 0) state = line.substr(10);
      else if (line.rfind("ip_address=", 0) == 0) ip = line.substr(11);
    }
    if (!ssid.empty() && state == "COMPLETED") {
      return ip.empty() ? "Joined: " + ssid + " (no IP)" : "Connected: " + ssid;
    }
    if (!ssid.empty() && !state.empty()) return "Connecting: " + ssid;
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
  for (fs::directory_iterator it_entry(net_dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
    const auto& entry = *it_entry;
    const std::string name = entry.path().filename().string();
    if (name == "lo") continue;
    if (name.rfind("wl", 0) == 0) {
      const std::string mac = read_mac(entry.path());
      if (!mac.empty()) return mac;
    }
  }
  for (fs::directory_iterator it_entry(net_dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
    const auto& entry = *it_entry;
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
    // Ensure wlan0 interface and wpa_supplicant daemon are up on embedded Linux (TG5050/TG5040)
    run_quiet("rfkill unblock wifi >/dev/null 2>&1 || true");
    run_quiet("for rf in /sys/class/rfkill/rfkill*; do "
              "[ -f \"$rf/type\" ] && [ \"$(cat \"$rf/type\" 2>/dev/null)\" = wlan ] && "
              "echo 1 > \"$rf/state\" 2>/dev/null || true; done");
    run_quiet("mkdir -p /var/run/wpa_supplicant >/dev/null 2>&1 || true");
    run_quiet("ifconfig wlan0 up >/dev/null 2>&1 || ip link set wlan0 up >/dev/null 2>&1");
    std::string wpa = wpa_cli_prefix();
    if (std::system((wpa + " ping >/dev/null 2>&1").c_str()) != 0) {
      std::string conf;
      if (path_exists("/mnt/UDISK/portal_wpa.conf")) {
        conf = "/mnt/UDISK/portal_wpa.conf";
      } else if (path_exists("/etc/wpa_supplicant.conf")) {
        conf = "/etc/wpa_supplicant.conf";
      } else if (path_exists("/etc/wifi/wpa_supplicant.conf")) {
        conf = "/etc/wifi/wpa_supplicant.conf";
      } else {
        conf = "/tmp/wpa_supplicant.conf";
        run_quiet("printf 'ctrl_interface=/var/run/wpa_supplicant\\ndisable_scan_offload=1\\nupdate_config=1\\n' > /tmp/wpa_supplicant.conf");
      }
      const std::string qc = shell_quote(conf);
      run_quiet("wpa_supplicant -B -D nl80211 -i wlan0 -c " + qc + " >/dev/null 2>&1 || "
                "wpa_supplicant -B -D wext -i wlan0 -c " + qc + " >/dev/null 2>&1 || "
                "wpa_supplicant -B -i wlan0 -c " + qc + " >/dev/null 2>&1");
      run_quiet("sleep 1");
      wpa = wpa_cli_prefix();
    }
    std::string current_ssid;
    {
      const std::string st = run_capture(wpa + " status 2>/dev/null | grep '^ssid='");
      if (st.rfind("ssid=", 0) == 0) {
        current_ssid = st.substr(5);
        while (!current_ssid.empty() && (current_ssid.back() == '\n' || current_ssid.back() == '\r')) {
          current_ssid.pop_back();
        }
      }
    }
    const std::string scan_out = run_capture(wpa + " scan 2>&1");
    run_quiet("sleep 2");
    std::string out = run_capture(wpa + " scan_results 2>/dev/null | tail -n +2");
    if (out.empty()) {
      run_quiet("sleep 1");
      out = run_capture(wpa + " scan_results 2>/dev/null | tail -n +2");
    }
    std::fprintf(stderr, "[PortalOS WiFi] scan (%s): scan='%s' results_bytes=%zu\n",
                 wpa.c_str(),
                 scan_out.empty() ? "" : scan_out.substr(0, scan_out.find('\n')).c_str(),
                 out.size());
    {
      // Log the networks themselves (freq / flags show 5 GHz or WPA3-only
      // networks), but only when the list changed, to keep the log short.
      static std::string last_logged;
      if (out != last_logged) {
        last_logged = out;
        std::istringstream rows(out);
        std::string row;
        while (std::getline(rows, row)) {
          if (!row.empty()) std::fprintf(stderr, "[PortalOS WiFi]   ap: %s\n", row.c_str());
        }
      }
    }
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
      w.connected = (!current_ssid.empty() && ssid == current_ssid);
      try {
        w.signal = std::clamp((std::stoi(sig) + 100) * 2, 0, 100);
      } catch (...) {
      }
      w.secured = (flags.find("WPA") != std::string::npos || flags.find("WEP") != std::string::npos);
      auto it = std::find_if(list.begin(), list.end(),
                             [&](const WifiNetwork& x) { return x.ssid == w.ssid; });
      if (it == list.end()) {
        list.push_back(std::move(w));
      } else if (w.connected) {
        it->connected = true;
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
    const std::string wpa = wpa_cli_prefix();
    // Drop earlier entries for this SSID (wrong passwords would otherwise
    // pile up in wpa_supplicant.conf and be retried forever).
    {
      std::istringstream ls(run_capture(wpa + " list_networks 2>/dev/null | tail -n +2"));
      std::string line;
      while (std::getline(ls, line)) {
        const auto t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        const auto t2 = line.find('\t', t1 + 1);
        const std::string name = line.substr(t1 + 1, t2 == std::string::npos ? std::string::npos : t2 - t1 - 1);
        const std::string id = line.substr(0, t1);
        if (name == ssid && !id.empty() &&
            id.find_first_not_of("0123456789") == std::string::npos) {
          run_quiet(wpa + " remove_network " + id + " >/dev/null 2>&1");
        }
      }
    }
    const std::string id_str = run_capture(wpa + " add_network 2>/dev/null");
    int net_id = -1;
    try {
      net_id = std::stoi(id_str);
    } catch (...) {
      out_msg = "wpa_cli add_network failed";
      return false;
    }
    const std::string sid = std::to_string(net_id);
    // The SSID goes in as hex, so quotes, apostrophes or shell characters in a
    // network name can neither break the command nor run anything.
    static const char* kHex = "0123456789abcdef";
    std::string ssid_hex;
    for (unsigned char c : ssid) {
      ssid_hex += kHex[c >> 4];
      ssid_hex += kHex[c & 15];
    }
    const std::string r_ssid = run_capture(wpa + " set_network " + sid + " ssid " + ssid_hex + " 2>&1");
    if (r_ssid.find("OK") == std::string::npos) {
      run_quiet(wpa + " set_network " + sid + " ssid " + shell_quote("\"" + ssid + "\"") + " >/dev/null 2>&1");
    }
    run_quiet(wpa + " set_network " + sid + " scan_ssid 1 >/dev/null 2>&1");
    run_quiet(wpa + " set_network " + sid + " ieee80211w 0 >/dev/null 2>&1");
    std::string r_psk;
    if (!password.empty()) {
      run_quiet(wpa + " set_network " + sid + " key_mgmt WPA-PSK >/dev/null 2>&1");
      r_psk = run_capture(wpa + " set_network " + sid + " psk " + shell_quote("\"" + password + "\"") + " 2>&1");
    } else {
      r_psk = run_capture(wpa + " set_network " + sid + " key_mgmt NONE 2>&1");
    }
    // Release the lease of the previous network first: its address stayed on
    // wlan0 while associating elsewhere and looked like a working connection.
    run_quiet("pidof udhcpc >/dev/null 2>&1 && killall -USR2 udhcpc >/dev/null 2>&1; "
              "ip -4 addr flush dev wlan0 >/dev/null 2>&1; true");
    const std::string r_en = run_capture(wpa + " enable_network " + sid + " 2>&1");
    const std::string r_sel = run_capture(wpa + " select_network " + sid + " 2>&1");
    run_quiet(wpa + " reconnect >/dev/null 2>&1");
    run_quiet(wpa + " reassociate >/dev/null 2>&1");
    run_quiet(wpa + " save_config >/dev/null 2>&1");
    // Wi-Fi power save breaks association on the TG5040's XR829 and every
    // (re)start turns it back on.
    run_quiet("iw dev wlan0 set power_save off >/dev/null 2>&1 || iwconfig wlan0 power off >/dev/null 2>&1; true");

    auto trim = [](std::string s) {
      while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
      return s;
    };
    auto wpa_state = [&]() {
      return trim(run_capture(wpa + " status 2>/dev/null | sed -n 's/^wpa_state=//p'"));
    };
    auto wlan_ip = [&]() {
      return trim(run_capture("ip -4 -o addr show wlan0 2>/dev/null | awk '{print $4}' | head -n 1"));
    };

    // Association (4-way handshake) first: up to 20 s.
    std::string state;
    for (int i = 0; i < 40; ++i) {
      state = wpa_state();
      if (state == "COMPLETED") break;
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    std::string ip;
    if (state == "COMPLETED") {
      // Associated: renew the background udhcpc (runportal.sh starts it with
      // PortalOS's own script), or start one. Then wait up to 15 s for a lease.
      run_quiet("if pidof udhcpc >/dev/null 2>&1; then killall -USR1 udhcpc; else "
                "s=''; for p in /tmp/portal_udhcpc.sh /usr/share/udhcpc/default.script /etc/udhcpc.script "
                "/etc/wifi/udhcpc_wlan0; do [ -x \"$p\" ] && { s=\"-s $p\"; break; }; done; "
                "(cd /tmp && udhcpc -i wlan0 $s -b -t 5 -T 3 -A 10 -p /var/run/udhcpc.wlan0.pid "
                "</dev/null >/dev/null 2>&1 &); fi");
      for (int i = 0; i < 30; ++i) {
        ip = wlan_ip();
        if (!ip.empty()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
      }
    }

    const std::string route = trim(run_capture("ip route 2>/dev/null | grep '^default' | head -n 1"));
    const std::string dns =
        trim(run_capture("grep '^nameserver' /etc/resolv.conf 2>/dev/null | awk '{print $2}' | tr '\\n' ' '"));
    std::string ping_gw = "-";
    std::string ping_inet = "-";
    std::string resolve = "-";
    if (!ip.empty()) {
      ping_gw = route.empty() ? "no-route"
                : (std::system(("ping -c 1 -W 2 $(ip route | awk '/^default/{print $3; exit}') "
                                ">/dev/null 2>&1")) == 0 ? "ok" : "fail");
      ping_inet = std::system("ping -c 1 -W 2 1.1.1.1 >/dev/null 2>&1") == 0 ? "ok" : "fail";
      resolve = std::system("nslookup github.com >/dev/null 2>&1") == 0 ? "ok" : "fail";
    }
    auto first_line = [](const std::string& s) {
      const auto p = s.find_first_of("\r\n");
      return p == std::string::npos ? s : s.substr(0, p);
    };
    std::fprintf(stderr,
                 "[PortalOS WiFi] connect '%s' id=%s ssid=%s psk=%s en=%s sel=%s | wpa_state=%s ip=%s "
                 "route='%s' dns='%s' | ping gw=%s 1.1.1.1=%s | dns github.com=%s\n",
                 ssid.c_str(), sid.c_str(), first_line(r_ssid).c_str(), first_line(r_psk).c_str(),
                 first_line(r_en).c_str(), first_line(r_sel).c_str(), state.c_str(), ip.c_str(),
                 route.c_str(), dns.c_str(), ping_gw.c_str(), ping_inet.c_str(), resolve.c_str());

    if (state != "COMPLETED") {
      // Why not associated? The scan row (freq, flags) and the network's
      // list_networks flags ([TEMP-DISABLED] = authentication failed, usually
      // the password) tell the cases apart.
      std::string ap_row;
      {
        std::istringstream rows(run_capture(wpa + " scan_results 2>/dev/null | tail -n +2"));
        std::string row;
        while (std::getline(rows, row)) {
          while (!row.empty() && (row.back() == '\r' || row.back() == ' ')) row.pop_back();
          const auto tab = row.rfind('\t');
          if (tab != std::string::npos && row.substr(tab + 1) == ssid) {
            ap_row = row;
            break;
          }
        }
      }
      std::string net_row;
      {
        std::istringstream rows(run_capture(wpa + " list_networks 2>/dev/null | tail -n +2"));
        std::string row;
        while (std::getline(rows, row)) {
          if (row.rfind(sid + "\t", 0) == 0) {
            net_row = row;
            break;
          }
        }
      }
      const std::string st_full = run_capture(wpa + " status 2>/dev/null | tr '\\n' ' '");
      std::fprintf(stderr, "[PortalOS WiFi] not associated | ap: '%s' | net: '%s' | status: %s\n",
                   ap_row.c_str(), net_row.c_str(), st_full.c_str());
      const bool has_psk = ap_row.find("PSK") != std::string::npos;
      const bool has_sae = ap_row.find("SAE") != std::string::npos;
      if (ap_row.empty()) {
        out_msg = ssid + " not found (5 GHz or out of range?)";
      } else if (has_sae && !has_psk) {
        out_msg = ssid + " is WPA3-only: set the hotspot to WPA2";
      } else if (net_row.find("TEMP-DISABLED") != std::string::npos) {
        out_msg = ssid + ": wrong password?";
      } else {
        out_msg = "Could not join " + ssid + " (password / WPA2 / 2.4 GHz?)";
      }
      run_quiet("pidof udhcpc >/dev/null 2>&1 && killall -USR1 udhcpc >/dev/null 2>&1; true");
      return false;
    }
    if (ip.empty()) {
      out_msg = "Joined " + ssid + ", but no IP address (DHCP)";
      return false;
    }
    if (resolve == "ok") {
      out_msg = "Connected: " + ssid + " (" + ip + ")";
    } else if (ping_inet == "ok") {
      out_msg = "Connected: " + ssid + ", but DNS fails";
    } else {
      out_msg = "Connected: " + ssid + " (" + ip + "), no internet";
    }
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

bool is_newer_version(const std::string& candidate, const std::string& current) {
  auto parse = [](std::string s) {
    s = strip_v(s);
    // Drop any pre-release suffix like "-rc1"
    const auto dash = s.find('-');
    if (dash != std::string::npos) s.resize(dash);
    // Four parts: app packages add a revision to the upstream version
    // (e.g. 5.4.1.0 -> 5.4.1.1), like tools/portalapp.py compares them.
    std::array<int, 4> v = {0, 0, 0, 0};
    std::istringstream ss(s);
    std::string part;
    for (int i = 0; i < 4 && std::getline(ss, part, '.'); ++i) {
      try {
        v[i] = std::stoi(part);
      } catch (...) {
        v[i] = 0;
      }
    }
    return v;
  };
  const auto a = parse(candidate);
  const auto b = parse(current);
  for (int i = 0; i < 4; ++i) {
    if (a[i] != b[i]) return a[i] > b[i];
  }
  return false;
}

std::string select_ota_asset_url(const std::string& release_json,
                                 std::string* out_asset_name,
                                 std::string* out_sha256_url) {
  const std::string marker = "\"browser_download_url\"";
  std::string best_url;
  std::string best_name;
  std::string sha_url;
  int best_score = -1;

  std::size_t pos = 0;
  while ((pos = release_json.find(marker, pos)) != std::string::npos) {
    pos = release_json.find(':', pos + marker.size());
    if (pos == std::string::npos) break;
    pos = release_json.find('"', pos + 1);
    if (pos == std::string::npos) break;
    const std::size_t end = release_json.find('"', pos + 1);
    if (end == std::string::npos) break;
    const std::string url = release_json.substr(pos + 1, end - pos - 1);
    pos = end + 1;

    const auto slash = url.rfind('/');
    const std::string fname = (slash == std::string::npos) ? url : url.substr(slash + 1);

#ifdef PORTAL_TARGET_RG40XXV
    constexpr const char* kExactOta = "PortalOS-RG40XXV-OTA.tar.gz";
    constexpr const char* kExactSha = "PortalOS-RG40XXV-OTA.tar.gz.sha256";
    constexpr const char* kTargetTag = "RG40XXV";
    constexpr const char* kOtherTag1 = "TG5050";
    constexpr const char* kOtherTag2 = "TG5040";
#elif defined(PORTAL_TARGET_TG3040)
    constexpr const char* kExactOta = "PortalOS-TG3040-OTA.tar.gz";
    constexpr const char* kExactSha = "PortalOS-TG3040-OTA.tar.gz.sha256";
    constexpr const char* kTargetTag = "TG3040";
    constexpr const char* kOtherTag1 = "TG5050";
    constexpr const char* kOtherTag2 = "TG5040";
#elif defined(PORTAL_TARGET_TG5040)
    constexpr const char* kExactOta = "PortalOS-TG5040-OTA.tar.gz";
    constexpr const char* kExactSha = "PortalOS-TG5040-OTA.tar.gz.sha256";
    constexpr const char* kTargetTag = "TG5040";
    constexpr const char* kOtherTag1 = "TG5050";
    constexpr const char* kOtherTag2 = "TG3040";
#else
    constexpr const char* kExactOta = "PortalOS-TG5050-OTA.tar.gz";
    constexpr const char* kExactSha = "PortalOS-TG5050-OTA.tar.gz.sha256";
    constexpr const char* kTargetTag = "TG5050";
    constexpr const char* kOtherTag1 = "TG5040";
    constexpr const char* kOtherTag2 = "TG3040";
#endif
    const bool is_other = (fname.find(kOtherTag1) != std::string::npos ||
                           fname.find(kOtherTag2) != std::string::npos);
    if (fname == kExactSha ||
        (!is_other &&
         fname.find("OTA") != std::string::npos && fname.size() > 7 &&
         fname.compare(fname.size() - 7, 7, ".sha256") == 0)) {
      sha_url = url;
      continue;
    }

    if (is_other) continue;

    int score = -1;
    if (fname == kExactOta) {
      score = 100;
    } else if (fname.find(kTargetTag) != std::string::npos &&
               fname.find("OTA") != std::string::npos &&
               fname.size() > 7 &&
               fname.compare(fname.size() - 7, 7, ".tar.gz") == 0) {
      score = 90;
    } else if (fname.find("OTA") != std::string::npos &&
               fname.size() > 7 &&
               fname.compare(fname.size() - 7, 7, ".tar.gz") == 0) {
      score = 70;
    } else if (fname.size() > 7 &&
               fname.compare(fname.size() - 7, 7, ".tar.gz") == 0) {
      score = 50;
    }

    if (score > best_score) {
      best_score = score;
      best_url = url;
      best_name = fname;
    }
  }

  if (out_asset_name) *out_asset_name = best_name;
  if (out_sha256_url) *out_sha256_url = sha_url;
  return best_url;
}

namespace {
// Turns a failed curl run (pclose status) into a message that says what
// actually went wrong instead of a generic "not reachable".
std::string describe_curl_failure(int status, long http_code) {
  const int code = (status >= 0 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
  switch (code) {
    case 6: return "No internet: GitHub could not be resolved (check Wi-Fi)";
    case 7:
    case 28: return "GitHub did not respond (check Wi-Fi / internet access)";
    case 35:
    case 51:
    case 53:
    case 58:
    case 60:
    case 77:
    case 83: return "Secure connection failed (CA certificates missing or clock wrong)";
    case 22:
      if (http_code == 404) return "Update repository or release not found (404)";
      if (http_code == 403) return "GitHub rate limit reached, try again later (403)";
      return "GitHub returned HTTP " + std::to_string(http_code);
    case 127: return "curl is not available on this system";
    default: return "Could not reach GitHub releases (curl error " + std::to_string(code) + ")";
  }
}
}  // namespace

UpdateInfo check_github_update(const std::string& repo_slug, const std::string& current_ver) {
  UpdateInfo info;
  info.current_version = current_ver;
  if (repo_slug.empty()) {
    info.error = "No update repository configured";
    return info;
  }

  const std::string url = "https://api.github.com/repos/" + repo_slug + "/releases/latest";
  int rc = 0;
  // -w appends the HTTP status on its own line after the body.
  std::string json = run_capture(
      "curl -fsSL --connect-timeout 6 --max-time 15 -H 'User-Agent: PortalOS-Updater' "
      "-H 'Accept: application/vnd.github+json' -w '\\n%{http_code}' " +
          shell_quote(url) + " 2>" + kCurlErr,
      &rc);
  long http_code = 0;
  const auto nl = json.find_last_of('\n');
  if (nl != std::string::npos) {
    http_code = std::strtol(json.c_str() + nl + 1, nullptr, 10);
    json.erase(nl);
  } else {
    http_code = std::strtol(json.c_str(), nullptr, 10);
    json.clear();
  }
  const char* ca = std::getenv("CURL_CA_BUNDLE");
  ota_log("check " + url + ": curl exit " + std::to_string(exit_code_of(rc)) + ", HTTP " +
          std::to_string(http_code) + ", " + std::to_string(json.size()) + " bytes, CA bundle " +
          (ca ? ca : "(unset)"));
  if (rc != 0 || json.empty()) {
    info.error = describe_curl_failure(rc, http_code);
    ota_log("  curl: " + read_curl_err());
    ota_log("  -> " + info.error);
    return info;
  }

  info.checked = true;
  info.latest_version = strip_v(extract_json_field(json, "tag_name"));
  info.download_url = select_ota_asset_url(json, &info.asset_name, &info.sha256_url);
  {
    JsonValue release;
    if (!info.download_url.empty() && JsonValue::parse(json, release)) {
      for (const auto& asset : release["assets"].items()) {
        if (asset["browser_download_url"].string_or("") == info.download_url) {
          info.asset_size = static_cast<long long>(asset["size"].as_number(0.0));
          break;
        }
      }
    }
  }
  if (info.latest_version.empty()) {
    info.error = "No published release found";
    return info;
  }
  info.available = is_newer_version(info.latest_version, current_ver);
  ota_log("  latest v" + info.latest_version + ", installed v" + current_ver + ", package " +
          (info.asset_name.empty() ? "(none)" : info.asset_name) +
          (info.available ? " -> update available" : " -> up to date"));
  if (info.available && info.download_url.empty()) {
    info.error = "Release v" + info.latest_version + " has no OTA .tar.gz package";
  }
  return info;
}

std::string ota_partial_download_path(const std::string& data_root) {
  return data_root + "/PortalOS/updates/pending_ota.tar.gz.tmp";
}

bool download_and_stage_update(const UpdateInfo& info,
                               const std::string& data_root,
                               std::string& out_msg) {
  if (!info.available || info.download_url.empty()) {
    out_msg = info.error.empty() ? "No OTA update package available" : info.error;
    return false;
  }
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path upd_dir = fs::path(data_root) / "PortalOS" / "updates";
  fs::create_directories(upd_dir, ec);
  const fs::path tmp_pkg = ota_partial_download_path(data_root);
  const fs::path final_pkg = upd_dir / "pending_ota.tar.gz";
  fs::remove(tmp_pkg, ec);

  const std::string dl_cmd =
      // No fixed total time: slow Wi-Fi may need several minutes. A stalled
      // transfer (under 2 KB/s for 45 s) still fails.
      "curl -fsSL --connect-timeout 15 --speed-limit 2048 --speed-time 45 --max-time 3600 "
      "-H 'User-Agent: PortalOS-Updater' -o " +
      shell_quote(tmp_pkg.string()) + " " + shell_quote(info.download_url) + " >/dev/null 2>" +
      kCurlErr;
  ota_log("download " + info.download_url);
  const int dl_rc = std::system(dl_cmd.c_str());
  const auto dl_size = fs::exists(tmp_pkg, ec) ? fs::file_size(tmp_pkg, ec) : 0;
  ota_log("  curl exit " + std::to_string(exit_code_of(dl_rc)) + ", " + std::to_string(dl_size) + " bytes");
  if (dl_rc != 0 || dl_size < 1024) {
    ota_log("  curl: " + read_curl_err());
    fs::remove(tmp_pkg, ec);
    out_msg = "OTA download failed";
    return false;
  }

  // Optional SHA-256 verification when a .sha256 sidecar asset is present in the release
  if (!info.sha256_url.empty() && has_cmd("sha256sum")) {
    const fs::path sha_file = upd_dir / "pending_ota.sha256";
    const std::string sha_cmd =
        "curl -fsSL --connect-timeout 10 --max-time 30 -H 'User-Agent: PortalOS-Updater' -o " +
        shell_quote(sha_file.string()) + " " + shell_quote(info.sha256_url) + " >/dev/null 2>&1";
    if (std::system(sha_cmd.c_str()) == 0 && fs::exists(sha_file, ec)) {
      std::ifstream sf(sha_file);
      std::string expected;
      sf >> expected;
      const std::string actual_line =
          run_capture("sha256sum " + shell_quote(tmp_pkg.string()) + " 2>/dev/null");
      std::istringstream as(actual_line);
      std::string actual;
      as >> actual;
      fs::remove(sha_file, ec);
      if (expected.size() == 64 && !actual.empty() && expected != actual) {
        fs::remove(tmp_pkg, ec);
        out_msg = "OTA checksum mismatch (corrupted download)";
    ota_log("  -> OTA checksum mismatch (corrupted download)");
        return false;
      }
    }
  }

  // Verify tar.gz archive integrity and confirm it contains the PortalOS binary.
  // The stock busybox tar has no -z option, so decompress with gzip and pipe.
  const std::string q = shell_quote(tmp_pkg.string());
  const std::string verify_cmd = "gzip -t " + q + " 2>" + kCurlErr + " && gzip -dc " + q +
                                 " 2>/dev/null | tar -tf - 2>/dev/null | grep -q 'PortalOS/bin/portal-xmb'";
  if (std::system(verify_cmd.c_str()) != 0) {
    ota_log("  gzip: " + read_curl_err());
    fs::remove(tmp_pkg, ec);
    out_msg = "Invalid OTA package archive";
    ota_log("  -> Invalid OTA package archive (gzip test or listing failed, or no PortalOS/bin/portal-xmb)");
    return false;
  }

  // Verify target device ID if PortalOS/ota_device.txt is present in the archive,
  // so a TG5040 never installs a TG5050 package and vice versa.
#ifdef PORTAL_TARGET_RG40XXV
  const std::string expected_dev = "rg40xxv";
#elif defined(PORTAL_TARGET_TG3040)
  const std::string expected_dev = "tg3040";
#elif defined(PORTAL_TARGET_TG5040)
  const std::string expected_dev = "tg5040";
#else
  const std::string expected_dev = "tg5050";
#endif
  const std::string pkg_dev_raw =
      run_capture("gzip -dc " + q + " 2>/dev/null | tar -xOf - PortalOS/ota_device.txt 2>/dev/null");
  std::string pkg_dev;
  for (char c : pkg_dev_raw) {
    if (c != '\r' && c != '\n' && c != ' ' && c != '\t') pkg_dev.push_back(c);
  }
  if (!pkg_dev.empty() && pkg_dev != expected_dev) {
    fs::remove(tmp_pkg, ec);
    out_msg = "Wrong device OTA package (expected " + expected_dev + ", got " + pkg_dev + ")";
    ota_log("  -> " + out_msg);
    return false;
  }

  fs::rename(tmp_pkg, final_pkg, ec);
  if (ec) {
    fs::remove(tmp_pkg, ec);
    out_msg = "Failed to stage OTA package";
    ota_log("  -> Failed to stage OTA package");
    return false;
  }

  std::ofstream vf(upd_dir / "pending_version.txt", std::ios::trunc);
  if (vf.is_open()) vf << info.latest_version << "\n";

  out_msg = "OTA v" + info.latest_version + " staged — applying...";
  ota_log("  staged " + final_pkg.string());
  return true;
}

}  // namespace portal
