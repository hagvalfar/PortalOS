#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <unordered_map>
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
  std::string format;  // ISO, CSO, CHD, EBOOT, PORT, or retro system short name (GB/GBA/PSX/...)
  std::string icon_path;
  std::string pic1_path;
  uint64_t size_bytes = 0;
  std::string retro_core;       // Non-empty for classic Libretro ROMs (TG3040 Brick)
  bool retro_high_perf = false; // True for PSX / Amiga / Sega CD
  // Ports only: what the script in /Data/ports starts, from the marker line
  // the PortalOS apps write into their stubs: "RPGMaker" (mkxp-z, EasyRPG),
  // "DC" (Flycast), "NDS" (DraStic), otherwise "Ports".
  std::string port_kind;
};

// Parses a binary PARAM.SFO buffer (\0PSF magic).
PspSfoInfo parse_param_sfo(const std::vector<uint8_t>& data);

// Extracts metadata (PARAM.SFO, ICON0.PNG, PIC1.PNG) from an uncompressed .iso file
// and caches PNGs under <cache_root>/<disc_id_or_hash>/.
bool extract_iso_metadata(const std::string& iso_path,
                          const std::string& cache_root,
                          PspGameEntry& out);

// Extracts metadata (PARAM.SFO, ICON0.PNG, PIC1.PNG) from a compressed .cso (CISO v1) file
// and caches PNGs under <cache_root>/<disc_id_or_hash>/.
bool extract_cso_metadata(const std::string& cso_path,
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

// The libretro-thumbnails name in `names` that fits a ROM or game name best
// (any language and region; accents, tags and "Edition"/"Version" ignored),
// or "" when none is close enough.
std::string best_thumbnail_name(const std::vector<std::string>& names, const std::string& rom_name);

// Scrapes boxart/title image from Libretro Thumbnails into <data_root>/cache/<id>/boxart.png.
// Returns true if game.icon_path was populated (either from cache or newly downloaded).
// Marks a game as "no cover" only when the server answered 404 for every
// candidate; network errors leave it to be retried later. `stop` (optional)
// is checked between downloads.
bool scrape_psp_boxart(PspGameEntry& game, const std::string& data_root, bool force_retry = false,
                       const std::atomic<bool>* stop = nullptr);

// Same for a classic ROM (retro_core set): Libretro Thumbnails of its system
// into <data_root>/Imgs/<rom folder>/<rom name>.png, where the library looks
// for covers. Not-found markers go to <data_root>/cache/retro-covers/.
bool scrape_retro_boxart(PspGameEntry& game, const std::string& data_root, bool force_retry = false,
                         const std::atomic<bool>* stop = nullptr);

// Safely deletes a PSP game (.iso/.cso/.chd under ISO/ or Roms/PSP/, or EBOOT folder under
// PSP/GAME/<dir>) plus its cover/PIC1 cache, OR uninstalls a PortMaster port (Data/ports/<port>.sh,
// its port folder when unshared, and Roms/PORTS/<port>.sh). Never touches /PSP/SAVEDATA.
bool delete_psp_game(const PspGameEntry& game, const std::string& data_root);

struct GameStats {
  bool favorite = false;
  uint64_t playtime_sec = 0;
  int64_t last_played = 0;  // Unix epoch seconds
};

using GameStatsMap = std::unordered_map<std::string, GameStats>;

// Stable lookup key for a game or port (disc_id if available, otherwise filename stem).
std::string game_stats_key(const PspGameEntry& game);

// Loads / saves per-game favorites, playtime, and last-played timestamps in
// <data_root>/PortalOS/game_stats.tsv.
GameStatsMap load_game_stats(const std::string& data_root);
bool save_game_stats(const std::string& data_root, const GameStatsMap& stats);

// Formats playtime seconds as "", "< 1m", "42m", or "3h 15m".
std::string format_playtime(uint64_t seconds);

struct PspSaveEntry {
  std::string dir_name;
  std::string path;        // <data_root>/PSP/SAVEDATA/<dir_name>
  std::string title;       // From PARAM.SFO TITLE, fallback dir_name
  std::string subtitle;    // From PARAM.SFO SAVEDATA_TITLE (if present)
  std::string icon_path;   // <path>/ICON0.PNG if present
  uint64_t size_bytes = 0;
  int64_t mtime = 0;
};

// Scans <data_root>/PSP/SAVEDATA/ for PSP save folders (reads PARAM.SFO + ICON0.PNG).
std::vector<PspSaveEntry> scan_psp_savedata(const std::string& data_root);

// Copies a PSP save folder into <data_root>/PortalOS/save_backups/<dir>_<timestamp>/.
bool backup_psp_savedata(const PspSaveEntry& save, const std::string& data_root,
                         std::string* out_backup_path = nullptr);

// Safely deletes a PSP save folder strictly inside <data_root>/PSP/SAVEDATA/.
bool delete_psp_savedata(const PspSaveEntry& save, const std::string& data_root);

}  // namespace portal
