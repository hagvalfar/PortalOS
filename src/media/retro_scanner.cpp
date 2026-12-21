#include "media/retro_scanner.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace fs = std::filesystem;

namespace portal {
namespace {

std::vector<std::string> split_pipe(const char* s) {
  std::vector<std::string> out;
  std::istringstream ss(s ? s : "");
  std::string tok;
  while (std::getline(ss, tok, '|')) {
    if (!tok.empty()) out.push_back(tok);
  }
  return out;
}

std::string lower_str(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string clean_rom_title(const std::string& stem) {
  std::string out;
  out.reserve(stem.size());
  int paren = 0;
  int bracket = 0;
  for (char c : stem) {
    if (c == '(') {
      ++paren;
      continue;
    }
    if (c == ')' && paren > 0) {
      --paren;
      continue;
    }
    if (c == '[') {
      ++bracket;
      continue;
    }
    if (c == ']' && bracket > 0) {
      --bracket;
      continue;
    }
    if (paren == 0 && bracket == 0) {
      out.push_back(c == '_' ? ' ' : c);
    }
  }
  while (!out.empty() && (out.back() == ' ' || out.back() == '-')) out.pop_back();
  while (!out.empty() && out.front() == ' ') out.erase(out.begin());
  return out.empty() ? stem : out;
}

std::string find_cover(const std::string& data_root, const std::string& sys_folder,
                       const fs::path& rom) {
  std::error_code ec;
  const std::string stem = rom.stem().string();
  const fs::path candidates[] = {
      fs::path(data_root) / "Imgs" / sys_folder / (stem + ".png"),
      fs::path(data_root) / "Imgs" / sys_folder / (stem + ".jpg"),
      fs::path(data_root) / "Roms" / sys_folder / "Imgs" / (stem + ".png"),
      fs::path(data_root) / "Roms" / sys_folder / "Imgs" / (stem + ".jpg"),
      rom.parent_path() / "Imgs" / (stem + ".png"),  // ROM in a sub folder
      rom.parent_path() / "Imgs" / (stem + ".jpg"),
  };
  for (const auto& p : candidates) {
    if (fs::is_regular_file(p, ec)) return p.string();
  }
  return {};
}

// Sub folder levels searched below a system folder (3: Roms/GBA/a/b/c/x.gba).
constexpr int kMaxRomDepth = 3;

// Folders that hold covers or other non-ROM files, never games.
bool is_skipped_dir(const std::string& name) {
  if (name.empty() || name[0] == '.') return true;
  const std::string n = lower_str(name);
  return n == "imgs" || n == "media" || n == "images" || n == "boxart" || n == "covers";
}

// Adds the discs a playlist lists (one path per line, relative to it).
void add_playlist_discs(const fs::path& m3u, std::unordered_set<std::string>& out) {
  std::ifstream in(m3u, std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    const fs::path disc(line);
    out.insert((disc.is_absolute() ? disc : m3u.parent_path() / disc).lexically_normal().string());
  }
}

}  // namespace

const std::vector<RetroSystemSpec>& retro_system_specs() {
  static const std::vector<RetroSystemSpec> kSpecs = {
      {"GB", "Game Boy", "GB", "gambatte_libretro.so", "Roms/GB", ".gb|.zip|.7z", false},
      {"GBC", "Game Boy Color", "GBC", "gambatte_libretro.so", "Roms/GBC", ".gbc|.zip|.7z", false},
      {"GBA", "Game Boy Advance", "GBA", "mgba_libretro.so", "Roms/GBA", ".gba|.zip|.7z", false},
      {"NES", "NES / Famicom", "NES", "fceumm_libretro.so", "Roms/FC|Roms/NES", ".nes|.fds|.zip|.7z", false},
      {"SNES", "Super Nintendo", "SNES", "snes9x_libretro.so", "Roms/SFC|Roms/SNES", ".sfc|.smc|.zip|.7z", false},
      {"PSX", "PlayStation", "PSX", "pcsx_rearmed_libretro.so", "Roms/PS|Roms/PSX", ".chd|.pbp|.cue|.m3u|.iso", true},
      {"MD", "Sega Mega Drive", "MD", "genesis_plus_gx_libretro.so", "Roms/MD|Roms/GENESIS", ".md|.gen|.smd|.bin|.zip|.7z", false},
      {"MS", "Sega Master System", "SMS", "genesis_plus_gx_libretro.so", "Roms/MS|Roms/SMS", ".sms|.zip|.7z", false},
      {"GG", "Sega Game Gear", "GG", "genesis_plus_gx_libretro.so", "Roms/GG", ".gg|.zip|.7z", false},
      {"SEGACD", "Sega CD", "SCD", "genesis_plus_gx_libretro.so", "Roms/SEGACD|Roms/MDCD", ".chd|.cue|.iso|.m3u", true},
      {"AMIGA", "Commodore Amiga", "AMIGA", "puae_libretro.so", "Roms/AMIGA", ".adf|.lha|.hdf|.ipf|.m3u|.zip", true},
      {"PCE", "PC Engine", "PCE", "mednafen_pce_fast_libretro.so", "Roms/PCE", ".pce|.chd|.cue|.zip", false},
      {"NGP", "Neo Geo Pocket", "NGP", "mednafen_ngp_libretro.so", "Roms/NGP", ".ngp|.zip|.7z", false},
      {"NGPC", "Neo Geo Pocket Color", "NGPC", "mednafen_ngp_libretro.so", "Roms/NGPC|Roms/NGC", ".ngc|.ngpc|.zip|.7z", false},
      {"WS", "WonderSwan / Color", "WS", "mednafen_wswan_libretro.so", "Roms/WS|Roms/WSC", ".ws|.wsc|.zip|.7z", false},
      {"LYNX", "Atari Lynx", "LYNX", "handy_libretro.so", "Roms/LYNX", ".lnx|.zip|.7z", false},
      {"VB", "Virtual Boy", "VB", "mednafen_vb_libretro.so", "Roms/VB", ".vb|.vboy|.zip|.7z", false},
      {"MSX", "MSX", "MSX", "bluemsx_libretro.so", "Roms/MSX|Roms/MSX2", ".rom|.mx1|.mx2|.dsk|.zip|.7z", false},
      {"ARCADE", "Arcade / Neo Geo", "ARCADE", "fbneo_libretro.so", "Roms/FBNEO|Roms/NEOGEO|Roms/ARCADE", ".zip|.7z", true},
  };
  return kSpecs;
}

const char* retro_thumbnail_system(const std::string& id) {
  static const struct { const char* id; const char* name; } kNames[] = {
      {"GB", "Nintendo - Game Boy"},
      {"GBC", "Nintendo - Game Boy Color"},
      {"GBA", "Nintendo - Game Boy Advance"},
      {"NES", "Nintendo - Nintendo Entertainment System"},
      {"SNES", "Nintendo - Super Nintendo Entertainment System"},
      {"PSX", "Sony - PlayStation"},
      {"MD", "Sega - Mega Drive - Genesis"},
      {"MS", "Sega - Master System - Mark III"},
      {"GG", "Sega - Game Gear"},
      {"SEGACD", "Sega - Mega-CD - Sega CD"},
      {"AMIGA", "Commodore - Amiga"},
      {"PCE", "NEC - PC Engine - TurboGrafx 16"},
      {"NGP", "SNK - Neo Geo Pocket"},
      {"NGPC", "SNK - Neo Geo Pocket Color"},
      {"WS", "Bandai - WonderSwan Color"},
      {"LYNX", "Atari - Lynx"},
      {"VB", "Nintendo - Virtual Boy"},
      {"MSX", "Microsoft - MSX"},
  };
  for (const auto& n : kNames) {
    if (id == n.id) return n.name;
  }
  return nullptr;
}

std::string retro_system_folder(const std::string& rom_path) {
  // ROMs may sit in sub folders (Roms/GBA/Pokemon/x.gba): the system folder
  // is the one directly below "Roms", not the ROM's own folder.
  const fs::path rom(rom_path);
  for (fs::path dir = rom.parent_path(); dir.has_parent_path() && dir != dir.parent_path();
       dir = dir.parent_path()) {
    if (dir.parent_path().filename() == "Roms") return dir.filename().string();
  }
  return rom.parent_path().filename().string();
}

std::vector<RetroSystemLibrary> scan_retro_libraries(const std::string& data_root) {
  std::vector<RetroSystemLibrary> libs;
  const auto& specs = retro_system_specs();
  std::error_code ec;

  for (const auto& spec : specs) {
    RetroSystemLibrary lib;
    lib.spec = &spec;
    const auto folders = split_pipe(spec.folders);
    const auto exts = split_pipe(spec.extensions);
    // Files a playlist (.m3u) names are its discs: listed once, as the playlist.
    std::unordered_set<std::string> playlist_discs;

    for (const auto& rel_dir : folders) {
      const fs::path dir = fs::path(data_root) / rel_dir;
      if (!fs::is_directory(dir, ec)) continue;
      const std::string sys_folder = dir.filename().string();
      // Sub folders count too (Roms/GBA/Pokemon/...), up to kMaxRomDepth
      // levels below the system folder. One pass per folder keeps FAT fast.
      fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
      for (const fs::recursive_directory_iterator end; it != end; it.increment(ec)) {
        if (ec) {
          ec.clear();
          continue;
        }
        const fs::path p = it->path();
        const std::string fname = p.filename().string();
        if (it->is_directory(ec)) {
          if (it.depth() >= kMaxRomDepth || is_skipped_dir(fname)) it.disable_recursion_pending();
          continue;
        }
        if (!it->is_regular_file(ec)) continue;
        if (fname.empty() || fname[0] == '.') continue;
        const std::string ext = lower_str(p.extension().string());
        if (std::find(exts.begin(), exts.end(), ext) == exts.end()) continue;
        if (ext == ".m3u") add_playlist_discs(p, playlist_discs);

        const std::string stem = p.stem().string();
        RetroGameEntry g;
        g.system_id = spec.id;
        g.core = spec.core;
        g.title = clean_rom_title(stem);
        g.path = p.string();
        g.cover_path = find_cover(data_root, sys_folder, p);
        lib.games.push_back(std::move(g));
      }
    }

    if (!playlist_discs.empty()) {
      lib.games.erase(std::remove_if(lib.games.begin(), lib.games.end(),
                                     [&](const RetroGameEntry& g) {
                                       return playlist_discs.count(fs::path(g.path).lexically_normal().string()) > 0;
                                     }),
                      lib.games.end());
    }
    std::sort(lib.games.begin(), lib.games.end(), [](const RetroGameEntry& a, const RetroGameEntry& b) {
      return lower_str(a.title) < lower_str(b.title);
    });
    libs.push_back(std::move(lib));
  }
  return libs;
}

}  // namespace portal
