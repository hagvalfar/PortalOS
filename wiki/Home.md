<p align="center"><img src="https://hagvalfar.github.io/PortalOS/img/logo-dark.png" alt="PortalOS" width="280"></p>

# Welcome to the PortalOS Wiki

<p align="center"><img src="https://hagvalfar.github.io/PortalOS/img/screenshots/game.png" alt="PortalOS XMB" width="720"></p>

🌐 **[PortalOS website](https://hagvalfar.github.io/PortalOS/)**

**PortalOS** is a lightweight, native C++20 / OpenGL ES **PSP-style XMB (XrossMediaBar)** operating environment built specifically for the **Trimui Smart Pro S (`TG5050`)**.

It transforms the Trimui Smart Pro S into a sleek, dedicated PSP gaming and media handheld while keeping Trimui's official `TG5050` Linux kernel, Mali-G57 Vulkan/GLES drivers, Wi-Fi 6, Bluetooth 5.4, active cooling fan, and RGB joystick rings.

---

## Official Editions (`v0.44`)

PortalOS ships in **two official SD card editions** so you can choose between Trimui's stock PPSSPP build or the latest PPSSPP 2.0 release:

| Edition | Image Asset | PPSSPP Backend | Highlights |
|---|---|---|---|
| **PPSSPP 1.19.3** | `PortalOS-v0.44-TG5050-PPSSPP-1.19.3.img.xz` | Stock TG5050 PPSSPP 1.19.3 (SDL2) | Proven stock stability, Vulkan & OpenGL ES |
| **PPSSPP 2.0** | `PortalOS-v0.44-TG5050-PPSSPP-2.0.img.xz` | Cross-compiled PPSSPP v2.0 (static SDL3) | Latest PPSSPP 2.0 fixes & features, KMSDRM/Mali Vulkan & OpenGL ES |

> **Upgrading from `v0.42` or earlier:** Earlier builds lacked either the HTTPS CA bundle (`v0.2.1`) or the boot-time DHCP client (`v0.42`), so flashing **`v0.43`** once gives you working Wi-Fi DNS, large-card SD auto-resize, power-on logo switching, and reliable OTA updates going forward.

Download both editions from **[GitHub Releases](https://github.com/hagvalfar/PortalOS/releases)**.

---

## What's New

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

## Hardware Target (`TG5050`)

- **Device:** Trimui Smart Pro S (`TG5050`) — *do not flash `TG5040` images on the Smart Pro S!*
- **SoC / GPU:** Allwinner A523 (8× Cortex-A55) + ARM Mali-G57 MC1 (Vulkan & OpenGL ES)
- **Display:** 4.96" IPS, 1280×720 (exact 16:9 PSP aspect ratio)
- **Memory:** 1 GB LPDDR4X + **512 MiB LZ4/ZSTD zRAM Swap** (PortalOS unloads itself when launching PPSSPP so games get maximum RAM)

---

## Documentation Index

1. **[Installation & Flashing](Installation-and-Flashing)** — eMMC recovery (if your TSPS has no OS), flashing `.img.xz` with balenaEtcher, Setup Wizard, automatic SD resize, folder structure, and custom bootlogo.
2. **[Supported File Formats](Supported-File-Formats)** — Complete list of supported PSP ROM formats (`.iso`, `.cso`, `.chd`, `EBOOT.PBP`), media formats (Photo, Music, Video), themes, and apps.
3. **[Controls & Daily Usage](Controls-and-Usage)** — Trimui Smart Pro S button mapping (`A / B / X / Y` & PlayStation icons), XMB categories, VSH Menu, Standby/Power, volume, USB file transfer (MTP), date & time, Input Tester, Button Remapper, Media Players, Wi-Fi, Bluetooth, and OTA Updates.
4. **[Theme Creation Guide](Theme-Creation-Guide)** — Creating custom `.ptheme` packs (`theme.json`), wave colors, local testing, and publishing to the Theme Store.
5. **[App Store & App Packaging](App-Store-and-Packaging)** — Installing PortMaster, RetroArch, Moonlight, Grout, PICO-8, FTP/SSH servers & more, plus packaging your own apps and `.pak.zip` bundles.
6. **[Building from Source](Building-from-Source)** — Ubuntu PC preview, Docker TG5050 cross-compilation, building PPSSPP v2.0 (SDL3), building both SD images, and troubleshooting with `portal.log`.
7. **[Roadmap](Roadmap)** — Milestones to `v1.0`: release pipeline, everyday comfort features and the Trimui Smart Pro (`TG5040`) port.
8. **[Credits & Sources](Credits-and-Sources)** — Upstream open-source repositories, credits, and AI-assisted development note.

---

> **Development Note:** PortalOS was developed collaboratively with AI assistance and tested directly on real Trimui Smart Pro S (`TG5050`) hardware. Contributions, bug reports, translations, and custom themes are welcome!
