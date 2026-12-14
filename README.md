<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/img/logo-dark.png">
    <img src="docs/img/logo-light.png" alt="PortalOS" width="320">
  </picture>
</p>

<p align="center">
  <img src="docs/screenshots/game.png" alt="PortalOS XMB, Game category" width="720">
</p>

**PortalOS** is a lightweight, native C++20 / OpenGL ES **PSP-style XMB (XrossMediaBar)** operating environment built specifically for the **Trimui Smart Pro S (`TG5050`)**.

Designed to turn the Trimui Smart Pro S into a sleek, dedicated modern PSP & media handheld, PortalOS replaces the stock interface while keeping the official `TG5050` Linux kernel and hardware drivers (Mali-G57 Vulkan, Wi-Fi 6, Bluetooth 5.4, active cooling fan, and RGB joystick rings).

🌐 **[Website](https://hagvalfar.github.io/PortalOS/)** · 📖 **[Full Documentation & Guides in the PortalOS Wiki](https://github.com/hagvalfar/PortalOS/wiki)** · 📦 **[Download Latest Release (`v0.43`)](https://github.com/hagvalfar/PortalOS/releases)** · 📝 **[Patch Notes](docs/PATCHNOTES.md)**

---

## Screenshots

| | | |
|---|---|---|
| ![Settings](docs/screenshots/settings.png) | ![VSH quick menu](docs/screenshots/vsh.png) | ![Music](docs/screenshots/music.png) |
| Settings | VSH quick menu (MENU / SELECT) | Music |
| ![Theme Store](docs/screenshots/themestore.png) | ![Bootscreens](docs/screenshots/bootscreens.png) | ![December Crimson theme](docs/screenshots/theme-december.png) |
| Theme Store with the PSP month colours | Bootscreen selection | PSP December Crimson theme |

---

## Target Hardware

- **Device:** Trimui Smart Pro S (`TG5050`)
- **SoC / GPU:** Allwinner A523 (8× Cortex-A55) + ARM Mali-G57 MC1 (Vulkan & OpenGL ES)
- **Display:** 4.96" IPS, 1280×720 (exact 16:9 PSP aspect ratio)
- **Memory:** 1 GB LPDDR4X + **512 MiB LZ4/ZSTD zRAM Swap** (PortalOS uses a lean native C++/SDL2/GLES shell and unloads itself when launching PPSSPP so games get maximum RAM)

---

## Key Features & Highlights

- **Authentic PSP XMB Experience:**
  - Smooth anti-aliased icons, [M PLUS 1p](https://github.com/coz-m/MPLUS_FONTS) typography (SIL OFL), procedural GLSL flowing ribbon waves, and classic XMB navigation sounds.
  - PSP-inspired **Coldboot** and **Gameboot** animations with five selectable bootscreens (*Store → Bootscreens*) and a `1280×720` `bootlogo.bmp` with the PortalOS handheld emblem.
  - Clean 6-category layout: **Settings**, **Photo**, **Music**, **Video**, **Game**, and **Store** (with zero legacy PSN/UMD clutter).
- **Dedicated PSP Gaming — Two Official Editions (`PPSSPP 1.19.3` & `PPSSPP 2.0`):**
  - **PPSSPP 1.19.3 Edition:** Uses Trimui's stock Vulkan/OpenGL ES build (`SDL2`).
  - **PPSSPP 2.0 Edition:** Uses a custom cross-compiled **PPSSPP v2.0** binary with static **SDL3 + SDL3_ttf** (KMSDRM/Mali-G57 Vulkan & OpenGL ES).
  - Scans `/ISO` (`.iso`, `.cso`, `.chd`) and `/PSP/GAME` (`EBOOT.PBP`).
  - Reads `PARAM.SFO`, `ICON0.PNG`, and `PIC1.PNG` (fullscreen game backgrounds) directly from ISO9660 images.
  - **Automatic Language Sync & Background Boxart Scraper:** Syncs PortalOS's language (`English` / `German`) into `ppsspp.ini` on launch and fetches missing covers from Libretro Thumbnails in the background without blocking the UI.
  - **In-Game Home & Menu Buttons:** Mapped in PPSSPP (`controls.ini`) to open the Pause / Exit menu (`--pause-menu-exit`) with fast return back to the XMB.
  - **Bottom Navigation Bar & Home Confirmation:** Consistent button-hint bar across every screen (matching the Trimui Smart Pro S `A / B / X / Y` layout or optional PlayStation icons `✕ / ○ / △ / □`), plus a `HOME` confirmation popup (`OK` / `Cancel`) and `MENU` / `SELECT` VSH Menu shortcut.
  - **Built-in Input Tester & Button Remapper:** Located under **Game → Apps** (`Input Tester` for live testing all buttons, dual analog sticks, triggers, and raw SDL IDs; `Button Remapper` for persistent custom button mapping in `/PortalOS/keyremap.conf`).
- **Direct Boot, Standby & Power Management:**
  - Boots directly into PortalOS via `.tmp_update/updater` (and can also be launched from Stock OS → Apps → PortalOS).
  - **Power-Button Standby (`portal-powerd`):** Short press blanks the display, turns off the RGB rings and Wi-Fi, and suspends to RAM (works in both XMB and PPSSPP); the next press wakes the device. Long press (≥ 2.5s) powers off cleanly. Standby is skipped while USB file transfer is on.
- **Audio, Volume & Clock:** The volume keys work everywhere (XMB and PPSSPP, 20 steps, remembered across reboots) with an on-screen volume bar; the speaker turns off while headphones are plugged in. Date and time sync automatically over NTP as soon as there is internet, with a selectable time zone (*Settings → Theme & Display*, daylight saving automatic).
- **USB File Transfer (MTP):** *Settings → System → USB File Transfer* (or the VSH menu) shares the SD card with a PC or laptop over USB-C as an MTP device (Windows Explorer, macOS with Android File Transfer/OpenMTP, Linux file managers). The card stays mounted, so PortalOS keeps running while connected. Turn it off before unplugging. Powered by [uMTP-Responder](https://github.com/viveris/uMTP-Responder) (GPL-3.0).
  - **Settings & VSH Power Actions:** Clean **Restart System** and **Shut Down** entries directly under **Settings** (plus `SELECT` VSH Menu).
  - **Post-Setup Auto-Resize:** Automatically expands the FAT32 SD partition to 100% of your SD card right after completing the Setup Wizard using a bundled static `aarch64` `fatresize`.
- **CFW-Inspired VSH Menu & Hardware Control:**
  - Press `SELECT` anywhere in the XMB for an **ARK-4-style VSH Menu** (CPU profile, fan mode, PPSSPP backend & 1×–3× resolution, X/O button swap, reboot/shutdown).
  - **RGB Joystick Rings & FN Switch:** Full `/sys/class/led_anim/` RGB ring control (Off, ThemeSync, Static, Pulse, brightness) and configurable FN switch quick actions.
- **Built-in Media Players:**
  - **Photo:** Fullscreen viewer with zoom/pan and *"Set as Wallpaper"*.
  - **Music:** Audio playback (`MP3`, `FLAC`, `OGG`, `WAV`, `M4A`) with folder/ID3 `APIC` album art extraction, spectrum visualizer, and background playback.
  - **Video:** Fullscreen playback via `mpv`.
- **Theme Store, App Store & OTA Updates:**
  - **Theme Store:** Browse and apply wave themes (`XMB Classic Blue`, `Emerald Green`, `Sunset Orange`, `Duotone`, or custom `.ptheme` packs).
  - **App Store (with NextUI `.pak.zip` support):** Install **PortMaster** and GitHub-hosted apps directly to `/Apps/` — including **Moonlight**, **Grout (RomM)**, **itch.io**, **PICO-8**, **Audiobookshelf**, **Cheat Downloader**, **Pocket Controller**, **FTP / HTTP / SSH Servers**, **HTTP File Browser**, **Syncthing**, and **RetroArch**.
  - **Wi-Fi, Bluetooth, Storage Management & In-Place OTA Updater:** Built-in Wi-Fi scanner with On-Screen Keyboard, Bluetooth audio pairing, color-coded **SD Card Storage Management** (with cover/OTA cache cleanup), PSP-style System Information (IP, MAC, storage), and **one-click GitHub Releases OTA updates** (`PortalOS-TG5050-OTA.tar.gz` with SHA-256 verification and automatic rollback).
- **First-Run Setup Wizard & Bilingual UI:**
  - Guided 7-step setup on first boot (Language with **English** default / German, Wi-Fi with On-Screen Keyboard, OTA update check, Date/Time & 12h/24h clock, Theme, Optional Apps **PortMaster & RetroArch**, and Controls overview).

---

## Quick Start (Ubuntu PC Preview)

```bash
./scripts/setup-dev-ubuntu.sh
./scripts/build-pc.sh
```

## Flashing & Installing on Trimui Smart Pro S (`TG5050`)

- **Device & SD Image Setup:** [docs/TSPS_SETUP.md](docs/TSPS_SETUP.md)
- **Creating Themes & App Store Packages:** [docs/THEMES_AND_APPS.md](docs/THEMES_AND_APPS.md)

### Pre-Built Releases (Recommended)

Download either edition from [GitHub Releases](https://github.com/hagvalfar/PortalOS/releases):
- **`PortalOS-v0.43-TG5050-PPSSPP-1.19.3.img.xz`** — Stable Stock PPSSPP 1.19.3 edition
- **`PortalOS-v0.43-TG5050-PPSSPP-2.0.img.xz`** — Modern PPSSPP 2.0 (SDL3) edition
- **`PortalOS-TG5050-OTA.tar.gz`** — Lightweight in-place OTA update package (installed automatically via **Settings → System Update** without touching your ROMs, saves, configs, or PPSSPP edition; includes Mozilla CA bundle `cacert.pem` and boot-time DHCP so HTTPS/OTA works out of the box from `v0.43` onward)

Flash the `.img.xz` file directly with **balenaEtcher** (no manual decompression required). On Linux, unplug and re-plug the SD card after flashing so your desktop automounter mounts the FAT32 partition with user write access without `sudo`. On first boot, complete the Setup Wizard and PortalOS will automatically expand the FAT32 partition to 100% of your SD card.

### Building SD Images from Source

```bash
./scripts/setup-cross-ubuntu.sh
newgrp docker

# 1) Build PPSSPP 1.19.3 SD image -> dist/PortalOS-TG5050-PPSSPP-1.19.3-SD.img
./scripts/build-sd-image.sh

# 2) Cross-compile PPSSPP v2.0 (SDL3) and build PPSSPP 2.0 SD image -> dist/PortalOS-TG5050-PPSSPP-2.0-SD.img
./scripts/build-ppsspp2-tg5050.sh
PORTAL_PPSSPP_DIR=build/tg5050-ppsspp2 ./scripts/build-sd-image.sh
```

---

## Roadmap

Many early milestones (in-place GitHub OTA updates with CA bundle, working SD auto-resize, audio/volume/in-game OSD, USB MTP, NTP clock, Storage Management, and 12 PSP themes) have shipped in `v0.42`–`v0.42.1`. Upcoming goals (see the full [Roadmap in the Wiki](https://github.com/hagvalfar/PortalOS/wiki/Roadmap)):

- **Bug Fixes & Hardware Verification (`TG5050`):** Confirming all `v0.42.1` hardware features on device (in-game OSD, volume/headphones, background MTP, NTP sync, live OTA) and tuning PPSSPP 2.0 (SDL3).
- **More Languages (i18n):** Expanding beyond English and German (Spanish, French, Italian, Portuguese, Polish, Japanese, Chinese, etc.).
- **Quality of Life & CFW Features:** Quick-brightness hotkeys (`START + Vol+/-`), Favorites / Recently Played & playtime tracking, Auto-Sleep/Deep-Sleep timers, In-Game Screenshots, Quick Resume, PSP Saved Data Utility, Per-Game Options (`X`), RetroAchievements sync into `ppsspp.ini`, external Bluetooth controllers, ambient XMB BGM themes, and `.cso`/`.chd` metadata extraction.
- **New 16:9 ARM Linux Handheld Ports:**
  - **Flagship `v1.0` Milestone:** **Anbernic RG Vita Pro (`RK3576`, 5.5" 1080p 16:9, official 64-bit Linux SD boot, 3×–4× PSP)**.
  - **Tier 1 (Primary):** **Trimui Smart Pro (`TG5040`)**, **Powkiddy X55** & **RGB10 Max 3 (`RK3566`)**, and **Powkiddy RGB10 Max 3 Pro (`A311D`)**.
  - **Tier 2 (Long-Term Linux Dual-Boot):** **Retroid Pocket 5 (`SD865`)** and **AYN Odin 2 / Odin 2 Mini (`SD8 Gen 2`)** via ROCKNIX Linux SD boot.

---

## Development Note (AI-Assisted Project)

For full transparency: **PortalOS was developed collaboratively with AI** — covering architecture, C++20/OpenGL ES implementation, TG5050 cross-compilation, packaging, and documentation — and tested iteratively on real Trimui Smart Pro S hardware. Bug reports, custom themes, translations, and pull requests from the community are very welcome!

---

## Credits & Upstream Sources

PortalOS builds on top of and draws inspiration or packages from these awesome open-source projects:

- **UI Design, Icons & Inspiration:**
  - [xmb-menu-es-de](https://github.com/anthonycaccese/xmb-menu-es-de) — XMB layout proportions, menu look, status bar iconography, and classic/emerald/sunset/duotone color themes
  - [M PLUS 1p](https://github.com/coz-m/MPLUS_FONTS) — UI typeface, SIL Open Font License 1.1
  - [ARK-4 (PSP CFW)](https://github.com/PSP-Archive/ARK-4) — Inspiration for the CFW VSH Menu design and controls
- **Trimui Smart Pro S (`TG5050`) Base & Toolchain:**
  - [trimui/firmware_smartpro_s](https://github.com/trimui/firmware_smartpro_s) & [trimui/assets_smartpro_s](https://github.com/trimui/assets_smartpro_s) — Official `TG5050` base OS, kernel/drivers, and stock SD assets
  - [LoveRetro/tg5050-toolchain](https://github.com/LoveRetro/tg5050-toolchain) — Docker `aarch64` cross-compilation toolchain (`ghcr.io/loveretro/tg5050-toolchain`)
- **Emulation, Media & Core Tools:**
  - [hrydgard/ppsspp](https://github.com/hrydgard/ppsspp) — PPSSPP emulator (`v2.0` cross-compiled for the PPSSPP 2.0 edition)
  - [libsdl-org/SDL](https://github.com/libsdl-org/SDL) & [libsdl-org/SDL_ttf](https://github.com/libsdl-org/SDL_ttf) — SDL2 (XMB) & static SDL3/SDL3_ttf (PPSSPP 2.0)
  - [libretro-thumbnails/Sony_-_PlayStation_Portable](https://github.com/libretro-thumbnails/Sony_-_PlayStation_Portable) — Automatic background PSP boxart scraper
  - [ya-mouse/fatresize](https://github.com/ya-mouse/fatresize) — Automatic post-setup FAT32 SD card partition expansion
- **App Store Catalog & `.pak.zip` Ecosystem:**
  - [NextUI Pak Store](https://nextui.loveretro.games/pak-store/) — Inspiration and `.pak.zip` compatibility
  - [PortsMaster/PortMaster-GUI](https://github.com/PortsMaster/PortMaster-GUI) — PortMaster for Trimui
  - [josegonzalez](https://github.com/josegonzalez) — [FTP Server](https://github.com/josegonzalez/minui-ftpserver-pak), [Moonlight](https://github.com/josegonzalez/trimui-brick-moonlight-pak), [PICO-8](https://github.com/josegonzalez/minui-pico-8-pak), [HTTP Filebrowser](https://github.com/josegonzalez/minui-filebrowser-pak), [HTTP Server (dufs)](https://github.com/josegonzalez/minui-dufs-server-pak), [Syncthing](https://github.com/josegonzalez/minui-syncthing-pak), [SSH Server (Dropbear)](https://github.com/josegonzalez/minui-dropbear-server-pak)
  - [ExpandedPlum](https://github.com/ExpandedPlum) — [Another Cheat Downloader](https://github.com/ExpandedPlum/another-nextui-cheat-downloader), [Audiobookshelf](https://github.com/ExpandedPlum/ABS-NextUi)
  - [rommapp/grout](https://github.com/rommapp/grout) — Grout (RomM client)
  - [carroarmato0/NextUI-Itchio-Pak](https://github.com/carroarmato0/NextUI-Itchio-Pak) — itch.io client
  - [fnune/pocket-controller](https://github.com/fnune/pocket-controller) — Pocket Controller
