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
  std::string artist;
  std::string album;
  std::string extension;
  std::string cover_path;
  // Filled on first use (media_size()): stat() of every file during the
  // scan costs a directory search each on FAT/exFAT, quadratic in folders
  // with thousands of files.
  mutable uint64_t size_bytes = 0;
  mutable bool size_known = false;
  MediaKind kind = MediaKind::Photo;
};

uint64_t media_size(const MediaEntry& m);

std::vector<MediaEntry> scan_media_dir(const std::string& data_root, MediaKind kind);

// Safely deletes a media file strictly inside <data_root>/{Pictures,Music,Videos}/.
bool delete_media_file(const MediaEntry& m, const std::string& data_root);

}  // namespace portal
