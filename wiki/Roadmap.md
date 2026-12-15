# PortalOS Roadmap

PortalOS currently focuses on **Trimui handhelds only**: the Trimui Smart Pro S (`TG5050`) and, next, the Trimui Smart Pro (`TG5040`). Ports to other devices are optional ideas for after `v1.0` (see the end of this page).

Community feedback, bug reports, translations and pull requests are always welcome!

---

## The `v1.0` goal

**`v1.0` = PortalOS is a reliable everyday system on both Trimui Smart Pro models.** Concretely:

1. **Two devices:** `TG5050` and `TG5040` are fully supported, each with its own SD images and OTA packages. An OTA package for one device is refused by the other.
2. **All hardware verified** on both devices: audio including headphone switching, volume and brightness keys, standby and wake, Wi-Fi, MTP, clock sync, SD resize, OTA.
3. **Safe updates:** every release is built and tested automatically from its tag. An update can be rolled back completely if it fails.
4. **Everyday comfort features:** recently played, favorites, playtime, auto-sleep, brightness hotkeys, compressed `.cso` games with cover and title.
5. **Community-ready translations:** UI texts live in per-language files that can be translated without touching C++.
6. **Complete documentation:** installation, updating, themes, building, all up to date.

---

## Done (`v0.2.1` → `v0.45.7`)

Tested on a real Trimui Smart Pro S unless noted otherwise.

- ✅ **Two PSP editions:** stock PPSSPP 1.19.3 (SDL2) and cross-compiled PPSSPP 2.0 (static SDL3, Mali-G57 KMSDRM).
- ✅ **SD card auto-resize**, including 256 GB cards.
- ✅ **Audio, volume keys and in-game volume bar** in PortalOS style, FN mute.
- ✅ **USB file transfer (MTP)** in the background while PortalOS keeps running.
- ✅ **Standby and power management:** suspend with clean wake, long-press shutdown.
- ✅ **Automatic clock sync** with time zone setting.
- ✅ **Wi-Fi with DHCP/DNS**, so OTA, App Store and Theme Store reach the internet.
- ✅ **OTA updates:** check, download, SHA-256 check and install, with `PortalOS/ota.log`. *The install works with the gzip fix ([PR #6](https://github.com/hagvalfar/PortalOS/pull/6)), which is not part of `v0.43`. Devices on `v0.42`–`v0.43` must install the next release once by hand; after that, OTA works.*
- ✅ **Storage management** with cover and OTA cache cleanup.
- ✅ **Restyled XMB**, M PLUS 1p font, VSH menu, 12 PSP monthly themes in the Theme Store.
- ✅ **New logo, five selectable bootscreens, PortalOS power-on logo** (replaces the TRIMUI logo, reversible).
- ✅ **Project website and screenshots.**
- ✅ **Translations in per-language files** (`v0.44`): 8 languages, translatable without touching C++.
- ✅ **App Store with its own package format** (`v0.45`): catalog repository, fullscreen apps and background services, updates, autostart, per-app logs. 14 apps, among them RetroArch, PortMaster, Moonlight, PICO-8, Syncthing and file servers.
- ✅ **Fast boot with large libraries** (`v0.45.1`–`v0.45.3`): first frame under 1 s, background library scan, boot log, crash restart, power-cut-safe settings.
- ✅ **PortMaster and ports** (`v0.45.5`–`v0.45.7`): installed ports start from *Game*, MENU ends them, PortMaster in a PortalOS theme.

**Known issue:** switching audio between speaker and headphones does not work yet.

---

## Milestones on the way to `v1.0`

### `v0.43.x` — Fixes
- Release the OTA gzip fix ([PR #6](https://github.com/hagvalfar/PortalOS/pull/6)) and explain the one-time manual install in the release notes.
- Fix speaker/headphone switching.
- Fix bugs reported by testers.

### `v0.44` — Release pipeline and update safety
- **CI builds every release asset** from the tag: OTA package, checksum and both SD images. No more packages built by hand.
- **CI tests the OTA package the way the device does:** with busybox tools (no `tar -z`), checking that it contains every file and that the version in the code matches the tag.
- **Device ID in OTA packages,** so a `TG5040` never installs a `TG5050` package, and the other way round.
- **Full rollback:** back up every file an update replaces, not only `portal-xmb` and `runportal.sh`.

### `v0.5` — Everyday comfort
- **Recently played, favorites and playtime** under *Game*.
- **Auto-sleep timer:** screen dim, idle standby and optional power-off under *Settings → Power*.
- **Brightness hotkeys** (`START + Vol+/Vol−`) with a PortalOS bar, also in games.
- **`.cso` metadata:** title and icon read straight from compressed games.

### `v0.6` — Trimui Smart Pro (`TG5040`) port
- **Separate device layer:** move the device-specific parts (audio mixer values, power key, OSD service, boot partition, paths) out of the shared code, so both models use the same UI.
- **`TG5040` build target** with clearly named SD images and OTA packages.
- **Tune PPSSPP for the `TG5040`** (Allwinner A133P with PowerVR GPU instead of Mali): which PPSSPP edition runs best, default resolution, performance.
- **Check every hardware feature** on the `TG5040`: audio, standby, Wi-Fi, MTP, resize, power-on logo.

### `v0.7` – `v0.9` — Polish and beta
- **Quick resume:** start straight back into the last game with a savestate.
- **Per-game options** (`X` on a game): favorite, resolution, graphics backend, CPU profile, rescrape cover.
- **PSP Saved Data Utility:** view, delete and back up saves.
- **Screenshot hotkey** using PPSSPP's own screenshot function, saved to *Photo*.
- **More languages:** Spanish, French, Italian, Portuguese, Polish, Japanese. Font coverage for Chinese needs checking first.
- **Public beta on both devices** and a fix round for the `v1.0` criteria.

### `v1.0` — Stable on both Trimui Smart Pro models
All six goals at the top of this page are met.

---

## Ideas for after `v1.0` (need research first)

- **RetroAchievements:** PPSSPP stores a login token, not a password, so this needs a login flow rather than writing credentials into `ppsspp.ini`.
- **`.chd` games** (needs libchdr).
- **Bluetooth controllers:** depend on the stock Bluetooth stack, which does not run while PortalOS replaces the stock launcher.
- **XMB background music** in theme packs.
- **More theme colors** and community theme packs in the Theme Store.

---

## Optional: devices other than Trimui (not planned at the moment)

These devices run a different base system (mostly ROCKNIX or another Linux), not the Trimui firmware PortalOS builds on. A port would need the device layer from `v0.6` and a lot of new platform work. They are kept here as ideas only:

- Anbernic RG Vita Pro (`RK3576`, 1080p): the 1280×720 layout scales cleanly to 1080p (×1.5).
- Powkiddy X55 / RGB10 Max 3 (`RK3566`, 720p).
- Powkiddy RGB10 Max 3 Pro (`A311D`, 854×480): the UI would need a smaller layout.
- Retroid Pocket 5 (`SD865`) and AYN Odin 2 / Odin 2 Mini (`SD8 Gen 2`) via Linux SD boot.

---

## Want to contribute?
- Report bugs or suggest features in **[GitHub Issues](https://github.com/hagvalfar/PortalOS/issues)**.
- Submit translations, `.ptheme` packs or App Store entries.
- `TG5040` owners: testing help for the port is especially welcome.
