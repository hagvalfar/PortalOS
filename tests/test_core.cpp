#include <algorithm>
#include <chrono>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <zlib.h>

#include "core/config.hpp"
#include "core/hardware.hpp"
#include "core/i18n.hpp"
#include "core/network.hpp"
#include "media/media_scanner.hpp"
#include "media/psp_scanner.hpp"
#include "media/retro_scanner.hpp"
#include "apps/apps.hpp"
#include "core/json.hpp"
#include "core/sha256.hpp"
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
  assert(std::string(portal::kPortalOsVersion).size() >= 3);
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

  // The second scan takes the metadata from cache/games.idx without opening
  // the image: break the PVD in place (same size and time) and scan again.
  assert(fs::exists(tmp / "cache" / "games.idx"));
  {
    const auto mtime = fs::last_write_time(iso_file);
    std::fstream f(iso_file, std::ios::binary | std::ios::in | std::ios::out);
    f.seekp(16 * kSec);
    f.put(0x00);
    f.close();
    fs::last_write_time(iso_file, mtime);
  }
  const auto cached = portal::scan_psp_games(tmp.string());
  assert(cached.size() == 1 && cached[0].title == "Ridge Racer Portal");
  // A changed file (new time) is read again; the broken PVD gives no title.
  fs::last_write_time(iso_file, fs::last_write_time(iso_file) + std::chrono::seconds(5));
  const auto reread = portal::scan_psp_games(tmp.string());
  assert(reread.size() == 1 && reread[0].title == "test_game");
  {
    std::fstream f(iso_file, std::ios::binary | std::ios::in | std::ios::out);
    f.seekp(16 * kSec);
    f.put(0x01);
  }
  fs::last_write_time(iso_file, fs::last_write_time(iso_file) + std::chrono::seconds(5));
  const auto restored = portal::scan_psp_games(tmp.string());
  assert(restored.size() == 1 && restored[0].title == "Ridge Racer Portal");

  // Test Libretro title normalization & cached PNG boxart loading
  {
    // Cover names in any language (libretro-thumbnails, Game Boy).
    const std::vector<std::string> gb = {
        "Pokemon - Blaue Edition (Germany) (SGB Enhanced)",
        "Pokemon - Blue Version (USA, Europe) (SGB Enhanced)",
        "Pokemon - Edicion Azul (Spain) (SGB Enhanced)",
        "Pokemon - Gelbe Edition - Special Pikachu Edition (Germany) (CGB+SGB Enhanced)",
        "Pokemon - Rote Edition (Germany) (SGB Enhanced)",
        "Pokemon - Red Version (USA, Europe) (SGB Enhanced)",
        "Pokemon - Version Bleue (France) (SGB Enhanced)",
        "Pokemon - Versione Blu (Italy) (SGB Enhanced)",
        "Pokemon - Yellow Version - Special Pikachu Edition (USA, Europe) (CGB+SGB Enhanced)",
        "Tetris (World) (Rev 1)", "Tetris (Japan) (En)", "Tetris (World) (Beta)",
        "Legend of Zelda, The - Link's Awakening (USA, Europe) (Rev 2)"};
    assert(portal::best_thumbnail_name(gb, "Pokemon Blaue Edition") == gb[0]);
    assert(portal::best_thumbnail_name(gb, "Pokémon Blaue Edition") == gb[0]);
    assert(portal::best_thumbnail_name(gb, "Pokemon Gelbe Edition") == gb[3]);
    assert(portal::best_thumbnail_name(gb, "Pokemon Rote Edition") == gb[4]);
    assert(portal::best_thumbnail_name(gb, "Pokemon Blue Edition") == gb[1]);
    assert(portal::best_thumbnail_name(gb, "Pokemon - Version Bleue (France)") == gb[6]);
    assert(portal::best_thumbnail_name(gb, "Pokemon Versione Blu") == gb[7]);
    assert(portal::best_thumbnail_name(gb, "Tetris") == gb[9]);
    assert(portal::best_thumbnail_name(gb, "Zelda Links Awakening").empty() ||
           portal::best_thumbnail_name(gb, "Zelda Links Awakening") == gb[12]);
    assert(portal::best_thumbnail_name(gb, "Super Mario Land").empty());
    // Only the translation fallback knows "Blauer Diamant" is not here; a
    // colour alone must not pick another game.
    assert(portal::best_thumbnail_name(gb, "Blaue").empty());
  }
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
}

void write_text(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}

// Builds a zip from (name, content) pairs with Python's zipfile (tests only).
void make_zip(const fs::path& zip, const std::vector<std::pair<std::string, std::string>>& files) {
  const fs::path src = zip.string() + ".src";
  fs::remove_all(src);
  std::string py = "import zipfile,sys\nz=zipfile.ZipFile(sys.argv[1],'w')\n";
  int i = 0;
  for (const auto& [name, content] : files) {
    const fs::path f = src / ("f" + std::to_string(i++));
    write_text(f, content);
    py += "z.write('" + f.string() + "','" + name + "')\n";
  }
  py += "z.close()\n";
  write_text(src / "mk.py", py);
  const std::string cmd = "python3 '" + (src / "mk.py").string() + "' '" + zip.string() + "'";
  assert(std::system(cmd.c_str()) == 0);
  fs::remove_all(src);
}

std::string manifest_json(const std::string& id, const std::string& version, const std::string& extra = "") {
  return R"({"schema": 1, "id": ")" + id + R"(", "version": ")" + version +
         R"(", "name": {"en": "Hello", "de": "Hallo"}, "description": "Test app")" + extra + "}";
}

void test_json_and_sha256() {
  portal::JsonValue v;
  assert(portal::JsonValue::parse(R"({"a": [1, 2.5, true, null], "s": "xä😀\n"})", v));
  assert(v["a"].items().size() == 4);
  assert(v["a"].items()[1].as_number() == 2.5);
  assert(v["s"].as_string() == "x\xc3\xa4\xf0\x9f\x98\x80\n");
  assert(v["missing"].is_null());
  std::string err;
  assert(!portal::JsonValue::parse(R"({"a": 1,})", v, &err));
  assert(!err.empty());
  assert(!portal::JsonValue::parse("[1] x", v));

  assert(portal::sha256_hex("", 0) ==
         "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  assert(portal::sha256_hex("abc", 3) ==
         "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  const std::string million(1000000, 'a');
  assert(portal::sha256_hex(million.data(), million.size()) ==
         "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

void test_app_manifest() {
  portal::JsonValue v;
  portal::AppManifest m;
  std::string err;

  assert(portal::JsonValue::parse(manifest_json("hello-app", "1.0.0"), v));
  assert(portal::parse_app_manifest(v, m, err));
  assert(m.type == portal::AppType::App && m.launch == "launch.sh");
  assert(m.name.get("de") == "Hallo" && m.name.get("fr") == "Hello");
  assert(m.description.get("de") == "Test app");

  for (const char* bad_id : {"Hello", "a", "-x", "has space", "../x"}) {
    assert(portal::JsonValue::parse(manifest_json(bad_id, "1.0.0"), v));
    assert(!portal::parse_app_manifest(v, m, err));
  }
  assert(portal::JsonValue::parse(manifest_json("ok", "v1"), v));
  assert(!portal::parse_app_manifest(v, m, err));
  assert(portal::JsonValue::parse(manifest_json("ok", "1.0", R"(, "launch": "../escape.sh")"), v));
  assert(!portal::parse_app_manifest(v, m, err));
  assert(portal::JsonValue::parse(manifest_json("svc", "1.0", R"(, "type": "service", "service": {"start": "start.sh"})"), v));
  assert(!portal::parse_app_manifest(v, m, err));
  assert(portal::JsonValue::parse(R"({"schema": 99, "id": "x1", "version": "1", "name": "X"})", v));
  assert(!portal::parse_app_manifest(v, m, err));
  assert(err.find("newer PortalOS") != std::string::npos);

  m.min_portalos = "99.0";
  assert(!portal::app_is_compatible(m));
  m.min_portalos = "0.1";
  assert(portal::app_is_compatible(m));

  // "devices": catalog entries for another device are left out.
  {
    const std::string other = std::string(portal::portal_device_id()) == "tg3040" ? "tg5040" : "tg3040";
    const std::string cat = std::string(R"({"schema": 1, "apps": [)") +
        R"({"schema": 1, "id": "mine", "version": "1.0", "name": "M", "devices": [")" +
        portal::portal_device_id() + R"("]},)" +
        R"({"schema": 1, "id": "other", "version": "1.0", "name": "O", "devices": [")" + other + R"("]},)" +
        R"({"schema": 1, "id": "all", "version": "1.0", "name": "A"}]})";
    std::vector<portal::CatalogApp> list;
    assert(portal::parse_app_catalog(cat, list, err, nullptr));
    assert(list.size() == 2 && list[0].manifest.id == "mine" && list[1].manifest.id == "all");
  }

  // The bundled catalog parses and has every app of the old store.
  std::ifstream in(std::string(SOURCE_DIR_ASSETS) + "/app_store/catalog.json");
  std::stringstream ss;
  ss << in.rdbuf();
  std::vector<portal::CatalogApp> catalog;
  std::vector<std::string> warnings;
  assert(portal::parse_app_catalog(ss.str(), catalog, err, &warnings));
  assert(warnings.empty());
  // The 14 apps of the old store (some still "coming soon") plus new ones.
  assert(catalog.size() >= 14);
  for (const char* id : {"portmaster", "retroarch", "audiobookshelf", "grout", "moonlight", "itchio",
                         "cheat-downloader", "pico8", "pocket-controller", "ftp-server",
                         "filebrowser", "dufs", "syncthing", "ssh-server"}) {
    assert(std::any_of(catalog.begin(), catalog.end(),
                       [&](const portal::CatalogApp& a) { return a.manifest.id == id; }));
  }
}

void test_app_install_and_services(const fs::path& tmp) {
  const fs::path root = tmp / "apps_root";
  fs::remove_all(root);
  fs::create_directories(root / "PortalOS");
  fs::copy_file(std::string(SOURCE_DIR_TARGET) + "/app_runner.sh", root / "PortalOS" / "app_runner.sh");
  const portal::AppPaths paths = portal::AppPaths::for_root(root.string());
  std::string err;

  // Install from a zip whose files sit in one top-level folder.
  const fs::path zip1 = tmp / "hello-1.zip";
  make_zip(zip1, {{"hello/app.json", manifest_json("hello", "1.0.0")},
                  {"hello/launch.sh", "#!/bin/sh\necho \"$PORTAL_APP_ID $PORTAL_LANG\" > \"$PORTAL_DATA_DIR/ran.txt\"\n"},
                  {"hello/icon.png", "png"}});
  assert(portal::install_app_zip(zip1.string(), root.string(), "hello", err));
  auto apps = portal::discover_installed_apps(root.string());
  assert(apps.size() == 1 && apps[0].id == "hello" && apps[0].manifest.version == "1.0.0");
  assert(!apps[0].icon_path.empty());
  assert(fs::is_directory(fs::path(paths.data_dir) / "hello"));

  // Run it through the runner like runportal.sh does.
  const std::string run = portal::app_runner_command(root.string(), "run", apps[0].dir, "launch.sh", "de");
  assert(std::system(run.c_str()) == 0);
  std::ifstream ran(fs::path(paths.data_dir) / "hello" / "ran.txt");
  std::string ran_text;
  std::getline(ran, ran_text);
  assert(ran_text == "hello de");
  assert(fs::exists(fs::path(paths.logs_dir) / "hello.log"));

  // Wrong id and unsafe paths are refused; the installed version stays.
  assert(!portal::install_app_zip(zip1.string(), root.string(), "other", err));
  const fs::path evil = tmp / "evil.zip";
  make_zip(evil, {{"app.json", manifest_json("hello", "9.0.0")}, {"../outside.txt", "x"}});
  assert(!portal::install_app_zip(evil.string(), root.string(), "hello", err));
  assert(!fs::exists(root / "PortalOS" / "outside.txt"));
  const fs::path missing = tmp / "missing.zip";
  make_zip(missing, {{"app.json", manifest_json("hello", "9.0.0")}});
  assert(!portal::install_app_zip(missing.string(), root.string(), "hello", err));
  assert(err.find("launch.sh") != std::string::npos);

  // Catalog install over file:// with checksum; an update keeps the data dir.
  const fs::path zip2 = tmp / "hello-2.zip";
  make_zip(zip2, {{"app.json", manifest_json("hello", "1.1.0")}, {"launch.sh", "#!/bin/sh\n"}});
  portal::CatalogApp entry;
  entry.manifest.id = "hello";
  entry.manifest.version = "1.1.0";
  entry.download_url = "file://" + zip2.string();
  entry.sha256 = std::string(64, '0');
  assert(!portal::install_catalog_app(entry, root.string(), err));
  assert(err.find("checksum") != std::string::npos);
  entry.sha256 = portal::sha256_file_hex(zip2.string());
  assert(portal::install_catalog_app(entry, root.string(), err));
  apps = portal::discover_installed_apps(root.string());
  assert(apps.size() == 1 && apps[0].manifest.version == "1.1.0");
  assert(fs::exists(fs::path(paths.data_dir) / "hello" / "ran.txt"));

  // A service: start / status / stop through the runner, autostart list.
  const fs::path svc_zip = tmp / "svc.zip";
  make_zip(svc_zip,
           {{"app.json", manifest_json("test-svc", "1.0.0",
                                       R"(, "type": "service", "service": {"start": "start.sh", "stop": "stop.sh", "info": "ftp://{ip}:21"})")},
            {"start.sh", "#!/bin/sh\n: > \"$PORTAL_DATA_DIR/up\"\n"},
            {"stop.sh", "#!/bin/sh\nrm -f \"$PORTAL_DATA_DIR/up\"\n"}});
  assert(portal::install_app_zip(svc_zip.string(), root.string(), "", err));
  portal::InstalledApp svc;
  for (const auto& a : portal::discover_installed_apps(root.string())) {
    if (a.id == "test-svc") svc = a;
  }
  assert(svc.is_service());
  assert(portal::service_info_text(svc, "10.0.0.2") == "ftp://10.0.0.2:21");
  portal::service_stop(svc, root.string(), "en");
  assert(!portal::service_running(svc, root.string()));
  assert(portal::service_start(svc, root.string(), "en", err));
  assert(portal::service_running(svc, root.string()));
  assert(fs::exists(fs::path(paths.data_dir) / "test-svc" / "up"));
  {
    std::ofstream info(fs::path(paths.data_dir) / "test-svc" / "service-info.txt");
    info << "ftp://{ip}:2121  user portal  pw abc\n";
  }
  assert(portal::service_info_text(svc, "10.0.0.2", root.string()) ==
         "ftp://10.0.0.2:2121  user portal  pw abc");
  assert(portal::service_stop(svc, root.string(), "en"));
  assert(!portal::service_running(svc, root.string()));
  assert(portal::set_autostart(svc, root.string(), true));
  assert(portal::load_autostart(root.string()).count("test-svc") == 1);
  assert(portal::set_autostart(svc, root.string(), false));
  assert(portal::load_autostart(root.string()).empty());

  // Old apps under /Apps: stock tools PortalOS replaces are hidden, apps of
  // the old store point to their replacement.
  write_text(root / "Apps" / "Audiobookshelf" / "launch.sh", "#!/bin/sh\n");
  write_text(root / "Apps" / "InputTester" / "launch.sh", "#!/bin/sh\n");
  write_text(root / "Apps" / "Stock" / "launch.sh", "#!/bin/sh\n");
  write_text(root / "Apps" / "Stock" / "config.json", R"({"label": "Stock Tool", "icon": "icon.png"})");
  apps = portal::discover_installed_apps(root.string());
  assert(apps.size() == 4);
  assert(apps[0].kind == portal::InstalledKind::Package);
  bool found_abs = false, found_stock = false;
  for (const auto& a : apps) {
    if (a.id == "Audiobookshelf") found_abs = (a.replaced_by == "audiobookshelf");
    if (a.id == "Stock") found_stock = (a.display_name("en") == "Stock Tool" && a.replaced_by.empty());
    assert(a.id != "InputTester");
  }
  assert(found_abs && found_stock);

  // An install cut off between the two renames is rolled back at startup.
  fs::rename(fs::path(paths.apps_dir) / "hello", fs::path(paths.apps_dir) / ".old-hello");
  fs::create_directories(fs::path(paths.apps_dir) / ".staging-hello");
  portal::recover_interrupted_installs(root.string());
  assert(fs::exists(fs::path(paths.apps_dir) / "hello" / "app.json"));
  assert(!fs::exists(fs::path(paths.apps_dir) / ".old-hello"));
  assert(!fs::exists(fs::path(paths.apps_dir) / ".staging-hello"));

  // Uninstall keeps the app's data.
  assert(portal::uninstall_app("hello", root.string(), false, err));
  assert(!fs::exists(fs::path(paths.apps_dir) / "hello"));
  assert(fs::exists(fs::path(paths.data_dir) / "hello" / "ran.txt"));
  assert(!portal::uninstall_app("../x", root.string(), false, err));
}

void test_ota_helpers() {
  assert(portal::is_newer_version("0.2.1", "0.2.0"));
  assert(portal::is_newer_version("v0.10.0", "0.2.0"));
  assert(portal::is_newer_version("1.0.0", "0.9.9"));
  assert(!portal::is_newer_version("0.2.0", "0.2.0"));
  assert(!portal::is_newer_version("0.1.9", "0.2.0"));
  // App package revisions (fourth part).
  assert(portal::is_newer_version("5.4.1.1", "5.4.1.0"));
  assert(portal::is_newer_version("1.1.1.1", "1.1.1"));
  assert(!portal::is_newer_version("1.1.1", "1.1.1.0"));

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

void test_robustness_helpers(const fs::path& tmp) {
  // Atomic writes replace the file and leave no temp file behind.
  const fs::path f = tmp / "atomic" / "portal.conf";
  fs::create_directories(f.parent_path());
  assert(portal::write_file_atomic(f.string(), "a=1\n"));
  assert(portal::write_file_atomic(f.string(), "a=2\n"));
  {
    std::ifstream in(f);
    std::string line;
    std::getline(in, line);
    assert(line == "a=2");
  }
  assert(!fs::exists(f.string() + ".tmp"));
  assert(!portal::write_file_atomic((tmp / "no" / "such" / "dir" / "x").string(), "x"));
  assert(!portal::path_exists(tmp / "missing"));

  // Music: folder cover found through the per-folder listing; an MP3 with an
  // ID3 tag but no picture gets a ".none" marker so its tag is read once.
  const fs::path album = tmp / "mroot" / "Music" / "Album";
  fs::create_directories(album);
  { std::ofstream(album / "cover.jpg") << "x"; }
  {
    std::ofstream mp3(album / "01.mp3", std::ios::binary);
    const unsigned char hdr[10] = {'I', 'D', '3', 3, 0, 0, 0, 0, 0, 20};
    mp3.write(reinterpret_cast<const char*>(hdr), 10);
    const unsigned char frame[20] = {'T', 'I', 'T', '2', 0, 0, 0, 2, 0, 0, 0, 'A'};
    mp3.write(reinterpret_cast<const char*>(frame), 20);
  }
  const fs::path single = tmp / "mroot" / "Music" / "Single";
  fs::create_directories(single);
  fs::copy_file(album / "01.mp3", single / "02.mp3");
  auto music = portal::scan_media_dir((tmp / "mroot").string(), portal::MediaKind::Music);
  assert(music.size() == 2);
  for (const auto& m : music) {
    if (m.filename == "01.mp3") assert(m.cover_path == (album / "cover.jpg").string());
    if (m.filename == "02.mp3") assert(m.cover_path.empty());
  }
  bool none_marker = false;
  std::error_code ec;
  for (fs::directory_iterator it(tmp / "mroot" / "cache" / "music", ec), end; it != end; it.increment(ec)) {
    if (it->path().extension() == ".none") none_marker = true;
  }
  assert(none_marker);
}

void test_ports(const fs::path& tmp) {
  const fs::path ports = tmp / "proot" / "Data" / "ports";
  fs::create_directories(ports / "celeste");
  { std::ofstream(ports / "Celeste.sh") << "#!/bin/bash\n"; }
  { std::ofstream(ports / "Zork.sh") << "#!/bin/bash\n"; }
  { std::ofstream(ports / "celeste" / "cover.png") << "png"; }
  {
    std::ofstream(ports / "celeste" / "gameinfo.xml")
        << "<?xml version=\"1.0\"?>\n<gameList>\n  <game>\n    <path>./Celeste.sh</path>\n"
           "    <name>Celeste &amp; Friends</name>\n    <image>./celeste/cover.png</image>\n  </game>\n"
           "  <game><path>../../evil.sh</path><name>x</name></game>\n</gameList>\n";
  }
  const auto list = portal::scan_ports((tmp / "proot").string());
  assert(list.size() == 2);
  assert(list[0].title == "Celeste & Friends");
  assert(list[0].format == "Port");
  assert(list[0].icon_path == (ports / "celeste" / "cover.png").string());
  assert(list[1].title == "Zork" && list[1].icon_path.empty());
  assert(portal::scan_ports((tmp / "nothing").string()).empty());
}

void test_v050_features(const fs::path& tmp) {
  const fs::path root = tmp / "v050_test";
  fs::create_directories(root / "ISO");
  fs::create_directories(root / "PSP" / "GAME" / "MYHOMEBREW");
  fs::create_directories(root / "PSP" / "SAVEDATA" / "ULUS10000");
  fs::create_directories(root / "cache" / "ULUS10000");
  fs::create_directories(root / "Data" / "ports" / "celeste");
  fs::create_directories(root / "Roms" / "PORTS");

  // 1. Delete PSP ISO + cache while preserving SAVEDATA
  const fs::path iso = root / "ISO" / "TestGame.iso";
  { std::ofstream f(iso); f << "iso"; }
  { std::ofstream f(root / "cache" / "ULUS10000" / "ICON0.PNG"); f << "png"; }
  const fs::path save = root / "PSP" / "SAVEDATA" / "ULUS10000" / "DATA.BIN";
  { std::ofstream f(save); f << "save"; }
  const fs::path eboot = root / "PSP" / "GAME" / "MYHOMEBREW" / "EBOOT.PBP";
  { std::ofstream f(eboot); f << "pbp"; }
  const fs::path outside = root / "outside.txt";
  { std::ofstream f(outside); f << "keep"; }

  portal::PspGameEntry iso_entry;
  iso_entry.path = iso.string();
  iso_entry.disc_id = "ULUS10000";
  iso_entry.format = "ISO";
  assert(portal::delete_psp_game(iso_entry, root.string()));
  assert(!fs::exists(iso));
  assert(!fs::exists(root / "cache" / "ULUS10000"));
  assert(fs::exists(save));

  // 2. Delete EBOOT folder
  portal::PspGameEntry eboot_entry;
  eboot_entry.path = eboot.string();
  eboot_entry.format = "EBOOT";
  assert(portal::delete_psp_game(eboot_entry, root.string()));
  assert(!fs::exists(root / "PSP" / "GAME" / "MYHOMEBREW"));

  // 3. Refuse outside path
  portal::PspGameEntry bad_entry;
  bad_entry.path = outside.string();
  bad_entry.format = "ISO";
  assert(!portal::delete_psp_game(bad_entry, root.string()));
  assert(fs::exists(outside));

  // 4. Uninstall PortMaster port (script + gameinfo folder + Roms/PORTS copy)
  const fs::path port_sh = root / "Data" / "ports" / "Celeste.sh";
  { std::ofstream f(port_sh); f << "#!/bin/sh\n"; }
  { std::ofstream f(root / "Roms" / "PORTS" / "Celeste.sh"); f << "#!/bin/sh\n"; }
  {
    std::ofstream f(root / "Data" / "ports" / "celeste" / "gameinfo.xml");
    f << "<gameList><game><path>./Celeste.sh</path><name>Celeste Classic</name></game></gameList>\n";
  }
  portal::PspGameEntry port_entry;
  port_entry.path = port_sh.string();
  port_entry.format = "Port";
  assert(portal::delete_psp_game(port_entry, root.string()));
  assert(!fs::exists(port_sh));
  assert(!fs::exists(root / "Data" / "ports" / "celeste"));
  assert(!fs::exists(root / "Roms" / "PORTS" / "Celeste.sh"));

  // 5. GameStats roundtrip & format_playtime
  assert(portal::format_playtime(0).empty());
  assert(portal::format_playtime(30) == "< 1m");
  assert(portal::format_playtime(42 * 60) == "42m");
  assert(portal::format_playtime(2 * 3600 + 15 * 60) == "2h 15m");

  portal::GameStatsMap stats;
  stats["ULUS10566"] = portal::GameStats{true, 8100, 1765800000};
  assert(portal::save_game_stats(root.string(), stats));
  const auto loaded = portal::load_game_stats(root.string());
  assert(loaded.count("ULUS10566") == 1);
  assert(loaded.at("ULUS10566").favorite == true);
  assert(loaded.at("ULUS10566").playtime_sec == 8100);
  assert(loaded.at("ULUS10566").last_played == 1765800000);

  // 6. Config roundtrip for screen_dim_sec and auto_sleep_min
  portal::PortalConfig cfg;
  cfg.screen_dim_sec = 120;
  cfg.auto_sleep_min = 15;
  const std::string cfg_path = (root / "portal.conf").string();
  assert(portal::save_config(cfg_path, cfg));
  portal::PortalConfig cfg2;
  assert(portal::load_config(cfg_path, cfg2));
  assert(cfg2.screen_dim_sec == 120);
  assert(cfg2.auto_sleep_min == 15);

  // 7. Synthetic .cso (CISO v1) zlib extraction
  const fs::path src_iso = tmp / "ISO" / "demo_game.iso";
  if (fs::exists(src_iso)) {
    std::ifstream in(src_iso, std::ios::binary);
    std::vector<uint8_t> iso_bytes((std::istreambuf_iterator<char>(in)),
                                   std::istreambuf_iterator<char>());
    constexpr uint32_t kBlk = 2048;
    const uint32_t nblk = static_cast<uint32_t>((iso_bytes.size() + kBlk - 1) / kBlk);
    iso_bytes.resize(static_cast<size_t>(nblk) * kBlk, 0);

    std::vector<uint8_t> cso(24 + (nblk + 1) * 4, 0);
    std::memcpy(&cso[0], "CISO", 4);
    write_u32_le(cso, 4, 24);
    const uint64_t total_sz = iso_bytes.size();
    write_u32_le(cso, 8, static_cast<uint32_t>(total_sz & 0xFFFFFFFFU));
    write_u32_le(cso, 12, static_cast<uint32_t>(total_sz >> 32));
    write_u32_le(cso, 16, kBlk);
    cso[20] = 1;
    cso[21] = 0;

    for (uint32_t b = 0; b < nblk; ++b) {
      const uint32_t pos = static_cast<uint32_t>(cso.size());
      write_u32_le(cso, 24 + b * 4, pos);
      std::vector<uint8_t> comp(kBlk * 2);
      z_stream zs{};
      assert(deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) ==
             Z_OK);
      zs.next_in = &iso_bytes[b * kBlk];
      zs.avail_in = kBlk;
      zs.next_out = comp.data();
      zs.avail_out = static_cast<uInt>(comp.size());
      assert(deflate(&zs, Z_FINISH) == Z_STREAM_END);
      const size_t clen = zs.total_out;
      deflateEnd(&zs);
      cso.insert(cso.end(), comp.begin(), comp.begin() + clen);
    }
    write_u32_le(cso, 24 + nblk * 4, static_cast<uint32_t>(cso.size()));

    const fs::path cso_path = root / "ISO" / "demo_game.cso";
    std::ofstream out(cso_path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(cso.data()), static_cast<std::streamsize>(cso.size()));
    out.close();

    portal::PspGameEntry cso_entry;
    cso_entry.path = cso_path.string();
    cso_entry.format = "CSO";
    assert(portal::extract_cso_metadata(cso_path.string(), (root / "cache").string(), cso_entry));
    assert(!cso_entry.title.empty());
    assert(!cso_entry.disc_id.empty());
  }

  // 8. Music Artist/Album inference & safe delete_media_file
  const fs::path song = root / "Music" / "Daft Punk" / "Discovery" / "One More Time.mp3";
  fs::create_directories(song.parent_path());
  { std::ofstream f(song); f << "dummy-mp3"; }
  const auto tracks = portal::scan_media_dir(root.string(), portal::MediaKind::Music);
  assert(tracks.size() == 1);
  assert(tracks[0].artist == "Daft Punk");
  assert(tracks[0].album == "Discovery");
  assert(portal::delete_media_file(tracks[0], root.string()));
  assert(!fs::exists(song));

  portal::MediaEntry bad_media;
  bad_media.path = outside.string();
  bad_media.kind = portal::MediaKind::Music;
  assert(!portal::delete_media_file(bad_media, root.string()));
  assert(fs::exists(outside));
}

// ROMs in sub folders (Roms/GBA/Pokemon/x.gba) are found; cover folders are
// skipped; discs listed by an .m3u show up once, as the playlist.
void test_retro_subfolders(const fs::path& tmp) {
  const fs::path root = tmp / "retro_sd";
  auto touch = [](const fs::path& p, const std::string& body = "x") {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << body;
  };
  touch(root / "Roms/GBA/Top.gba");
  touch(root / "Roms/GBA/Pokemon/Pokemon Smaragd (G).gba");
  touch(root / "Roms/GBA/Pokemon/Hacks/Deep/Hack.gba");
  touch(root / "Roms/GBA/Pokemon/Imgs/Pokemon Smaragd (G).png");
  touch(root / "Roms/GBA/Imgs/Ignored.gba");
  touch(root / "Roms/GBA/.hidden/Hidden.gba");
  touch(root / "Roms/GBA/a/b/c/d/TooDeep.gba");
  touch(root / "Roms/PS/Final Fantasy VII/FF7 (Disc 1).cue");
  touch(root / "Roms/PS/Final Fantasy VII/FF7 (Disc 2).cue");
  touch(root / "Roms/PS/Final Fantasy VII/Final Fantasy VII.m3u", "FF7 (Disc 1).cue\r\nFF7 (Disc 2).cue\n");
  touch(root / "Roms/PS/Single/Crash.chd");

  std::vector<std::string> gba, psx;
  std::string smaragd_cover;
  for (const auto& lib : portal::scan_retro_libraries(root.string())) {
    for (const auto& g : lib.games) {
      if (lib.spec->id == std::string("GBA")) gba.push_back(g.title);
      if (lib.spec->id == std::string("PSX")) psx.push_back(g.title);
      if (g.title == "Pokemon Smaragd") smaragd_cover = g.cover_path;
    }
  }
  assert((gba == std::vector<std::string>{"Hack", "Pokemon Smaragd", "Top"}));
  assert((psx == std::vector<std::string>{"Crash", "Final Fantasy VII"}));
  assert(fs::path(smaragd_cover).filename() == "Pokemon Smaragd (G).png");

  assert(portal::retro_system_folder((root / "Roms/GBA/Pokemon/x.gba").string()) == "GBA");
  assert(portal::retro_system_folder((root / "Roms/GBA/x.gba").string()) == "GBA");
  assert(portal::retro_system_folder("/somewhere/GB/x.gb") == "GB");

  // New retro systems (NGP, NGPC, WS, LYNX, VB, MSX) have specs & thumbnail names.
  assert(portal::retro_thumbnail_system("NGP") != nullptr);
  assert(portal::retro_thumbnail_system("NGPC") != nullptr);
  assert(portal::retro_thumbnail_system("WS") != nullptr);
  assert(portal::retro_thumbnail_system("LYNX") != nullptr);
  assert(portal::retro_thumbnail_system("VB") != nullptr);
  assert(portal::retro_thumbnail_system("MSX") != nullptr);

  // Safe deletion of retro ROMs inside Roms/ (and refusal outside Roms/).
  const fs::path gba_rom = root / "Roms/GBA/Top.gba";
  portal::PspGameEntry retro_entry;
  retro_entry.path = gba_rom.string();
  retro_entry.retro_core = "mgba_libretro.so";
  retro_entry.format = "GBA";
  assert(portal::delete_psp_game(retro_entry, root.string()));
  assert(!fs::exists(gba_rom));

  const fs::path outside_rom = tmp / "outside.gba";
  { std::ofstream f(outside_rom); f << "keep"; }
  portal::PspGameEntry bad_retro;
  bad_retro.path = outside_rom.string();
  bad_retro.retro_core = "mgba_libretro.so";
  bad_retro.format = "GBA";
  assert(!portal::delete_psp_game(bad_retro, root.string()));
  assert(fs::exists(outside_rom));
}

void test_savedata_and_playlists(const fs::path& tmp) {
  const fs::path root = tmp / "v10_helpers";
  const fs::path save_dir = root / "PSP" / "SAVEDATA" / "ULUS10566DATA00";
  fs::create_directories(save_dir);
  { std::ofstream f(save_dir / "DATA.BIN", std::ios::binary); f << "1234567890"; }
  { std::ofstream f(save_dir / "ICON0.PNG", std::ios::binary); f << "png"; }

  const auto saves = portal::scan_psp_savedata(root.string());
  assert(saves.size() == 1);
  assert(saves[0].dir_name == "ULUS10566DATA00");
  assert(saves[0].size_bytes == 13);
  assert(!saves[0].icon_path.empty());

  std::string backup_path;
  assert(portal::backup_psp_savedata(saves[0], root.string(), &backup_path));
  assert(fs::is_regular_file(fs::path(backup_path) / "DATA.BIN"));

  assert(portal::delete_psp_savedata(saves[0], root.string()));
  assert(!fs::exists(save_dir));
  assert(fs::is_regular_file(fs::path(backup_path) / "DATA.BIN"));

  portal::PspSaveEntry bad_save;
  bad_save.path = (root / "PSP").string();
  bad_save.dir_name = "PSP";
  assert(!portal::delete_psp_savedata(bad_save, root.string()));

  // .m3u playlist scan (relative entries, skips comments & missing files)
  const fs::path music_dir = root / "Music";
  fs::create_directories(music_dir);
  { std::ofstream f(music_dir / "a.mp3"); f << "a"; }
  { std::ofstream f(music_dir / "b.flac"); f << "b"; }
  {
    std::ofstream f(music_dir / "Favorites.m3u");
    f << "#EXTM3U\n"
      << "a.mp3\n"
      << "missing.mp3\n"
      << "b.flac\n";
  }
  const auto playlists = portal::scan_music_playlists(root.string());
  assert(playlists.size() == 1);
  assert(playlists[0].name == "Favorites");
  assert(playlists[0].tracks.size() == 2);
}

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
  test_json_and_sha256();
  test_app_manifest();
  test_app_install_and_services(tmp);
  test_robustness_helpers(tmp);
  test_ports(tmp);
  test_v050_features(tmp);
  test_retro_subfolders(tmp);
  test_savedata_and_playlists(tmp);

  fs::remove_all(tmp, ec);
  std::cout << "[PortalOS] All core tests passed!\n";
  return 0;
}
