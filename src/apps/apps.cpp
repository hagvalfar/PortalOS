#include "apps/apps.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include <zlib.h>

#include "core/hardware.hpp"
#include "core/network.hpp"
#include "core/sha256.hpp"

namespace portal {
namespace fs = std::filesystem;

namespace {

std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in.is_open()) return {};
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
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

int exit_code_of(int rc) {
  if (rc == -1) return -1;
  return (rc >> 8) & 0xFF;
}

// A path inside a package: relative, no "..", no backslashes.
bool is_safe_rel_path(const std::string& p) {
  if (p.empty() || p[0] == '/' || p.find('\\') != std::string::npos) return false;
  std::stringstream ss(p);
  std::string part;
  while (std::getline(ss, part, '/')) {
    if (part == "..") return false;
  }
  return true;
}

LocalizedText parse_localized(const JsonValue& v) {
  LocalizedText t;
  if (v.is_string()) {
    if (!v.as_string().empty()) t.by_lang["en"] = v.as_string();
  } else if (v.is_object()) {
    for (const auto& [lang, text] : v.members()) {
      if (text.is_string() && !text.as_string().empty()) t.by_lang[lang] = text.as_string();
    }
  }
  return t;
}

bool is_valid_version(const std::string& v) {
  if (v.empty() || v.size() > 32) return false;
  if (!std::isdigit(static_cast<unsigned char>(v[0]))) return false;
  return std::all_of(v.begin(), v.end(), [](unsigned char c) {
    return std::isalnum(c) || c == '.' || c == '-' || c == '+';
  });
}

// Old NextUI store directories under /Apps and the packages replacing them.
const std::map<std::string, std::string>& legacy_replacements() {
  static const std::map<std::string, std::string> kMap = {
      {"Audiobookshelf", "audiobookshelf"}, {"BootRetroArch", "retroarch"},
      {"CheatDownloader", "cheat-downloader"}, {"FtpServer", "ftp-server"},
      {"Grout", "grout"}, {"HttpFilebrowser", "filebrowser"},
      {"HttpServer", "dufs"}, {"ItchIo", "itchio"},
      {"Moonlight", "moonlight"}, {"Pico8", "pico8"},
      {"PocketController", "pocket-controller"}, {"PortMaster", "portmaster"},
      {"SshServer", "ssh-server"}, {"Syncthing", "syncthing"},
  };
  return kMap;
}

struct ZipEntry {
  std::string name;
  uint16_t method = 0;
  uint32_t comp_size = 0;
  uint32_t uncomp_size = 0;
  uint32_t local_offset = 0;
};

uint16_t read_u16_le(const uint8_t* p) {
  return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

uint32_t read_u32_le(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

// Native ZIP Central Directory parser (no external `unzip` binary required).
bool parse_zip_directory(const std::string& zip_path, std::vector<ZipEntry>& entries) {
  entries.clear();
  std::ifstream in(zip_path, std::ios::binary | std::ios::ate);
  if (!in.is_open()) return false;
  const std::streamoff file_size = in.tellg();
  if (file_size < 22) return false;

  const std::streamoff tail_len = std::min<std::streamoff>(file_size, 65557);
  std::vector<uint8_t> tail(static_cast<size_t>(tail_len));
  in.seekg(file_size - tail_len, std::ios::beg);
  in.read(reinterpret_cast<char*>(tail.data()), tail_len);
  if (!in) return false;

  // Locate End of Central Directory (0x06054b50) from the back.
  std::streamoff eocd_pos = -1;
  for (std::streamoff i = tail_len - 22; i >= 0; --i) {
    if (read_u32_le(&tail[static_cast<size_t>(i)]) == 0x06054b50u) {
      eocd_pos = i;
      break;
    }
  }
  if (eocd_pos < 0) return false;

  const uint8_t* eocd = &tail[static_cast<size_t>(eocd_pos)];
  const uint16_t total_entries = read_u16_le(eocd + 10);
  const uint32_t cd_size = read_u32_le(eocd + 12);
  const uint32_t cd_offset = read_u32_le(eocd + 16);
  if (static_cast<std::streamoff>(cd_offset) + static_cast<std::streamoff>(cd_size) > file_size) {
    return false;
  }

  std::vector<uint8_t> cd(cd_size);
  in.seekg(cd_offset, std::ios::beg);
  in.read(reinterpret_cast<char*>(cd.data()), cd_size);
  if (!in) return false;

  size_t pos = 0;
  entries.reserve(total_entries);
  while (pos + 46 <= cd.size()) {
    if (read_u32_le(&cd[pos]) != 0x02014b50u) return false;
    ZipEntry e;
    e.method = read_u16_le(&cd[pos + 10]);
    e.comp_size = read_u32_le(&cd[pos + 20]);
    e.uncomp_size = read_u32_le(&cd[pos + 24]);
    const uint16_t name_len = read_u16_le(&cd[pos + 28]);
    const uint16_t extra_len = read_u16_le(&cd[pos + 30]);
    const uint16_t comment_len = read_u16_le(&cd[pos + 32]);
    e.local_offset = read_u32_le(&cd[pos + 42]);
    if (pos + 46 + name_len + extra_len + comment_len > cd.size()) return false;
    e.name.assign(reinterpret_cast<const char*>(&cd[pos + 46]), name_len);
    entries.push_back(std::move(e));
    pos += 46 + name_len + extra_len + comment_len;
  }
  return !entries.empty();
}

bool list_zip_entries(const std::string& zip_path, std::vector<std::string>& names) {
  names.clear();
  std::vector<ZipEntry> entries;
  if (!parse_zip_directory(zip_path, entries)) return false;
  names.reserve(entries.size());
  for (const auto& e : entries) names.push_back(e.name);
  return !names.empty();
}

bool extract_zip_native(const std::string& zip_path, const fs::path& dst_dir, std::string& err) {
  std::vector<ZipEntry> entries;
  if (!parse_zip_directory(zip_path, entries)) {
    err = "not a valid zip package";
    return false;
  }
  std::ifstream in(zip_path, std::ios::binary);
  if (!in.is_open()) {
    err = "cannot open zip package";
    return false;
  }

  std::error_code ec;
  std::vector<uint8_t> in_buf(65536);
  std::vector<uint8_t> out_buf(65536);

  for (const auto& e : entries) {
    if (!is_safe_rel_path(e.name)) {
      err = "package contains an unsafe path: " + e.name;
      return false;
    }
    const fs::path out_path = dst_dir / e.name;
    if (!e.name.empty() && e.name.back() == '/') {
      fs::create_directories(out_path, ec);
      continue;
    }
    if (out_path.has_parent_path()) fs::create_directories(out_path.parent_path(), ec);

    // Read Local File Header (30 bytes + name_len + extra_len) to find data start.
    uint8_t lfh[30];
    in.seekg(e.local_offset, std::ios::beg);
    in.read(reinterpret_cast<char*>(lfh), sizeof(lfh));
    if (!in || read_u32_le(lfh) != 0x04034b50u) {
      err = "corrupt zip entry header: " + e.name;
      return false;
    }
    const uint16_t l_name = read_u16_le(lfh + 26);
    const uint16_t l_extra = read_u16_le(lfh + 28);
    in.seekg(static_cast<std::streamoff>(e.local_offset) + 30 + l_name + l_extra, std::ios::beg);

    std::ofstream out(out_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
      err = "cannot write file (SD card full?): " + e.name;
      return false;
    }

    if (e.method == 0) {
      uint32_t rem = e.comp_size;
      while (rem > 0) {
        const size_t chunk = std::min<size_t>(rem, in_buf.size());
        in.read(reinterpret_cast<char*>(in_buf.data()), static_cast<std::streamsize>(chunk));
        if (!in) {
          err = "unexpected EOF in zip: " + e.name;
          return false;
        }
        out.write(reinterpret_cast<const char*>(in_buf.data()), static_cast<std::streamsize>(chunk));
        if (!out) {
          err = "write failed (SD card full?)";
          return false;
        }
        rem -= static_cast<uint32_t>(chunk);
      }
    } else if (e.method == 8) {
      z_stream zs{};
      if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) {
        err = "zlib init failed";
        return false;
      }
      uint32_t rem = e.comp_size;
      int zrc = Z_OK;
      while (rem > 0 && zrc != Z_STREAM_END) {
        const size_t chunk = std::min<size_t>(rem, in_buf.size());
        in.read(reinterpret_cast<char*>(in_buf.data()), static_cast<std::streamsize>(chunk));
        if (!in) {
          inflateEnd(&zs);
          err = "unexpected EOF in zip: " + e.name;
          return false;
        }
        rem -= static_cast<uint32_t>(chunk);
        zs.next_in = in_buf.data();
        zs.avail_in = static_cast<uInt>(chunk);
        do {
          zs.next_out = out_buf.data();
          zs.avail_out = static_cast<uInt>(out_buf.size());
          zrc = inflate(&zs, Z_NO_FLUSH);
          if (zrc != Z_OK && zrc != Z_STREAM_END && zrc != Z_BUF_ERROR) {
            inflateEnd(&zs);
            err = "zip decompression failed: " + e.name;
            return false;
          }
          const size_t have = out_buf.size() - zs.avail_out;
          if (have > 0) {
            out.write(reinterpret_cast<const char*>(out_buf.data()), static_cast<std::streamsize>(have));
            if (!out) {
              inflateEnd(&zs);
              err = "write failed (SD card full?)";
              return false;
            }
          }
        } while (zs.avail_out == 0);
      }
      inflateEnd(&zs);
      if (zrc != Z_STREAM_END && e.uncomp_size > 0) {
        err = "incomplete zip stream: " + e.name;
        return false;
      }
    } else {
      err = "unsupported zip compression method";
      return false;
    }
  }
  return true;
}

}  // namespace

bool zip_entries_safe(const std::string& zip_path) {
  std::vector<std::string> names;
  if (!list_zip_entries(zip_path, names) || names.empty()) return false;
  return std::all_of(names.begin(), names.end(), [](const std::string& n) { return is_safe_rel_path(n); });
}

std::string LocalizedText::get(const std::string& lang) const {
  if (auto it = by_lang.find(lang); it != by_lang.end()) return it->second;
  if (auto it = by_lang.find("en"); it != by_lang.end()) return it->second;
  return by_lang.empty() ? std::string() : by_lang.begin()->second;
}

bool is_valid_app_id(const std::string& id) {
  if (id.size() < 2 || id.size() > 48) return false;
  if (!std::islower(static_cast<unsigned char>(id[0])) &&
      !std::isdigit(static_cast<unsigned char>(id[0]))) {
    return false;
  }
  return std::all_of(id.begin(), id.end(), [](unsigned char c) {
    return std::islower(c) || std::isdigit(c) || c == '-';
  });
}

bool parse_app_manifest(const JsonValue& v, AppManifest& out, std::string& err) {
  if (!v.is_object()) {
    err = "manifest is not a JSON object";
    return false;
  }
  AppManifest m;
  m.schema = static_cast<int>(v["schema"].as_number(0));
  if (m.schema < 1) {
    err = "missing \"schema\"";
    return false;
  }
  if (m.schema > kAppManifestSchema) {
    err = "manifest schema " + std::to_string(m.schema) + " needs a newer PortalOS";
    return false;
  }
  m.id = v["id"].as_string();
  if (!is_valid_app_id(m.id)) {
    err = "invalid \"id\" (lower-case letters, digits and '-', 2-48 chars)";
    return false;
  }
  m.version = v["version"].as_string();
  if (!is_valid_version(m.version)) {
    err = "invalid \"version\" (e.g. 1.2.0)";
    return false;
  }
  m.name = parse_localized(v["name"]);
  if (m.name.empty()) {
    err = "missing \"name\"";
    return false;
  }
  m.description = parse_localized(v["description"]);
  m.author = v["author"].as_string();
  m.license = v["license"].as_string();
  m.category = v["category"].string_or("Tools");
  m.homepage = v["homepage"].as_string();
  m.min_portalos = v["min_portalos"].as_string();
  for (const auto& n : v["needs"].items()) {
    if (n.is_string()) m.needs.push_back(n.as_string());
  }
  for (const auto& d : v["devices"].items()) {
    if (d.is_string()) m.devices.push_back(d.as_string());
  }

  const std::string type = v["type"].string_or("app");
  if (type == "app") {
    m.type = AppType::App;
    m.launch = v["launch"].string_or("launch.sh");
    if (!is_safe_rel_path(m.launch)) {
      err = "invalid \"launch\" path";
      return false;
    }
  } else if (type == "service") {
    m.type = AppType::Service;
    m.launch.clear();
    const JsonValue& svc = v["service"];
    m.service_start = svc["start"].as_string();
    m.service_stop = svc["stop"].as_string();
    m.service_status = svc["status"].as_string();
    m.service_info = svc["info"].as_string();
    if (!is_safe_rel_path(m.service_start) || !is_safe_rel_path(m.service_stop)) {
      err = "a service needs \"service.start\" and \"service.stop\" scripts";
      return false;
    }
    if (!m.service_status.empty() && !is_safe_rel_path(m.service_status)) {
      err = "invalid \"service.status\" path";
      return false;
    }
  } else {
    err = "\"type\" must be \"app\" or \"service\"";
    return false;
  }
  out = std::move(m);
  return true;
}

bool load_app_manifest_file(const std::string& path, AppManifest& out, std::string& err) {
  const std::string text = read_file(path);
  if (text.empty()) {
    err = "app.json not found or empty";
    return false;
  }
  JsonValue v;
  std::string jerr;
  if (!JsonValue::parse(text, v, &jerr)) {
    err = "app.json: " + jerr;
    return false;
  }
  return parse_app_manifest(v, out, err);
}

bool app_is_compatible(const AppManifest& m) {
  return m.min_portalos.empty() || !is_newer_version(m.min_portalos, kPortalOsVersion);
}

const char* portal_device_id() {
#ifdef PORTAL_TARGET_RG40XXV
  return "rg40xxv";
#elif defined(PORTAL_TARGET_TG3040)
  return "tg3040";
#elif defined(PORTAL_TARGET_TG5040)
  return "tg5040";
#else
  return "tg5050";
#endif
}

bool app_is_for_this_device(const AppManifest& m) {
  if (m.devices.empty()) return true;
  return std::find(m.devices.begin(), m.devices.end(), portal_device_id()) != m.devices.end();
}

bool parse_app_catalog(const std::string& json_text, std::vector<CatalogApp>& out,
                       std::string& err, std::vector<std::string>* warnings) {
  JsonValue root;
  std::string jerr;
  if (!JsonValue::parse(json_text, root, &jerr)) {
    err = "catalog: " + jerr;
    return false;
  }
  const int schema = static_cast<int>(root["schema"].as_number(0));
  if (schema < 1 || schema > kAppCatalogSchema || !root["apps"].is_array()) {
    err = "catalog: unsupported schema or no \"apps\" list";
    return false;
  }
  std::vector<CatalogApp> list;
  std::set<std::string> seen;
  for (const auto& entry : root["apps"].items()) {
    CatalogApp app;
    std::string merr;
    if (!parse_app_manifest(entry, app.manifest, merr)) {
      if (warnings) warnings->push_back(entry["id"].as_string() + ": " + merr);
      continue;
    }
    if (!app_is_for_this_device(app.manifest)) continue;  // made for another device
    if (!seen.insert(app.manifest.id).second) {
      if (warnings) warnings->push_back(app.manifest.id + ": duplicate id");
      continue;
    }
    const JsonValue& dl = entry["download"];
    app.download_url = dl["url"].as_string();
    app.sha256 = dl["sha256"].as_string();
    std::transform(app.sha256.begin(), app.sha256.end(), app.sha256.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    app.size = static_cast<uint64_t>(dl["size"].as_number(0));
    app.icon_url = entry["icon_url"].as_string();
    app.featured = entry["featured"].as_bool(false);
    list.push_back(std::move(app));
  }
  out = std::move(list);
  return true;
}

AppPaths AppPaths::for_root(const std::string& data_root) {
  const fs::path root(data_root);
  const fs::path portal = root / "PortalOS";
  AppPaths p;
  p.apps_dir = (portal / "apps").string();
  p.data_dir = (portal / "appdata").string();
  p.logs_dir = (portal / "logs").string();
  p.cache_dir = (portal / "cache" / "apps").string();
  p.runner = (portal / "app_runner.sh").string();
  p.autostart = (portal / "apps" / "autostart.list").string();
  p.legacy_dir = (root / "Apps").string();
  return p;
}

std::string InstalledApp::display_name(const std::string& lang) const {
  if (kind == InstalledKind::Package) return manifest.name.get(lang);
  return legacy_name.empty() ? id : legacy_name;
}

void recover_interrupted_installs(const std::string& data_root) {
  const AppPaths paths = AppPaths::for_root(data_root);
  std::error_code ec;
  if (!fs::is_directory(paths.apps_dir, ec)) return;
  std::vector<fs::path> entries;
  for (fs::directory_iterator it_e(paths.apps_dir, ec), end_e; it_e != end_e; it_e.increment(ec)) {
    const auto& e = *it_e;
    entries.push_back(e.path());
  }
  for (const auto& p : entries) {
    const std::string name = p.filename().string();
    if (name.rfind(".staging-", 0) == 0) {
      fs::remove_all(p, ec);
    } else if (name.rfind(".old-", 0) == 0) {
      const fs::path current = fs::path(paths.apps_dir) / name.substr(5);
      if (fs::exists(current / "app.json", ec)) {
        fs::remove_all(p, ec);
      } else {
        fs::remove_all(current, ec);
        fs::rename(p, current, ec);
        app_log(data_root, "restored " + current.filename().string() + " after an interrupted install");
      }
    }
  }
}

std::vector<InstalledApp> discover_installed_apps(const std::string& data_root) {
  const AppPaths paths = AppPaths::for_root(data_root);
  std::vector<InstalledApp> apps;
  std::error_code ec;

  if (fs::is_directory(paths.apps_dir, ec)) {
    for (fs::directory_iterator it_entry(paths.apps_dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
      const auto& entry = *it_entry;
      if (!entry.is_directory(ec)) continue;
      const std::string name = entry.path().filename().string();
      if (name.empty() || name[0] == '.') continue;  // staging / old copies
      InstalledApp a;
      std::string err;
      if (!load_app_manifest_file((entry.path() / "app.json").string(), a.manifest, err)) continue;
      if (a.manifest.id != name) continue;
      a.kind = InstalledKind::Package;
      a.id = a.manifest.id;
      a.dir = entry.path().string();
      if (fs::exists(entry.path() / "icon.png", ec)) a.icon_path = (entry.path() / "icon.png").string();
      apps.push_back(std::move(a));
    }
  }

  if (fs::is_directory(paths.legacy_dir, ec)) {
    for (fs::directory_iterator it_entry(paths.legacy_dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
      const auto& entry = *it_entry;
      if (!entry.is_directory(ec)) continue;
      const std::string name = entry.path().filename().string();
      // PortalOS itself, the stock guide, and the stock tools PortalOS
      // replaces with its own screens.
      if (name == "PortalOS" || name == "user_guide" || name == "InputTester" ||
          name == "KeyMapper" || name.empty() || name[0] == '.') {
        continue;
      }
      // Installed and started by a package (e.g. PortMaster, which needs
      // this fixed place): listed as that package, not as an old app.
      if (fs::exists(entry.path() / ".portalos-managed", ec)) continue;
      std::string script;
      if (fs::exists(entry.path() / "launch.sh", ec)) script = "launch.sh";
      else if (fs::exists(entry.path() / "PortMaster.sh", ec)) script = "PortMaster.sh";
      else continue;
      InstalledApp a;
      a.kind = InstalledKind::Legacy;
      a.id = name;
      a.dir = entry.path().string();
      a.legacy_launch = script;
      a.legacy_name = name;
      // Stock TrimUI apps describe themselves in config.json ("label", "icon").
      JsonValue cfg;
      if (JsonValue::parse(read_file((entry.path() / "config.json").string()), cfg)) {
        if (!cfg["label"].as_string().empty()) a.legacy_name = cfg["label"].as_string();
        const std::string icon = cfg["icon"].as_string();
        if (!icon.empty() && is_safe_rel_path(icon) && fs::exists(entry.path() / icon, ec)) {
          a.icon_path = (entry.path() / icon).string();
        }
      }
      const auto& repl = legacy_replacements();
      if (auto it = repl.find(name); it != repl.end()) a.replaced_by = it->second;
      apps.push_back(std::move(a));
    }
  }

  std::sort(apps.begin(), apps.end(), [](const InstalledApp& a, const InstalledApp& b) {
    if (a.kind != b.kind) return a.kind == InstalledKind::Package;
    std::string an = a.display_name("en"), bn = b.display_name("en");
    std::transform(an.begin(), an.end(), an.begin(), [](unsigned char c) { return std::tolower(c); });
    std::transform(bn.begin(), bn.end(), bn.begin(), [](unsigned char c) { return std::tolower(c); });
    return an < bn;
  });
  return apps;
}

std::vector<CatalogApp> load_app_catalog(const std::string& data_root,
                                         const std::string& assets_root) {
  const AppPaths paths = AppPaths::for_root(data_root);
  std::vector<CatalogApp> list;
  std::string err;
  const std::string cached = read_file((fs::path(paths.cache_dir) / "catalog.json").string());
  if (!cached.empty() && parse_app_catalog(cached, list, err)) return list;
  const std::string bundled = read_file((fs::path(assets_root) / "app_store" / "catalog.json").string());
  if (!bundled.empty() && parse_app_catalog(bundled, list, err)) return list;
  return {};
}

bool fetch_app_catalog(const std::string& url, const std::string& data_root, std::string& err) {
  if (url.empty()) {
    err = "no catalog URL";
    return false;
  }
  const AppPaths paths = AppPaths::for_root(data_root);
  std::error_code ec;
  fs::create_directories(paths.cache_dir, ec);
  const fs::path final_path = fs::path(paths.cache_dir) / "catalog.json";
  const fs::path tmp = fs::path(paths.cache_dir) / "catalog.json.tmp";
  const std::string cmd = "curl -fsSL --connect-timeout 8 --max-time 30 -o " +
                          shell_quote(tmp.string()) + " " + shell_quote(url) + " >/dev/null 2>&1";
  const int rc = std::system(cmd.c_str());
  if (rc != 0) {
    fs::remove(tmp, ec);
    err = "catalog download failed (curl " + std::to_string(exit_code_of(rc)) + ")";
    app_log(data_root, err + ": " + url);
    return false;
  }
  std::vector<CatalogApp> parsed;
  if (!parse_app_catalog(read_file(tmp.string()), parsed, err)) {
    fs::remove(tmp, ec);
    app_log(data_root, err);
    return false;
  }
  fs::rename(tmp, final_path, ec);
  if (ec) {
    err = "cannot store catalog";
    return false;
  }
  return true;
}

std::string cached_icon_path(const CatalogApp& app, const std::string& data_root) {
  const AppPaths paths = AppPaths::for_root(data_root);
  const fs::path p = fs::path(paths.cache_dir) / "icons" / (app.manifest.id + "-" + app.manifest.version + ".png");
  std::error_code ec;
  return fs::exists(p, ec) ? p.string() : std::string();
}

bool fetch_app_icon(const CatalogApp& app, const std::string& data_root) {
  if (app.icon_url.empty()) return false;
  const AppPaths paths = AppPaths::for_root(data_root);
  const fs::path dir = fs::path(paths.cache_dir) / "icons";
  const fs::path p = dir / (app.manifest.id + "-" + app.manifest.version + ".png");
  std::error_code ec;
  if (fs::exists(p, ec)) return true;
  fs::create_directories(dir, ec);
  const fs::path tmp = p.string() + ".tmp";
  const std::string cmd = "curl -fsSL --connect-timeout 8 --max-time 20 --max-filesize 524288 -o " +
                          shell_quote(tmp.string()) + " " + shell_quote(app.icon_url) +
                          " >/dev/null 2>&1";
  if (std::system(cmd.c_str()) != 0) {
    fs::remove(tmp, ec);
    return false;
  }
  fs::rename(tmp, p, ec);
  return !ec;
}

bool install_app_zip(const std::string& zip_path, const std::string& data_root,
                     const std::string& expected_id, std::string& err) {
  const AppPaths paths = AppPaths::for_root(data_root);
  std::error_code ec;
  fs::create_directories(paths.apps_dir, ec);

  std::vector<std::string> names;
  if (!list_zip_entries(zip_path, names) || names.empty()) {
    err = "not a valid zip package";
    return false;
  }
  for (const auto& n : names) {
    if (!is_safe_rel_path(n)) {
      err = "package contains an unsafe path: " + n;
      return false;
    }
  }

  const std::string tag = expected_id.empty() ? std::string("pkg") : expected_id;
  const fs::path staging = fs::path(paths.apps_dir) / (".staging-" + tag);
  fs::remove_all(staging, ec);
  fs::create_directories(staging, ec);
  if (!extract_zip_native(zip_path, staging, err)) {
    fs::remove_all(staging, ec);
    return false;
  }

  // app.json at the top, or inside a single top-level folder.
  fs::path root = staging;
  if (!fs::exists(root / "app.json", ec)) {
    fs::path only;
    int dirs = 0;
    for (fs::directory_iterator it_e(staging, ec), end_e; it_e != end_e; it_e.increment(ec)) {
      const auto& e = *it_e;
      if (e.is_directory(ec)) {
        only = e.path();
        ++dirs;
      }
    }
    if (dirs == 1 && fs::exists(only / "app.json", ec)) root = only;
  }

  AppManifest m;
  if (!load_app_manifest_file((root / "app.json").string(), m, err)) {
    fs::remove_all(staging, ec);
    return false;
  }
  if (!expected_id.empty() && m.id != expected_id) {
    fs::remove_all(staging, ec);
    err = "package id \"" + m.id + "\" does not match \"" + expected_id + "\"";
    return false;
  }
  if (!app_is_compatible(m)) {
    fs::remove_all(staging, ec);
    err = "needs PortalOS " + m.min_portalos + " or newer";
    return false;
  }
  for (const std::string& script :
       {m.launch, m.service_start, m.service_stop, m.service_status}) {
    if (!script.empty() && !fs::exists(root / script, ec)) {
      fs::remove_all(staging, ec);
      err = "script missing in package: " + script;
      return false;
    }
  }

  const fs::path final_dir = fs::path(paths.apps_dir) / m.id;
  const fs::path old_dir = fs::path(paths.apps_dir) / (".old-" + m.id);
  fs::remove_all(old_dir, ec);
  if (fs::exists(final_dir, ec)) {
    fs::rename(final_dir, old_dir, ec);
    if (ec) {
      fs::remove_all(staging, ec);
      err = "cannot replace the installed version";
      return false;
    }
  }
  fs::rename(root, final_dir, ec);
  if (ec) {
    // Put the previous version back.
    std::error_code ec2;
    if (fs::exists(old_dir, ec2)) fs::rename(old_dir, final_dir, ec2);
    fs::remove_all(staging, ec2);
    err = "cannot move the app into place";
    return false;
  }
  fs::remove_all(old_dir, ec);
  fs::remove_all(staging, ec);
  fs::create_directories(fs::path(paths.data_dir) / m.id, ec);

  // FAT32 has no permission bits on the device; on other filesystems make
  // scripts and bundled programs executable.
  const std::string chmod_cmd = "chmod -R u+rwX " + shell_quote(final_dir.string()) +
                                " >/dev/null 2>&1; find " + shell_quote(final_dir.string()) +
                                " \\( -name '*.sh' -o -path '*/bin/*' \\) -type f "
                                "-exec chmod +x {} + >/dev/null 2>&1";
  if (std::system(chmod_cmd.c_str()) != 0) {
    // not fatal
  }
  app_log(data_root, "installed " + m.id + " " + m.version);
  return true;
}

bool install_catalog_app(const CatalogApp& app, const std::string& data_root, std::string& err) {
  if (!app.downloadable()) {
    err = "no download available yet";
    return false;
  }
  if (!app_is_compatible(app.manifest)) {
    err = "needs PortalOS " + app.manifest.min_portalos + " or newer";
    return false;
  }
  const AppPaths paths = AppPaths::for_root(data_root);
  std::error_code ec;
  fs::create_directories(paths.cache_dir, ec);
  const fs::path zip = fs::path(paths.cache_dir) / (app.manifest.id + ".zip");
  fs::remove(zip, ec);
  const std::string err_file = (fs::path(paths.cache_dir) / "curl.err").string();
  const std::string cmd = "curl -fsSL --connect-timeout 15 --max-time 1800 -o " +
                          shell_quote(zip.string()) + " " + shell_quote(app.download_url) +
                          " >/dev/null 2>" + shell_quote(err_file);
  app_log(data_root, "download " + app.manifest.id + " " + app.download_url);
  const int rc = std::system(cmd.c_str());
  if (rc != 0) {
    app_log(data_root, "  curl exit " + std::to_string(exit_code_of(rc)) + ": " + read_file(err_file));
    fs::remove(zip, ec);
    err = "download failed (is Wi-Fi on?)";
    return false;
  }
  const std::string actual = sha256_file_hex(zip.string());
  if (actual != app.sha256) {
    app_log(data_root, "  sha256 mismatch: got " + actual + ", expected " + app.sha256);
    fs::remove(zip, ec);
    err = "checksum mismatch (corrupted download)";
    return false;
  }
  const bool ok = install_app_zip(zip.string(), data_root, app.manifest.id, err);
  if (!ok) app_log(data_root, "  install failed: " + err);
  fs::remove(zip, ec);
  return ok;
}

bool uninstall_app(const std::string& id, const std::string& data_root, bool remove_data,
                   std::string& err) {
  if (!is_valid_app_id(id)) {
    err = "invalid id";
    return false;
  }
  const AppPaths paths = AppPaths::for_root(data_root);
  std::error_code ec;
  const fs::path dir = fs::path(paths.apps_dir) / id;
  if (!fs::exists(dir, ec)) {
    err = "not installed";
    return false;
  }
  fs::remove_all(dir, ec);
  if (ec) {
    err = "cannot remove app files";
    return false;
  }
  if (remove_data) fs::remove_all(fs::path(paths.data_dir) / id, ec);
  InstalledApp stub;
  stub.id = id;
  set_autostart(stub, data_root, false);
  app_log(data_root, "uninstalled " + id);
  return true;
}

std::string app_runner_command(const std::string& data_root, const std::string& mode,
                               const std::string& app_dir, const std::string& script,
                               const std::string& lang) {
  const AppPaths paths = AppPaths::for_root(data_root);
  return "PORTAL_SDCARD=" + shell_quote(data_root) + " PORTAL_LANG=" + shell_quote(lang) +
         " sh " + shell_quote(paths.runner) + " " + mode + " " + shell_quote(app_dir) + " " +
         shell_quote(script) + " </dev/null >/dev/null 2>&1";
}

bool service_start(const InstalledApp& app, const std::string& data_root, const std::string& lang,
                   std::string& err) {
  if (!app.is_service()) {
    err = "not a service";
    return false;
  }
  const int rc = std::system(
      app_runner_command(data_root, "start", app.dir, app.manifest.service_start, lang).c_str());
  if (rc != 0) {
    err = "start script failed (exit " + std::to_string(exit_code_of(rc)) + ")";
    return false;
  }
  return true;
}

bool service_stop(const InstalledApp& app, const std::string& data_root, const std::string& lang) {
  if (!app.is_service()) return false;
  return std::system(
             app_runner_command(data_root, "stop", app.dir, app.manifest.service_stop, lang).c_str()) == 0;
}

bool service_running(const InstalledApp& app, const std::string& data_root) {
  if (!app.is_service()) return false;
  // The runner runs the status script, or checks the flag it set on start.
  const std::string script =
      app.manifest.service_status.empty() ? std::string("-") : app.manifest.service_status;
  return std::system(app_runner_command(data_root, "status", app.dir, script, "en").c_str()) == 0;
}

std::string service_info_text(const InstalledApp& app, const std::string& ip,
                              const std::string& data_root) {
  std::string s = app.manifest.service_info;
  if (!data_root.empty()) {
    std::ifstream in(fs::path(AppPaths::for_root(data_root).data_dir) / app.id / "service-info.txt");
    std::string line;
    if (std::getline(in, line)) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
      if (!line.empty()) s = line;
    }
  }
  const std::string key = "{ip}";
  for (auto pos = s.find(key); pos != std::string::npos; pos = s.find(key, pos + ip.size())) {
    s.replace(pos, key.size(), ip);
  }
  return s;
}

std::set<std::string> load_autostart(const std::string& data_root) {
  std::set<std::string> ids;
  std::ifstream in(AppPaths::for_root(data_root).autostart);
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream ls(line);
    std::string id;
    if (ls >> id && is_valid_app_id(id)) ids.insert(id);
  }
  return ids;
}

bool set_autostart(const InstalledApp& app, const std::string& data_root, bool enabled) {
  const AppPaths paths = AppPaths::for_root(data_root);
  // Lines: "<id> <start script>", read by runportal.sh at boot.
  std::vector<std::string> lines;
  {
    std::ifstream in(paths.autostart);
    std::string line;
    while (std::getline(in, line)) {
      std::istringstream ls(line);
      std::string id;
      if (!(ls >> id) || id == app.id) continue;
      lines.push_back(line);
    }
  }
  if (enabled) {
    if (!app.is_service() || !is_safe_rel_path(app.manifest.service_start)) return false;
    lines.push_back(app.id + " " + app.manifest.service_start);
  }
  std::error_code ec;
  fs::create_directories(fs::path(paths.autostart).parent_path(), ec);
  std::string data;
  for (const auto& l : lines) data += l + "\n";
  return write_file_atomic(paths.autostart, data);
}

bool write_app_launch_request(const std::string& app_dir, const std::string& script,
                              const std::string& lang) {
  std::ofstream out(kAppLaunchRequest, std::ios::trunc);
  if (!out.is_open()) return false;
  out << app_dir << "\n" << script << "\n" << lang << "\n";
  return out.good();
}

void app_log(const std::string& data_root, const std::string& line) {
  const AppPaths paths = AppPaths::for_root(data_root);
  std::error_code ec;
  fs::create_directories(paths.logs_dir, ec);
  const fs::path log = fs::path(paths.logs_dir) / "appstore.log";
  if (fs::exists(log, ec) && fs::file_size(log, ec) > 256 * 1024) fs::remove(log, ec);
  std::ofstream out(log, std::ios::app);
  if (!out.is_open()) return;
  char ts[32] = {0};
  const std::time_t now = std::time(nullptr);
  std::strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
  out << ts << "  " << line << "\n";
}

}  // namespace portal
