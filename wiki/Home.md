<p align="center"><img src="https://hagvalfar.github.io/PortalOS/img/logo-dark.png" alt="PortalOS" width="280"></p>

# Welcome to the PortalOS Wiki

<p align="center"><img src="https://hagvalfar.github.io/PortalOS/img/screenshots/game.png" alt="PortalOS XMB" width="720"></p>

🌐 **[PortalOS website](https://hagvalfar.github.io/PortalOS/)**

**PortalOS** is a lightweight, native C++20 / OpenGL ES **PSP-style XMB (XrossMediaBar)** operating environment built for the **Trimui Smart Pro S (`TG5050`)** and **Trimui Smart Pro (`TG5040`)**.

It transforms both Trimui Smart Pro handhelds into a sleek, dedicated PSP gaming and media console while keeping Trimui's official Linux kernels and hardware drivers (Mali-G57 Vulkan & active fan on `TG5050`; PowerVR GE8300 Vulkan on `TG5040`, Wi-Fi, Bluetooth, and RGB joystick rings).

---

## Official Editions (`v0.50.0`)

PortalOS ships as ready-to-flash SD card images for both devices:

| Device | Edition | Image Asset | PPSSPP Backend | Highlights |
|---|---|---|---|---|
| **Trimui Smart Pro (`TG5040`)** | **PPSSPP 2.0 PowerVR** | `PortalOS-v0.50.0-TG5040-PPSSPP-2.0.img.xz` | PPSSPP v2.0 PowerVR (`PPSSPPSDL_TrimUI`) | Tuned for Allwinner A133P / PowerVR GE8300 (Vulkan + OpenGL fallback) |
| **Trimui Smart Pro S (`TG5050`)** | **PPSSPP 1.19.3** | `PortalOS-v0.44-TG5050-PPSSPP-1.19.3.img.xz` | Stock TG5050 PPSSPP 1.19.3 (SDL2) | Proven stock stability, Vulkan & OpenGL ES (update via OTA to `v0.50.0`) |
| **Trimui Smart Pro S (`TG5050`)** | **PPSSPP 2.0** | `PortalOS-v0.44-TG5050-PPSSPP-2.0.img.xz` | Cross-compiled PPSSPP v2.0 (static SDL3) | Latest PPSSPP 2.0 fixes & features (update via OTA to `v0.50.0`) |

> **Important:** Match the image and OTA package to your device (`TG5050` for Smart Pro S, `TG5040` for Smart Pro). Since `v0.50.0`, PortalOS automatically rejects wrong-device OTA packages.

Download all editions from **[GitHub Releases](https://github.com/hagvalfar/PortalOS/releases)**.

---

## What's New

**v0.50.1:** Native `.m4a` (AAC-LC) & `.flac` music playback on both `TG5050` & `TG5040`, 5 real-time audio-reactive music visualizers (Spectrum, Mirror EQ, Waveform, Radial Pulse, Aurora) with album art, and **Cheat Downloader `v1.0.0`** live in the App Store.

**v0.50.0:** Full **Trimui Smart Pro (`TG5040`)** port with dedicated PPSSPP 2.0 PowerVR SD image and OTA; CSO metadata, favorites/recent/playtime, Game/Port/Music delete, Music search & sort, auto-sleep & brightness hotkeys, green charging indicator, themed SD resize screen, and device-checked OTA rollback.

**v0.45.7:** MENU ends a running port; PortMaster gets a PortalOS theme.

**v0.45.6:** PortMaster works on the stock firmware: port installs, RetroArch based ports (e.g. 2048).

**v0.45.5:** PortMaster in the App Store; installed ports start from the Game list.

**v0.45.4:** new apps Moonlight, Pocket Controller and PICO-8; apps can show a message when they return.

**v0.45.3:** much faster scan of large music folders.

**v0.45.2:** Wi-Fi starts alongside the menu (up to 4 s faster boot), games appear before the media scan finishes.

**v0.45.1:** faster boot with large game libraries (background scan and game index), boot log in `PortalOS/logs/boot.log`, automatic restart after a crash, settings that survive a power cut, and no more UI freezes during Wi-Fi, Bluetooth and theme downloads.

**v0.45:** own App Store with *My Apps*, background services (file server, FTP, SSH, Syncthing, Web Terminal), uninstall, update progress screen, MIT license.

See **[docs/PATCHNOTES.md](https://github.com/hagvalfar/PortalOS/blob/main/docs/PATCHNOTES.md)** for everything since v0.2.1: working SD auto-resize, sound and volume keys, USB file transfer (MTP), HTTPS/OTA fix, automatic time sync, clean standby wake, the XMB restyle new PSP color themes, the new logo with selectable bootscreens, and the resize fix for large SD cards.

---

## Screenshots

| | | |
|---|---|---|
| ![Settings](https://hagvalfar.github.io/PortalOS/img/screenshots/settings.png) | ![VSH menu](https://hagvalfar.github.io/PortalOS/img/screenshots/vsh.png) | ![Music](https://hagvalfar.github.io/PortalOS/img/screenshots/music.png) |
| ![Theme Store](https://hagvalfar.github.io/PortalOS/img/screenshots/themestore.png) | ![Bootscreens](https://hagvalfar.github.io/PortalOS/img/screenshots/bootscreens.png) | ![Coldboot](https://hagvalfar.github.io/PortalOS/img/screenshots/coldboot.png) |
| ![App Store](https://hagvalfar.github.io/PortalOS/img/screenshots/appstore.png) | ![My Apps](https://hagvalfar.github.io/PortalOS/img/screenshots/myapps.png) | ![Store](https://hagvalfar.github.io/PortalOS/img/screenshots/store.png) |

---

## Supported Hardware (`TG5050` & `TG5040`)

- **Trimui Smart Pro S (`TG5050`):** Allwinner A523 (8× Cortex-A55) + ARM Mali-G57 MC1 (Vulkan & OpenGL ES), Wi-Fi 6, Bluetooth 5.4, active fan, L3/R3 & Home button.
- **Trimui Smart Pro (`TG5040`):** Allwinner A133P (4× Cortex-A53) + PowerVR GE8300 (Vulkan & OpenGL ES), 2.4 GHz Wi-Fi (XR829), Bluetooth, passive cooling.
- **Display:** 4.96" IPS, 1280×720 (exact 16:9 PSP aspect ratio) on both devices.
- **Memory:** 1 GB LPDDR4X + **512 MiB LZ4/ZSTD zRAM Swap** (PortalOS unloads itself when launching PPSSPP so games get maximum RAM).
- *Do not flash `TG5040` images on a `TG5050` (Smart Pro S) or vice versa!*

---

## Documentation Index

1. **[Installation & Flashing](Installation-and-Flashing)** — eMMC recovery (if your TSPS has no OS), flashing `.img.xz` with balenaEtcher, Setup Wizard, automatic SD resize, folder structure, and custom bootlogo.
2. **[Supported File Formats](Supported-File-Formats)** — Complete list of supported PSP ROM formats (`.iso`, `.cso`, `.chd`, `EBOOT.PBP`), media formats (Photo, Music, Video), themes, and apps.
3. **[Controls & Daily Usage](Controls-and-Usage)** — Trimui Smart Pro S button mapping (`A / B / X / Y` & PlayStation icons), XMB categories, VSH Menu, Standby/Power, volume, USB file transfer (MTP), date & time, Input Tester, Button Remapper, Media Players, Wi-Fi, Bluetooth, and OTA Updates.
4. **[Theme Creation Guide](Theme-Creation-Guide)** — Creating custom `.ptheme` packs (`theme.json`), wave colors, local testing, and publishing to the Theme Store.
5. **[App Store & App Packaging](App-Store-and-Packaging)** — Installing PortMaster, RetroArch, Moonlight, Grout, PICO-8, Cheat Downloader, FTP/SSH servers & more, plus packaging your own apps and `.pak.zip` bundles.
6. **[PortalOS Sync](PortalOS-Sync)** — Sync PSP saves, music, pictures, themes & ROMs between two PortalOS handhelds over Wi-Fi, USB-C (`HOST` ↔ `DC`), or a USB flash drive.
7. **[Building from Source](Building-from-Source)** — Ubuntu PC preview, Docker TG5050/TG5040 cross-compilation, building PPSSPP v2.0 (SDL3), building SD images, and troubleshooting with `portal.log`.
8. **[Roadmap](Roadmap)** — Milestones to `v1.0`: release pipeline, everyday comfort features and the Trimui Smart Pro (`TG5040`) port.
9. **[Credits & Sources](Credits-and-Sources)** — Upstream open-source repositories, credits, and AI-assisted development note.

---

> **Development Note:** PortalOS was developed collaboratively with AI assistance and tested directly on real Trimui Smart Pro S (`TG5050`) and Trimui Smart Pro (`TG5040`) hardware. Contributions, bug reports, translations, and custom themes are welcome!
