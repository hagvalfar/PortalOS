# Handoff: PortalOS state (v0.50.1 pre-release with TG5040 + TG5050 on `main`)

This is a briefing for an AI assistant that continues work on PortalOS. It explains what the system does on the device, why things are built the way they are, and what is still open. For the details, read the commit messages; they explain the reasoning behind each change. For the user-facing summary, see `docs/PATCHNOTES.md`.

Version history in short: v0.42 clock sync, v0.43.x DHCP/OTA fixes, logo and bootscreens, v0.44 file-based translations (8 languages), v0.45 App Store v2 (own package format, catalog repo), v0.45.1–v0.45.3 robustness and boot speed, v0.45.4 more apps, v0.45.5–v0.45.7 PortMaster and ports, v0.50 WIP (CSO metadata, favorites/recent/playtime, delete, music search/sort, auto-sleep & brightness hotkeys, TG5040 port, OTA hardening & CI). All work is on `main`; `v0.45.7` is marked *Latest* on GitHub, older v0.45.x releases are pre-releases.

## Device facts (TG5050 stock firmware)

These were found by reading the stock rootfs (`vendor/fw-analysis/rootfs.img`, read with `debugfs`) and binaries, or confirmed on the device. Check any new idea against them first.

- **`/mnt/SDCARD` is a symlink.** mdev mounts the card at `/mnt/sdcard/mmcblk1p1` (`/etc/mdev/sdcard_insert`) and links `/mnt/SDCARD` to it. `/proc/mounts` only lists the real path.
- **mdev card scripts.** On a remove event, mdev runs `umount -l` and then `rm -rf /mnt/sdcard/<dev>*`. Never trigger a partition re-read while the card is mounted.
- **PortalOS replaces the stock launcher.** On first boot, `trimui/app/MainUI` swaps `/usr/trimui/bin/runtrimui.sh` for our own. None of the stock daemons start, including `keymon` and `hardwareservice`, and the stock audio init never runs. Anything stock did there, PortalOS has to do itself. The init scripts before it (`S10udev`, `S20mdev`, …) still run, so **udevd runs** and has the full rule set (`60-input-id.rules` etc.).
- **Audio.**
  - At boot, stock runs `tinymix set 23 1`, `tinymix set 18 23` and `tinymix set 26..29 1`, and writes `echo 0 > /sys/class/speaker/mute`.
  - `keymon` sets the volume as level 0..20 on card 0, control 12, with value `0` or `24 + level*39/20` (found by disassembling it).
  - `keymon` also handles the power key and suspend. Do not start it next to `portal-powerd`.
- **Input.** `trimui_inputd` turns the buttons into the joystick `TRIMUI Player1` (`event4`; SDL's gamecontrollerdb names it *Xbox 360 Controller*, MENU is `BTN_MODE`). Power is `axp2202-pek`, volume keys are `sunxi-keyboard`, headphone jack `audiocodec Headphones`.
- **No CA certificates.** `/etc/ssl/certs` is empty, and curl 7.83.1 verifies against it. PortalOS sets `CURL_CA_BUNDLE` to `PortalOS/certs/cacert.pem`.
- **The system clock holds local time.** The stock firmware keeps local time in the system clock and labels it UTC. `/etc/localtime` links to `/tmp/localtime`, which does not exist. `main.cpp` sets `TZ=UTC0` when unset.
- **`/bin/sh` is bash.** glibc 2.33, aarch64.
- **Tools available:** ISC `ntpd` 4.2.8, busybox (`hwclock`, `nslookup`, `ip`, `killall`, `pgrep`, `setsid`, `sleep` with fractions, `md5sum`), `tinymix`, `fuser`, `lsof`, `mountpoint`, `unsquashfs`, `udevadm`, python3.10.
- **Tools missing:** `timeout`, `pkill`, `ldconfig` (no `ld.so.cache`), `ld`, `gcc`; `/dev/shm` does not exist.
- **busybox `tar` has no gzip or xz support:** never use `tar -z`; use `gzip -dc file | tar -xf -`. This broke OTA verify/apply up to v0.43.
- **Python 3.10.4 is incomplete:** no `xml` package, `pyexpat`, `_lzma`, `_bz2`, `sqlite3`, `_decimal`, CJK codecs or `readline` (only `.pyc` files, no sources). Libraries: SDL2 2.32.6, SDL2_ttf/image/mixer/gfx in `/usr/lib` (not `/usr/trimui/lib`).
- **No DHCP client runs unless PortalOS starts one** (`udhcpc`, started in `runportal.sh` `setup_wifi`, in the background since v0.45.2).
- **Stock on-screen display:** `/usr/trimui/osd/trimui_osdd` draws a volume bar over any running app. `/usr/trimui/osd/show_volume_msg.sh <level>` writes `/tmp/trimui_osd/osd_toast_msg`, which osdd displays. Its quick menu opens only when `keymon` touches `/tmp/show_osdd`, so with keymon not running it never appears.
- **Persistent internal storage:** `/mnt/UDISK` (ext4) stays mounted while the SD card is not.
- **FAT is slow for big folders:** every `stat` searches the whole directory, so scanning thousands of files with a size lookup each is O(n²). The media scan lists each folder once and reads sizes lazily (v0.45.3).
- **RetroArch** is the TrimUI build `ra64.trimui` in `/RetroArch` on the SD card (from the TrimUI SD base); there is no `/usr/bin/retroarch`.
- **Known issue:** switching audio between speaker and headphones does not work reliably.

## Boot and process model

- `runportal.sh` (`target/tg5050/`, on the card as `PortalOS/runportal.sh`) starts the daemons (`trimui_inputd`, `portal-powerd`, `trimui_osdd`, time sync), Wi-Fi in the background, then loops over `portal-xmb`:
  - exit 42 + launch flag: start a game (`launch_ppsspp.sh`) or a port (`*.sh` → `run_port`), then restart with `--skip-coldboot`;
  - exit 43 + `/tmp/portal_launch_app`: run an app through `app_runner.sh`, then reopen *My Apps*;
  - power flag `/tmp/portal_power_action` (`apply_ota`, poweroff, reboot);
  - a crash restarts the UI; 3 crashes within 60 s end the loop.
- `PortalOS/logs/boot.log` records the time of each boot phase (`boot_mark`) and the library scan times. Typical: first frame 0.85 s after the script starts, 101 games in 375 ms, 2,788 songs in 630 ms.
- **Worker threads in `XmbApp`:** library scan (games are published first via `library_games_ready_`, then media), covers, OTA check/download, Wi-Fi scan, generic `run_in_background(work, finish)` for Bluetooth, theme installs and Wi-Fi connect, and the boxart scraper. `exit_busy()` defers quitting while an app job, OTA download or background job runs; `save_config_if_dirty` runs before quit.
- **Files are written atomically** (`write_file_atomic` in `core/hardware.*`: tmp + fsync + rename + dir fsync) for config, key remap and autostart; use `path_exists` instead of the throwing `std::filesystem::exists`.
- `portal-powerd` (`src/tools/powerd.cpp`): power key (standby, long press = power off with SD quiesce), volume keys, headphone switch, and since v0.45.7 **MENU ends a running port** (see PortMaster).

## What changed, by area (before v0.45)

| Area | Files | Summary |
|---|---|---|
| Standby | `src/tools/powerd.cpp` | Clean resume: grace period after wake, `mem` retry instead of falling back to `freeze`, LED, Wi-Fi and backlight restore. Long press shuts down. Standby is skipped while `/tmp/portal_mtp_active` exists. |
| Volume and headphones | `src/tools/powerd.cpp`, `runportal.sh` (`setup_audio`) | Volume uses keymon's scale and is stored in `/mnt/UDISK/portal_volume`. powerd writes `/tmp/portal_volume`, and the XMB polls it for the on-screen volume bar. |
| SD resize | `target/tg5050/expand_sdcard.sh`, `runportal.sh` | Resolves the symlink, frees the card (daemon subshells close inherited fds), keeps the partition end ≤ length−2 (libparted), remounts with `mdev -s` and reboots if that fails. Logs to `/mnt/UDISK/portal_sd_expand.log`. |
| Boot scripts | `runportal.sh`, `.tmp_update/tg5050.sh` | Both re-exec from `/tmp` so they do not hold the SD card. Daemons start with cwd `/tmp`. |
| MTP | `target/tg5050/usb_mtp.sh`, `target/tg5050/umtprd/`, `src/ui/xmb.cpp` | configfs gadget `g1` with `ffs.mtp` and umtprd, toggled in the background (`/tmp/portal_mtp_result`), log `PortalOS/usb_mtp.log`. |
| HTTPS / OTA | `target/tg5050/certs/cacert.pem`, `src/core/network.cpp`, `runportal.sh` (`apply_pending_ota`) | CA bundle, curl error classification, every step in `PortalOS/ota.log`. A downloaded update waits as `PortalOS/updates/pending_ota.tar.gz` + `pending_version.txt` and is applied on the next start. |
| Clock | `target/tg5050/time_sync.sh`, `config.timezone` | NTP loop with a watchdog; the zone is applied once `/mnt/UDISK/portal_clock_utc` exists. |
| Theme Store | `assets/theme_store/catalog.json`, `src/ui/theme_store.cpp` | 12 PSP monthly themes; the bundled catalog is merged with the online one by id. Catalog downloads go to `.part` and replace the old one only if they parse; zips are checked for unsafe paths. |
| In-game volume bar | `src/tools/powerd.cpp`, `assets/osd/` | Pre-rendered `vol_<lang>_<level>.png` shown through `trimui_osdd` when the XMB is not running (`scripts/gen-volume-osd.sh`). |
| Logo and bootscreens | `scripts/gen-logo.py`, `assets/boot/`, `install_bootlogo.sh` | Emblem logo, five bootscreens (*Store → Bootscreens*), power-on logo on the boot partition (install/restore). |
| Translations | `assets/lang/*.lang`, `src/core/i18n.cpp` | 8 languages in per-language files; every new string goes into `i18n.cpp` (English) and the `.lang` files. |
| Website | `site/index.html`, `scripts/build-site.sh` | GitHub Pages on `gh-pages`; screenshots from the PC build with neutral demo data. |

## App Store v2 (released in v0.45)

Why: the old store installed NextUI `.pak` bundles into `/Apps/` and started them with `system()` while `portal-xmb` kept the display, so SDL apps showed a black screen; most paks also need NextUI libraries missing on stock. PortalOS has its own format and catalog repo: `hagvalfar/PortalOS-Apps` (local clone `~/Documents/PortalOS-Apps`).

| Part | Files |
|---|---|
| Format spec for developers | `docs/APP_FORMAT.md`, examples in `docs/examples/` |
| Manifest, catalog, install, services | `src/apps/apps.{hpp,cpp}` (tested in `tests/test_core.cpp`), `src/core/json.*`, `src/core/sha256.*` |
| Runtime environment | `target/tg5050/app_runner.sh` (run/start/stop/status; sets `PORTAL_*`, `PORTAL_MESSAGE_FILE`) |
| UI | `src/ui/xmb_apps.cpp` (App Store, My Apps, options menu, worker thread `run_app_jobs`) |
| Bundled catalog | `assets/app_store/catalog.json`, a copy of the catalog repo's `catalog.json` |

- Paths: `PortalOS/apps/<id>`, `PortalOS/appdata/<id>` (kept on update/uninstall), `PortalOS/logs/<id>.log`, `PortalOS/cache/apps/`; autostart in `PortalOS/apps/autostart.list`.
- **App messages:** an app that cannot start writes up to three lines to `$PORTAL_MESSAGE_FILE` (`/tmp/portal_app_message`); the XMB shows them as a toast after a fast start.
- **Catalog repo workflow:** `packaging/<id>/build.sh` (helpers in `packaging/common.sh`: `fetch` with sha256, `stage`, `finish`) builds `build/aarch64/<id>-<version>.zip` and its entry. Publish as GitHub release `<id>-v<version>` with the zip and `icon-<id>.png`, copy the entry to `apps/<id>/app.json` (add `icon_url`), run `tools/portalapp.py build-catalog` and `check-entry --download`, commit, then copy `catalog.json` to PortalOS `assets/app_store/catalog.json`. **Never replace an existing release zip**; bump the version instead.
- **Apps in the catalog (all with downloads):** PortMaster, RetroArch, Syncthing, dufs, Audiobookshelf, File Browser, FTP server, Grout, itch.io, Moonlight (stock client), PICO-8 (needs the user's `pico8_64`/`pico8.dat` in `/Bios/PICO`), Pocket Controller, SSH server, web terminal. **Cheat Downloader** stays *Coming soon*: it needs `libmsettings`/`libsamplerate` and NextUI resources missing on stock.
- PC preview aid: `PORTAL_PREVIEW_SCREEN=appstore|myapps|myapps-menu|store` and `PORTAL_SCREENSHOT=<file.ppm>` (`PORTAL_SCREENSHOT_FRAME`), PC build only.

## PortMaster and ports (v0.45.5–v0.45.7, app 2026.12.20)

The official **TrimUI edition** of PortMaster (PortMaster-GUI release 2026.12.14-0830) is bundled in the app `portmaster` (catalog repo `packaging/portmaster/`). It needs fixed places on the card:

| Path | Content |
|---|---|
| `/Apps/PortMaster` | PortMaster (controlfolder `/Apps/PortMaster/PortMaster`), unpacked on first start, marked with `.portalos-managed` so *My Apps* does not list it as an old app |
| `/Data/ports` | installed ports (`<name>.sh` + folder); PortalOS lists them in *Game* (`scan_ports` in `src/media/psp_scanner.cpp`, title and image from `gameinfo.xml`) |
| `/Roms/PORTS` | copies of the launch scripts PortMaster makes for the TrimUI launcher |
| `/System/etc/ex_config`, `/System/resources` | TrimUI files PortMaster reads, created by the launcher |
| `/Data/home` | `HOME` of PortMaster and the ports (set by its `mod_TrimUI.txt`) |

**The app's `launch.sh`** (each start, idempotent) fills in what the stock firmware lacks:
- patches pysdl2's `PYSDL2_DLL_PATH` to `/usr/lib` in a copy of PortMaster's `launch.sh` (PortMaster rewrites the original on updates);
- unpacks `pylibs.zip` and the Noto fonts (`NotoSans.tar.xz`) with PortMaster's own `7zzs.aarch64`, because python has no lzma and busybox tar no xz;
- patches harbourmaster's `add_port_script` (`os.path.samefile` on a not yet existing copy made every port install fail);
- installs the `xml` package (CPython 3.10.4 source) and `pyexpat` (cross-compiled with the TG5050 toolchain, `packaging/portmaster/pyext/build-pyext.sh`) to `/Data/home/.local/lib/python3.10/site-packages`;
- creates `/dev/shm` (tmpfs) for PortMaster's dialog pipes;
- installs the **PortalOS theme** to `PortMaster/themes/portalos` (built from PortMaster's default theme by `packaging/portmaster/theme/make_theme.py`; XMB wave background from `make_background.py`, PortalSans, PortalOS scroll sound, no music) and selects it once, only while PortMaster still uses `default_theme`.

**Starting a port:** `runportal.sh` `run_port` runs the app's `run_port.sh` (if present) in its own session (`setsid`) and writes the process group to `/tmp/portal_port_pgid`; output goes to `PortalOS/logs/ports.log`. `portal-powerd` sends TERM to that group on MENU (KILL after 2 s). `run_port.sh` puts shims on `PATH` (`pkill` via `pgrep`, `sdl2imgshow`, `retroarch` → `/RetroArch/ra64.trimui`), runs a copy of scripts that call `$raloc/retroarch`, writes Celeste Classic's controller mapping when its `ccleste-input-cfg.txt` has none (pause on L3, since gptokeyb already sends Esc for START), and logs the input devices, their udev properties and which process has which device open.

**Logs:** `PortalOS/logs/portmaster.log` (app start), `/Apps/PortMaster/PortMaster/log.txt` (PortMaster's own), `PortalOS/logs/ports.log` (ports). Tested on the device: PortMaster GUI, port install (2048, Celeste Classic), Celeste with controls, pause and MENU exit.

## TG5040 port (Trimui Smart Pro — Allwinner A133P / PowerVR GE8300)

Added full multi-target support (`-DPORTAL_TARGET_TG5040=ON`, shared `PORTAL_TARGET_TRIMUI=1` macro) alongside TG5050:

- **Build & packaging:** `scripts/build-tg5040.sh` (Docker `ghcr.io/loveretro/tg5040-toolchain:latest`, GCC 8.3 + `stdc++fs`), `scripts/build-ota-package-tg5040.sh`, `scripts/build-sd-image-tg5040.sh`, `target/tg5040/`.
- **Hardware differences vs TG5050 (confirmed on device):**
  - **No fan:** Fan setting hidden on `TG5040` in VSH menu (`src/ui/vsh_menu.cpp`), Performance settings (`src/ui/xmb.cpp`), and FN-switch action cycling (`ToggleFanMax` skipped).
  - **No Home button, no L3/R3:** Input Tester hides `HOME`/`L3`/`R3` and centers `MENU`; Key Remapper hides `Home`. `src/core/input.cpp` maps `SDL_CONTROLLER_BUTTON_GUIDE`, raw joystick button 8, and evdev `BTN_MODE`/`KEY_MENU` to `Action::Menu` with a 250 ms debounce so SDL + evdev cannot double-trigger.
  - **Audio (inverted ALSA attenuation):** On TG5040 (`amixer`), `Headphone` and `digital volume` are **inverted** (`0` = 0 dB / 100% max volume, `63` = mute). Fixed in `src/tools/powerd.cpp` (`atten = level <= 0 ? 63 : max(0, 40 - level * 2)`) and `target/tg5040/runportal.sh` (`Headphone 0`, `digital volume 8`, `DAC Swap Off`). Confirmed working on hardware.
  - **MP3 playback (`libmad.so.0` crash):** Stock TG5040 `SDL2_mixer 2.0.1` links `libmad.so.0`, which causes distorted audio and heap corruption (`SIGSEGV` exit 139 / `SIGABRT` exit 134) on AArch64. Replaced MP3 playback on `TG5040` with a 64-bit-safe streaming decoder (`src/media/dr_mp3.h`, `src/media/mp3_player.{hpp,cpp}`) via `Mix_HookMusic()` with resampling.
  - **Wi-Fi (Allwinner XR829, 2.4 GHz only):** `wpa_cli` on TG5040 defaults to `/etc/wifi/sockets` while `runportal.sh` starts `wpa_supplicant` on `/var/run/wpa_supplicant`. Fixed `src/core/network.cpp` to auto-detect the socket dir and always pass `-p <dir> -i wlan0`, import `/etc/wifi/wpa_supplicant.conf`, set `scan_ssid 1`, `ieee80211w 0`, `key_mgmt WPA-PSK`, pass `-s <script>` to `udhcpc`, and log `[PortalOS WiFi]` scan/connect/status/IP to `PortalOS/portal.log`. Note: XR829 does **not** see 5 GHz hotspots.
  - **PPSSPP 2.0 PowerVR (`JuggyMcNutty/ppsspp-powervr-handhelds`):** Default TG5040 config in `src/core/config.hpp` is `Performance` CPU (1.8–2.0 GHz), `1x` resolution, `Vulkan` (with automatic OpenGL fallback in `target/tg5040/launch_ppsspp.sh`). One-time A133P defaults applied to `ppsspp.ini`: `AnisotropyLevel=0`, `SplineBezierQuality=0`, `HardwareTransform=True`, `SoftwareSkinning=True`, `TextureBackoffCache=True`, `FastMemoryAccess=True`, `InflightFrames=2`, `VSync=False`. `controls.ini` binds `Pause = 1-111,10-4,10-198,10-110,1-122,1-82`; MENU itself goes through `portal-powerd` signals (see the TG5040 session section).
  - **In-game volume OSD:** `trimui_osdd` only exists on TG5040 firmware v1.1.0+; `runportal.sh` checks both `/usr/trimui/osd/trimui_osdd` and `/usr/trimui/bin/trimui_osdd` and logs its PID.

## OTA hardening & CI / Release workflows

- **Device & version verification:** `scripts/build-ota-package.sh` (now multi-device via `PORTAL_DEVICE=tg5050|tg5040`) writes `PortalOS/ota_device.txt` and `PortalOS/ota_version.txt`. Both `src/core/network.cpp` (`download_and_stage_update`) and `runportal.sh` (`apply_pending_ota`) reject wrong-device packages.
- **Full rollback without `tar -T`:** Stock BusyBox `tar` does not support `-T`. Both `target/tg5050/runportal.sh` and `target/tg5040/runportal.sh` collect existing overwritten files via POSIX `set --` and archive them into `ota_rollback.tar` before extraction, restoring them on failure.
- **Automated verification & CI:** `scripts/test-ota-package.sh` verifies OTA archives using `busybox gzip` + `busybox tar`, SHA-256, device ID, version consistency, AArch64 ELF headers, and excluded user-data paths. Added `.github/workflows/ci.yml` (PC tests + TG5050 & TG5040 OTA builds/tests) and updated `.github/workflows/release.yml` for dual-device OTA + SD image releases.

## Conventions

- **Device builds:** `scripts/build-tg5050.sh` (docker toolchain `ghcr.io/loveretro/tg5050-toolchain`; output owned by root). Arm64 emulation (binfmt/qemu) is not available, so device binaries cannot be run on the PC; check symbols against the firmware image instead.
- **PC build and tests:** a CMake debug build of `portal-xmb` and `portal-core-tests` (`./portal-core-tests` must pass before every release).
- **Release flow:** bump `kPortalOsVersion` (`src/core/network.hpp`) and the CMake version; update `docs/PATCHNOTES.md`, the README download line, the `site/index.html` eyebrow and the wiki Home *What's New*; `scripts/build-tg5050.sh` and `scripts/build-ota-package.sh`; commit, tag, push; `gh release create vX --prerelease` with `dist/PortalOS-TG5050-OTA.tar.gz` and its `.sha256`; `scripts/push-wiki.sh`; `scripts/build-site.sh --publish`. Mark a release *Latest* only after it was tested on the device.
- **Testing on the device without OTA download:** copy the package to `PortalOS/updates/pending_ota.tar.gz` and the version to `pending_version.txt` over MTP (`gio copy` to `mtp://PortalOS_Smart_Pro_S_PORTALOS0001/SD Card/...`), read it back and compare the sha256. If MTP writes fail with "Could not send object info", remount with `gio mount -u` / `gio mount`.
- **SD image:** TG5050 `PORTAL_OUT_IMG=... scripts/build-sd-image.sh` (published images are from v0.44; newer versions arrive by OTA); TG5040 `scripts/build-sd-image-tg5040.sh` → `dist/PortalOS-TG5040-PPSSPP-2.0-SD.img`.
- **GLES2 on the device:** mipmaps only work for power-of-two textures.
- **Shell scripts that unmount or resize the card** must run from `/tmp`, must not inherit SD file descriptors, and must log somewhere that survives the unmount.
- **Long actions must not block the UI thread.** Use a worker or `run_in_background` and poll for the result.
- **Privacy:** never send the user's email or other personal data to external services.

## TG5040 session 2026-12-16: what was done, why, and what is left

Everything in this section is **uncommitted** in both repos (`PortalOS` and `PortalOS-Apps`), and **no GitHub release was published**. The version is still `0.45.7`.

### Build outputs (local, in `/home/jack/Documents/PortalOS/dist/`)

| File | Content |
|---|---|
| `PortalOS-TG5040-PPSSPP-2.0-SD.img` (+ `.sha256`) | New TG5040 SD image with this session's state. Includes the new `fatresize`, `udhcpc_portal.sh`, `build_epoch.txt` and `ota_device.txt` (`tg5040`). The binaries in the image match `build/tg5040/` byte for byte. |
| `PortalOS-TG5040-OTA.tar.gz` (+ `.sha256`) | OTA package of the same state; `scripts/test-ota-package.sh` passes (tg5040, 0.45.7). The device currently runs an earlier build from the same day, without the `is_newer_version` change. |
| `PortalOS-TG5050-OTA.tar.gz` | TG5050 OTA. It builds, but it has not been tested on hardware. |
| `apps/itchio-1.1.1.1.zip`, `apps/grout-5.4.1.1.zip`, `apps/audiobookshelf-0.4.1.1.zip`, `apps/pocket-controller-0.3.0.1.zip` | The adjusted apps (see "Apps"). Each passes `portalapp.py validate`. |
| `apps/<id>.json`, `apps/SHA256SUMS` | Each app's catalog entry with sha256, size and the planned release URL `.../releases/download/<id>-v<version>/<id>-<version>.zip`. |

### Status on hardware (TG5040)

| Area | Status |
|---|---|
| Wi-Fi association, DHCP, route, DNS | ✅ confirmed |
| App download from the App Store (PortMaster 2026.12.20) | ✅ confirmed |
| Clock restore + busybox `ntpd -p` | ✅ confirmed |
| MENU in PPSSPP (short = pause menu, hold = save + quit) | ✅ confirmed |
| SD resize | ✅ confirmed |
| MP3 playback | ✅ confirmed |
| Battery charges (green percent while charging) | ✅ charges; the indicator is untested |
| Resize screen with theme, wallpaper and translations | ⏳ untested |
| "Trimui Smart Pro" (without "S") in the texts | ⏳ untested |
| Adjusted apps (itchio, grout, audiobookshelf, pocket-controller) | ⏳ untested, not released |
| In-game volume OSD | ❌ open |

### What was done and why

**1. Wi-Fi.** Problem: the status said "connected", but the device was offline.
- **Scanning.** The XR829 (xradio, Linux 4.9) stayed in `SCANNING`. Fixes, as in NextUI, CrossMix, MinUI and muOS:
  - The wpa config header has `disable_scan_offload=1` and `wowlan_triggers=any`. A running supplicant without them is restarted.
  - SDIO `power/control=on`.
  - `iw dev wlan0 set power_save off`, at startup and after each connect.
  - `reassociate` after `select_network`.
- **DHCP.** A stale lease made the device look online. The stock udhcpc script did not reliably set the route or DNS.
  - New `target/tg5040/udhcpc_portal.sh` (copied to `/tmp/portal_udhcpc.sh`). It sets the address, the default route and `resolv.conf`; it falls back to 1.1.1.1/8.8.8.8 and bind-mounts `resolv.conf` when `/etc` is read-only. It logs to `logs/wifi.log`.
  - `connect_wifi` (`src/core/network.cpp`) releases the old lease and waits for `wpa_state=COMPLETED` (20 s), then for an IP (15 s).
  - It logs the IP, route, DNS, ping and a DNS lookup. On failure, the toast says which step failed: not found (5 GHz?), WPA3-only, or wrong password.
  - `get_wifi_status_text` only says "Connected" when the state is `COMPLETED`.
- **Two supplicants (main cause).** Downloads still failed with `curl (7)` because the stock firmware starts a second `wpa_supplicant` (`-O /etc/wifi/sockets`). The two fight over `wlan0`. While ours runs, `portal-powerd` ends the foreign one every 5 s and logs it to `wifi.log`.
- **Limits.** The XR829 only does 2.4 GHz. WPA3-only (SAE) hotspots very likely won't work with wpa_supplicant 2.6.

**2. MENU button in PPSSPP.**
- Root cause: `PPSSPPSDL_TrimUI` (`vendor/ppsspp2-tg5040`, spruceOS patch set) maps Guide to `NKCODE_UNKNOWN` on purpose. No `controls.ini` binding for MENU can ever fire, so `10-4` and Escape via uinput both failed.
- The build's own interface: **SIGUSR2** opens the pause menu; **SIGUSR1** saves a state and quits (spruceOS `menubutton_watchdog.sh`).
- `portal-powerd` (`src/tools/powerd.cpp`, `#ifdef` TG5040) watches evdev 316/`KEY_MENU`:
  - short press (< 1.5 s): SIGUSR2
  - hold 1.5 s: SIGUSR1, then TERM after 6 s and KILL after 9 s if PPSSPP hangs
  - each event is logged to `logs/input.log`
- `portal-xmb` ignores MENU for 2.5 s after start (`src/core/input.cpp`). Otherwise the hold that ends the game also opened the VSH menu.
- The uinput keyboard is gone. `Pause` in `launch_ppsspp.sh` still includes `10-4`; that is harmless.

**3. Battery at 36%.**
- It does charge (`axp2202-usb/online=1`, `status=Charging`), just very slowly from a laptop port (~500 mA SDP). None of the other CFWs write charger limits, so PortalOS doesn't either.
- Changes:
  - The status bar percent turns green while charging (`battery_charging()` in `src/ui/xmb.cpp`).
  - `portal-powerd` writes all `power_supply` values to `logs/battery.log` every 60 s.

**4. Clock and HTTPS.**
- The device boots in 1970, so every HTTPS request failed with `curl 60` "certificate is not yet valid".
- `runportal.sh` `restore_clock`: if the clock is before 2025, it sets max(`/mnt/UDISK/portal_last_time`, `PortalOS/build_epoch.txt`). The build scripts write `build_epoch.txt`.
- `time_sync.sh` tries, in order: ntpd, busybox `ntpd -n -q -p`, ntpdate, then the HTTP `Date` header. It writes `portal_last_time` hourly and logs to `logs/time_sync.log`.
- When `/usr/share/zoneinfo` is missing, the time zone falls back to a POSIX TZ rule.

**5. SD resize.**
- The stock `/usr/trimui/bin/runtrimui.sh` (an ancestor of our process, cwd on the card) blocked the unmount. `kill_sd_holders` in `expand_sdcard.sh` no longer spares it.
- The shared TG5050 `fatresize` failed with "FATAL: kernel too old". Its static glibc needs Linux ≥ 5.15; the TG5040 runs 4.9.
- New `scripts/build-fatresize-tg5040.sh` builds `target/tg5040/fatresize` in the TG5040 toolchain from util-linux 2.39.3, parted 3.6 and fatresize 1.1.0:
  - libparted, libblkid and libuuid are linked statically; glibc is dynamic (max `GLIBC_2.26`).
  - `--allow-multiple-definition` is needed because parted and fatresize both define `fat_boot_sector_analyse`.

**6. Resize/update screen theming (both devices).**
- While the card is unmounted, the screen runs from `/tmp/portal_resize_ui`, so it lost the theme, the wallpaper and the translations.
- `runportal.sh` (tg5040 and tg5050) now copies into it:
  - `assets/lang` and `assets/themes`
  - the active theme from `/Themes/*` (matched by `"id"`)
  - the custom wallpaper (< 16 MB), rewriting `custom_wallpaper` in the RAM copy of `portal.conf`
- The ExpandingSdView draws the wallpaper.

**7. Device name.** The TG5040 showed "Smart Pro S".
- `PORTAL_DEVICE_NAME(_UC)` in `src/core/i18n.hpp`.
- The `{device}` / `{DEVICE}` placeholders in `assets/lang/*.lang` are replaced in `load_lang_file`.

**8. Apps (compared with the TG5050).**
- **`app_runner.sh`.** On the TG5040, `PORTAL_PLATFORM` said `tg5050`. Both devices now set their own value. Both also export `PORTAL_NEXTUI_DEVICE` (`smartpro` / `smartpros`), and apps without `app.json` get `PLATFORM`/`DEVICE` (see `docs/APP_FORMAT.md`).
- **NextUI paks.** In PortalOS-Apps, `packaging/{itchio,grout,audiobookshelf}/portal-launch.sh` and `packaging/pocket-controller/launch.sh` had `PLATFORM=tg5050 DEVICE=smartpros` hard-coded. On the TG5040, itchio then loaded `lib/tg5050`, which needs glibc 2.33.
  - Now: use `PORTAL_NEXTUI_DEVICE`/`PORTAL_PLATFORM`; otherwise read `PortalOS/ota_device.txt`; otherwise default to tg5050. The fallback is for older PortalOS versions.
- **App versions.** They get a 4th "packaging revision" part: itchio 1.1.1.1, grout 5.4.1.1, audiobookshelf 0.4.1.1, pocket-controller 0.3.0.1. `is_newer_version` now compares 4 parts (tests are in `tests/test_core.cpp`).
- Everything else matches the TG5050: runportal flow, OTA, ports, App Store. The intended differences are no fan, no L3/R3/HOME, audio, Wi-Fi and the clock.

### What is left, and how to do it

1. **Test this state on the TG5040.**
   - Install either the image (`dd`/balenaEtcher to the card) or the OTA:
     - copy `dist/PortalOS-TG5040-OTA.tar.gz` over MTP to `PortalOS/updates/pending_ota.tar.gz`, and `0.45.7` to `pending_version.txt`
     - read the file back and compare the sha256, then reboot
   - Check:
     - the resize screen's theme and wallpaper (shown at the first boot after flashing the image)
     - "Trimui Smart Pro" in Settings → Reboot and in the Input Tester
     - the green percent while charging
   - Logs: `PortalOS/portal.log` and `PortalOS/logs/{wifi,input,battery,time_sync}.log`.
2. **Test the apps on the device before releasing them.**
   - Unzip each zip from `dist/apps/` to `/mnt/SDCARD/PortalOS/apps/<id>/` and start it in *Store → My Apps*. Its output goes to `PortalOS/logs/<id>.log`.
   - **grout:** `lib/libSDL2_gfx-1.0.so.0` needs `pow@GLIBC_2.29`. The toolchain has 2.28; the real glibc on the device is unknown.
     - If the log says `GLIBC_2.29 not found`, the library has to be rebuilt with the TG5040 toolchain, or taken from grout's tg5040 build.
     - To check the version: `strings /lib/libc.so.6 | grep GLIBC_2.2` on the device. Over MTP you can only see `/mnt/SDCARD`, so have a script write the output to `PortalOS/logs/`.
3. **Release the apps** (only after step 2; this is outward-facing). In `/home/jack/Documents/PortalOS-Apps`:
   ```sh
   gh release create <id>-v<version> /home/jack/Documents/PortalOS/dist/apps/<id>-<version>.zip apps/<id>/icon.png#icon-<id>.png \
     --title "<id> <version>" --notes "TG5040 support (PLATFORM/DEVICE detection)"
   cp /home/jack/Documents/PortalOS/dist/apps/<id>.json apps/<id>/app.json   # keep icon_url / featured from the old file!
   python3 tools/portalapp.py check-entry --download apps/<id>/app.json
   python3 tools/portalapp.py build-catalog
   git add -A && git commit && git push
   cp catalog.json /home/jack/Documents/PortalOS/assets/app_store/catalog.json
   ```
   - Never replace an existing release zip: devices check the sha256.
   - Merge the old `icon_url` and any other fields into the new `app.json`; the generated entries in `dist/apps/` don't have them.
   - If a zip has to be rebuilt, run `packaging/<id>/build.sh`, raise the 4th part (e.g. `5.4.1.2`; a 5th part is not compared), and check the URL in `--url`.
4. **Note on older devices:** PortalOS ≤ 0.45.7 compares only 3 version parts.
   - It does not offer `1.1.1 → 1.1.1.1` as an update.
   - New installs on the TG5040 still get the new zip, because the catalog points to it.
   - Alternative: bump to the next real patch version (e.g. `1.1.2`) instead of a 4th part.
5. **Release v0.50.0.**
   - Bump the version in `CMakeLists.txt` and `src/core/network.hpp` (`kPortalOsVersion`).
   - Update `docs/PATCHNOTES.md`, the `README.md` download line, `site/index.html` and the wiki Home.
   - Then follow the release flow under *Conventions*, with both OTAs and the TG5040 image. Build the image with `scripts/build-sd-image-tg5040.sh`.
6. **Commit.** Nothing is committed yet. Commit PortalOS and PortalOS-Apps separately:
   - PortalOS: `src/`, `target/tg5040`, `target/tg5050`, `scripts/`, `assets/lang`, `tests/`, `docs/`
   - PortalOS-Apps: `packaging/*`, `apps/*/app.json`
   - Don't commit `dist/` or `build/`.
7. **Rebuild `fatresize` only when needed:** `scripts/build-fatresize-tg5040.sh` (docker). Afterwards, `readelf -V` must show no glibc version above `GLIBC_2.28` (currently max `GLIBC_2.26`).
8. **Still open:**
   - **In-game volume OSD:** `trimui_osdd` only exists from stock firmware v1.1.0; `portal.log` shows `trimui_osdd pid: none`. An own overlay in `portal-powerd` would be needed (draw directly to `/dev/fb0` or the pvrfb surface), or a note telling users to update the stock firmware.
   - **Moonlight** depends on the stock `/usr/trimui/apps/moonlight`.
   - **Cheat Downloader** needs a compatibility layer for NextUI libraries.
   - **Ports:** only 2048 and Celeste Classic are tested. `logs/ports.log` shows the input devices and the port's output.
   - **Speaker/headphone switching** is unreliable.
   - **Boot:** the `sleep 1` after `trimui_inputd` could be replaced by waiting for the device.
   - **Firmware 6.00 XMB colors** are not in the Theme Store.
   - **TG5050 texts** on the site and wiki should name both devices.
   - **Devices on v0.2.1** cannot update over the air and need the SD image once.
   - Milestones: `wiki/Roadmap.md`.
