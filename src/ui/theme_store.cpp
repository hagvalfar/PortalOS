#include "ui/theme_store.hpp"
#include "apps/apps.hpp"
#include "core/hardware.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace portal {
namespace {

std::string read_file_str(const std::string& path) {
  std::ifstream in(path);
  if (!in.is_open()) return {};
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void skip_ws(const std::string& s, std::size_t& pos) {
  while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) {
    ++pos;
  }
}

bool parse_json_string(const std::string& s, std::size_t& pos, std::string& out) {
  skip_ws(s, pos);
  if (pos >= s.size() || s[pos] != '"') return false;
  ++pos;
  out.clear();
  while (pos < s.size()) {
    const char c = s[pos++];
    if (c == '"') return true;
    if (c == '\\' && pos < s.size()) {
      const char esc = s[pos++];
      switch (esc) {
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        case 'n': out.push_back('\n'); break;
        case 't': out.push_back('\t'); break;
        default: out.push_back(esc); break;
      }
    } else {
      out.push_back(c);
    }
  }
  return false;
}

bool parse_json_number(const std::string& s, std::size_t& pos, double& out) {
  skip_ws(s, pos);
  const std::size_t start = pos;
  while (pos < s.size() &&
         (std::isdigit(static_cast<unsigned char>(s[pos])) || s[pos] == '-' ||
          s[pos] == '+' || s[pos] == '.' || s[pos] == 'e' || s[pos] == 'E')) {
    ++pos;
  }
  if (pos == start) return false;
  try {
    out = std::stod(s.substr(start, pos - start));
    return true;
  } catch (...) {
    return false;
  }
}

bool parse_rgb_array(const std::string& s, std::size_t& pos, RgbColor& out) {
  skip_ws(s, pos);
  if (pos >= s.size() || s[pos] != '[') return false;
  ++pos;
  double vals[3] = {0, 0, 0};
  for (int i = 0; i < 3; ++i) {
    if (!parse_json_number(s, pos, vals[i])) return false;
    skip_ws(s, pos);
    if (i < 2) {
      if (pos >= s.size() || s[pos] != ',') return false;
      ++pos;
    }
  }
  skip_ws(s, pos);
  if (pos >= s.size() || s[pos] != ']') return false;
  ++pos;
  out.r = static_cast<float>(std::clamp(vals[0], 0.0, 255.0) / 255.0);
  out.g = static_cast<float>(std::clamp(vals[1], 0.0, 255.0) / 255.0);
  out.b = static_cast<float>(std::clamp(vals[2], 0.0, 255.0) / 255.0);
  return true;
}

void skip_json_value(const std::string& s, std::size_t& pos);

void skip_json_container(const std::string& s, std::size_t& pos, char open_ch, char close_ch) {
  if (pos >= s.size() || s[pos] != open_ch) return;
  ++pos;
  int depth = 1;
  while (pos < s.size() && depth > 0) {
    if (s[pos] == '"') {
      std::string dummy;
      parse_json_string(s, pos, dummy);
      continue;
    }
    if (s[pos] == open_ch) ++depth;
    else if (s[pos] == close_ch) --depth;
    ++pos;
  }
}

void skip_json_value(const std::string& s, std::size_t& pos) {
  skip_ws(s, pos);
  if (pos >= s.size()) return;
  if (s[pos] == '"') {
    std::string dummy;
    parse_json_string(s, pos, dummy);
  } else if (s[pos] == '{') {
    skip_json_container(s, pos, '{', '}');
  } else if (s[pos] == '[') {
    skip_json_container(s, pos, '[', ']');
  } else {
    while (pos < s.size() && s[pos] != ',' && s[pos] != '}' && s[pos] != ']') {
      ++pos;
    }
  }
}

bool parse_theme_object(const std::string& s, std::size_t& pos, ThemeSpec& out) {
  skip_ws(s, pos);
  if (pos >= s.size() || s[pos] != '{') return false;
  ++pos;

  out = make_default_theme();
  while (pos < s.size()) {
    skip_ws(s, pos);
    if (pos < s.size() && s[pos] == '}') {
      ++pos;
      return true;
    }
    std::string key;
    if (!parse_json_string(s, pos, key)) return false;
    skip_ws(s, pos);
    if (pos >= s.size() || s[pos] != ':') return false;
    ++pos;
    skip_ws(s, pos);

    if (key == "id") parse_json_string(s, pos, out.id);
    else if (key == "name") parse_json_string(s, pos, out.name);
    else if (key == "author") parse_json_string(s, pos, out.author);
    else if (key == "version") parse_json_string(s, pos, out.version);
    else if (key == "description") parse_json_string(s, pos, out.description);
    else if (key == "url") parse_json_string(s, pos, out.url);
    else if (key == "wave_speed") {
      double v = 1.0;
      if (parse_json_number(s, pos, v)) out.wave_speed = static_cast<float>(v);
    } else if (key == "wave_amplitude") {
      double v = 1.0;
      if (parse_json_number(s, pos, v)) out.wave_amplitude = static_cast<float>(v);
    } else if (key == "use_monthly_colors") {
      if (s.compare(pos, 4, "true") == 0) {
        out.use_monthly_colors = true;
        pos += 4;
      } else if (s.compare(pos, 5, "false") == 0) {
        out.use_monthly_colors = false;
        pos += 5;
      } else {
        skip_json_value(s, pos);
      }
    } else if (key == "wave_primary") {
      parse_rgb_array(s, pos, out.wave_primary);
    } else if (key == "wave_secondary") {
      parse_rgb_array(s, pos, out.wave_secondary);
    } else if (key == "accent_color") {
      parse_rgb_array(s, pos, out.accent_color);
    } else if (key == "text_color") {
      parse_rgb_array(s, pos, out.text_color);
    } else if (key == "monthly_colors") {
      if (pos < s.size() && s[pos] == '[') {
        ++pos;
        for (int i = 0; i < 12; ++i) {
          skip_ws(s, pos);
          if (pos < s.size() && s[pos] == ']') break;
          RgbColor c;
          if (parse_rgb_array(s, pos, c)) {
            out.monthly_colors[i] = c;
          } else {
            break;
          }
          skip_ws(s, pos);
          if (pos < s.size() && s[pos] == ',') ++pos;
        }
        skip_ws(s, pos);
        if (pos < s.size() && s[pos] == ']') ++pos;
      } else {
        skip_json_value(s, pos);
      }
    } else {
      skip_json_value(s, pos);
    }

    skip_ws(s, pos);
    if (pos < s.size() && s[pos] == ',') ++pos;
  }
  return false;
}

bool is_safe_id(const std::string& id) {
  if (id.empty()) return false;
  return std::all_of(id.begin(), id.end(), [](unsigned char c) {
    return std::isalnum(c) || c == '-' || c == '_';
  });
}

std::string shell_quote(const std::string& s) {
  std::string out = "'";
  for (char c : s) {
    if (c == '\'') out += "'\\''";
    else out.push_back(c);
  }
  out.push_back('\'');
  return out;
}

}  // namespace

ThemeSpec make_default_theme() {
  ThemeSpec t;
  t.id = "default";
  t.name = "PortalOS Classic";
  t.author = "PortalOS Team";
  t.version = "1.0.0";
  t.description = "Klassisches PSP-XMB-Design mit 12 monatlichen Wellenfarben.";
  t.use_monthly_colors = false;
  t.monthly_colors = {{
      {205 / 255.f, 215 / 255.f, 225 / 255.f},  // Jan
      {225 / 255.f, 195 / 255.f, 65 / 255.f},   // Feb
      {115 / 255.f, 195 / 255.f, 75 / 255.f},   // Mar
      {225 / 255.f, 130 / 255.f, 175 / 255.f},  // Apr
      {45 / 255.f, 145 / 255.f, 70 / 255.f},    // May
      {135 / 255.f, 110 / 255.f, 195 / 255.f},  // Jun
      {40 / 255.f, 170 / 255.f, 210 / 255.f},   // Jul
      {25 / 255.f, 85 / 255.f, 195 / 255.f},    // Aug
      {135 / 255.f, 55 / 255.f, 175 / 255.f},   // Sep
      {220 / 255.f, 135 / 255.f, 45 / 255.f},   // Oct
      {140 / 255.f, 95 / 255.f, 55 / 255.f},    // Nov
      {205 / 255.f, 45 / 255.f, 45 / 255.f},    // Dec
  }};
  return t;
}

bool parse_theme_json_file(const std::string& json_path, ThemeSpec& out) {
  const std::string raw = read_file_str(json_path);
  if (raw.empty()) return false;
  std::size_t pos = 0;
  if (!parse_theme_object(raw, pos, out)) return false;
  out.base_dir = std::filesystem::path(json_path).parent_path().string();
  out.installed = true;
  return true;
}

std::vector<ThemeSpec> parse_catalog_json_file(const std::string& catalog_path) {
  std::vector<ThemeSpec> list;
  const std::string raw = read_file_str(catalog_path);
  if (raw.empty()) return list;

  std::size_t pos = 0;
  skip_ws(raw, pos);
  if (pos >= raw.size() || raw[pos] != '{') return list;
  ++pos;

  while (pos < raw.size()) {
    skip_ws(raw, pos);
    if (pos < raw.size() && raw[pos] == '}') break;
    std::string key;
    if (!parse_json_string(raw, pos, key)) break;
    skip_ws(raw, pos);
    if (pos >= raw.size() || raw[pos] != ':') break;
    ++pos;
    skip_ws(raw, pos);

    if (key == "themes" && pos < raw.size() && raw[pos] == '[') {
      ++pos;
      while (pos < raw.size()) {
        skip_ws(raw, pos);
        if (pos < raw.size() && raw[pos] == ']') {
          ++pos;
          break;
        }
        ThemeSpec item;
        if (!parse_theme_object(raw, pos, item)) break;
        item.installed = false;
        list.push_back(std::move(item));
        skip_ws(raw, pos);
        if (pos < raw.size() && raw[pos] == ',') ++pos;
      }
    } else {
      skip_json_value(raw, pos);
    }

    skip_ws(raw, pos);
    if (pos < raw.size() && raw[pos] == ',') ++pos;
  }

  return list;
}

std::vector<ThemeSpec> discover_installed_themes(const std::string& data_root,
                                                 const std::string& assets_root) {
  namespace fs = std::filesystem;
  std::vector<ThemeSpec> themes;
  std::error_code ec;

  auto scan_root = [&](const fs::path& root) {
    if (!fs::exists(root, ec) || !fs::is_directory(root, ec)) return;
    for (fs::directory_iterator it_entry(root, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
      const auto& entry = *it_entry;
      if (!entry.is_directory(ec)) continue;
      const fs::path manifest = entry.path() / "theme.json";
      if (!fs::exists(manifest, ec)) continue;
      ThemeSpec t;
      if (parse_theme_json_file(manifest.string(), t)) {
        const auto existing = std::find_if(themes.begin(), themes.end(),
                                           [&](const ThemeSpec& x) { return x.id == t.id; });
        if (existing == themes.end()) {
          themes.push_back(std::move(t));
        }
      }
    }
  };

  scan_root(fs::path(data_root) / "Themes");
  scan_root(fs::path(assets_root) / "themes");

  if (themes.empty()) {
    themes.push_back(make_default_theme());
  }
  return themes;
}

std::vector<ThemeSpec> load_theme_store_catalog(const std::string& data_root,
                                                const std::string& assets_root,
                                                const std::string& remote_url,
                                                bool fetch_remote) {
  namespace fs = std::filesystem;
  const fs::path cached_catalog = fs::path(data_root) / "cache" / "theme_catalog.json";
  const fs::path local_catalog = fs::path(assets_root) / "theme_store" / "catalog.json";

  if (fetch_remote && !remote_url.empty()) {
    std::error_code ec;
    fs::create_directories(cached_catalog.parent_path(), ec);
    // Into a temp file first: a cut-off transfer must not replace a good
    // cached catalog.
    const fs::path tmp = cached_catalog.string() + ".part";
    const std::string cmd =
        "curl -fsSL --connect-timeout 5 --max-time 20 -o " + shell_quote(tmp.string()) + " " +
        shell_quote(remote_url) + " >/dev/null 2>&1";
    if (std::system(cmd.c_str()) == 0 && !parse_catalog_json_file(tmp.string()).empty()) {
      fs::rename(tmp, cached_catalog, ec);
    }
    fs::remove(tmp, ec);
  }

  // The bundled catalog is the base; the online catalog (cached) adds new
  // themes and updates existing ones by id. Replacing the bundled list
  // outright would hide themes shipped with a newer PortalOS.
  std::vector<ThemeSpec> catalog;
  if (path_exists(local_catalog)) {
    catalog = parse_catalog_json_file(local_catalog.string());
  }
  if (path_exists(cached_catalog)) {
    for (auto& remote : parse_catalog_json_file(cached_catalog.string())) {
      auto it = std::find_if(catalog.begin(), catalog.end(),
                             [&](const ThemeSpec& t) { return t.id == remote.id; });
      if (it != catalog.end()) {
        *it = std::move(remote);
      } else {
        catalog.push_back(std::move(remote));
      }
    }
  }

  const auto installed = discover_installed_themes(data_root, assets_root);
  for (auto& item : catalog) {
    for (const auto& inst : installed) {
      if (inst.id == item.id) {
        item.installed = true;
        item.base_dir = inst.base_dir;
        break;
      }
    }
  }
  return catalog;
}

bool install_theme_from_catalog(const ThemeSpec& theme, const std::string& data_root) {
  if (!is_safe_id(theme.id)) return false;
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path target_dir = fs::path(data_root) / "Themes" / theme.id;
  fs::create_directories(target_dir, ec);

  if (!theme.url.empty()) {
    const fs::path tmp_zip = fs::path(data_root) / "cache" / (theme.id + ".ptheme");
    fs::create_directories(tmp_zip.parent_path(), ec);
    const std::string dl = "curl -fsSL --connect-timeout 10 --max-time 120 -o " + shell_quote(tmp_zip.string()) +
                           " " + shell_quote(theme.url) + " >/dev/null 2>&1";
    if (std::system(dl.c_str()) == 0 && zip_entries_safe(tmp_zip.string())) {
      const std::string uz = "unzip -oq " + shell_quote(tmp_zip.string()) + " -d " +
                             shell_quote(target_dir.string()) + " >/dev/null 2>&1";
      if (std::system(uz.c_str()) == 0 && path_exists(target_dir / "theme.json")) {
        return true;
      }
    }
  }

  // Write local preset manifest so built-in catalog themes install cleanly offline too.
  const fs::path manifest = target_dir / "theme.json";
  std::ofstream out(manifest, std::ios::trunc);
  if (!out.is_open()) return false;
  auto esc = [](const std::string& in) {
    std::string o;
    for (unsigned char c : in) {
      if (c == '"' || c == '\\') {
        o += '\\';
        o += static_cast<char>(c);
      } else if (c < 0x20) {
        o += ' ';
      } else {
        o += static_cast<char>(c);
      }
    }
    return o;
  };
  auto c255 = [](float v) { return static_cast<int>(std::clamp(v * 255.0f, 0.0f, 255.0f)); };
  out << "{\n"
      << "  \"id\": \"" << esc(theme.id) << "\",\n"
      << "  \"name\": \"" << esc(theme.name) << "\",\n"
      << "  \"author\": \"" << esc(theme.author) << "\",\n"
      << "  \"version\": \"" << esc(theme.version) << "\",\n"
      << "  \"description\": \"" << esc(theme.description) << "\",\n"
      << "  \"wave_primary\": [" << c255(theme.wave_primary.r) << ", "
      << c255(theme.wave_primary.g) << ", " << c255(theme.wave_primary.b) << "],\n"
      << "  \"wave_secondary\": [" << c255(theme.wave_secondary.r) << ", "
      << c255(theme.wave_secondary.g) << ", " << c255(theme.wave_secondary.b) << "],\n"
      << "  \"accent_color\": [" << c255(theme.accent_color.r) << ", "
      << c255(theme.accent_color.g) << ", " << c255(theme.accent_color.b) << "],\n"
      << "  \"text_color\": [" << c255(theme.text_color.r) << ", "
      << c255(theme.text_color.g) << ", " << c255(theme.text_color.b) << "],\n"
      << "  \"wave_speed\": " << theme.wave_speed << ",\n"
      << "  \"use_monthly_colors\": " << (theme.use_monthly_colors ? "true" : "false") << "\n"
      << "}\n";
  return out.good();
}

}  // namespace portal
