# PortalOS Roadmap

This roadmap tracks what has already shipped and outlines the planned milestones and target handheld ports for **PortalOS**. Community feedback, bug reports, translations, and pull requests are always welcome!

---

## Completed (`v0.2.1` → `v0.42.2`)

- ✅ **Two Official PSP Editions:** Stock PPSSPP 1.19.3 (SDL2) & cross-compiled PPSSPP 2.0 (static SDL3 / Mali-G57 KMSDRM).
- ✅ **Reliable SD Card Auto-Resize:** Symlink-safe, RAM-executed, libparted-aligned FAT32 expansion with persistent internal log (`/mnt/UDISK/portal_sd_expand.log`) and daemon cleanup for large cards.
- ✅ **Verified In-Place GitHub OTA Updates:** Bundled Mozilla CA certificates (`cacert.pem`), SHA-256 & archive verification, automatic rollback, `PortalOS/ota.log` diagnostics, and working live Theme & App Store catalogs.
- ✅ **Audio, Volume & In-Game OSD:** Boot audio init, 20-step hardware volume keys, headphone switching, PortalOS-styled in-game volume bar (`trimui_osdd`), and working FN Mute toggle.
- ✅ **USB File Transfer (MTP):** Background `umtprd` gadget mode while PortalOS stays running.
- ✅ **Clean Standby & Power Management:** Suspend-to-RAM with clean resume, RGB/Wi-Fi/backlight restore, and long-press shutdown via `portal-powerd`.
- ✅ **Automatic NTP Clock & Timezones:** Background NTP sync with hardware clock save and timezone selector.
- ✅ **SD Card Storage Management:** Color-coded segmented storage breakdown with Cover & OTA cache cleanup.
- ✅ **Restyled XMB & 12 PSP Themes:** `xmb-menu-es-de`-inspired layout, `M PLUS 1p` (OFL) font, `SELECT`/`MENU` VSH shortcut everywhere, and 12 PSP monthly color themes in a scrolling Theme Store.
- ✅ **New Logo & Selectable Bootscreens:** Handheld emblem as boot logo, launcher icon and website logo; five coldboot screens in *Store → Bootscreens*.
- ✅ **Project Website & Screenshots:** GitHub Pages site and screenshots in the README and wiki.

---

## Short-Term Goals (`v0.43` – `v0.5.0`)

### 1. Real-Hardware Verification & Bug Fixes (`TG5050`)
- Confirm the newest `v0.42`–`v0.42.2` features on real Trimui Smart Pro S hardware (in-game PortalOS volume bar, volume keys & headphone switching, background MTP toggle, NTP clock/timezone sync, live OTA updates with `PortalOS/ota.log`, and the SD resize fix for large cards).
- Fine-tune **PPSSPP 2.0 (SDL3 / Mali-G57 KMSDRM)** performance, audio latency, and controller edge cases.
- Polish Wi-Fi, Bluetooth, and UI edge cases reported by testers.

### 2. More Languages (i18n)
- Expand PortalOS beyond **English** and **German**.
- Planned additions: **Spanish, French, Italian, Portuguese, Polish, Japanese, Chinese** (and community-contributed translations).
- Keep PPSSPP's language automatically synced with the active PortalOS UI language.

### 3. Quality-of-Life & CFW-Inspired Features
- **Quick Brightness & Night Mode Hotkeys:** `START + Vol+/Vol-` for display brightness (with PortalOS OSD bar everywhere, including in-game) and optional warm color temperature mode.
- **Favorites, Recently Played & Playtime Tracker:** Quick-access Favorites / Recent list under **Game** with per-title playtime tracking.
- **Auto-Sleep & Deep-Sleep Timer:** Configurable screen dim, idle standby, and deep-sleep power-off timers under *Settings → Power* to prevent battery drain.
- **In-Game & XMB Screenshot Hotkey:** Save PNG screenshots straight to `/Pictures/Screenshots/` (immediately viewable in **Photo** and usable as wallpapers).
- **Quick Resume:** Optional auto-boot straight back into the last played PSP game (with PPSSPP savestate) on power-on.
- **PSP Saved Data Utility & Cloud Backup:** Authentic PSP-style `/PSP/SAVEDATA/` manager under **Game** (showing game icon, title, size, delete/backup, and Syncthing sync).
- **Per-Game Options Menu (`X` on any game):** PSP-style context menu for Favorite, Vulkan/GLES backend, 1×–3× resolution, CPU profile, manual cover scrape, and game info.
- **RetroAchievements Integration:** Enter RetroAchievements credentials once in Settings and sync them automatically into `ppsspp.ini`.
- **External Bluetooth Controllers & Docking Mode:** Seamless pairing and auto-switching for DualShock/DualSense/8BitDo controllers (especially valuable for 1080p devices like the RG Vita Pro).
- **Ambient XMB BGM & Custom Theme Soundpacks:** Optional background music (`.ogg`/`.mp3`) inside `.ptheme` packs that fades out automatically when launching a game or playing music.
- **`.cso` / `.chd` Metadata Extraction:** Read `PARAM.SFO` and `ICON0.PNG` directly from compressed PSP images without requiring uncompressed `.iso`.
- **Expanded Theme Store:** Add PSP Firmware 6.00 extra XMB colors (once verified) and community-created `.ptheme` packs.

---

## Planned Device Ports (16:9 ARM Linux Handhelds)

PortalOS targets **horizontal 16:9 ARM Linux handhelds** with solid PSP emulation capability (no x86 PC handhelds, no 4:3-only devices, and no Android-only devices without Linux boot).

### Tier 1 — Primary Linux 16:9 Targets
1. **Trimui Smart Pro (`TG5040` / Allwinner A133P — 4.96" `1280×720` 16:9)** *(First Port)*
   - Nearly identical Trimui ecosystem to the Smart Pro S (`TG5050`), same `1280×720` aspect ratio and PSP form factor, lowest porting effort and large community.
   - Separate `TG5040` build target & clearly named SD images/OTA bundles so `TG5040` and `TG5050` can never be mixed up.
2. **Anbernic RG Vita Pro (`Rockchip RK3576` — 5.5" `1920×1080` 16:9)** *(Flagship `v1.0` Milestone)*
   - Official 64-bit Linux SD dual-boot (zero brick risk alongside Android 14), PS Vita silhouette, 4 GB RAM, Wi-Fi 6, Bluetooth 5.2, and RGB Hall-effect sticks.
   - Runs virtually 100% of the PSP library at 3×–4× Full HD (`1920×1080` scales cleanly from PortalOS's 16:9 GLES2 layout).
3. **Powkiddy X55 & Powkiddy RGB10 Max 3 (`RK3566` — 5.5" / 5.0" `1280×720` 16:9)**
   - Mature mainline Linux / ROCKNIX platform with exact `1280×720` displays and strong PortMaster support; one shared RK3566 port covers both devices.
4. **Powkiddy RGB10 Max 3 Pro (`Amlogic A311D` — 5.0" `854×480` 16:9)**
   - Significantly faster PSP performance than RK3566/A133P; requires clean UI scaling to `854×480`.

### Tier 2 — Long-Term Linux Dual-Boot Targets (High-End PSP Power)
5. **Retroid Pocket 5 (`Snapdragon 865` — 5.5" 1080p AMOLED 16:9)**
6. **AYN Odin 2 / Odin 2 Mini (`Snapdragon 8 Gen 2` — 1080p 16:9)**
   - Capable of running 100% of the PSP library at 3×–4× resolution via **ROCKNIX Linux SD dual-boot**. Planned as long-term targets once Linux audio/standby/driver support on Snapdragon handhelds matures further.

---

## Want to Contribute?
- Report bugs or suggest features in **[GitHub Issues](https://github.com/hagvalfar/PortalOS/issues)**.
- Submit translations, custom `.ptheme` packs, App Store entries, or device port PRs!
