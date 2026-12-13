#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace portal {

enum class MediaKind {
  Photo,
  Music,
  Video,
};

struct MediaEntry {
  std::string path;
  std::string filename;
  std::string display_name;
  std::string extension;
  std::string cover_path;
  uint64_t size_bytes = 0;
  MediaKind kind = MediaKind::Photo;
};

std::vector<MediaEntry> scan_media_dir(const std::string& data_root, MediaKind kind);

}  // namespace portal
