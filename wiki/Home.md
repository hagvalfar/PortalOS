<p align="center"><img src="https://hagvalfar.github.io/PortalOS/img/logo-dark.png" alt="PortalOS" width="280"></p>

# Welcome to the PortalOS Wiki

<p align="center"><img src="https://hagvalfar.github.io/PortalOS/img/screenshots/retro-wide-games.png" alt="PortalRetro" width="360"> <img src="https://hagvalfar.github.io/PortalOS/img/screenshots/game.png" alt="PortalOS XMB" width="360"></p>

🌐 **[PortalOS website](https://hagvalfar.github.io/PortalOS/)**

**PortalOS** is a lightweight, native C++20 / OpenGL ES system for the **Trimui Smart Pro S (`TG5050`)**, **Trimui Smart Pro (`TG5040`)** and **Trimui Brick (`TG3040`)**. It replaces the stock menu with **two home screens**, keeps Trimui's official Linux kernel and drivers, and runs from the SD card (take the card out and the device boots its stock system).

- **PSP-style XMB (XrossMediaBar):** PSP games with PPSSPP, music, photos, video, 16 wave themes. Default on the Smart Pro S and Smart Pro.
- **[PortalRetro](PortalRetro)** 🆕: a tabbed retro console launcher with one tile per console, covers for 12 systems, a retro music player and 15 themes. Default on the Brick, optional on the Smart Pro.
- **App Store with 25 apps:** [PortalOS Sync](PortalOS-Sync), [OldBits Hub](OldBits-Hub), PortMaster, RetroArch, Flycast, DraStic, [mkxp-z](MKXP-Z) *(experimental)*, [EasyRPG](EasyRPG), the [RPG Maker Game Catalog](RPG-Maker-Catalog), JukaHub, Moonlight and more.
- **Every shortcut on one page:** [Controls & Shortcuts](Controls-and-Usage).

---

## Editions (`v1.0.0`)

| Device | Home screen | Image (`v1.0.0`) | Highlights |
|---|---|---|---|
| **Trimui Brick (`TG3040`)** | PortalRetro | `PortalOS-v1.0.0-TG3040-Brick-SD.img.xz` | 1024×768 (4:3), 19 retro systems with RetroArch, PortMaster preinstalled, Brick lights, boots in about 12 s; PPSSPP and JukaHub from the App Store |
| **Trimui Smart Pro (`TG5040`)** | XMB (PortalRetro optional) | `PortalOS-v1.0.0-TG5040-PPSSPP-2.0.img.xz` | A133P / PowerVR GE8300, PPSSPP 2.0 PowerVR, GPU boost |
| **Trimui Smart Pro S (`TG5050`)** | XMB (PortalRetro optional) | `PortalOS-v1.0.0-TG5050-SD.img.xz` | A523 / Mali-G57, PPSSPP 2.0, active fan, Wi-Fi 6 |

> **Important:** Match the image and OTA package to your device (`TG5050`, `TG5040` or `TG3040`). PortalOS refuses OTA packages for another device.

Download from **[GitHub Releases](https://github.com/hagvalfar/PortalOS/releases)**.

---

## What's New

**v1.0.0 (Stable Trimui Lineup Release):**
- **PSP Saved Data Utility:** view, back up and delete `/PSP/SAVEDATA/` folders (*Settings → System → PSP Saved Data* or **`Y`** in *Storage*).
- **DAP Sleep Timer (`R2`) & `.m3u` Playlists (`R2`):** `Off / 15 / 30 / 60 min` sleep timer with auto-suspend in both XMB and PortalRetro; analog `L2`/`R2` trigger edge detection fixed.
- **PortalRetro upgrades:** global game search (**`Y`** in *Games*), `★` **Favorites** tile, per-game options (**`X`**), **Quick Resume** (**`Y`** in *Recent* for RetroArch & PPSSPP), and 6 new systems (`NGP`, `NGPC`, `WS`, `LYNX`, `VB`, `MSX`).
- **TG5050:** ships with **PPSSPP 2.0 only** (1.19.3 dropped).

**v0.53.3:**
- **[Background music](PortalRetro-Background-Music) in four styles:** *16Bit Zen* (20 tracks), *Retro Games 16Bit* (30, SNES era), *GB/GBC Retro* (30, Game Boy sound) and *PSX Retro* (20), all of PortalOS's own; or all mixed, or your own music from the `BGM` folder on the SD card.
- **PortalRetro System tab reorganized:** new *Games & RetroArch* and *Power* pages, clock and time zone under *System*; the grid no longer jumps on the last row.
- **No speaker pops** at boot on the Smart Pro S or when waking any device from standby; Wi-Fi reconnects on its own on the Smart Pro S too.

**v0.53.2:**
- **PortalRetro**, the new home screen: tabs *Recent, Games, Music, Pictures, Apps, System*; one tile per console; covers for Game Boy, GBC, GBA, NES, SNES, PlayStation, Mega Drive, Master System, Game Gear, Mega-CD, Amiga and PC Engine; own loading screen with a chiptune jingle; frames for old consoles; RetroArch hotkeys (MENU opens the RetroArch menu); background music; covers also for German, French, Spanish and Italian titles; 15 themes with live preview. Default on the Brick, selectable on the Smart Pro (*Settings → Display → Boot Interface*).
- **Brick:** boots about twice as fast, no speaker pop, runs cooler in the menu, *Games & RetroArch* settings, Brick lights, PSP with the new **PPSSPP (PSP)** app.
- **RPG Maker XP support for Windows-era games:** [mkxp-z](MKXP-Z) `2.4.2.22` adapts Ruby 1.8 scripts, emulates Win32 calls and runs older Pokémon Essentials games (tested: Pokémon Uranium on the Smart Pro, 45–49 FPS). **Experimental:** not every game runs, or runs well.
- **RPG Maker Game Catalog `1.3.3`** with an **RTP tab** (official 2000/2003/XP/VX/VX Ace runtimes in one step).
- **[OldBits Hub](OldBits-Hub)** in the App Store; stand-alone ports start without PortMaster.
- **15 new bootscreens** (21 in total), boot logo fixed on the Brick and Smart Pro, Wi-Fi reconnects on its own, firmware SSH can be turned off, App Store shows MB and percent.
- Full list: **[PATCHNOTES.md](https://github.com/hagvalfar/PortalOS/blob/main/docs/PATCHNOTES.md)**.

**v0.51.2:** **Trimui Brick (`TG3040`) Boot-UI Switch** (*Settings → Display → Boot Interface*: boot directly into **JukaHub** or **PortalOS XMB**, press `Select + Start` in JukaHub to return to XMB); plus **23 apps** in the App Store including **JukaHub `v1.0.0`** (native `1024×768` / `1280×720` alternative UI & Media Hub), **Flycast Standalone `v2.7.0`** (Dreamcast / NAOMI / Atomiswave, tuned for A133P/A523), and **DraStic `v1.0.0`** (NDS Optimized).

**v0.51.1:** **DAP Music Player** card layout & `X`/`Y` key-hint polish; rebuilt `TG3040` Brick SD image with pre-installed **PortMaster & RetroArch**; **PortalOS Sync `v1.1.0`** (RPG Maker Saves sync) and **RPG Maker Game Catalog `v1.2.0`** (32 verified 1-click direct downloads, live progress bar, `SELECT` Direct-DL filter).

**v0.51.0:** **Trimui Brick (`TG3040`)** 4:3 Brick Edition with classic retro library & pre-installed PortMaster; **DAP Music Player** upgrade (5-preset software EQ, seek ±10s, Repeat/Shuffle, Screen-Off Pocket Hold); **Retro-inspired Bootlogos** for all 3 devices; **PPSSPP performance upgrades** (GPU devfreq boost, Quality/Balanced/Max Speed presets, PPSSPP Profiles); **Standby Wi-Fi auto-reconnect**; plus **PortalOS Sync**, **mkxp-z 2.4.2**, **EasyRPG Player 0.8.1.1**, and the **RPG Maker Game Catalog** (65 curated XP/VX/Ace & RM2k/2k3 games) in the App Store!

![PortalOS Retro Bootlogos](https://raw.githubusercontent.com/hagvalfar/PortalOS/main/docs/img/retro-bootlogos.png)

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
| ![PortalRetro Recent](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-recent.png) | ![PortalRetro music player](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-player.png) | ![PortalRetro themes](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-themes.png) |

---

## Supported Hardware

- **Trimui Smart Pro S (`TG5050`):** Allwinner A523 (8× Cortex-A55) + ARM Mali-G57 MC1 (Vulkan & OpenGL ES), Wi-Fi 6, Bluetooth 5.4, active fan, L3/R3 & Home button.
- **Trimui Smart Pro (`TG5040`):** Allwinner A133P (4× Cortex-A53) + PowerVR GE8300 (Vulkan & OpenGL ES), 2.4 GHz Wi-Fi (XR829), Bluetooth, passive cooling.
- **Trimui Brick (`TG3040`):** Allwinner A133P (4× Cortex-A53) + PowerVR GE8300, 3.2" 1024×768 (4:3) IPS, F1/F2 key light, top and back LEDs.
- **Display (Smart Pro S / Smart Pro):** 4.96" IPS, 1280×720 (exact 16:9 PSP aspect ratio).
- **Memory:** 1 GB LPDDR4X + **512 MiB LZ4/ZSTD zRAM Swap** (PortalOS unloads itself when launching PPSSPP so games get maximum RAM).
- *Only flash the image made for your device.*

---

## Documentation Index

1. **[Installation & Flashing](Installation-and-Flashing)** — eMMC recovery (if your TSPS has no OS), flashing `.img.xz` with balenaEtcher, Setup Wizard, automatic SD resize, folder structure, and custom bootlogo.
2. **[Supported File Formats](Supported-File-Formats)** — Complete list of supported PSP ROM formats (`.iso`, `.cso`, `.chd`, `EBOOT.PBP`), media formats (Photo, Music, Video), themes, and apps.
3. **[Controls & Shortcuts](Controls-and-Usage)** — Shortcut overview for menus, music player and games, Trimui Smart Pro S button mapping (`A / B / X / Y` & PlayStation icons), XMB categories, VSH Menu, Standby/Power, volume, USB file transfer (MTP), date & time, Input Tester, Button Remapper, Media Players, Wi-Fi, Bluetooth, and OTA Updates.
4. **[Theme Creation Guide](Theme-Creation-Guide)** — Creating custom `.ptheme` packs (`theme.json`), wave colors, local testing, and publishing to the Theme Store.
5. **[App Store & App Packaging](App-Store-and-Packaging)** — Installing PortMaster, RetroArch, Moonlight, Grout, PICO-8, Cheat Downloader, FTP/SSH servers & more, plus packaging your own apps and `.pak.zip` bundles.
6. **[PortalOS Sync](PortalOS-Sync)** — Sync PSP saves, music, pictures, themes & ROMs between two PortalOS handhelds over Wi-Fi, USB-C (`HOST` ↔ `DC`), or a USB flash drive.
7. **[mkxp-z (RPG Maker XP/VX)](MKXP-Z)** *(experimental)* — Run RPG Maker XP, VX & VX Ace games natively with OpenGL ES 2.0, a Ruby 1.8 / Win32 compatibility layer, RTP support, and direct *Game*-tab integration.
   - **[PortalRetro](PortalRetro)** — The retro home screen: tabs, systems and folders, covers, themes, controls.
   - **[OldBits Hub](OldBits-Hub)** — Installing the OldBits Hub and its games.
   - **[RPG Maker Game Catalog](RPG-Maker-Catalog)** / **[EasyRPG](EasyRPG)** / **[DAP Music Player](DAP-Music-Player)**.
8. **[Building from Source](Building-from-Source)** — Ubuntu PC preview, Docker TG5050/TG5040 cross-compilation, building PPSSPP v2.0 (SDL3), building SD images, and troubleshooting with `portal.log`.
9. **[Roadmap](Roadmap)** — Milestones to `v1.0` for all three devices, plus PortalRetro and RPG Maker plans.
10. **[Credits & Sources](Credits-and-Sources)** — Upstream open-source repositories, credits, and AI-assisted development note.

---

> **Development Note:** PortalOS was developed collaboratively with AI assistance and tested directly on real Trimui Smart Pro S (`TG5050`), Smart Pro (`TG5040`) and Brick (`TG3040`) hardware. Contributions, bug reports, translations, and custom themes are welcome!
