#pragma once

#include <string>
#include <vector>

namespace portal {

constexpr const char* kPortalOsVersion = "0.50.0";

struct WifiNetwork {
  std::string ssid;
  int signal = 0;
  bool secured = true;
  bool connected = false;
};

struct BluetoothDevice {
  std::string mac;
  std::string name;
  bool paired = false;
  bool connected = false;
};

struct UpdateInfo {
  bool checked = false;
  bool available = false;
  std::string current_version = kPortalOsVersion;
  std::string latest_version;
  std::string asset_name;
  std::string download_url;
  std::string sha256_url;
  long long asset_size = 0;  // bytes of the OTA package, 0 if unknown
  std::string notes;
  std::string error;
};

bool is_newer_version(const std::string& candidate, const std::string& current);
std::string select_ota_asset_url(const std::string& release_json,
                                 std::string* out_asset_name = nullptr,
                                 std::string* out_sha256_url = nullptr);

std::string get_wifi_status_text();
std::string get_local_ip_address();
std::string get_mac_address();
std::vector<WifiNetwork> scan_wifi_networks();
bool connect_wifi(const std::string& ssid, const std::string& password, std::string& out_msg);

bool set_bluetooth_power(bool on);
std::vector<BluetoothDevice> scan_bluetooth_devices();
bool connect_bluetooth(const std::string& mac, std::string& out_msg);

UpdateInfo check_github_update(const std::string& repo_slug,
                               const std::string& current_ver = kPortalOsVersion);
bool download_and_stage_update(const UpdateInfo& info,
                               const std::string& data_root,
                               std::string& out_msg);
// Partial download written by download_and_stage_update; its size is the
// download progress.
std::string ota_partial_download_path(const std::string& data_root);

}  // namespace portal
