#pragma once

// PortalOS app packages: manifest (app.json), store catalog, install /
// uninstall, and the runtime contract (app_runner.sh) for apps and services.
// The format is specified in docs/APP_FORMAT.md.

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/json.hpp"

namespace portal {

constexpr int kAppManifestSchema = 1;
constexpr int kAppCatalogSchema = 1;

enum class AppType { App, Service };

// A text with per-language variants ({"en": "...", "de": "..."}) or a plain
// string (stored under "en").
struct LocalizedText {
  std::map<std::string, std::string> by_lang;
  // `lang` is a language code ("de"); falls back to "en", then any variant.
  std::string get(const std::string& lang) const;
  bool empty() const { return by_lang.empty(); }
};

struct AppManifest {
  int schema = kAppManifestSchema;
  std::string id;
  std::string version;
  LocalizedText name;
  LocalizedText description;
  std::string author;
  std::string license;
  std::string category;
  std::string homepage;
  std::string min_portalos;
  AppType type = AppType::App;
  std::vector<std::string> needs;  // e.g. "network"
  // Devices the app is made for (tg5040, tg5050, tg3040); empty = all.
  // The store hides entries for other devices.
  std::vector<std::string> devices;

  // type "app": script run in fullscreen while the XMB is unloaded.
  std::string launch = "launch.sh";

  // type "service": scripts that start (and return) / stop a background
  // service; `status` is optional (exit 0 = running). `info` is shown in the
  // XMB while it runs, "{ip}" is replaced by the device's IP address.
  std::string service_start;
  std::string service_stop;
  std::string service_status;
  std::string service_info;
};

// id: 2-48 chars, lower-case letters, digits and '-', starting with a letter
// or digit.
bool is_valid_app_id(const std::string& id);
// True if the zip can be listed and no entry is absolute or contains "..".
bool zip_entries_safe(const std::string& zip_path);

// Parses and validates a manifest. `err` names the first problem found.
bool parse_app_manifest(const JsonValue& v, AppManifest& out, std::string& err);
bool load_app_manifest_file(const std::string& path, AppManifest& out, std::string& err);

// True when this PortalOS version satisfies `min_portalos`.
bool app_is_compatible(const AppManifest& m);

// Device id of this build: "tg5040", "tg5050" or "tg3040".
const char* portal_device_id();
// True when `devices` is empty or names this device.
bool app_is_for_this_device(const AppManifest& m);

struct CatalogApp {
  AppManifest manifest;
  std::string download_url;
  std::string sha256;
  uint64_t size = 0;
  std::string icon_url;
  bool featured = false;  // offered in the setup wizard
  bool downloadable() const { return !download_url.empty() && sha256.size() == 64; }
};

// Parses a catalog. Invalid entries are skipped (listed in `warnings`).
bool parse_app_catalog(const std::string& json_text, std::vector<CatalogApp>& out,
                       std::string& err, std::vector<std::string>* warnings = nullptr);

// Locations on the SD card (data_root = /mnt/SDCARD).
struct AppPaths {
  std::string apps_dir;    // PortalOS/apps/<id>/        installed packages
  std::string data_dir;    // PortalOS/appdata/<id>/     kept across updates
  std::string logs_dir;    // PortalOS/logs/<id>.log
  std::string cache_dir;   // PortalOS/cache/apps/       downloads, catalog, icons
  std::string runner;      // PortalOS/app_runner.sh
  std::string autostart;   // PortalOS/apps/autostart.list
  std::string legacy_dir;  // Apps/                      stock / old NextUI apps
  static AppPaths for_root(const std::string& data_root);
};

enum class InstalledKind {
  Package,  // PortalOS app package with app.json
  Legacy,   // directory under /Apps with launch.sh (stock TrimUI or old .pak)
};

struct InstalledApp {
  InstalledKind kind = InstalledKind::Package;
  std::string id;
  std::string dir;
  std::string icon_path;  // empty: use the default icon
  AppManifest manifest;   // Package only
  // Legacy only: launch script and, for apps of the old NextUI store, the id
  // of the PortalOS package that replaces it.
  std::string legacy_launch;
  std::string legacy_name;
  std::string replaced_by;

  std::string display_name(const std::string& lang) const;
  bool is_service() const {
    return kind == InstalledKind::Package && manifest.type == AppType::Service;
  }
};

std::vector<InstalledApp> discover_installed_apps(const std::string& data_root);

// Call once at startup, before any install runs: finishes or rolls back an
// install that was cut off (power loss, XMB killed): restores apps/.old-<id>
// when apps/<id> is missing and removes leftover staging folders.
void recover_interrupted_installs(const std::string& data_root);

// Catalog: the cached online copy, else the bundled one.
std::vector<CatalogApp> load_app_catalog(const std::string& data_root,
                                         const std::string& assets_root);
// Downloads the online catalog into the cache (only replaced when it parses).
bool fetch_app_catalog(const std::string& url, const std::string& data_root, std::string& err);
// Downloads a catalog app's icon into the cache; returns its path or "".
std::string cached_icon_path(const CatalogApp& app, const std::string& data_root);
bool fetch_app_icon(const CatalogApp& app, const std::string& data_root);

// Installs a package zip. `expected_id` (if not empty) must match app.json.
// An existing install of the same id is replaced; its data dir is kept.
bool install_app_zip(const std::string& zip_path, const std::string& data_root,
                     const std::string& expected_id, std::string& err);
// Downloads (curl, any URL scheme curl supports), verifies SHA-256, installs.
bool install_catalog_app(const CatalogApp& app, const std::string& data_root, std::string& err);
bool uninstall_app(const std::string& id, const std::string& data_root, bool remove_data,
                   std::string& err);

// Runtime. `lang` is a language code passed to the app as PORTAL_LANG.
// Command line that runs `script` of the app in `app_dir` through the runner
// (mode "run", "start", "stop" or "status"; status script "-" = check the
// flag the runner set on start).
std::string app_runner_command(const std::string& data_root, const std::string& mode,
                               const std::string& app_dir, const std::string& script,
                               const std::string& lang);
bool service_start(const InstalledApp& app, const std::string& data_root, const std::string& lang,
                   std::string& err);
bool service_stop(const InstalledApp& app, const std::string& data_root, const std::string& lang);
bool service_running(const InstalledApp& app, const std::string& data_root);
// Text shown in My Apps while a service runs, with {ip} replaced. A service
// can write its own line (address, user, generated password) to
// $PORTAL_DATA_DIR/service-info.txt when it starts; that line wins over the
// manifest's service.info. Pass data_root to look for it.
std::string service_info_text(const InstalledApp& app, const std::string& ip,
                              const std::string& data_root = "");

std::set<std::string> load_autostart(const std::string& data_root);
bool set_autostart(const InstalledApp& app, const std::string& data_root, bool enabled);

// Request file read by runportal.sh after portal-xmb exits with
// kAppLaunchExitCode: line 1 app dir, line 2 script, line 3 language code.
constexpr int kAppLaunchExitCode = 43;
constexpr const char* kAppLaunchRequest = "/tmp/portal_launch_app";
bool write_app_launch_request(const std::string& app_dir, const std::string& script,
                              const std::string& lang);

void app_log(const std::string& data_root, const std::string& line);

}  // namespace portal
