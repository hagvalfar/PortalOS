#include "media/media_scanner.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace portal {
namespace {

std::string lower_ext(const std::filesystem::path& p) {
  std::string ext = p.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return ext;
}

bool matches_kind(const std::string& ext, MediaKind kind) {
  switch (kind) {
    case MediaKind::Photo:
      return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".webp";
    case MediaKind::Music:
      return ext == ".mp3" || ext == ".flac" || ext == ".ogg" || ext == ".wav" || ext == ".m4a";
    case MediaKind::Video:
      return ext == ".mp4" || ext == ".mkv" || ext == ".avi" || ext == ".mov" || ext == ".webm";
  }
  return false;
}

const char* folder_for_kind(MediaKind kind) {
  switch (kind) {
    case MediaKind::Photo: return "Pictures";
    case MediaKind::Music: return "Music";
    case MediaKind::Video: return "Videos";
  }
  return "Pictures";
}

// File names per folder, listed once per scan: looking up sidecar covers
// for every track with stat() costs up to 13 card accesses per file.
class DirCache {
 public:
  bool has(const std::filesystem::path& dir, const std::string& name) {
    auto it = dirs_.find(dir.string());
    if (it == dirs_.end()) {
      std::unordered_set<std::string> names;
      std::error_code ec;
      for (std::filesystem::directory_iterator d(dir, ec), end; d != end; d.increment(ec)) {
        names.insert(d->path().filename().string());
      }
      it = dirs_.emplace(dir.string(), std::move(names)).first;
    }
    return it->second.count(name) > 0;
  }
  void add(const std::filesystem::path& dir, const std::string& name) {
    auto it = dirs_.find(dir.string());
    if (it != dirs_.end()) it->second.insert(name);
  }

 private:
  std::unordered_map<std::string, std::unordered_set<std::string>> dirs_;
};

std::string find_sidecar_cover(const std::filesystem::path& media_path, bool check_folder_names,
                               DirCache& cache) {
  const std::filesystem::path dir = media_path.parent_path();
  const std::string stem = media_path.stem().string();
  for (const char* ext : {".jpg", ".jpeg", ".png"}) {
    if (cache.has(dir, stem + ext)) return (dir / (stem + ext)).string();
  }
  if (check_folder_names) {
    static const char* kFolderCandidates[] = {
        "cover.jpg",  "cover.jpeg",  "cover.png",  "folder.jpg", "folder.png",
        "album.jpg",  "album.png",   "Cover.jpg",  "Cover.png",  "Folder.jpg",
    };
    for (const char* name : kFolderCandidates) {
      if (cache.has(dir, name)) return (dir / name).string();
    }
  }
  return {};
}

uint32_t read_syncsafe(const uint8_t* p) {
  return ((static_cast<uint32_t>(p[0]) & 0x7F) << 21) |
         ((static_cast<uint32_t>(p[1]) & 0x7F) << 14) |
         ((static_cast<uint32_t>(p[2]) & 0x7F) << 7) |
         (static_cast<uint32_t>(p[3]) & 0x7F);
}

uint32_t read_be32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

std::string decode_id3_text(const uint8_t* data, std::size_t len) {
  if (len <= 1) return {};
  const uint8_t enc = data[0];
  const uint8_t* s = data + 1;
  std::size_t n = len - 1;
  std::string out;
  if (enc == 0 || enc == 3) {
    // ISO-8859-1 or UTF-8
    while (n > 0 && s[n - 1] == 0) --n;
    if (enc == 3) {
      out.assign(reinterpret_cast<const char*>(s), n);
    } else {
      for (std::size_t i = 0; i < n; ++i) {
        const uint8_t c = s[i];
        if (c < 0x80) {
          out.push_back(static_cast<char>(c));
        } else {
          out.push_back(static_cast<char>(0xC0 | (c >> 6)));
          out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
      }
    }
  } else if (enc == 1 || enc == 2) {
    // UTF-16 (with or without BOM)
    bool le = false;
    std::size_t i = 0;
    if (enc == 1 && n >= 2) {
      if (s[0] == 0xFF && s[1] == 0xFE) { le = true; i = 2; }
      else if (s[0] == 0xFE && s[1] == 0xFF) { le = false; i = 2; }
    }
    while (i + 1 < n) {
      const uint16_t u = le ? static_cast<uint16_t>(s[i] | (s[i + 1] << 8))
                            : static_cast<uint16_t>((s[i] << 8) | s[i + 1]);
      i += 2;
      if (u == 0) break;
      if (u < 0x80) {
        out.push_back(static_cast<char>(u));
      } else if (u < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (u >> 6)));
        out.push_back(static_cast<char>(0x80 | (u & 0x3F)));
      } else {
        out.push_back(static_cast<char>(0xE0 | (u >> 12)));
        out.push_back(static_cast<char>(0x80 | ((u >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (u & 0x3F)));
      }
    }
  }
  while (!out.empty() && (out.back() == ' ' || out.back() == '\r' || out.back() == '\n')) {
    out.pop_back();
  }
  return out;
}

void infer_music_tags_from_path(const std::filesystem::path& music_root,
                                const std::filesystem::path& file_path,
                                MediaEntry& m) {
  std::error_code ec;
  const auto rel = std::filesystem::relative(file_path, music_root, ec);
  if (!ec) {
    std::vector<std::string> parts;
    for (const auto& p : rel) parts.push_back(p.string());
    if (parts.size() >= 3) {
      if (m.artist.empty()) m.artist = parts[parts.size() - 3];
      if (m.album.empty()) m.album = parts[parts.size() - 2];
    } else if (parts.size() == 2) {
      if (m.album.empty()) m.album = parts[0];
    }
  }
  if (m.artist.empty()) {
    const auto dash = m.display_name.find(" - ");
    if (dash != std::string::npos && dash > 0 && dash + 3 < m.display_name.size()) {
      m.artist = m.display_name.substr(0, dash);
    }
  }
}

void extract_mp3_tags_and_apic(const std::filesystem::path& mp3_path,
                               const std::filesystem::path& cache_dir, DirCache& cache,
                               MediaEntry& m, bool need_cover) {
  namespace fs = std::filesystem;
  const std::string key = std::to_string(std::hash<std::string>{}(mp3_path.string()));
  const fs::path meta_path = cache_dir / (key + ".meta");

  bool have_meta = false;
  if (cache.has(cache_dir, key + ".meta")) {
    std::ifstream mf(meta_path);
    std::string t, ar, al;
    if (std::getline(mf, t) && std::getline(mf, ar) && std::getline(mf, al)) {
      if (!t.empty()) m.display_name = t;
      if (!ar.empty()) m.artist = ar;
      if (!al.empty()) m.album = al;
      have_meta = true;
    }
  }
  bool have_cover_status = !need_cover;
  if (need_cover) {
    if (cache.has(cache_dir, key + ".jpg")) {
      m.cover_path = (cache_dir / (key + ".jpg")).string();
      have_cover_status = true;
    } else if (cache.has(cache_dir, key + ".png")) {
      m.cover_path = (cache_dir / (key + ".png")).string();
      have_cover_status = true;
    } else if (cache.has(cache_dir, key + ".none")) {
      have_cover_status = true;
    }
  }
  if (have_meta && have_cover_status) return;

  std::ifstream in(mp3_path, std::ios::binary);
  if (!in.is_open()) return;

  uint8_t hdr[10] = {};
  in.read(reinterpret_cast<char*>(hdr), 10);
  if (in.gcount() != 10 || hdr[0] != 'I' || hdr[1] != 'D' || hdr[2] != '3') return;

  const uint8_t ver_major = hdr[3];
  if (ver_major < 3 || ver_major > 4) return;
  const uint32_t tag_size = read_syncsafe(&hdr[6]);
  if (tag_size == 0 || tag_size > 12 * 1024 * 1024) return;

  std::error_code ec;
  const fs::path cached_jpg = cache_dir / (key + ".jpg");
  const fs::path cached_png = cache_dir / (key + ".png");

  std::vector<uint8_t> tag(tag_size);
  in.read(reinterpret_cast<char*>(tag.data()), static_cast<std::streamsize>(tag_size));
  const std::size_t avail = static_cast<std::size_t>(in.gcount());

  std::string tag_title, tag_artist, tag_album;
  bool found_cover = false;

  std::size_t pos = 0;
  while (pos + 10 <= avail) {
    if (tag[pos] == 0) break;
    const uint32_t frame_size =
        (ver_major == 4) ? read_syncsafe(&tag[pos + 4]) : read_be32(&tag[pos + 4]);
    if (frame_size == 0 || pos + 10 + frame_size > avail) break;

    const uint8_t* f = &tag[pos + 10];
    if (std::memcmp(&tag[pos], "TIT2", 4) == 0 && tag_title.empty()) {
      tag_title = decode_id3_text(f, frame_size);
    } else if (std::memcmp(&tag[pos], "TPE1", 4) == 0 && tag_artist.empty()) {
      tag_artist = decode_id3_text(f, frame_size);
    } else if (std::memcmp(&tag[pos], "TALB", 4) == 0 && tag_album.empty()) {
      tag_album = decode_id3_text(f, frame_size);
    } else if (!have_cover_status && !found_cover &&
               std::memcmp(&tag[pos], "APIC", 4) == 0 && frame_size > 4) {
      const uint8_t enc = f[0];
      std::size_t p = 1;
      while (p < frame_size && f[p] != 0) ++p;
      ++p;
      if (p < frame_size) {
        ++p;  // picture type
        if (enc == 1 || enc == 2) {
          while (p + 1 < frame_size && !(f[p] == 0 && f[p + 1] == 0)) p += 2;
          p += 2;
        } else {
          while (p < frame_size && f[p] != 0) ++p;
          ++p;
        }
        if (p + 8 < frame_size) {
          const uint8_t* img = &f[p];
          const std::size_t img_len = frame_size - p;
          const bool is_png = (img_len >= 8 && img[0] == 0x89 && img[1] == 'P' && img[2] == 'N');
          const bool is_jpg = (img_len >= 3 && img[0] == 0xFF && img[1] == 0xD8);
          if (is_png || is_jpg) {
            fs::create_directories(cache_dir, ec);
            const fs::path out_path = is_png ? cached_png : cached_jpg;
            std::ofstream out(out_path, std::ios::binary | std::ios::trunc);
            if (out.is_open()) {
              out.write(reinterpret_cast<const char*>(img), static_cast<std::streamsize>(img_len));
              if (out.good()) {
                m.cover_path = out_path.string();
                cache.add(cache_dir, out_path.filename().string());
                found_cover = true;
              }
            }
          }
        }
      }
    }
    pos += 10 + frame_size;
  }

  if (!tag_title.empty()) m.display_name = tag_title;
  if (!tag_artist.empty()) m.artist = tag_artist;
  if (!tag_album.empty()) m.album = tag_album;

  fs::create_directories(cache_dir, ec);
  if (!have_meta) {
    std::ofstream mf(meta_path, std::ios::trunc);
    if (mf.is_open()) {
      mf << tag_title << '\n' << tag_artist << '\n' << tag_album << '\n';
      cache.add(cache_dir, key + ".meta");
    }
  }
  if (!have_cover_status && !found_cover) {
    std::ofstream none(cache_dir / (key + ".none"), std::ios::trunc);
    if (none.is_open()) cache.add(cache_dir, key + ".none");
  }
}

}  // namespace

uint64_t media_size(const MediaEntry& m) {
  if (!m.size_known) {
    std::error_code ec;
    const auto sz = std::filesystem::file_size(m.path, ec);
    m.size_bytes = ec ? 0 : static_cast<uint64_t>(sz);
    m.size_known = true;
  }
  return m.size_bytes;
}

std::vector<MediaEntry> scan_media_dir(const std::string& data_root, MediaKind kind) {
  namespace fs = std::filesystem;
  std::vector<MediaEntry> items;
  std::error_code ec;

  const fs::path dir = fs::path(data_root) / folder_for_kind(kind);
  if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
    return items;
  }

  const fs::path music_cache = fs::path(data_root) / "cache" / "music";
  DirCache dir_cache;

  for (fs::recursive_directory_iterator it_entry(dir, ec), end_entry; it_entry != end_entry; it_entry.increment(ec)) {
    const auto& entry = *it_entry;
    if (!entry.is_regular_file(ec)) continue;
    const std::string ext = lower_ext(entry.path());
    if (!matches_kind(ext, kind)) continue;

    MediaEntry m;
    m.path = entry.path().string();
    m.filename = entry.path().filename().string();
    m.display_name = entry.path().stem().string();
    m.extension = ext;
    m.kind = kind;

    if (kind == MediaKind::Photo) {
      m.cover_path = m.path;
    } else if (kind == MediaKind::Music) {
      m.cover_path = find_sidecar_cover(entry.path(), true, dir_cache);
      if (ext == ".mp3") {
        extract_mp3_tags_and_apic(entry.path(), music_cache, dir_cache, m, m.cover_path.empty());
      }
      infer_music_tags_from_path(dir, entry.path(), m);
    } else if (kind == MediaKind::Video) {
      m.cover_path = find_sidecar_cover(entry.path(), false, dir_cache);
    }

    items.push_back(std::move(m));
  }

  std::sort(items.begin(), items.end(), [](const MediaEntry& a, const MediaEntry& b) {
    return a.display_name < b.display_name;
  });
  return items;
}

bool delete_media_file(const MediaEntry& m, const std::string& data_root) {
  namespace fs = std::filesystem;
  if (m.path.empty() || data_root.empty()) return false;
  std::error_code ec;

  const fs::path allowed = fs::weakly_canonical(fs::path(data_root) / folder_for_kind(m.kind), ec);
  const fs::path target = fs::weakly_canonical(fs::path(m.path), ec);
  if (ec || allowed.empty() || target.empty() || target == allowed) return false;

  auto c_it = target.begin();
  for (auto r_it = allowed.begin(); r_it != allowed.end(); ++r_it, ++c_it) {
    if (c_it == target.end() || *c_it != *r_it) return false;
  }
  if (c_it == target.end() || !fs::is_regular_file(target, ec)) return false;

  if (!fs::remove(target, ec) || ec) return false;

  if (m.kind == MediaKind::Music) {
    const std::string key = std::to_string(std::hash<std::string>{}(m.path));
    const fs::path music_cache = fs::path(data_root) / "cache" / "music";
    for (const char* suf : {".jpg", ".png", ".none", ".meta"}) {
      fs::remove(music_cache / (key + suf), ec);
    }
  }
  return true;
}

std::vector<MusicPlaylist> scan_music_playlists(const std::string& data_root) {
  namespace fs = std::filesystem;
  std::vector<MusicPlaylist> lists;
  if (data_root.empty()) return lists;
  std::error_code ec;
  const fs::path music_root = fs::path(data_root) / "Music";
  if (!fs::is_directory(music_root, ec)) return lists;

  for (fs::recursive_directory_iterator it(music_root, fs::directory_options::skip_permission_denied, ec), end;
       it != end; it.increment(ec)) {
    std::error_code tec;
    if (!it->is_regular_file(tec)) continue;
    const std::string ext = lower_ext(it->path());
    if (ext != ".m3u" && ext != ".m3u8") continue;

    MusicPlaylist pl;
    pl.name = it->path().stem().string();
    pl.path = it->path().string();

    std::ifstream in(it->path(), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
      if (line.empty() || line[0] == '#') continue;
      const fs::path ref(line);
      const fs::path resolved = (ref.is_absolute() ? ref : it->path().parent_path() / ref).lexically_normal();
      if (fs::is_regular_file(resolved, tec)) {
        pl.tracks.push_back(resolved.string());
      }
    }
    if (!pl.tracks.empty()) lists.push_back(std::move(pl));
  }
  std::sort(lists.begin(), lists.end(), [](const MusicPlaylist& a, const MusicPlaylist& b) {
    return a.name < b.name;
  });
  return lists;
}

}  // namespace portal
