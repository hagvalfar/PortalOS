#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace portal {

struct PspSfoInfo {
  std::string title;
  std::string disc_id;
  std::string system_version;
  uint32_t parental_level = 0;
  bool valid = false;
};

struct PspGameEntry {
  std::string path;
  std::string title;
  std::string disc_id;
  std::string system_version;
  std::string format;  // ISO, CSO, CHD, EBOOT
  std::string icon_path;
  std::string pic1_path;
  uint64_t size_bytes = 0;
};

// Parses a binary PARAM.SFO buffer (\0PSF magic).
PspSfoInfo parse_param_sfo(const std::vector<uint8_t>& data);

// Extracts metadata (PARAM.SFO, ICON0.PNG, PIC1.PNG) from an uncompressed .iso file
// and caches PNGs under <cache_root>/<disc_id_or_hash>/.
bool extract_iso_metadata(const std::string& iso_path,
                          const std::string& cache_root,
                          PspGameEntry& out);

// Scans <data_root>/ISO and <data_root>/PSP/GAME for PSP games.
std::vector<PspGameEntry> scan_psp_games(const std::string& data_root);

// PortMaster ports (TrimUI layout): the launch scripts in
// <data_root>/Data/ports/*.sh, named and pictured from the gameinfo.xml of
// each port folder. format is "Port"; path is the script. Sorted by title.
std::vector<PspGameEntry> scan_ports(const std::string& data_root);

// Normalizes a game title for Libretro Thumbnails naming conventions.
std::string normalize_libretro_title(const std::string& title);

// Scrapes boxart/title image from Libretro Thumbnails into <data_root>/cache/<id>/boxart.png.
// Returns true if game.icon_path was populated (either from cache or newly downloaded).
// Marks a game as "no cover" only when the server answered 404 for every
// candidate; network errors leave it to be retried later. `stop` (optional)
// is checked between downloads.
bool scrape_psp_boxart(PspGameEntry& game, const std::string& data_root, bool force_retry = false,
                       const std::atomic<bool>* stop = nullptr);

}  // namespace portal
