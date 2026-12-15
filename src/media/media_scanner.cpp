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

std::string extract_mp3_apic(const std::filesystem::path& mp3_path,
                             const std::filesystem::path& cache_dir, DirCache& cache) {
  namespace fs = std::filesystem;
  // Results are cached by path hash: <key>.jpg/.png, or <key>.none when the
  // tag has no picture, so the (up to 12 MB) tag is read only once.
  const std::string key = std::to_string(std::hash<std::string>{}(mp3_path.string()));
  if (cache.has(cache_dir, key + ".jpg")) return (cache_dir / (key + ".jpg")).string();
  if (cache.has(cache_dir, key + ".png")) return (cache_dir / (key + ".png")).string();
  if (cache.has(cache_dir, key + ".none")) return {};

  std::ifstream in(mp3_path, std::ios::binary);
  if (!in.is_open()) return {};

  uint8_t hdr[10] = {};
  in.read(reinterpret_cast<char*>(hdr), 10);
  if (in.gcount() != 10 || hdr[0] != 'I' || hdr[1] != 'D' || hdr[2] != '3') return {};

  const uint8_t ver_major = hdr[3];
  if (ver_major < 3 || ver_major > 4) return {};
  const uint32_t tag_size = read_syncsafe(&hdr[6]);
  if (tag_size == 0 || tag_size > 12 * 1024 * 1024) return {};

  std::error_code ec;
  const fs::path cached_jpg = cache_dir / (key + ".jpg");
  const fs::path cached_png = cache_dir / (key + ".png");

  std::vector<uint8_t> tag(tag_size);
  in.read(reinterpret_cast<char*>(tag.data()), static_cast<std::streamsize>(tag_size));
  const std::size_t avail = static_cast<std::size_t>(in.gcount());

  std::size_t pos = 0;
  while (pos + 10 <= avail) {
    if (tag[pos] == 0) break;
    const uint32_t frame_size =
        (ver_major == 4) ? read_syncsafe(&tag[pos + 4]) : read_be32(&tag[pos + 4]);
    if (frame_size == 0 || pos + 10 + frame_size > avail) break;

    if (std::memcmp(&tag[pos], "APIC", 4) == 0 && frame_size > 4) {
      const uint8_t* f = &tag[pos + 10];
      const uint8_t enc = f[0];
      std::size_t p = 1;
      // Skip MIME type null-terminated string
      while (p < frame_size && f[p] != 0) ++p;
      ++p;  // null
      if (p >= frame_size) break;
      ++p;  // picture type byte
      // Skip description string
      if (enc == 1 || enc == 2) {
        while (p + 1 < frame_size && !(f[p] == 0 && f[p + 1] == 0)) p += 2;
        p += 2;
      } else {
        while (p < frame_size && f[p] != 0) ++p;
        ++p;
      }
      if (p + 8 >= frame_size) break;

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
          if (out.good()) return out_path.string();
        }
      }
      break;
    }
    pos += 10 + frame_size;
  }
  fs::create_directories(cache_dir, ec);
  std::ofstream none(cache_dir / (key + ".none"), std::ios::trunc);
  if (none.is_open()) cache.add(cache_dir, key + ".none");
  return {};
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
      if (m.cover_path.empty() && ext == ".mp3") {
        m.cover_path = extract_mp3_apic(entry.path(), music_cache, dir_cache);
      }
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

}  // namespace portal
