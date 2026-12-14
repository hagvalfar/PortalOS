# PortalOS

**PortalOS** is a lightweight, native C++20 / OpenGL ES **PSP-style XMB (XrossMediaBar)** operating environment built specifically for the **Trimui Smart Pro S (`TG5050`)**.

Designed to turn the Trimui Smart Pro S into a sleek, dedicated modern PSP & media handheld, PortalOS replaces the stock interface while keeping the official `TG5050` Linux kernel and hardware drivers (Mali-G57 Vulkan, Wi-Fi 6, Bluetooth 5.4, active cooling fan, and RGB joystick rings).

---

## Target Hardware

- **Device:** Trimui Smart Pro S (`TG5050`)
- **SoC / GPU:** Allwinner A523 (8× Cortex-A55) + ARM Mali-G57 MC1 (Vulkan & OpenGL ES)
- **Display:** 4.96" IPS, 1280×720 (exact 16:9 PSP aspect ratio)
- **Memory:** 1 GB LPDDR4X + **512 MiB LZ4/ZSTD zRAM Swap** (PortalOS uses a lean native C++/SDL2/GLES shell and unloads itself when launching PPSSPP so games get maximum RAM)

---

## Key Features & Highlights

- **Authentic PSP XMB Experience:**
  - Smooth anti-aliased icons, `FOT-NewRodin` typography, procedural GLSL flowing ribbon waves, and classic XMB navigation sounds.
  - PSP-inspired **Coldboot** and **Gameboot** animations plus a custom `1280×720` `bootlogo.bmp`.
  - Clean 6-category layout: **Settings**, **Photo**, **Music**, **Video**, **Game**, and **Store** (with zero legacy PSN/UMD clutter).
- **Dedicated PSP Gaming (Standalone PPSSPP + Vulkan):**
  - Scans `/ISO` (`.iso`, `.cso`, `.chd`) and `/PSP/GAME` (`EBOOT.PBP`).
  - Reads `PARAM.SFO`, `ICON0.PNG`, and `PIC1.PNG` (fullscreen game backgrounds) directly from ISO9660 images.
  - **Automatic Background Boxart Scraper:** Fetches missing covers from Libretro Thumbnails in the background without blocking the UI.
  - **In-Game Home & Menu Buttons:** Mapped in PPSSPP (`controls.ini`) to open the Pause / Exit menu so you can cleanly quit back to the XMB.
  - **Bottom Navigation Bar & Home Confirmation:** Consistent button-hint bar across every screen (adapting to `swap_xo`), plus a `HOME` button confirmation popup (`OK` / `Cancel`) and `MENU` / `SELECT` VSH Menu shortcut.
  - **Built-in Input Tester & Button Remapper:** Located under **Game → Apps** (`Input Tester` for live testing all buttons, sticks, triggers, and raw SDL IDs; `Button Remapper` for persistent custom button mapping in `/PortalOS/keyremap.conf`).
- **Direct Boot, Standby & Power Management:**
  - Boots directly into PortalOS via `.tmp_update/updater` (and can also be launched from Stock OS → Apps → PortalOS).
  - **Power-Button Standby (`portal-powerd`):** Short press blanks the display and enters `/sys/power/state` suspend (works in both XMB and PPSSPP); long press (≥ 2.5s) powers off cleanly.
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
  - **Wi-Fi, Bluetooth & OTA Updater:** Built-in Wi-Fi scanner with On-Screen Keyboard, Bluetooth audio pairing, PSP-style System Information (IP, MAC, storage), and GitHub Releases OTA update checks.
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

To cross-compile and build a flashable FAT32 SD image (`dist/PortalOS-TG5050-SD.img`):

```bash
./scripts/setup-cross-ubuntu.sh
newgrp docker
./scripts/build-sd-image.sh
```

Flash `dist/PortalOS-TG5050-SD.img` with **balenaEtcher** (on Linux, unplug and re-plug the SD card after flashing so your desktop automounter mounts the FAT32 partition with user write access without `sudo`).
