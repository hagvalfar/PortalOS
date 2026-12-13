#pragma once

#include <array>
#include <string>
#include <vector>

namespace portal {

struct RgbColor {
  float r = 0.1f;
  float g = 0.3f;
  float b = 0.6f;
};

struct ThemeSpec {
  std::string id = "default";
  std::string name = "PortalOS Classic";
  std::string author = "PortalOS Team";
  std::string version = "1.0.0";
  std::string description;
  std::string url;
  bool installed = false;
  bool use_monthly_colors = true;
  float wave_speed = 1.0f;
  float wave_amplitude = 1.0f;
  RgbColor wave_primary{0.07f, 0.30f, 0.60f};
  RgbColor wave_secondary{0.29f, 0.66f, 1.0f};
  RgbColor accent_color{0.47f, 0.82f, 1.0f};
  RgbColor text_color{0.96f, 0.97f, 1.0f};
  std::array<RgbColor, 12> monthly_colors{};
  std::string base_dir;
};

ThemeSpec make_default_theme();

bool parse_theme_json_file(const std::string& json_path, ThemeSpec& out);
std::vector<ThemeSpec> parse_catalog_json_file(const std::string& catalog_path);

// Scans <data_root>/Themes and <assets_root>/themes for installed themes.
std::vector<ThemeSpec> discover_installed_themes(const std::string& data_root,
                                                 const std::string& assets_root);

// Loads catalog from <assets_root>/theme_store/catalog.json (or remote URL via curl),
// marking themes that are installed locally.
std::vector<ThemeSpec> load_theme_store_catalog(const std::string& data_root,
                                                const std::string& assets_root,
                                                const std::string& remote_url,
                                                bool fetch_remote);

// Installs or activates a theme from catalog into <data_root>/Themes/<id>/.
// If remote url is non-empty, downloads .ptheme ZIP and extracts it; otherwise writes theme.json.
bool install_theme_from_catalog(const ThemeSpec& theme, const std::string& data_root);

}  // namespace portal
