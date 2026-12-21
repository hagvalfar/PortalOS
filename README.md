<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/img/logo-dark.png">
    <img src="docs/img/logo-light.png" alt="PortalOS" width="320">
  </picture>
</p>

<p align="center">
  <img src="docs/screenshots/retro-wide-games.png" alt="PortalRetro on the Smart Pro" width="400">
  <img src="docs/screenshots/game.png" alt="PortalOS XMB, Game category" width="400">
</p>

**PortalOS** is a lightweight, native C++20 / OpenGL ES system for the **Trimui Smart Pro S (`TG5050`)**, **Trimui Smart Pro (`TG5040`)** and **Trimui Brick (`TG3040`)**. It replaces the stock menu with **two home screens**: the PSP-style **XMB (XrossMediaBar)** and **PortalRetro**, a retro console launcher. It keeps Trimui's official Linux kernel and drivers and runs from the SD card.

🌐 **[Website](https://hagvalfar.github.io/PortalOS/)** · 📖 **[Wiki](https://github.com/hagvalfar/PortalOS/wiki)** · 🎮 **[Controls & Shortcuts](https://github.com/hagvalfar/PortalOS/wiki/Controls-and-Usage)** · 📦 **[Releases](https://github.com/hagvalfar/PortalOS/releases)** · 📝 **[Patch Notes](docs/PATCHNOTES.md)** · 🗺️ **[Roadmap](https://github.com/hagvalfar/PortalOS/wiki/Roadmap)**

<p align="center">
  <a href="https://ko-fi.com/A3T32CK6UE"><img src="https://ko-fi.com/img/githubbutton_sm.svg" alt="Support me on Ko-fi"></a>
</p>

> **New in `v1.0.0`:** First stable release across the Trimui lineup (`TG5050` with PPSSPP 2.0, `TG5040`, `TG3040`) — featuring PSP Saved Data Utility, DAP Sleep Timer & `.m3u` playlists, PortalRetro global game search & `★` Favorites tile, Quick Resume for PSP & RetroArch, per-game options, and 6 new retro systems (`NGP`, `NGPC`, `WS`, `LYNX`, `VB`, `MSX`).

---

## Two home screens

| | **PSP-style XMB** | **PortalRetro** 🆕 |
|---|---|---|
| Default on | Smart Pro S, Smart Pro | Brick |
| Optional on | — | Smart Pro S, Smart Pro |
| Layout | The PSP cross: Settings, Photo, Music, Video, Game, Store | Tabs: Recent, Games, Music, Pictures, Apps, System |
| Focus | PSP games with PPSSPP, media | 8-, 16- and 32-bit consoles with RetroArch, plus RPG Maker, Dreamcast, NDS, ports |
| Looks | 16 wave themes incl. the 12 PSP month colours, coldboot & gameboot | 15 themes (Pixel 16 with a pixel font, Green LCD, CRT Amber, Woodgrain …), own loading screen with a chiptune jingle |

Switch under **Display → Boot Interface**; the change applies at once.

---

## Screenshots

**PortalRetro** (games in the screenshots are made up)

| | | |
|---|---|---|
| ![Recent](docs/screenshots/retro-recent.png) | ![Games](docs/screenshots/retro-games.png) | ![Game list](docs/screenshots/retro-list.png) |
| Recent: last games with play time | Games: one tile per console (Pixel 16) | Game list with covers (Green LCD) |
| ![Loading screen](docs/screenshots/retro-gameboot.png) | ![Music player](docs/screenshots/retro-player.png) | ![Themes](docs/screenshots/retro-themes.png) |
| Own loading screen (Swirl Orange) | Retro music player (Arcade Neon) | 15 themes with live preview |
| ![Music](docs/screenshots/retro-music.png) | ![System](docs/screenshots/retro-system.png) | ![App Store](docs/screenshots/retro-store.png) |
| Music (Outrun) | System (Super Lilac) | App Store (CRT Amber) |

**XMB**

| | | |
|---|---|---|
| ![Settings](docs/screenshots/settings.png) | ![VSH quick menu](docs/screenshots/vsh.png) | ![Music](docs/screenshots/music.png) |
| Settings | VSH quick menu (MENU / SELECT) | Music |
| ![Theme Store](docs/screenshots/themestore.png) | ![Bootscreens](docs/screenshots/bootscreens.png) | ![December Crimson theme](docs/screenshots/theme-december.png) |
| Theme Store with the PSP month colours | 21 bootscreens | PSP December Crimson theme |
| ![App Store](docs/screenshots/appstore.png) | ![PortalOS Sync](docs/screenshots/portalsync-home.png) | ![Coldboot](docs/screenshots/coldboot.png) |
| App Store | PortalOS Sync | Coldboot |

---

## Target Hardware

| Device | Chip | Screen | Home screen |
|---|---|---|---|
| **Trimui Smart Pro S (`TG5050`)** | Allwinner A523 (8× Cortex-A55), Mali-G57, Wi-Fi 6, BT 5.4, fan | 4.96" 1280×720 | XMB (PortalRetro optional) |
| **Trimui Smart Pro (`TG5040`)** | Allwinner A133P (4× Cortex-A53), PowerVR GE8300 | 4.96" 1280×720 | XMB (PortalRetro optional) |
| **Trimui Brick (`TG3040`)** | Allwinner A133P (4× Cortex-A53), PowerVR GE8300 | 3.2" 1024×768 (4:3) | PortalRetro |

All three: 1 GB LPDDR4X plus 512 MiB zRAM swap. PortalOS steps aside completely while a game runs.

---

## Highlights

### PortalRetro (new in `v0.53.2`)
- **One tile per console** for 13 retro systems (Game Boy, GBC, GBA, NES, SNES, PlayStation, Mega Drive, Master System, Game Gear, Sega CD, Amiga, PC Engine, Arcade), plus *RPG Maker*, *Dreamcast*, *Nintendo DS*, *PSP* and *Ports*.
- **Covers for 12 consoles**, fetched in the background from the libretro-thumbnails archive (also for names without a region tag and for German, French, Spanish or Italian titles).
- **Frames for old consoles** (GB, GBC, GG, GBA, NES, SNES, Mega Drive, PC Engine; Master System on the Smart Pro): pixel-exact in a frame in the console's colours, on the Brick and the Smart Pro / Smart Pro S.
- **RetroArch hotkeys:** MENU opens the RetroArch menu, SELECT + START quits, SELECT + R1/L1 save/load state, SELECT + R2 fast forward, SELECT + L2 rewind.
- **Background music:** 100 tracks of its own in four styles (*16Bit Zen*, *Retro Games 16Bit*, *GB/GBC Retro*, *PSX Retro*) or all mixed, or [your own music](https://github.com/hagvalfar/PortalOS/wiki/PortalRetro-Background-Music) from the `BGM` folder; on/off, style, volume and next track.
- **Recent** carousel with play time, per-game favourites and statistics; **Music** and **Pictures** tabs with a retro music player (5 visualizers, EQ, key lock) and a zooming viewer.
- **15 themes** with live preview; every page, the setup, the quick menu, the RPG Maker Catalog, PortalOS Sync and PortMaster follow the theme.
- **Brick:** boots in about 12 s (was 24 s), no speaker pop, about 12 FPS in the idle menu, *Games & RetroArch* settings without touching `retroarch.cfg`, F1/F2 and LED lights, PSP with the *PPSSPP (PSP)* app.

### RPG Maker, natively
- **[mkxp-z](https://github.com/hagvalfar/PortalOS/wiki/MKXP-Z) `2.4.2.22`** for RPG Maker XP, VX and VX Ace, with a compatibility layer for games written for Windows and Ruby 1.8: byte regexes, `Thread.critical`, `Win32API` / `GetAsyncKeyState` from the gamepad (START menu, SELECT F5), RGSS Linker and FmodEx fallbacks, case-insensitive file names, the 512×384 screen, name entry, speech bubbles and GPU map view of older Pokémon Essentials games. Tested: Pokémon Uranium on the Smart Pro at 45–49 FPS.
- ⚠️ **mkxp-z is experimental: not every game runs, and some run slowly or with glitches.**
- **[EasyRPG Player](https://github.com/hagvalfar/PortalOS/wiki/EasyRPG)** for RPG Maker 2000/2003.
- **[RPG Maker Game Catalog](https://github.com/hagvalfar/PortalOS/wiki/RPG-Maker-Catalog)**: 65 games, 32 direct downloads, and an **RTP tab** for the official runtimes.

### PSP-style XMB
- Smooth icons, [M PLUS 1p](https://github.com/coz-m/MPLUS_FONTS) typography, procedural GLSL waves, XMB sounds, coldboot and gameboot, **21 bootscreens**.
- PSP library from `/ISO` (`.iso`, `.cso`, `.chd`) and `/PSP/GAME`, with `PARAM.SFO`, `ICON0.PNG` and `PIC1.PNG` read straight from the images; background cover scraper.
- **PPSSPP 2.0** (cross-compiled, SDL3, Mali-G57 / PowerVR), presets, GPU boost, game profiles; MENU opens PPSSPP's pause menu, holding it saves a state and returns.
- **VSH quick menu** (MENU / SELECT) with CPU profile, fan, PPSSPP backend & resolution, USB file transfer, restart and power off.

### App Store with 25 apps
- **[PortalOS Sync](https://github.com/hagvalfar/PortalOS/wiki/PortalOS-Sync):** saves (PSP and RPG Maker), music, pictures, themes and ROMs between two PortalOS handhelds over Wi-Fi (auto-discovery) or USB-C, or from a USB drive.
- **[OldBits Hub](https://github.com/hagvalfar/PortalOS/wiki/OldBits-Hub):** installs the official hub from oldbits.net (SHA-256 checked) for its native ports and recompilations.
- **PortMaster**, **RetroArch**, **Flycast** (Dreamcast / NAOMI / Atomiswave), **DraStic** (NDS), **PPSSPP for the Brick**, **JukaHub**, Moonlight, PICO-8, itch.io, Grout (RomM), Cheat Downloader, Audiobookshelf, Pocket Controller, and services: SSH, FTP, Web Terminal, Syncthing, two file servers.
- Own package format with checksums, updates, autostart and per-app logs. Developers: [docs/APP_FORMAT.md](docs/APP_FORMAT.md) and [PortalOS-Apps](https://github.com/hagvalfar/PortalOS-Apps).

### Everyday system
- **Standby** on a short power press (Wi-Fi reconnects on wake), clean shutdown on a 2.5 s hold, volume (20 steps) and **START + Vol** brightness everywhere.
- **USB file transfer (MTP)** while PortalOS keeps running ([uMTP-Responder](https://github.com/viveris/uMTP-Responder), GPL-3.0).
- **Wi-Fi updates** with SHA-256 check and full rollback; device-checked OTA packages.
- Wi-Fi with on-screen keyboard and automatic reconnect, Bluetooth, NTP clock with time zones, storage overview, SD auto-resize, own power-on logo, firmware SSH switch, **8 languages**, input tester and key mapper.

---

## Shortcuts at a glance

| Keys | Action |
|---|---|
| **Power** / hold 2.5 s | Standby / clean shutdown |
| **Vol + / −** · **START + Vol + / −** | Volume · brightness |
| **L1 / R1** | XMB category / PortalRetro tab; in the music player: track |
| **MENU** (or **SELECT** in the XMB) | Quick menu |
| **MENU** in PPSSPP / hold 1.5 s | Pause menu / save state and quit |
| **MENU** in ports, RPG Maker, OldBits | End the game |
| **SELECT** in the music player | Key lock with the screen off |

All shortcuts: **[Controls & Shortcuts](https://github.com/hagvalfar/PortalOS/wiki/Controls-and-Usage)**.

---

## Installing

Download the image for your device from [GitHub Releases](https://github.com/hagvalfar/PortalOS/releases):

| Device | SD image (`v1.0.0`) |
|---|---|
| Trimui Brick (`TG3040`) | `PortalOS-v1.0.0-TG3040-Brick-SD.img.xz` |
| Trimui Smart Pro (`TG5040`) | `PortalOS-v1.0.0-TG5040-PPSSPP-2.0.img.xz` |
| Trimui Smart Pro S (`TG5050`) | `PortalOS-v1.0.0-TG5050-SD.img.xz` |

Already on PortalOS? **Settings → System Update** installs `PortalOS-TG{3040,5040,5050}-OTA.tar.gz` without touching your ROMs, saves or settings.

Flash the `.img.xz` file with **balenaEtcher** or Raspberry Pi Imager (no unpacking needed). On first boot the setup wizard asks for language, Wi-Fi, time and theme, then expands the card to its full size. Guide: [Installation & Flashing](https://github.com/hagvalfar/PortalOS/wiki/Installation-and-Flashing).

### Quick start (Ubuntu PC preview)

```bash
./scripts/setup-dev-ubuntu.sh
./scripts/build-pc.sh
# PortalRetro in the PC preview, at the Brick's size:
PORTAL_PREVIEW_RETRO=1 PORTAL_WINDOW=1024x768 ./scripts/build-pc.sh
```

### Building SD images from source

See [Building from Source](https://github.com/hagvalfar/PortalOS/wiki/Building-from-Source) and [docs/TSPS_SETUP.md](docs/TSPS_SETUP.md).

---

## Roadmap

**`v1.0` goal: a reliable everyday system on all three Trimui handhelds, in both home screens.** Full plan: [Roadmap in the Wiki](https://github.com/hagvalfar/PortalOS/wiki/Roadmap).

- **`v1.0.0`:** stable Trimui release (`TG5050` PPSSPP 2.0-only, `TG5040`, `TG3040`) — PSP Saved Data Utility, DAP Sleep Timer & `.m3u` playlists, PortalRetro global game search, `★` Favorites tile, per-game options, Quick Resume, and 6 new retro systems.
- **`v0.53.3`:** background music in four styles and your own music, reorganized System tab, no speaker pops, Wi-Fi reconnect on the Smart Pro S.
- **`v0.53.2`:** PortalRetro (frames for old consoles, RetroArch hotkeys, background music, multilingual covers), Brick boot speed, covers for 12 consoles, RPG Maker XP compatibility layer (experimental), RTP tab, OldBits Hub, 15 new bootscreens.
- **Next:** quick resume and per-game options in PortalRetro, more retro systems, an mkxp-z compatibility list, MIDI music for RPG Maker, DAP playlists and sleep timer.
- **`v0.7`–`v0.9`:** PSP saved data utility, public beta on all three devices.

---

## Development Note (AI-Assisted Project)

For full transparency: **PortalOS was developed collaboratively with AI** — covering architecture, C++20/OpenGL ES implementation, TG5050 cross-compilation, packaging, and documentation — and tested iteratively on real Trimui Smart Pro S, Smart Pro and Brick hardware. Bug reports, custom themes, translations, and pull requests from the community are very welcome!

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
  - [libretro-thumbnails](https://github.com/libretro-thumbnails) — Automatic background boxart scraper for PSP and 12 retro consoles
  - [libretro/RetroArch](https://github.com/libretro/RetroArch) and its cores — retro systems started from PortalRetro
  - [mkxp-z/mkxp-z](https://github.com/mkxp-z/mkxp-z) (GPL-2.0+) and [EasyRPG/Player](https://github.com/EasyRPG/Player) (GPL-3.0) — RPG Maker players in the App Store
  - [ya-mouse/fatresize](https://github.com/ya-mouse/fatresize) — Automatic post-setup FAT32 SD card partition expansion
- **Apps in the PortalOS catalog** ([hagvalfar/PortalOS-Apps](https://github.com/hagvalfar/PortalOS-Apps), each package carries its licenses):
  - [sigoden/dufs](https://github.com/sigoden/dufs), [filebrowser/filebrowser](https://github.com/filebrowser/filebrowser), [syncthing/syncthing](https://github.com/syncthing/syncthing), [fclairamb/ftpserver](https://github.com/fclairamb/ftpserver), [tsl0922/ttyd](https://github.com/tsl0922/ttyd) and [Dropbear](https://matt.ucc.asn.au/dropbear/dropbear.html) (build from [josegonzalez/minui-dropbear-server-pak](https://github.com/josegonzalez/minui-dropbear-server-pak)) — the services
  - [rommapp/grout](https://github.com/rommapp/grout) (RomM client), [carroarmato0/NextUI-Itchio-Pak](https://github.com/carroarmato0/NextUI-Itchio-Pak) (itch.io) and [ExpandedPlum/ABS-NextUi](https://github.com/ExpandedPlum/ABS-NextUi) (Audiobookshelf, downloaded from its author on first start)
  - [josegonzalez](https://github.com/josegonzalez)'s MinUI paks and the [NextUI Pak Store](https://nextui.loveretro.games/pak-store/) — the apps of the first App Store and the inspiration for it
  - [fnune/pocket-controller](https://github.com/fnune/pocket-controller) (Pocket Controller, AGPL-3.0), Moonlight (launcher for the client in the TrimUI firmware, idea from [josegonzalez/trimui-brick-moonlight-pak](https://github.com/josegonzalez/trimui-brick-moonlight-pak)), PICO-8 launcher with settings from [josegonzalez/minui-pico-8-pak](https://github.com/josegonzalez/minui-pico-8-pak)
  - [PortsMaster/PortMaster-GUI](https://github.com/PortsMaster/PortMaster-GUI) (PortMaster, TrimUI edition, MIT; ports keep their own licenses)
  - [Another Cheat Downloader](https://github.com/ExpandedPlum/another-nextui-cheat-downloader)
  - [OldBits Hub](https://oldbits.net) — proprietary, downloaded from its author by the installer app; not included in PortalOS

---

## License

PortalOS is free and open source under the [MIT License](LICENSE): use, change and share it as you like, also commercially; keep the copyright notice. Bundled third-party parts keep their own licenses: uMTP-Responder (GPL-3.0, `PortalOS/licenses/`), the M PLUS 1p font (SIL OFL 1.1), PPSSPP (GPL-2.0+) and the TrimUI stock components.

PortalOS is not affiliated with or endorsed by Sony Interactive Entertainment, Trimui, Nintendo or any other console maker. The games shown in the PortalRetro screenshots are made up.
