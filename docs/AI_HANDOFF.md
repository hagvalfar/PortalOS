# Handoff: work since v0.2.1 (latest release v0.44.1, App Store rebuild on `feature/app-store-v2`)

This is a briefing for an AI assistant that continues work on PortalOS. It explains what changed after v0.2.1 and why, and what is still open. v0.42 contains everything up to the clock sync, v0.43.x the DHCP/OTA fixes, logo and bootscreens, v0.44 the file-based translations (8 languages), v0.44.1 a texture-cache fix for the category icons. The App Store rebuild (see *App Store v2* below) is not released. For the details, read the commit messages. They explain the reasoning behind each change. For the user-facing summary, see `docs/PATCHNOTES.md`.

## Device facts these fixes depend on (TG5050 stock firmware)

These were found by reading the stock rootfs and binaries. Check any new idea against them first.

- **`/mnt/SDCARD` is a symlink.** mdev mounts the card at `/mnt/sdcard/mmcblk1p1` (`/etc/mdev/sdcard_insert`) and links `/mnt/SDCARD` to it. `/proc/mounts` only lists the real path.
- **mdev card scripts.** On a remove event, mdev runs `umount -l` and then `rm -rf /mnt/sdcard/<dev>*`. Never trigger a partition re-read while the card is mounted.
- **PortalOS replaces the stock launcher.** On first boot, `trimui/app/MainUI` swaps `/usr/trimui/bin/runtrimui.sh` for our own. As a result, none of the stock daemons start, including `keymon` and `hardwareservice`, and the stock audio init never runs. Anything stock did there, PortalOS has to do itself.
- **Audio.**
  - At boot, stock runs `tinymix set 23 1`, `tinymix set 18 23` and `tinymix set 26..29 1`, and writes `echo 0 > /sys/class/speaker/mute`.
  - `keymon` sets the volume as level 0..20 on card 0, control 12, with value `0` or `24 + level*39/20` (found by disassembling it).
  - `keymon` also handles the power key and suspend. Do not start it next to `portal-powerd`.
- **No CA certificates.** `/etc/ssl/certs` is empty, and curl 7.83.1 verifies against it. PortalOS sets `CURL_CA_BUNDLE` to `PortalOS/certs/cacert.pem`.
- **The system clock holds local time.** The stock firmware keeps local time in the system clock and labels it UTC. `/etc/localtime` links to `/tmp/localtime`, which does not exist.
- **Tools available:** ISC `ntpd` 4.2.8, busybox (`hwclock`, `nslookup`, `ip`, `killall`, and `sleep` with fractions), `tinymix`, `fuser`, `lsof` and `mountpoint`.
- **Tools missing:** there is **no `timeout` binary**.
- **busybox `tar` has no gzip support** (usage `c|x|t [-ahvokO]`): never use `tar -z`; use `gzip -dc file | tar -xf -`. This broke OTA verify/apply up to v0.43.
- **No DHCP client runs unless PortalOS starts one** (`udhcpc`, started in `runportal.sh` `setup_wifi`).
- **Confirmed on device (Dec 2026):** in-game volume bar, MTP toggle, NTP clock, 256 GB resize, power-on logo, DHCP/OTA check, OTA install (with the gzip fix). **Not working:** speaker/headphone switching.
- **`/bin/sh` is bash.**
- **Stock on-screen display:** `/usr/trimui/osd/trimui_osdd` draws a volume bar over any running app. `/usr/trimui/osd/show_volume_msg.sh <level>` writes `/tmp/trimui_osd/osd_toast_msg`, which osdd displays. Its quick menu opens only when `keymon` touches `/tmp/show_osdd`, so with keymon not running it never appears.
- **Persistent internal storage:** `/mnt/UDISK` (ext4) stays mounted while the SD card is not.

## What changed, by area

| Area | Files | Summary |
|---|---|---|
| Standby | `src/tools/powerd.cpp` | Clean resume: grace period after wake, `mem` retry instead of falling back to `freeze`, LED, Wi-Fi and backlight restore. Long press shuts down. Standby is skipped while `/tmp/portal_mtp_active` exists. |
| Volume and headphones | `src/tools/powerd.cpp`, `runportal.sh` (`setup_audio`) | powerd opens all input devices that have the power key, the volume keys or `SW_HEADPHONE_INSERT`. Volume uses keymon's scale and is stored in `/mnt/UDISK/portal_volume`. powerd writes `/tmp/portal_volume`, and the XMB polls it for the on-screen volume bar. |
| SD resize | `target/tg5050/expand_sdcard.sh`, `runportal.sh` | Resolves the symlink, frees the card, keeps the partition end ≤ length−2 (libparted constraint), runs a robust remount with `mdev -s` and reboots if that fails. Logs go to `/mnt/UDISK/portal_sd_expand.log`. The resize screen has no time limit. |
| Boot scripts | `runportal.sh`, `.tmp_update/tg5050.sh` | Both re-exec from `/tmp` so they do not hold the SD card. Daemons start with cwd `/tmp`. |
| MTP | `target/tg5050/usb_mtp.sh`, `target/tg5050/umtprd/`, `scripts/build-umtprd.sh`, `src/ui/xmb.cpp` (`toggle_usb_mtp` / `poll_usb_mtp`) | configfs gadget `g1` with `ffs.mtp`, MS OS descriptors and umtprd. The UI runs the script in the background and reads `/tmp/portal_mtp_result`. The script logs to `PortalOS/usb_mtp.log`. |
| HTTPS / OTA | `target/tg5050/certs/cacert.pem`, `scripts/update-cacert.sh`, `src/core/network.cpp` | CA bundle, curl error classification and complete OTA package contents. |
| Clock | `target/tg5050/time_sync.sh`, `runportal.sh` (`setup_time`), `src/ui/xmb.cpp` (`apply_timezone`), `config.timezone` | NTP loop with a watchdog. The zone is applied only once `/mnt/UDISK/portal_clock_utc` exists. |
| Theme Store | `assets/theme_store/catalog.json`, `src/ui/theme_store.cpp`, `config.theme_store_url` | 12 themes from the PSP monthly colors (primary = 0.42 × color, as the renderer does for monthly mode). The bundled catalog is merged with the online one by id. The online catalog is this repository's `assets/theme_store/catalog.json` on `main`. The store list scrolls 4 rows at a time. |
| In-game volume bar | `src/tools/powerd.cpp` (`xmb_running`, `show_volume_osd`), `runportal.sh` (`start_system_daemons`) | runportal starts `trimui_osdd` (cwd `/usr/trimui/osd`, system library path). After each volume change powerd checks `/proc/*/comm` for `portal-xmb`; if the XMB is not running, it writes a toast to `/tmp/trimui_osd/osd_toast_msg` whose `bg` is `PortalOS/assets/osd/vol_<en|de>_<level>.png`. These PNGs are pre-rendered copies of the XMB bar (`scripts/gen-volume-osd.sh`; re-run it if `render_volume_indicator` changes). osdd loads `bg` by absolute path (found by disassembly: its loader tries `dir/name`, then `name`). Without the PNGs powerd falls back to `show_volume_msg.sh`. |
| SELECT → VSH | `src/ui/xmb.cpp` (global input handler), `src/core/i18n.cpp` (`help.sub_right`) | `Action::Menu` and `Action::VshMenu` (SELECT) both toggle the VSH menu on every screen. The help bar shows *MENU / SELECT: VSH*. |
| Resize on large cards | `runportal.sh` (`close_inherited_fds`), `expand_sdcard.sh` (`kill_sd_holders`) | On a 256 GB card the resize was skipped as "card busy": the clock sync loop and its ntpd watchdog (both `sh`) had inherited SD file descriptors from the boot scripts. Every daemon subshell in runportal now closes fds > 2 before it starts. The resize stops time sync (pid file), osdd and ntpd, and after failed umount attempts 1 and 3 kills any remaining holder except itself and its parent chain. |
| OTA diagnostics | `src/core/network.cpp` (`ota_log`), `runportal.sh` (`apply_pending_ota`) | Every step goes to `PortalOS/ota.log` (curl exit code, HTTP code, curl stderr from `/tmp/portal_ota_curl.err`, CA bundle). |
| Logo and bootscreens | `scripts/gen-logo.py`, `assets/boot/`, `assets-src/logo/`, `src/ui/xmb.cpp` (`discover_bootscreens`, `BootscreenStoreView`, coldboot), `config.bootscreen` | The logo is a stylised landscape handheld above the wordmark (the user picked design C, Emblem, out of four). The other designs are selectable bootscreens in *Store → Bootscreens* (the user asked to keep them). The coldboot fades `assets/boot/bootscreens/<id>.png` in over the waves. With `skip_coldboot` the coldboot starts at `kColdbootSkipStart` (bootscreen visible about 1 s). `--skip-coldboot` (runportal after a game or resize) is a separate one-off `fast_start_` and is no longer written into the config; before, it silently stored `skip_coldboot=true`. Everything is rendered by headless Firefox; transparent files are drawn white on black and the brightness becomes alpha. The power-on logo is `bootlogo.bmp` on `/dev/mmcblk0p1` (PARTNAME boot-resource, vfat, 128 MB, ~119 MB free; also holds bootlogo-go.bmp 1200×1920, fastbootlogo.bmp, font24/32.sft, magic.bin, bat/). Stock: 396×66, 24 bpp, 40-byte header, bottom-up. `install_bootlogo.sh install|restore|status` (backup to the SD card, verify, rename) behind *Settings → System → Power-On Logo* (second A press confirms). Layout from the one-shot read-only probe `probe_boot_partition` in runportal.sh (`PortalOS/bootpart.log`). |
| Website | `site/index.html`, `scripts/build-site.sh`, `docs/screenshots/` | Static GitHub Pages site on the `gh-pages` branch. Screenshots are from the PC build with neutral demo data (no real Wi-Fi names, no commercial game names or covers). |
| UI | `src/ui/renderer.*`, `src/ui/style.hpp`, `src/ui/xmb.*`, `src/ui/vsh_menu.cpp`, `assets/` | xmb-menu-es-de style. Settings are table-driven (`kSettingsEntries`, `build_settings_rows`). New font M PLUS 1p (OFL). New icons, with sources in `assets-src/icons/`. |

## App Store v2 (branch `feature/app-store-v2`, not released)

Why: the old store installed NextUI `.pak` bundles into `/Apps/` and started them with `system()` while `portal-xmb` kept the display, so SDL apps showed a black screen. Most paks also need NextUI's `libmsettings`/`libsamplerate` (missing on stock) and NextUI env vars. The user decided: own format, own catalog repo (`hagvalfar/PortalOS-Apps`, public; local clone `~/Documents/PortalOS-Apps`: `apps/<id>/app.json` entries, `tools/portalapp.py`, CI that verifies packages on PRs and rebuilds `catalog.json` on main), developers host packages in their own GitHub releases, installed apps live in *Store → My Apps* (own screen, not in the Game column).

| Part | Files |
|---|---|
| Format spec for developers | `docs/APP_FORMAT.md`, examples in `docs/examples/` |
| Manifest, catalog, install, services | `src/apps/apps.{hpp,cpp}` (in `portal_core`, tested in `tests/test_core.cpp`), `src/core/json.*`, `src/core/sha256.*` |
| Runtime environment | `target/tg5050/app_runner.sh` (modes run/start/stop/status; sets `PORTAL_*`, NextUI vars for apps without `app.json`) |
| App launch | XMB writes `/tmp/portal_launch_app` (dir, script, lang) and exits 43; `runportal.sh` runs the runner, touches `/tmp/portal_return_myapps`, restarts with `--skip-coldboot`; init then opens My Apps. Same in `scripts/build-pc.sh`. |
| Autostart | `PortalOS/apps/autostart.list` ("id start-script"), started by `runportal.sh` `start_autostart_services` |
| UI | `src/ui/xmb_apps.cpp` (App Store, My Apps, options menu, worker thread `run_app_jobs`); Store column is Theme Store, App Store, My Apps, Bootscreens |
| Bundled catalog | `assets/app_store/catalog.json`: the 14 old apps with new ids, no downloads (*Coming soon*) |

- Paths: `PortalOS/apps/<id>`, `PortalOS/appdata/<id>` (kept on update/uninstall), `PortalOS/logs/<id>.log`, `PortalOS/cache/apps/`.
- Install: zip listing checked for unsafe paths, unzip to `apps/.staging-<id>`, validate, swap via `.old-<id>`. Downloads need `sha256` in the catalog.
- PC preview aid: `PORTAL_PREVIEW_SCREEN=appstore|myapps|myapps-menu|store` and `PORTAL_SCREENSHOT=<file.ppm>` (`src/main.cpp`, PC build only).
- New strings exist in EN/DE (`i18n.cpp`, `en.lang`, `de.lang`); the other six languages only got `store.apps*`, `store.myapps*`, `setup.step6` and fall back to English otherwise.
- **Next steps:** repackage the 14 apps (recipes in the catalog repo's `packaging/`) (services first: ftp, filebrowser, dufs, dropbear, syncthing; then Audiobookshelf and Grout, which only need stock SDL2 libs). Check each upstream license before redistributing.
- **Release:** templates use `"min_portalos": "0.45"`, so the version bump for this work should be 0.45.
- **Not tested on device yet:** everything in this section.

## Conventions

- **Device builds:** `scripts/build-tg5050.sh`, which uses the docker toolchain `ghcr.io/loveretro/tg5050-toolchain`. The build output is owned by root.
- **SD image:** `PORTAL_OUT_IMG=... scripts/build-sd-image.sh`.
- **GLES2 on the device:** mipmaps only work for power-of-two textures.
- **Shell scripts that unmount or resize the card** must run from `/tmp`, must not inherit SD file descriptors, and must log somewhere that survives the unmount.
- **Long shell actions must not block the UI thread.** Run them in the background and poll a result file, as the MTP toggle does.
- **i18n:** every UI string goes into `src/core/i18n.cpp` in English and German.

## Status and open points

- **Tested on device:** standby and wake, sound, SD resize (32 GB), MTP connection, UI style, icons, `trimui_osdd` in games (stock toast).
- **Not yet confirmed on device:**
  - the in-game volume bar
  - volume keys and headphone switching
  - the background MTP toggle (the previous synchronous version could freeze the UI)
  - the NTP clock sync and time zone
  - an OTA update with the CA bundle: **OTA from v0.42 failed**: `ota.log` showed curl exit 6 (could not resolve host). Cause: no DHCP client at boot, so no IP/`/tmp/resolv.conf`. `runportal.sh` `setup_wifi` now starts a persistent `udhcpc -b` (fds closed); `network.cpp` connect sends it USR1 or starts it. Not yet confirmed on device.
  - the resize fix on a 256 GB card
  - the bootscreens on the device
  - the power-on logo switch (install and restore)
- **The version is `0.42.1`** (`kPortalOsVersion`). The post-v0.42.1 work needs a bump and a release before OTA devices see it.
- **In-game volume bar:** `trimui_osdd` works on the device (the stock toast appeared in games). The PortalOS-styled toast with a custom `bg` is not yet confirmed; it is unclear whether osdd clips a custom background to its default 300×80 toast size. If the bar does not appear, check that `trimui_osdd` runs (`ps`) and that `/tmp/trimui_osd/` exists.
- **Devices on v0.2.1 cannot fetch updates over the air.** They have no CA bundle, so the new image has to be flashed once.
- **Why the old synchronous MTP script stalled is still unknown.** If it happens again, `PortalOS/usb_mtp.log` shows the last step reached.
- **The firmware 6.00 extra XMB colors** are not in the Theme Store yet; no verified RGB values were available.

## Latest round (after v0.42.1, not released)

1. **SD resize on large cards:** fixed the "card busy" skip, see the table above.
2. **OTA:** failed because DNS did not work (no udhcpc at boot). Fixed on this branch; confirm with `ota.log` after a version bump/release. Note for settings rows: a row with a non-empty value reacts to A via `change()`, not `activate()` (this broke the power-on logo row at first).
3. **New logo** (Emblem) as boot logo, launcher icon and README/site logo; four more designs as selectable **bootscreens**.
4. **Setup wizard:** the theme list scrolls (5 rows), it ran out of the panel with 16 themes.
5. **Website** on GitHub Pages and **screenshots** in the README and wiki.
