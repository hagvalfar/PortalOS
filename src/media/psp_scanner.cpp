#include "media/psp_scanner.hpp"
#include "core/hardware.hpp"

#include <unistd.h>

#include <sys/wait.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace portal {
namespace {

constexpr uint32_t kIsoSectorSize = 2048;

uint16_t read_u16_le(const uint8_t* p) {
  return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t read_u32_le(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

std::string lower_ext(const std::filesystem::path& p) {
  std::string ext = p.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return ext;
}

std::string upper_copy(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return s;
}

std::string sanitize_id(const std::string& s) {
  std::string out;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '_') {
      out.push_back(static_cast<char>(c));
    }
  }
  return out.empty() ? "UNKNOWN" : out;
}

struct IsoDirEntry {
  uint32_t lba = 0;
  uint32_t size = 0;
  bool is_dir = false;
  std::string name;
};

bool read_bytes_at(std::ifstream& in, uint64_t offset, uint32_t size, std::vector<uint8_t>& out) {
  out.resize(size);
  in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
  if (!in.good()) return false;
  in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size));
  return in.good() || static_cast<uint32_t>(in.gcount()) == size;
}

std::vector<IsoDirEntry> read_iso_dir(std::ifstream& in, uint32_t dir_lba, uint32_t dir_size) {
  std::vector<IsoDirEntry> entries;
  if (dir_size == 0 || dir_size > 4 * 1024 * 1024) return entries;

  std::vector<uint8_t> buf;
  if (!read_bytes_at(in, static_cast<uint64_t>(dir_lba) * kIsoSectorSize, dir_size, buf)) {
    return entries;
  }

  uint32_t offset = 0;
  while (offset + 33 <= buf.size()) {
    const uint8_t rec_len = buf[offset];
    if (rec_len == 0) {
      // Advance to next 2048-byte sector boundary
      const uint32_t next_sec = ((offset / kIsoSectorSize) + 1) * kIsoSectorSize;
      if (next_sec <= offset || next_sec >= buf.size()) break;
      offset = next_sec;
      continue;
    }
    if (offset + rec_len > buf.size() || rec_len < 33) break;

    const uint32_t lba = read_u32_le(&buf[offset + 2]);
    const uint32_t size = read_u32_le(&buf[offset + 10]);
    const uint8_t flags = buf[offset + 25];
    const uint8_t name_len = buf[offset + 32];
    if (offset + 33 + name_len <= buf.size() && name_len > 0) {
      std::string name(reinterpret_cast<const char*>(&buf[offset + 33]), name_len);
      // Skip '.' (0x00) and '..' (0x01)
      if (!(name_len == 1 && (buf[offset + 33] == 0x00 || buf[offset + 33] == 0x01))) {
        const auto semi = name.find(';');
        if (semi != std::string::npos) {
          name.resize(semi);
        }
        entries.push_back(IsoDirEntry{lba, size, (flags & 0x02) != 0, upper_copy(name)});
      }
    }
    offset += rec_len;
  }
  return entries;
}

bool find_iso_file(const std::vector<IsoDirEntry>& dir,
                   const std::string& target_upper,
                   IsoDirEntry& found) {
  for (const auto& e : dir) {
    if (e.name == target_upper) {
      found = e;
      return true;
    }
  }
  return false;
}

bool write_binary_file(const std::filesystem::path& path, const std::vector<uint8_t>& data) {
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out.is_open()) return false;
  out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
  return out.good();
}

std::string url_encode(const std::string& s) {
  static const char kHex[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(s.size() * 2);
  for (unsigned char c : s) {
    if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(kHex[(c >> 4) & 0x0F]);
      out.push_back(kHex[c & 0x0F]);
    }
  }
  return out;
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

bool is_valid_png_file(const std::filesystem::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in.is_open()) return false;
  uint8_t sig[8] = {};
  in.read(reinterpret_cast<char*>(sig), 8);
  if (in.gcount() != 8) return false;
  static constexpr uint8_t kPngSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  return std::memcmp(sig, kPngSig, 8) == 0;
}

}  // namespace

PspSfoInfo parse_param_sfo(const std::vector<uint8_t>& data) {
  PspSfoInfo info;
  if (data.size() < 20) return info;
  if (data[0] != 0x00 || data[1] != 'P' || data[2] != 'S' || data[3] != 'F') {
    return info;
  }

  const uint32_t key_table_start = read_u32_le(&data[8]);
  const uint32_t data_table_start = read_u32_le(&data[12]);
  const uint32_t entry_count = read_u32_le(&data[16]);

  if (key_table_start >= data.size() || data_table_start > data.size() ||
      20 + static_cast<uint64_t>(entry_count) * 16 > data.size()) {
    return info;
  }

  for (uint32_t i = 0; i < entry_count; ++i) {
    const uint8_t* rec = &data[20 + i * 16];
    const uint16_t key_offset = read_u16_le(rec);
    const uint16_t data_fmt = read_u16_le(rec + 2);
    const uint32_t data_len = read_u32_le(rec + 4);
    const uint32_t data_offset = read_u32_le(rec + 12);

    const uint64_t key_abs = static_cast<uint64_t>(key_table_start) + key_offset;
    const uint64_t val_abs = static_cast<uint64_t>(data_table_start) + data_offset;
    if (key_abs >= data.size() || val_abs + data_len > data.size()) continue;

    const char* key_ptr = reinterpret_cast<const char*>(&data[key_abs]);
    const size_t max_key_len = data.size() - static_cast<size_t>(key_abs);
    const size_t actual_key_len = strnlen(key_ptr, max_key_len);
    const std::string key(key_ptr, actual_key_len);

    if (data_fmt == 0x0204 && data_len > 0) {
      // UTF-8 string
      std::string val(reinterpret_cast<const char*>(&data[val_abs]), data_len);
      while (!val.empty() && val.back() == '\0') val.pop_back();
      if (key == "TITLE") info.title = val;
      else if (key == "DISC_ID") info.disc_id = val;
      else if (key == "PSP_SYSTEM_VER") info.system_version = val;
    } else if (data_fmt == 0x0404 && data_len >= 4) {
      const uint32_t val = read_u32_le(&data[val_abs]);
      if (key == "PARENTAL_LEVEL") info.parental_level = val;
    }
  }

  info.valid = !info.title.empty() || !info.disc_id.empty();
  return info;
}

bool extract_iso_metadata(const std::string& iso_path,
                          const std::string& cache_root,
                          PspGameEntry& out) {
  std::ifstream in(iso_path, std::ios::binary);
  if (!in.is_open()) return false;

  // Primary Volume Descriptor starts at sector 16 (offset 32768)
  std::vector<uint8_t> pvd;
  if (!read_bytes_at(in, 16ULL * kIsoSectorSize, kIsoSectorSize, pvd)) return false;
  if (pvd[0] != 0x01 || std::memcmp(&pvd[1], "CD001", 5) != 0) return false;

  const uint32_t root_lba = read_u32_le(&pvd[156 + 2]);
  const uint32_t root_size = read_u32_le(&pvd[156 + 10]);

  const auto root_entries = read_iso_dir(in, root_lba, root_size);
  IsoDirEntry psp_game_dir;
  if (!find_iso_file(root_entries, "PSP_GAME", psp_game_dir) || !psp_game_dir.is_dir) {
    return false;
  }

  const auto game_entries = read_iso_dir(in, psp_game_dir.lba, psp_game_dir.size);
  IsoDirEntry sfo_entry;
  if (find_iso_file(game_entries, "PARAM.SFO", sfo_entry) &&
      sfo_entry.size > 0 && sfo_entry.size < 1024 * 1024) {
    std::vector<uint8_t> sfo_buf;
    if (read_bytes_at(in, static_cast<uint64_t>(sfo_entry.lba) * kIsoSectorSize, sfo_entry.size,
                      sfo_buf)) {
      const PspSfoInfo info = parse_param_sfo(sfo_buf);
      if (info.valid) {
        if (!info.title.empty()) out.title = info.title;
        if (!info.disc_id.empty()) out.disc_id = info.disc_id;
        out.system_version = info.system_version;
      }
    }
  }

  const std::string id_dir =
      sanitize_id(out.disc_id.empty() ? std::filesystem::path(iso_path).stem().string()
                                      : out.disc_id);
  const std::filesystem::path game_cache = std::filesystem::path(cache_root) / id_dir;

  IsoDirEntry icon_entry;
  if (find_iso_file(game_entries, "ICON0.PNG", icon_entry) &&
      icon_entry.size > 0 && icon_entry.size < 4 * 1024 * 1024) {
    const auto dest = game_cache / "ICON0.PNG";
    if (!path_exists(dest)) {
      std::vector<uint8_t> png;
      if (read_bytes_at(in, static_cast<uint64_t>(icon_entry.lba) * kIsoSectorSize,
                        icon_entry.size, png)) {
        write_binary_file(dest, png);
      }
    }
    if (path_exists(dest)) out.icon_path = dest.string();
  }

  IsoDirEntry pic1_entry;
  if (find_iso_file(game_entries, "PIC1.PNG", pic1_entry) &&
      pic1_entry.size > 0 && pic1_entry.size < 8 * 1024 * 1024) {
    const auto dest = game_cache / "PIC1.PNG";
    if (!path_exists(dest)) {
      std::vector<uint8_t> png;
      if (read_bytes_at(in, static_cast<uint64_t>(pic1_entry.lba) * kIsoSectorSize,
                        pic1_entry.size, png)) {
        write_binary_file(dest, png);
      }
    }
    if (path_exists(dest)) out.pic1_path = dest.string();
  }

  return true;
}

namespace {

// cache/games.idx: what was read from each ISO, so later boots only open
// new or changed images. One line per game, tab-separated:
//   path, size, mtime, title, disc id, system version, ICON0, PIC1
constexpr const char* kGameIndexHeader = "portalos-games 1";

struct IndexedGame {
  uint64_t size = 0;
  long long mtime = 0;
  std::string title, disc_id, system_version, icon_path, pic1_path;
};

std::string index_field(std::string s) {
  for (char& c : s) {
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  }
  return s;
}

long long mtime_of(const std::filesystem::directory_entry& e) {
  std::error_code ec;
  const auto t = e.last_write_time(ec);
  return ec ? 0 : static_cast<long long>(t.time_since_epoch().count());
}

std::unordered_map<std::string, IndexedGame> load_game_index(const std::filesystem::path& file) {
  std::unordered_map<std::string, IndexedGame> idx;
  std::ifstream in(file);
  std::string line;
  if (!std::getline(in, line) || line != kGameIndexHeader) return idx;
  while (std::getline(in, line)) {
    std::vector<std::string> f;
    std::size_t start = 0;
    for (;;) {
      const auto tab = line.find('\t', start);
      f.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
      if (tab == std::string::npos) break;
      start = tab + 1;
    }
    if (f.size() != 8) continue;
    IndexedGame g;
    try {
      g.size = std::stoull(f[1]);
      g.mtime = std::stoll(f[2]);
    } catch (...) {
      continue;
    }
    g.title = f[3];
    g.disc_id = f[4];
    g.system_version = f[5];
    g.icon_path = f[6];
    g.pic1_path = f[7];
    idx.emplace(f[0], std::move(g));
  }
  return idx;
}

}  // namespace

namespace {

// Text of the first <tag>...</tag> in [from, to), trimmed; empty if none.
std::string xml_child(const std::string& xml, std::size_t from, std::size_t to, const std::string& tag) {
  const std::string open = "<" + tag + ">", close = "</" + tag + ">";
  const auto a = xml.find(open, from);
  if (a == std::string::npos || a >= to) return {};
  const auto b = xml.find(close, a);
  if (b == std::string::npos || b > to) return {};
  std::string v = xml.substr(a + open.size(), b - a - open.size());
  const auto first = v.find_first_not_of(" \t\r\n");
  const auto last = v.find_last_not_of(" \t\r\n");
  if (first == std::string::npos) return {};
  v = v.substr(first, last - first + 1);
  // The few entities gameinfo files use.
  const std::pair<const char*, const char*> ents[] = {
      {"&amp;", "&"}, {"&apos;", "'"}, {"&quot;", "\""}, {"&lt;", "<"}, {"&gt;", ">"}};
  for (const auto& [from_s, to_s] : ents) {
    for (std::size_t p = v.find(from_s); p != std::string::npos; p = v.find(from_s, p + 1)) {
      v.replace(p, std::strlen(from_s), to_s);
    }
  }
  return v;
}

std::string strip_dot_slash(std::string s) {
  if (s.rfind("./", 0) == 0) s.erase(0, 2);
  return s;
}

}  // namespace

std::vector<PspGameEntry> scan_ports(const std::string& data_root) {
  namespace fs = std::filesystem;
  std::vector<PspGameEntry> ports;
  const fs::path dir = fs::path(data_root) / "Data" / "ports";
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) return ports;

  // script file name -> (title, image path)
  std::unordered_map<std::string, std::pair<std::string, std::string>> info;
  std::vector<fs::path> scripts;
  for (fs::directory_iterator it(dir, ec), end; it != end; it.increment(ec)) {
    const fs::path p = it->path();
    std::error_code tec;
    if (it->is_directory(tec)) {
      std::ifstream in(p / "gameinfo.xml", std::ios::binary);
      if (!in.is_open()) continue;
      std::stringstream ss;
      ss << in.rdbuf();
      const std::string xml = ss.str();
      for (std::size_t g = xml.find("<game>"); g != std::string::npos; g = xml.find("<game>", g + 1)) {
        const std::size_t ge = xml.find("</game>", g);
        if (ge == std::string::npos) break;
        const std::string script = strip_dot_slash(xml_child(xml, g, ge, "path"));
        if (script.empty() || script.find('/') != std::string::npos) continue;
        std::string image = strip_dot_slash(xml_child(xml, g, ge, "image"));
        if (!image.empty() && (image.find("..") != std::string::npos || !path_exists(dir / image))) image.clear();
        info[script] = {xml_child(xml, g, ge, "name"), image.empty() ? "" : (dir / image).string()};
      }
    } else if (p.extension() == ".sh" && it->is_regular_file(tec)) {
      scripts.push_back(p);
    }
  }
  for (const auto& script : scripts) {
    PspGameEntry e;
    e.path = script.string();
    e.format = "Port";
    e.title = script.stem().string();
    if (auto it = info.find(script.filename().string()); it != info.end()) {
      if (!it->second.first.empty()) e.title = it->second.first;
      e.icon_path = it->second.second;
    }
    ports.push_back(std::move(e));
  }
  std::sort(ports.begin(), ports.end(), [](const PspGameEntry& a, const PspGameEntry& b) {
    return a.title < b.title;
  });
  return ports;
}

std::vector<PspGameEntry> scan_psp_games(const std::string& data_root) {
  namespace fs = std::filesystem;
  std::vector<PspGameEntry> games;
  std::error_code ec;

  const fs::path root(data_root);
  const std::string cache_root = (root / "cache").string();
  const fs::path index_file = root / "cache" / "games.idx";
  const auto index = load_game_index(index_file);
  std::ostringstream new_index;
  new_index << kGameIndexHeader << "\n";
  bool index_changed = false;
  std::size_t indexed = 0;

  const std::array<fs::path, 2> iso_dirs = {{root / "ISO", root / "Roms" / "PSP"}};
  for (const auto& iso_dir : iso_dirs) {
    if (!fs::is_directory(iso_dir, ec)) continue;
    // Not a range-for: its increment throws on an I/O error, this one
    // reports it in ec and the scan stops at that point instead of crashing.
    fs::recursive_directory_iterator it(iso_dir, fs::directory_options::skip_permission_denied, ec);
    for (; it != fs::recursive_directory_iterator(); it.increment(ec)) {
      const auto& entry = *it;
      if (!entry.is_regular_file(ec)) continue;
      const std::string ext = lower_ext(entry.path());
      if (ext != ".iso" && ext != ".cso" && ext != ".chd") continue;

      PspGameEntry g;
      g.path = entry.path().string();
      g.title = entry.path().stem().string();
      g.size_bytes = entry.file_size(ec);
      if (ext == ".iso") g.format = "ISO";
      else if (ext == ".cso") g.format = "CSO";
      else g.format = "CHD";
      const long long mtime = mtime_of(entry);

      const auto known = index.find(g.path);
      if (known != index.end() && known->second.size == g.size_bytes &&
          known->second.mtime == mtime) {
        const IndexedGame& k = known->second;
        if (!k.title.empty()) g.title = k.title;
        g.disc_id = k.disc_id;
        g.system_version = k.system_version;
        if (!k.icon_path.empty() && fs::exists(k.icon_path, ec)) g.icon_path = k.icon_path;
        if (!k.pic1_path.empty() && fs::exists(k.pic1_path, ec)) g.pic1_path = k.pic1_path;
      } else {
        index_changed = true;
        if (ext == ".iso") extract_iso_metadata(g.path, cache_root, g);
      }
      ++indexed;
      new_index << index_field(g.path) << '\t' << g.size_bytes << '\t' << mtime << '\t'
                << index_field(g.title) << '\t' << index_field(g.disc_id) << '\t'
                << index_field(g.system_version) << '\t' << index_field(g.icon_path) << '\t'
                << index_field(g.pic1_path) << '\n';

      if (g.icon_path.empty()) {
        const std::string id_dir = sanitize_id(
            g.disc_id.empty() ? entry.path().stem().string() : g.disc_id);
        const fs::path cached_boxart = fs::path(cache_root) / id_dir / "boxart.png";
        if (fs::exists(cached_boxart, ec) && is_valid_png_file(cached_boxart)) {
          g.icon_path = cached_boxart.string();
        }
      }
      games.push_back(std::move(g));
    }
    ec.clear();
  }
  if (indexed != index.size()) index_changed = true;  // games removed
  if (index_changed) {
    fs::create_directories(index_file.parent_path(), ec);
    const fs::path tmp = index_file.string() + ".tmp";
    {
      std::ofstream out(tmp, std::ios::trunc);
      out << new_index.str();
    }
    fs::rename(tmp, index_file, ec);
  }

  const fs::path psp_game_dir = root / "PSP" / "GAME";
  if (fs::is_directory(psp_game_dir, ec)) {
    fs::directory_iterator it(psp_game_dir, ec);
    for (; it != fs::directory_iterator(); it.increment(ec)) {
      const auto& dir = *it;
      if (!dir.is_directory(ec)) continue;
      const fs::path eboot = dir.path() / "EBOOT.PBP";
      if (fs::exists(eboot, ec)) {
        PspGameEntry g;
        g.path = eboot.string();
        g.title = dir.path().filename().string();
        g.format = "EBOOT";
        g.size_bytes = fs::file_size(eboot, ec);
        games.push_back(std::move(g));
      }
    }
  }

  std::sort(games.begin(), games.end(), [](const PspGameEntry& a, const PspGameEntry& b) {
    return a.title < b.title;
  });
  return games;
}

std::string normalize_libretro_title(const std::string& title) {
  std::string out;
  out.reserve(title.size());
  bool prev_space = false;
  for (unsigned char c : title) {
    if (c == '&' || c == '*' || c == '/' || c == ':' || c == '<' || c == '>' || c == '?' ||
        c == '\\' || c == '|') {
      out.push_back('_');
      prev_space = false;
    } else if (std::isspace(c)) {
      if (!prev_space && !out.empty()) {
        out.push_back(' ');
        prev_space = true;
      }
    } else {
      out.push_back(static_cast<char>(c));
      prev_space = false;
    }
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

bool scrape_psp_boxart(PspGameEntry& game, const std::string& data_root, bool force_retry,
                       const std::atomic<bool>* stop) {
  namespace fs = std::filesystem;
  std::error_code ec;

  if (!force_retry && !game.icon_path.empty() && fs::exists(game.icon_path, ec)) {
    return true;
  }

  const std::string id_dir =
      sanitize_id(game.disc_id.empty() ? fs::path(game.path).stem().string() : game.disc_id);
  const fs::path game_cache = fs::path(data_root) / "cache" / id_dir;
  const fs::path boxart_path = game_cache / "boxart.png";
  const fs::path notfound_marker = game_cache / ".notfound";

  if (!force_retry && fs::exists(boxart_path, ec) && is_valid_png_file(boxart_path)) {
    game.icon_path = boxart_path.string();
    return true;
  }
  if (!force_retry && fs::exists(notfound_marker, ec)) {
    return false;
  }

  fs::create_directories(game_cache, ec);
  const std::string clean_title = normalize_libretro_title(game.title);
  if (clean_title.empty()) return false;

  std::vector<std::string> candidates;
  candidates.push_back(clean_title);
  // If title has no region tag like (USA) or (Europe), try common PSP regions
  if (clean_title.find('(') == std::string::npos) {
    candidates.push_back(clean_title + " (USA)");
    candidates.push_back(clean_title + " (Europe)");
    candidates.push_back(clean_title + " (Japan)");
  }

  // Unique per call: the background scraper and a manual cover search may
  // work on the same game at once.
  static std::atomic<unsigned> tmp_seq{0};
  const fs::path tmp_png = game_cache / ("boxart." + std::to_string(::getpid()) + "-" +
                                         std::to_string(tmp_seq.fetch_add(1)) + ".tmp.png");
  const char* buckets[] = {"Named_Boxarts", "Named_Titles"};

  for (const char* bucket : buckets) {
    for (const auto& cand : candidates) {
      if (stop && stop->load()) return false;
      const std::string url =
          "https://thumbnails.libretro.com/Sony%20-%20PlayStation%20Portable/" +
          std::string(bucket) + "/" + url_encode(cand) + ".png";
      const std::string cmd = "curl -fsSL --connect-timeout 4 --max-time 8 -o " +
                              shell_quote(tmp_png.string()) + " " + shell_quote(url) +
                              " >/dev/null 2>&1";
      const int status = std::system(cmd.c_str());
      const int rc = (status != -1 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
      if (rc == 0 && is_valid_png_file(tmp_png)) {
        fs::rename(tmp_png, boxart_path, ec);
        fs::remove(notfound_marker, ec);
        game.icon_path = boxart_path.string();
        return true;
      }
      fs::remove(tmp_png, ec);
      // 22 = HTTP error (404: no such cover). Anything else (no network,
      // DNS, timeout) says nothing about the cover: try again another time.
      if (rc != 22 && rc != 0) return false;
    }
  }

  std::ofstream marker(notfound_marker, std::ios::trunc);
  return false;
}

}  // namespace portal
