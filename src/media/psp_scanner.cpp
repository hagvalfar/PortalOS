#include "media/psp_scanner.hpp"
#include "media/retro_scanner.hpp"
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
#include <functional>
#include <sstream>
#include <unordered_map>
#include <zlib.h>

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

uint64_t read_u64_le(const uint8_t* p) {
  return static_cast<uint64_t>(read_u32_le(p)) |
         (static_cast<uint64_t>(read_u32_le(p + 4)) << 32);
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

using ReadAtFn = std::function<bool(uint64_t offset, uint32_t size, std::vector<uint8_t>& out)>;

bool read_bytes_at(std::ifstream& in, uint64_t offset, uint32_t size, std::vector<uint8_t>& out) {
  out.resize(size);
  in.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
  if (!in.good()) return false;
  in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size));
  return in.good() || static_cast<uint32_t>(in.gcount()) == size;
}

class CsoStream {
 public:
  bool open(const std::string& path) {
    in_.open(path, std::ios::binary);
    if (!in_.is_open()) return false;
    uint8_t hdr[24] = {};
    in_.read(reinterpret_cast<char*>(hdr), 24);
    if (in_.gcount() != 24 || std::memcmp(hdr, "CISO", 4) != 0) return false;

    total_bytes_ = read_u64_le(&hdr[8]);
    block_size_ = read_u32_le(&hdr[16]);
    align_ = hdr[21];
    if (block_size_ == 0 || block_size_ > 1024 * 1024 || total_bytes_ == 0 || align_ > 16) {
      return false;
    }
    const uint64_t num_blocks = (total_bytes_ + block_size_ - 1) / block_size_;
    if (num_blocks == 0 || num_blocks > 4 * 1024 * 1024) return false;

    index_.resize(static_cast<size_t>(num_blocks + 1));
    std::vector<uint8_t> raw(index_.size() * 4);
    in_.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
    if (static_cast<size_t>(in_.gcount()) != raw.size()) return false;
    for (size_t i = 0; i < index_.size(); ++i) {
      index_[i] = read_u32_le(&raw[i * 4]);
    }
    return true;
  }

  bool read_at(uint64_t offset, uint32_t size, std::vector<uint8_t>& out) {
    if (offset + size > total_bytes_) return false;
    out.resize(size);
    uint32_t copied = 0;
    std::vector<uint8_t> block_buf(block_size_);

    while (copied < size) {
      const uint64_t cur = offset + copied;
      const uint64_t blk = cur / block_size_;
      const uint32_t blk_off = static_cast<uint32_t>(cur % block_size_);
      const uint32_t chunk = std::min<uint32_t>(size - copied, block_size_ - blk_off);

      if (!read_block(blk, block_buf)) return false;
      std::memcpy(&out[copied], &block_buf[blk_off], chunk);
      copied += chunk;
    }
    return true;
  }

 private:
  bool read_block(uint64_t blk, std::vector<uint8_t>& out_block) {
    if (blk + 1 >= index_.size()) return false;
    const uint32_t idx = index_[static_cast<size_t>(blk)];
    const uint32_t next_idx = index_[static_cast<size_t>(blk + 1)];
    const bool plain = (idx & 0x80000000U) != 0;
    const uint64_t pos = static_cast<uint64_t>(idx & 0x7FFFFFFFU) << align_;
    const uint64_t next_pos = static_cast<uint64_t>(next_idx & 0x7FFFFFFFU) << align_;

    if (plain) {
      in_.clear();
      in_.seekg(static_cast<std::streamoff>(pos), std::ios::beg);
      in_.read(reinterpret_cast<char*>(out_block.data()), static_cast<std::streamsize>(block_size_));
      return static_cast<uint32_t>(in_.gcount()) == block_size_;
    }

    if (next_pos <= pos || (next_pos - pos) > static_cast<uint64_t>(block_size_) * 2 + 64) {
      return false;
    }
    const uint32_t comp_len = static_cast<uint32_t>(next_pos - pos);
    std::vector<uint8_t> comp(comp_len);
    in_.clear();
    in_.seekg(static_cast<std::streamoff>(pos), std::ios::beg);
    in_.read(reinterpret_cast<char*>(comp.data()), static_cast<std::streamsize>(comp_len));
    if (static_cast<uint32_t>(in_.gcount()) != comp_len) return false;

    z_stream zs{};
    zs.next_in = comp.data();
    zs.avail_in = comp_len;
    zs.next_out = out_block.data();
    zs.avail_out = block_size_;
    if (inflateInit2(&zs, -15) != Z_OK) return false;
    const int rc = inflate(&zs, Z_FINISH);
    inflateEnd(&zs);
    return (rc == Z_STREAM_END || rc == Z_OK) && zs.total_out == block_size_;
  }

  std::ifstream in_;
  uint64_t total_bytes_ = 0;
  uint32_t block_size_ = 0;
  uint8_t align_ = 0;
  std::vector<uint32_t> index_;
};

std::vector<IsoDirEntry> read_iso_dir(const ReadAtFn& read_at, uint32_t dir_lba, uint32_t dir_size) {
  std::vector<IsoDirEntry> entries;
  if (dir_size == 0 || dir_size > 4 * 1024 * 1024) return entries;

  std::vector<uint8_t> buf;
  if (!read_at(static_cast<uint64_t>(dir_lba) * kIsoSectorSize, dir_size, buf)) {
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

bool extract_iso_metadata_from_reader(const ReadAtFn& read_at,
                                      const std::string& image_path,
                                      const std::string& cache_root,
                                      PspGameEntry& out) {
  // Primary Volume Descriptor starts at sector 16 (offset 32768)
  std::vector<uint8_t> pvd;
  if (!read_at(16ULL * kIsoSectorSize, kIsoSectorSize, pvd)) return false;
  if (pvd[0] != 0x01 || std::memcmp(&pvd[1], "CD001", 5) != 0) return false;

  const uint32_t root_lba = read_u32_le(&pvd[156 + 2]);
  const uint32_t root_size = read_u32_le(&pvd[156 + 10]);

  const auto root_entries = read_iso_dir(read_at, root_lba, root_size);
  IsoDirEntry psp_game_dir;
  if (!find_iso_file(root_entries, "PSP_GAME", psp_game_dir) || !psp_game_dir.is_dir) {
    return false;
  }

  const auto game_entries = read_iso_dir(read_at, psp_game_dir.lba, psp_game_dir.size);
  IsoDirEntry sfo_entry;
  if (find_iso_file(game_entries, "PARAM.SFO", sfo_entry) &&
      sfo_entry.size > 0 && sfo_entry.size < 1024 * 1024) {
    std::vector<uint8_t> sfo_buf;
    if (read_at(static_cast<uint64_t>(sfo_entry.lba) * kIsoSectorSize, sfo_entry.size, sfo_buf)) {
      const PspSfoInfo info = parse_param_sfo(sfo_buf);
      if (info.valid) {
        if (!info.title.empty()) out.title = info.title;
        if (!info.disc_id.empty()) out.disc_id = info.disc_id;
        out.system_version = info.system_version;
      }
    }
  }

  const std::string id_dir =
      sanitize_id(out.disc_id.empty() ? std::filesystem::path(image_path).stem().string()
                                      : out.disc_id);
  const std::filesystem::path game_cache = std::filesystem::path(cache_root) / id_dir;

  IsoDirEntry icon_entry;
  if (find_iso_file(game_entries, "ICON0.PNG", icon_entry) &&
      icon_entry.size > 0 && icon_entry.size < 4 * 1024 * 1024) {
    const auto dest = game_cache / "ICON0.PNG";
    if (!path_exists(dest)) {
      std::vector<uint8_t> png;
      if (read_at(static_cast<uint64_t>(icon_entry.lba) * kIsoSectorSize, icon_entry.size, png)) {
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
      if (read_at(static_cast<uint64_t>(pic1_entry.lba) * kIsoSectorSize, pic1_entry.size, png)) {
        write_binary_file(dest, png);
      }
    }
    if (path_exists(dest)) out.pic1_path = dest.string();
  }

  return true;
}

bool extract_iso_metadata(const std::string& iso_path,
                          const std::string& cache_root,
                          PspGameEntry& out) {
  std::ifstream in(iso_path, std::ios::binary);
  if (!in.is_open()) return false;
  ReadAtFn reader = [&in](uint64_t offset, uint32_t size, std::vector<uint8_t>& buf) {
    return read_bytes_at(in, offset, size, buf);
  };
  return extract_iso_metadata_from_reader(reader, iso_path, cache_root, out);
}

bool extract_cso_metadata(const std::string& cso_path,
                          const std::string& cache_root,
                          PspGameEntry& out) {
  CsoStream cso;
  if (!cso.open(cso_path)) return false;
  ReadAtFn reader = [&cso](uint64_t offset, uint32_t size, std::vector<uint8_t>& buf) {
    return cso.read_at(offset, size, buf);
  };
  return extract_iso_metadata_from_reader(reader, cso_path, cache_root, out);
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
    e.port_kind = "Ports";
    {
      std::ifstream in(script, std::ios::binary);
      char buf[512] = {};
      in.read(buf, sizeof(buf) - 1);
      const std::string head(buf, static_cast<std::size_t>(in.gcount()));
      if (head.find("# portalos-mkxp-z") != std::string::npos ||
          head.find("# portalos-easyrpg") != std::string::npos) {
        e.port_kind = "RPGMaker";
      } else if (head.find("# portalos-flycast") != std::string::npos) {
        e.port_kind = "DC";
      } else if (head.find("# portalos-drastic") != std::string::npos) {
        e.port_kind = "NDS";
      }
    }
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
      const bool needs_cso_rescan = (ext == ".cso" && known != index.end() &&
                                     known->second.disc_id.empty());
      if (known != index.end() && known->second.size == g.size_bytes &&
          known->second.mtime == mtime && !needs_cso_rescan) {
        const IndexedGame& k = known->second;
        if (!k.title.empty()) g.title = k.title;
        g.disc_id = k.disc_id;
        g.system_version = k.system_version;
        if (!k.icon_path.empty() && fs::exists(k.icon_path, ec)) g.icon_path = k.icon_path;
        if (!k.pic1_path.empty() && fs::exists(k.pic1_path, ec)) g.pic1_path = k.pic1_path;
      } else {
        index_changed = true;
        if (ext == ".iso") extract_iso_metadata(g.path, cache_root, g);
        else if (ext == ".cso") extract_cso_metadata(g.path, cache_root, g);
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

namespace {

enum class ThumbResult { Found, NotFound, Error };

// Tries the Libretro Thumbnails of `system` (e.g. "Nintendo - Game Boy
// Advance") for each candidate name, box art first, then title screens.
// Found: the PNG is at `dest`. NotFound: the server answered 404 for every
// candidate. Error: no network, DNS, timeout or stop requested; says
// nothing about the cover.
ThumbResult fetch_libretro_thumbnail(const std::string& system,
                                     const std::vector<std::string>& candidates,
                                     const std::filesystem::path& dest,
                                     const std::filesystem::path& tmp_dir,
                                     const std::atomic<bool>* stop) {
  namespace fs = std::filesystem;
  std::error_code ec;
  // Unique per call: the background scraper and a manual cover search may
  // work on the same game at once.
  static std::atomic<unsigned> tmp_seq{0};
  const fs::path tmp_png = tmp_dir / ("thumb." + std::to_string(::getpid()) + "-" +
                                      std::to_string(tmp_seq.fetch_add(1)) + ".tmp.png");
  // thumbnails.libretro.com serves nothing any more (empty index, 404 for
  // every cover, December 2026); the same images are in the
  // libretro-thumbnails repositories on GitHub, one per system, named like
  // the system with "_" for spaces.
  std::string repo = system;
  std::replace(repo.begin(), repo.end(), ' ', '_');
  const char* buckets[] = {"Named_Boxarts", "Named_Titles"};
  for (const char* bucket : buckets) {
    for (const auto& cand : candidates) {
      if (stop && stop->load()) return ThumbResult::Error;
      const std::string url = "https://raw.githubusercontent.com/libretro-thumbnails/" + repo +
                              "/master/" + std::string(bucket) + "/" + url_encode(cand) + ".png";
      const std::string cmd = "curl -fsSL --connect-timeout 4 --max-time 20 -o " +
                              shell_quote(tmp_png.string()) + " " + shell_quote(url) +
                              " >/dev/null 2>&1";
      const int status = std::system(cmd.c_str());
      const int rc = (status != -1 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
      if (rc == 0 && is_valid_png_file(tmp_png)) {
        fs::rename(tmp_png, dest, ec);
        if (!ec) return ThumbResult::Found;
        fs::remove(tmp_png, ec);
        return ThumbResult::Error;
      }
      fs::remove(tmp_png, ec);
      // 22 = HTTP error (404: no such cover). Anything else says nothing.
      if (rc != 22 && rc != 0) return ThumbResult::Error;
    }
  }
  return ThumbResult::NotFound;
}

void push_unique(std::vector<std::string>& v, const std::string& s) {
  if (!s.empty() && std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
}

}  // namespace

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
  // ".notfound" markers were written while thumbnails.libretro.com answered
  // 404 for everything; the GitHub source starts with a clean slate.
  const fs::path notfound_marker = game_cache / ".notfound-gh";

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

  switch (fetch_libretro_thumbnail("Sony - PlayStation Portable", candidates, boxart_path,
                                   game_cache, stop)) {
    case ThumbResult::Found:
      fs::remove(notfound_marker, ec);
      game.icon_path = boxart_path.string();
      return true;
    case ThumbResult::Error:
      return false;
    case ThumbResult::NotFound:
      break;
  }

  std::ofstream marker(notfound_marker, std::ios::trunc);
  return false;
}

bool scrape_retro_boxart(PspGameEntry& game, const std::string& data_root, bool force_retry,
                         const std::atomic<bool>* stop) {
  namespace fs = std::filesystem;
  std::error_code ec;
  if (game.retro_core.empty() || game.path.empty()) return false;
  if (!force_retry && !game.icon_path.empty() && fs::exists(game.icon_path, ec)) return true;
  const char* system = retro_thumbnail_system(game.disc_id);
  if (!system) return false;  // no Libretro Thumbnails by name (arcade ROM sets)

  // Where the library looks for covers: Imgs/<rom folder>/<rom name>.png
  // (also the TrimUI firmware's place for box art).
  const fs::path rom(game.path);
  const std::string sys_folder = rom.parent_path().filename().string();
  const std::string stem = rom.stem().string();
  const fs::path img_dir = fs::path(data_root) / "Imgs" / sys_folder;
  const fs::path dest = img_dir / (stem + ".png");
  const fs::path marker_dir = fs::path(data_root) / "cache" / "retro-covers" / sys_folder;
  const fs::path notfound_marker = marker_dir / (sanitize_id(stem) + ".notfound");

  if (!force_retry && fs::exists(dest, ec) && is_valid_png_file(dest)) {
    game.icon_path = dest.string();
    return true;
  }
  if (!force_retry && fs::exists(notfound_marker, ec)) return false;

  // ROM sets name files like the thumbnails (No-Intro: "Title (Region)"),
  // so the file name comes first; then the cleaned title with common regions.
  std::vector<std::string> candidates;
  push_unique(candidates, normalize_libretro_title(stem));
  const std::string title = normalize_libretro_title(game.title);
  push_unique(candidates, title);
  if (!title.empty() && title.find('(') == std::string::npos) {
    for (const char* region : {" (USA)", " (Europe)", " (USA, Europe)", " (World)", " (Japan)"}) {
      push_unique(candidates, title + region);
    }
  }
  if (candidates.empty()) return false;

  fs::create_directories(img_dir, ec);
  fs::create_directories(marker_dir, ec);
  switch (fetch_libretro_thumbnail(system, candidates, dest, img_dir, stop)) {
    case ThumbResult::Found:
      fs::remove(notfound_marker, ec);
      game.icon_path = dest.string();
      return true;
    case ThumbResult::Error:
      return false;
    case ThumbResult::NotFound:
      break;
  }
  std::ofstream marker(notfound_marker, std::ios::trunc);
  return false;
}

bool delete_psp_game(const PspGameEntry& game, const std::string& data_root) {
  namespace fs = std::filesystem;
  if (game.path.empty() || data_root.empty()) return false;
  std::error_code ec;

  const fs::path root(data_root);
  const fs::path iso_root = fs::weakly_canonical(root / "ISO", ec);
  const fs::path roms_psp_root = fs::weakly_canonical(root / "Roms" / "PSP", ec);
  const fs::path psp_game_root = fs::weakly_canonical(root / "PSP" / "GAME", ec);
  const fs::path ports_root = fs::weakly_canonical(root / "Data" / "ports", ec);
  const fs::path cache_root = fs::weakly_canonical(root / "cache", ec);
  const fs::path target = fs::weakly_canonical(fs::path(game.path), ec);
  if (ec || target.empty()) return false;

  auto is_strictly_inside = [](const fs::path& child, const fs::path& parent) {
    if (parent.empty() || child == parent) return false;
    auto c_it = child.begin();
    for (auto r_it = parent.begin(); r_it != parent.end(); ++r_it, ++c_it) {
      if (c_it == child.end() || *c_it != *r_it) return false;
    }
    return c_it != child.end();
  };

  if (game.format == "Port") {
    // PortMaster port: <data_root>/Data/ports/<name>.sh + its port folder + Roms/PORTS copy.
    if (!is_strictly_inside(target, ports_root) || target.parent_path() != ports_root ||
        target.extension() != ".sh" || !fs::is_regular_file(target, ec)) {
      return false;
    }
    const std::string script_name = target.filename().string();
    fs::path port_folder;
    bool folder_shared = false;
    for (fs::directory_iterator it(ports_root, ec), end; it != end; it.increment(ec)) {
      std::error_code tec;
      if (!it->is_directory(tec)) continue;
      std::ifstream in(it->path() / "gameinfo.xml", std::ios::binary);
      if (!in.is_open()) continue;
      std::stringstream ss;
      ss << in.rdbuf();
      const std::string xml = ss.str();
      bool matches = false;
      bool has_other = false;
      for (std::size_t g = xml.find("<game>"); g != std::string::npos; g = xml.find("<game>", g + 1)) {
        const std::size_t ge = xml.find("</game>", g);
        if (ge == std::string::npos) break;
        const std::string s = strip_dot_slash(xml_child(xml, g, ge, "path"));
        if (s == script_name) {
          matches = true;
        } else if (!s.empty() && s.find('/') == std::string::npos && path_exists(ports_root / s)) {
          has_other = true;
        }
      }
      if (matches) {
        port_folder = it->path();
        folder_shared = has_other;
        break;
      }
    }
    if (!fs::remove(target, ec) || ec) return false;
    if (!port_folder.empty() && !folder_shared && is_strictly_inside(port_folder, ports_root)) {
      fs::remove_all(port_folder, ec);
    }
    const fs::path rom_copy = root / "Roms" / "PORTS" / script_name;
    if (fs::is_regular_file(rom_copy, ec)) fs::remove(rom_copy, ec);
    return true;
  }

  bool removed = false;
  if (game.format == "EBOOT") {
    const fs::path game_dir = target.parent_path();
    if (is_strictly_inside(game_dir, psp_game_root) && game_dir.parent_path() == psp_game_root) {
      removed = fs::remove_all(game_dir, ec) > 0 && !ec;
    }
  } else {
    if ((is_strictly_inside(target, iso_root) || is_strictly_inside(target, roms_psp_root)) &&
        fs::is_regular_file(target, ec)) {
      removed = fs::remove(target, ec) && !ec;
    }
  }

  if (!removed) return false;

  const std::string id_dir =
      sanitize_id(game.disc_id.empty() ? fs::path(game.path).stem().string() : game.disc_id);
  if (!id_dir.empty()) {
    const fs::path game_cache = fs::weakly_canonical(cache_root / id_dir, ec);
    if (!ec && is_strictly_inside(game_cache, cache_root) && fs::is_directory(game_cache, ec)) {
      fs::remove_all(game_cache, ec);
    }
  }
  return true;
}

std::string game_stats_key(const PspGameEntry& game) {
  // Retro ROMs carry their console in disc_id ("GBA"): console plus file
  // name, or every game of a console would share one entry.
  if (!game.retro_core.empty()) {
    return sanitize_id(game.disc_id + "_" + std::filesystem::path(game.path).stem().string());
  }
  if (!game.disc_id.empty()) return sanitize_id(game.disc_id);
  return sanitize_id(std::filesystem::path(game.path).stem().string());
}

GameStatsMap load_game_stats(const std::string& data_root) {
  GameStatsMap map;
  if (data_root.empty()) return map;
  std::ifstream in(std::filesystem::path(data_root) / "PortalOS" / "game_stats.tsv");
  if (!in.is_open()) return map;
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream ss(line);
    std::string key;
    int fav = 0;
    uint64_t pt = 0;
    int64_t lp = 0;
    if (std::getline(ss, key, '\t') && (ss >> fav >> pt >> lp) && !key.empty()) {
      map[key] = GameStats{fav != 0, pt, lp};
    }
  }
  return map;
}

bool save_game_stats(const std::string& data_root, const GameStatsMap& stats) {
  namespace fs = std::filesystem;
  if (data_root.empty()) return false;
  std::error_code ec;
  const fs::path dir = fs::path(data_root) / "PortalOS";
  fs::create_directories(dir, ec);
  std::ofstream out(dir / "game_stats.tsv", std::ios::trunc);
  if (!out.is_open()) return false;
  out << "# PortalOS game stats: key\\tfavorite\\tplaytime_sec\\tlast_played\n";
  for (const auto& [key, st] : stats) {
    if (!st.favorite && st.playtime_sec == 0 && st.last_played == 0) continue;
    out << key << '\t' << (st.favorite ? 1 : 0) << '\t' << st.playtime_sec << '\t'
        << st.last_played << '\n';
  }
  return out.good();
}

std::string format_playtime(uint64_t seconds) {
  if (seconds == 0) return {};
  if (seconds < 60) return "< 1m";
  const uint64_t mins = seconds / 60;
  if (mins < 60) return std::to_string(mins) + "m";
  const uint64_t hrs = mins / 60;
  const uint64_t rem = mins % 60;
  return std::to_string(hrs) + "h " + std::to_string(rem) + "m";
}

}  // namespace portal
