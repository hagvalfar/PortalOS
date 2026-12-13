#pragma once

#include <string>
#include <vector>

namespace portal {

struct AppEntry {
  std::string id;
  std::string name;
  std::string author;
  std::string version;
  std::string category;
  std::string description;
  std::string url;
  std::string exec;
  std::string launch_path;
  bool installed = false;
};

std::vector<AppEntry> parse_app_catalog_json(const std::string& catalog_path);

// Discovers installed apps under <data_root>/Apps/ (each with launch.sh or PortMaster.sh).
std::vector<AppEntry> discover_installed_apps(const std::string& data_root);

// Loads App Store catalog from <assets_root>/app_store/catalog.json (or remote URL),
// marking locally installed apps.
std::vector<AppEntry> load_app_store_catalog(const std::string& data_root,
                                             const std::string& assets_root,
                                             const std::string& remote_url,
                                             bool fetch_remote);

// Downloads & extracts a remote .zip app (e.g. PortMaster) into <data_root>/Apps/,
// or creates a local launcher stub if url is empty.
bool install_app_from_catalog(const AppEntry& app, const std::string& data_root);

}  // namespace portal
