#include "ui/app_store.hpp"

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
  while (pos < s.size() && std::isspace(static_cast<unsigned char>(s[pos]))) ++pos;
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

void skip_json_value(const std::string& s, std::size_t& pos) {
  skip_ws(s, pos);
  if (pos >= s.size()) return;
  if (s[pos] == '"') {
    std::string dummy;
    parse_json_string(s, pos, dummy);
  } else if (s[pos] == '{' || s[pos] == '[') {
    const char open_ch = s[pos];
    const char close_ch = (open_ch == '{') ? '}' : ']';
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
  } else {
    while (pos < s.size() && s[pos] != ',' && s[pos] != '}' && s[pos] != ']') ++pos;
  }
}

bool parse_app_object(const std::string& s, std::size_t& pos, AppEntry& out) {
  skip_ws(s, pos);
  if (pos >= s.size() || s[pos] != '{') return false;
  ++pos;
  out = AppEntry{};
  while (pos < s.size()) {
    skip_ws(s, pos);
    if (pos < s.size() && s[pos] == '}') {
      ++pos;
      return !out.id.empty();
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
    else if (key == "category") parse_json_string(s, pos, out.category);
    else if (key == "description") parse_json_string(s, pos, out.description);
    else if (key == "url") parse_json_string(s, pos, out.url);
    else if (key == "exec") parse_json_string(s, pos, out.exec);
    else skip_json_value(s, pos);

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

std::vector<AppEntry> parse_app_catalog_json(const std::string& catalog_path) {
  std::vector<AppEntry> list;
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

    if (key == "apps" && pos < raw.size() && raw[pos] == '[') {
      ++pos;
      while (pos < raw.size()) {
        skip_ws(raw, pos);
        if (pos < raw.size() && raw[pos] == ']') {
          ++pos;
          break;
        }
        AppEntry app;
        if (!parse_app_object(raw, pos, app)) break;
        list.push_back(std::move(app));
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

std::vector<AppEntry> discover_installed_apps(const std::string& data_root) {
  namespace fs = std::filesystem;
  std::vector<AppEntry> apps;
  std::error_code ec;

  const fs::path apps_dir = fs::path(data_root) / "Apps";
  if (!fs::exists(apps_dir, ec) || !fs::is_directory(apps_dir, ec)) return apps;

  for (const auto& entry : fs::directory_iterator(apps_dir, ec)) {
    if (!entry.is_directory(ec)) continue;
    const std::string dir_name = entry.path().filename().string();
    if (dir_name == "PortalOS" || dir_name == "user_guide") continue;
    const fs::path launch = entry.path() / "launch.sh";
    const fs::path pm = entry.path() / "PortMaster.sh";
    fs::path exec_path;
    if (fs::exists(launch, ec)) exec_path = launch;
    else if (fs::exists(pm, ec)) exec_path = pm;
    else continue;

    AppEntry a;
    a.id = dir_name;
    if (a.id == "InputTester") a.name = "Input Tester";
    else if (a.id == "KeyMapper") a.name = "Button Remapper";
    else a.name = a.id;
    a.category = "App";
    a.launch_path = exec_path.string();
    a.installed = true;
    apps.push_back(std::move(a));
  }

  std::sort(apps.begin(), apps.end(), [](const AppEntry& a, const AppEntry& b) {
    return a.name < b.name;
  });
  return apps;
}

std::vector<AppEntry> load_app_store_catalog(const std::string& data_root,
                                             const std::string& assets_root,
                                             const std::string& remote_url,
                                             bool fetch_remote) {
  namespace fs = std::filesystem;
  const fs::path cached = fs::path(data_root) / "cache" / "app_catalog.json";
  const fs::path local = fs::path(assets_root) / "app_store" / "catalog.json";

  if (fetch_remote && !remote_url.empty()) {
    std::error_code ec;
    fs::create_directories(cached.parent_path(), ec);
    const std::string cmd = "curl -fsSL --connect-timeout 6 -o " + shell_quote(cached.string()) +
                            " " + shell_quote(remote_url) + " >/dev/null 2>&1";
    if (std::system(cmd.c_str()) != 0) {
      // Fallback to local catalog
    }
  }

  std::vector<AppEntry> catalog;
  if (fs::exists(cached)) catalog = parse_app_catalog_json(cached.string());
  if (catalog.empty() && fs::exists(local)) catalog = parse_app_catalog_json(local.string());

  const auto installed = discover_installed_apps(data_root);
  for (auto& item : catalog) {
    for (const auto& inst : installed) {
      if (inst.id == item.id) {
        item.installed = true;
        item.launch_path = inst.launch_path;
        break;
      }
    }
  }
  return catalog;
}

bool install_app_from_catalog(const AppEntry& app, const std::string& data_root) {
  if (!is_safe_id(app.id)) return false;
  namespace fs = std::filesystem;
  std::error_code ec;

  const fs::path apps_dir = fs::path(data_root) / "Apps";
  const fs::path app_dir = apps_dir / app.id;
  fs::create_directories(apps_dir, ec);

  if (!app.url.empty()) {
    const fs::path tmp_zip = fs::path(data_root) / "cache" / (app.id + ".zip");
    fs::create_directories(tmp_zip.parent_path(), ec);
    const std::string dl = "curl -fsSL --connect-timeout 15 -o " + shell_quote(tmp_zip.string()) +
                           " " + shell_quote(app.url) + " >/dev/null 2>&1";
    if (std::system(dl.c_str()) != 0) {
      return false;
    }
    const fs::path extract_target =
        (app.id == "PortMaster") ? apps_dir : app_dir;
    fs::create_directories(extract_target, ec);
    const std::string uz = "unzip -oq " + shell_quote(tmp_zip.string()) + " -d " +
                           shell_quote(extract_target.string()) + " >/dev/null 2>&1";
    if (std::system(uz.c_str()) != 0) {
      return false;
    }
    // Flatten single nested folder containing launch.sh (e.g. *.pak or PocketController/)
    if (app.id != "PortMaster" && !fs::exists(app_dir / "launch.sh", ec)) {
      for (const auto& entry : fs::directory_iterator(app_dir, ec)) {
        if (entry.is_directory(ec) && fs::exists(entry.path() / "launch.sh", ec)) {
          for (const auto& inner : fs::directory_iterator(entry.path(), ec)) {
            fs::rename(inner.path(), app_dir / inner.path().filename(), ec);
          }
          fs::remove_all(entry.path(), ec);
          break;
        }
      }
    }
    const std::string chmod_cmd =
        "chmod +x " + shell_quote((app_dir / "launch.sh").string()) + " >/dev/null 2>&1";
    if (std::system(chmod_cmd.c_str()) != 0) {
      // Non-fatal if launch.sh does not exist
    }
    return fs::exists(app_dir, ec);
  }

  // Create local app directory + placeholder launch.sh for built-in utilities
  fs::create_directories(app_dir, ec);
  const fs::path launch = app_dir / "launch.sh";
  std::ofstream out(launch, std::ios::trunc);
  if (!out.is_open()) return false;
  out << "#!/bin/sh\n"
      << "# " << app.name << " (" << app.version << ")\n"
      << "echo 'Launching " << app.name << "...'\n";
  return out.good();
}

}  // namespace portal
