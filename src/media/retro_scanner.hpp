#pragma once

#include <string>
#include <vector>

namespace portal {

struct RetroSystemSpec {
  const char* id;            // e.g. "GB", "GBA", "PSX", "MD", "AMIGA"
  const char* name;          // Display name, e.g. "Game Boy Advance"
  const char* short_name;    // Compact tab label, e.g. "GBA"
  const char* core;          // Libretro core filename, e.g. "mgba_libretro.so"
  const char* folders;       // Pipe-separated relative dirs under data_root, e.g. "Roms/GBA|Roms/gba"
  const char* extensions;    // Pipe-separated lowercase extensions, e.g. ".gba|.zip|.7z"
  bool high_perf;            // True for PSX / Amiga / Sega CD (uses performance CPU governor)
};

struct RetroGameEntry {
  std::string system_id;
  std::string core;
  std::string title;
  std::string path;
  std::string cover_path;
};

struct RetroSystemLibrary {
  const RetroSystemSpec* spec = nullptr;
  std::vector<RetroGameEntry> games;
};

const std::vector<RetroSystemSpec>& retro_system_specs();

// Libretro Thumbnails system name for a RetroSystemSpec id ("GBA" ->
// "Nintendo - Game Boy Advance"), or nullptr when covers can't be found by
// name (arcade ROM sets use short zip names).
const char* retro_thumbnail_system(const std::string& id);

// Scans all configured classic systems under data_root/Roms/<SYS>.
std::vector<RetroSystemLibrary> scan_retro_libraries(const std::string& data_root);

}  // namespace portal
