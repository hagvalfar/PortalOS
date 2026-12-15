#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/hardware.hpp"
#include "core/i18n.hpp"
#include "core/network.hpp"
#include "media/media_scanner.hpp"
#include "media/psp_scanner.hpp"
#include "ui/app_store.hpp"
#include "ui/theme_store.hpp"

namespace fs = std::filesystem;

namespace {

void write_u16_le(std::vector<uint8_t>& buf, size_t off, uint16_t v) {
  buf[off] = static_cast<uint8_t>(v & 0xFF);
  buf[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

void write_u32_le(std::vector<uint8_t>& buf, size_t off, uint32_t v) {
  buf[off] = static_cast<uint8_t>(v & 0xFF);
  buf[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
  buf[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
  buf[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}

std::vector<uint8_t> build_test_param_sfo(const std::string& disc_id, const std::string& title) {
  // Two UTF-8 entries: DISC_ID and TITLE
  const std::string keys = std::string("DISC_ID\0TITLE\0", 14);
  std::vector<uint8_t> data;
  data.resize(20 + 2 * 16 + keys.size() + disc_id.size() + 1 + title.size() + 1, 0);

  data[0] = 0x00;
  data[1] = 'P';
  data[2] = 'S';
  data[3] = 'F';
  write_u32_le(data, 4, 0x00000101);
  const uint32_t key_table = 20 + 32;
  const uint32_t data_table = key_table + static_cast<uint32_t>(keys.size());
  write_u32_le(data, 8, key_table);
  write_u32_le(data, 12, data_table);
  write_u32_le(data, 16, 2);

  // Entry 0: DISC_ID
  write_u16_le(data, 20 + 0, 0);
  write_u16_le(data, 20 + 2, 0x0204);
  write_u32_le(data, 20 + 4, static_cast<uint32_t>(disc_id.size() + 1));
  write_u32_le(data, 20 + 8, static_cast<uint32_t>(disc_id.size() + 1));
  write_u32_le(data, 20 + 12, 0);

  // Entry 1: TITLE
  write_u16_le(data, 36 + 0, 8);
  write_u16_le(data, 36 + 2, 0x0204);
  write_u32_le(data, 36 + 4, static_cast<uint32_t>(title.size() + 1));
  write_u32_le(data, 36 + 8, static_cast<uint32_t>(title.size() + 1));
  write_u32_le(data, 36 + 12, static_cast<uint32_t>(disc_id.size() + 1));

  std::memcpy(&data[key_table], keys.data(), keys.size());
  std::memcpy(&data[data_table], disc_id.data(), disc_id.size());
  std::memcpy(&data[data_table + disc_id.size() + 1], title.data(), title.size());
  return data;
}

void write_iso_dir_record(std::vector<uint8_t>& iso,
                          size_t offset,
                          uint32_t lba,
                          uint32_t size,
                          bool is_dir,
                          const std::string& name) {
  const uint8_t rec_len = static_cast<uint8_t>(33 + name.size() + ((name.size() % 2 == 0) ? 1 : 0));
  iso[offset] = rec_len;
  write_u32_le(iso, offset + 2, lba);
  write_u32_le(iso, offset + 10, size);
  iso[offset + 25] = is_dir ? 0x02 : 0x00;
  iso[offset + 32] = static_cast<uint8_t>(name.size());
  std::memcpy(&iso[offset + 33], name.data(), name.size());
}

void test_config_roundtrip(const fs::path& tmp) {
  portal::PortalConfig orig;
  assert(orig.language == portal::Language::English);
  assert(orig.setup_completed == false);
  orig.language = portal::Language::German;
  orig.setup_completed = true;
  orig.rgb_mode = portal::RgbMode::Static;
  orig.rgb_color = portal::RgbColorPreset::Orange;
  orig.rgb_brightness = 50;
  orig.fn_action = portal::FnAction::ToggleRgb;
  orig.update_repo = "MyUser/PortalOS";
  orig.cpu_profile = portal::CpuProfile::Performance;
  orig.fan_mode = portal::FanMode::Quiet;
  orig.ppsspp_backend = portal::PpssppBackend::OpenGLES;
  orig.ppsspp_resolution = 3;
  orig.swap_xo = true;
  orig.skip_coldboot = true;
  orig.active_theme = "obsidian-cfw";
  orig.show_battery_percent = false;
  orig.clock_12h = true;
  orig.show_status_cpu = true;

  const std::string path = (tmp / "portal.conf").string();
  assert(portal::save_config(path, orig));

  portal::PortalConfig loaded;
  assert(portal::load_config(path, loaded));
  assert(loaded.cpu_profile == portal::CpuProfile::Performance);
  assert(loaded.language == portal::Language::German);
  assert(loaded.setup_completed == true);
  assert(loaded.rgb_mode == portal::RgbMode::Static);
  assert(loaded.rgb_color == portal::RgbColorPreset::Orange);
  assert(loaded.rgb_brightness == 50);
  assert(loaded.fn_action == portal::FnAction::ToggleRgb);
  assert(loaded.update_repo == "MyUser/PortalOS");
  assert(std::string(portal::kPortalOsVersion) == "0.1.0");
  assert(std::string(portal::tr(portal::Language::English, "cat.settings")) == "Settings");
  assert(std::string(portal::tr(portal::Language::German, "cat.settings")) == "Einstellungen");
  assert(loaded.fan_mode == portal::FanMode::Quiet);
  assert(loaded.ppsspp_backend == portal::PpssppBackend::OpenGLES);
  assert(loaded.ppsspp_resolution == 3);
  assert(loaded.swap_xo == true);
  assert(loaded.skip_coldboot == true);
  assert(loaded.active_theme == "obsidian-cfw");
  assert(loaded.show_battery_percent == false);
  assert(loaded.clock_12h == true);
  assert(loaded.show_status_cpu == true);
}

void test_sfo_and_iso_scanner(const fs::path& tmp) {
  const auto sfo = build_test_param_sfo("ULUS10491", "Ridge Racer Portal");
  const auto info = portal::parse_param_sfo(sfo);
  assert(info.valid);
  assert(info.disc_id == "ULUS10491");
  assert(info.title == "Ridge Racer Portal");

  // Build minimal 20-sector ISO9660 image with PSP_GAME/PARAM.SFO
  constexpr size_t kSec = 2048;
  std::vector<uint8_t> iso(20 * kSec, 0);
  // Sector 16: PVD
  iso[16 * kSec] = 0x01;
  std::memcpy(&iso[16 * kSec + 1], "CD001", 5);
  write_u32_le(iso, 16 * kSec + 156 + 2, 17);
  write_u32_le(iso, 16 * kSec + 156 + 10, kSec);

  // Sector 17: root directory containing PSP_GAME
  write_iso_dir_record(iso, 17 * kSec, 18, kSec, true, "PSP_GAME");
  // Sector 18: PSP_GAME directory containing PARAM.SFO;1
  write_iso_dir_record(iso, 18 * kSec, 19, static_cast<uint32_t>(sfo.size()), false, "PARAM.SFO;1");
  // Sector 19: PARAM.SFO payload
  std::memcpy(&iso[19 * kSec], sfo.data(), sfo.size());

  const fs::path iso_dir = tmp / "ISO";
  fs::create_directories(iso_dir);
  const fs::path iso_file = iso_dir / "test_game.iso";
  {
    std::ofstream out(iso_file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(iso.data()), static_cast<std::streamsize>(iso.size()));
  }

  const auto games = portal::scan_psp_games(tmp.string());
  assert(games.size() == 1);
  assert(games[0].title == "Ridge Racer Portal");
  assert(games[0].disc_id == "ULUS10491");
  assert(games[0].format == "ISO");

  // Test Libretro title normalization & cached PNG boxart loading
  assert(portal::normalize_libretro_title("Ratchet & Clank: Size Matters") ==
         "Ratchet _ Clank_ Size Matters");
  const fs::path cache_dir = tmp / "cache" / "ULUS10491";
  fs::create_directories(cache_dir);
  const fs::path fake_png = cache_dir / "boxart.png";
  {
    std::ofstream png_out(fake_png, std::ios::binary);
    const unsigned char sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    png_out.write(reinterpret_cast<const char*>(sig), 8);
  }
  portal::PspGameEntry scraped = games[0];
  assert(portal::scrape_psp_boxart(scraped, tmp.string(), false));
  assert(scraped.icon_path == fake_png.string());
}

void test_media_and_themes(const fs::path& tmp) {
  fs::create_directories(tmp / "Music");
  fs::create_directories(tmp / "Pictures");
  fs::create_directories(tmp / "Videos");
  std::ofstream(tmp / "Music" / "b_track.mp3") << "x";
  std::ofstream(tmp / "Music" / "a_track.flac") << "x";
  std::ofstream(tmp / "Music" / "ignore.txt") << "x";
  std::ofstream(tmp / "Pictures" / "wall.png") << "x";
  std::ofstream(tmp / "Videos" / "clip.mp4") << "x";

  const auto music = portal::scan_media_dir(tmp.string(), portal::MediaKind::Music);
  assert(music.size() == 2);
  assert(music[0].display_name == "a_track");
  assert(music[1].display_name == "b_track");
  assert(portal::scan_media_dir(tmp.string(), portal::MediaKind::Photo).size() == 1);
  assert(portal::scan_media_dir(tmp.string(), portal::MediaKind::Video).size() == 1);

  const fs::path repo_assets = fs::path(SOURCE_DIR_ASSETS);
  const auto catalog =
      portal::load_theme_store_catalog(tmp.string(), repo_assets.string(), "", false);
  assert(catalog.size() >= 4);
  assert(portal::install_theme_from_catalog(catalog[1], tmp.string()));
  const auto installed = portal::discover_installed_themes(tmp.string(), repo_assets.string());
  bool found_theme = false;
  for (const auto& t : installed) {
    if (t.id == "xmb-green") found_theme = true;
  }
  assert(found_theme);

  auto apps = portal::load_app_store_catalog(tmp.string(), repo_assets.string(), "", false);
  assert(apps.size() >= 6);
  assert(apps[0].id == "PortMaster");
  // Install local stub app (BootRetroArch is the last item with empty url)
  assert(portal::install_app_from_catalog(apps.back(), tmp.string()));
  const auto inst_apps = portal::discover_installed_apps(tmp.string());
  assert(inst_apps.size() == 1);
  assert(inst_apps[0].id == "BootRetroArch");
}

void test_ota_helpers() {
  assert(portal::is_newer_version("0.2.1", "0.2.0"));
  assert(portal::is_newer_version("v0.10.0", "0.2.0"));
  assert(portal::is_newer_version("1.0.0", "0.9.9"));
  assert(!portal::is_newer_version("0.2.0", "0.2.0"));
  assert(!portal::is_newer_version("0.1.9", "0.2.0"));

  const std::string fake_json = R"({
    "tag_name": "v0.2.1",
    "assets": [
      {"browser_download_url": "https://github.com/hagvalfar/PortalOS/releases/download/v0.2.1/PortalOS-v0.2.1-TG5050-PPSSPP-1.19.3.img.xz"},
      {"browser_download_url": "https://github.com/hagvalfar/PortalOS/releases/download/v0.2.1/PortalOS-TG5050-OTA.tar.gz"},
      {"browser_download_url": "https://github.com/hagvalfar/PortalOS/releases/download/v0.2.1/PortalOS-TG5050-OTA.tar.gz.sha256"}
    ]
  })";
  std::string name, sha_url;
  const std::string ota_url = portal::select_ota_asset_url(fake_json, &name, &sha_url);
  assert(name == "PortalOS-TG5050-OTA.tar.gz");
  assert(ota_url.find("PortalOS-TG5050-OTA.tar.gz") != std::string::npos);
  assert(sha_url.find("PortalOS-TG5050-OTA.tar.gz.sha256") != std::string::npos);
}

void test_storage_breakdown(const fs::path& tmp) {
  const auto sb = portal::scan_storage_breakdown(tmp.string());
  assert(sb.games.file_count >= 1);
  assert(sb.games.bytes > 0);
  assert(sb.music.file_count >= 2);
  assert(sb.photos.file_count >= 1);
  assert(sb.videos.file_count >= 1);
  assert(portal::format_bytes_human(512) == "512 B");
  assert(portal::format_bytes_human(2048) == "2.0 KB");
  assert(portal::format_bytes_human(5ULL * 1024 * 1024) == "5.0 MB");
  assert(portal::format_bytes_human(2ULL * 1024 * 1024 * 1024) == "2.00 GB");

  const uint64_t freed = portal::clear_directory_contents((tmp / "cache").string());
  assert(freed > 0);
}

void test_i18n_languages() {
  portal::init_i18n(SOURCE_DIR_ASSETS);
  assert(std::string(portal::tr(portal::Language::English, "cat.settings")) == "Settings");
  assert(std::string(portal::tr(portal::Language::German, "cat.settings")) == "Einstellungen");
  assert(std::string(portal::tr(portal::Language::Spanish, "cat.settings")) == "Ajustes");
  assert(std::string(portal::tr(portal::Language::French, "cat.settings")) == "Paramètres");
  assert(std::string(portal::tr(portal::Language::Italian, "cat.settings")) == "Impostazioni");
  assert(std::string(portal::tr(portal::Language::Portuguese, "cat.settings")) == "Configurações");
  assert(std::string(portal::tr(portal::Language::Polish, "cat.settings")) == "Ustawienia");
  assert(std::string(portal::tr(portal::Language::Japanese, "cat.settings")) == "設定");
  assert(portal::language_from_string("fr") == portal::Language::French);
  assert(portal::language_from_string("ja") == portal::Language::Japanese);
  assert(portal::language_from_string("Polski") == portal::Language::Polish);
}

}  // namespace

int main() {
  const fs::path tmp = fs::temp_directory_path() / "portalos_core_tests";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  fs::create_directories(tmp, ec);

  test_config_roundtrip(tmp);
  test_sfo_and_iso_scanner(tmp);
  test_media_and_themes(tmp);
  test_ota_helpers();
  test_storage_breakdown(tmp);
  test_i18n_languages();

  fs::remove_all(tmp, ec);
  std::cout << "[PortalOS] All core tests passed!\n";
  return 0;
}
