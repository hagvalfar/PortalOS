#include "media/media_scanner.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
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

std::string find_sidecar_cover(const std::filesystem::path& media_path, bool check_folder_names) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = media_path.parent_path();
  const std::string stem = media_path.stem().string();

  const std::vector<std::string> stem_candidates = {
      stem + ".jpg",
      stem + ".jpeg",
      stem + ".png",
  };
  for (const auto& name : stem_candidates) {
    const fs::path p = dir / name;
    if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) return p.string();
  }

  if (check_folder_names) {
    const std::vector<std::string> folder_candidates = {
        "cover.jpg",  "cover.jpeg",  "cover.png",  "folder.jpg", "folder.png",
        "album.jpg",  "album.png",   "Cover.jpg",  "Cover.png",  "Folder.jpg",
    };
    for (const auto& name : folder_candidates) {
      const fs::path p = dir / name;
      if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) return p.string();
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
                             const std::filesystem::path& cache_dir) {
  namespace fs = std::filesystem;
  std::ifstream in(mp3_path, std::ios::binary);
  if (!in.is_open()) return {};

  uint8_t hdr[10] = {};
  in.read(reinterpret_cast<char*>(hdr), 10);
  if (in.gcount() != 10 || hdr[0] != 'I' || hdr[1] != 'D' || hdr[2] != '3') return {};

  const uint8_t ver_major = hdr[3];
  if (ver_major < 3 || ver_major > 4) return {};
  const uint32_t tag_size = read_syncsafe(&hdr[6]);
  if (tag_size == 0 || tag_size > 12 * 1024 * 1024) return {};

  const std::string key = std::to_string(std::hash<std::string>{}(mp3_path.string()));
  std::error_code ec;
  const fs::path cached_jpg = cache_dir / (key + ".jpg");
  const fs::path cached_png = cache_dir / (key + ".png");
  if (fs::exists(cached_jpg, ec)) return cached_jpg.string();
  if (fs::exists(cached_png, ec)) return cached_png.string();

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
  return {};
}

}  // namespace

std::vector<MediaEntry> scan_media_dir(const std::string& data_root, MediaKind kind) {
  namespace fs = std::filesystem;
  std::vector<MediaEntry> items;
  std::error_code ec;

  const fs::path dir = fs::path(data_root) / folder_for_kind(kind);
  if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) {
    return items;
  }

  const fs::path music_cache = fs::path(data_root) / "cache" / "music";

  for (const auto& entry : fs::recursive_directory_iterator(dir, ec)) {
    if (!entry.is_regular_file(ec)) continue;
    const std::string ext = lower_ext(entry.path());
    if (!matches_kind(ext, kind)) continue;

    MediaEntry m;
    m.path = entry.path().string();
    m.filename = entry.path().filename().string();
    m.display_name = entry.path().stem().string();
    m.extension = ext;
    m.size_bytes = entry.file_size(ec);
    m.kind = kind;

    if (kind == MediaKind::Photo) {
      m.cover_path = m.path;
    } else if (kind == MediaKind::Music) {
      m.cover_path = find_sidecar_cover(entry.path(), true);
      if (m.cover_path.empty() && ext == ".mp3") {
        m.cover_path = extract_mp3_apic(entry.path(), music_cache);
      }
    } else if (kind == MediaKind::Video) {
      m.cover_path = find_sidecar_cover(entry.path(), false);
    }

    items.push_back(std::move(m));
  }

  std::sort(items.begin(), items.end(), [](const MediaEntry& a, const MediaEntry& b) {
    return a.display_name < b.display_name;
  });
  return items;
}

}  // namespace portal
