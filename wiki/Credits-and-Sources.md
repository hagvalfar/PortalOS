# Credits, Sources & Development Note

## AI-Assisted Development Note

For full transparency: **PortalOS was developed collaboratively with AI** — covering the C++20/OpenGL ES XMB architecture, hardware integration, TG5050 cross-compilation (including PPSSPP 2.0 + static SDL3), SD image packaging, and documentation — and tested iteratively on real **Trimui Smart Pro S (`TG5050`)** hardware.

---

## Upstream Projects & Sources

PortalOS builds on top of, integrates, or takes inspiration from the following open-source projects and repositories:

### UI Design, Icons & CFW Inspiration
- **[anthonycaccese/xmb-menu-es-de](https://github.com/anthonycaccese/xmb-menu-es-de)** — XMB layout proportions, menu look, status bar iconography, and classic/emerald/sunset/duotone color themes
- **[M PLUS 1p](https://github.com/coz-m/MPLUS_FONTS)** — UI typeface (Medium & Bold), © The M+ Project Authors, SIL Open Font License 1.1 (`assets/fonts/OFL.txt`)
- **[PSP-Archive/ARK-4](https://github.com/PSP-Archive/ARK-4)** — Inspiration for the CFW-style VSH Menu layout and controls

### Trimui Smart Pro S (`TG5050`) Base OS & Toolchain
- **[trimui/firmware_smartpro_s](https://github.com/trimui/firmware_smartpro_s)** — Official `TG5050` firmware & SD recovery image
- **[trimui/assets_smartpro_s](https://github.com/trimui/assets_smartpro_s)** — Official `TG5050` SD base assets & stock PPSSPP 1.19.3
- **[LoveRetro/tg5050-toolchain](https://github.com/LoveRetro/tg5050-toolchain)** — Docker `aarch64` cross-compilation toolchain (`ghcr.io/loveretro/tg5050-toolchain`)

### Emulation, Graphics & System Utilities
- **[hrydgard/ppsspp](https://github.com/hrydgard/ppsspp)** — PPSSPP emulator (cross-compiled `v2.0` for the PPSSPP 2.0 edition)
- **[libsdl-org/SDL](https://github.com/libsdl-org/SDL)** & **[libsdl-org/SDL_ttf](https://github.com/libsdl-org/SDL_ttf)** — SDL2 (PortalOS XMB) and static SDL3 / SDL3_ttf (PPSSPP 2.0)
- **[libretro-thumbnails/Sony_-_PlayStation_Portable](https://github.com/libretro-thumbnails/Sony_-_PlayStation_Portable)** — Automatic background PSP cover art scraping
- **[ya-mouse/fatresize](https://github.com/ya-mouse/fatresize)** — Static `aarch64` FAT32 partition expansion after first-run setup
- **[curl CA extract](https://curl.se/docs/caextract.html)** — Mozilla CA certificate bundle (`PortalOS/certs/cacert.pem`, MPL-2.0) for HTTPS; the stock firmware ships no CA certificates. Refreshed with `scripts/update-cacert.sh`
- **[viveris/uMTP-Responder](https://github.com/viveris/uMTP-Responder)** — `umtprd`, the MTP responder behind USB file transfer. GPL-3.0; shipped unmodified as a separate program (`PortalOS/bin/umtprd`), built by `scripts/build-umtprd.sh`; license text and source revision in `PortalOS/licenses/`

### App Store Catalog (apps packaged for PortalOS)
- **[NextUI Pak Store](https://nextui.loveretro.games/pak-store/)** — Inspiration for the first App Store
- **[PortsMaster/PortMaster-GUI](https://github.com/PortsMaster/PortMaster-GUI)** — PortMaster for Trimui (MIT), bundled in its TrimUI edition; the PortalOS theme for PortMaster is built from its default theme
- **[mkxp-z/mkxp-z](https://github.com/mkxp-z/mkxp-z)** — Native OpenGL ES 2.0 RPG Maker XP / VX / VX Ace runtime (GPL-2.0-or-later), cross-compiled for `aarch64` with Ruby 3.1 & OpenAL-Soft 1.23.1 for the PortalOS App Store
- **[python/cpython](https://github.com/python/cpython)** & **[libexpat](https://github.com/libexpat/libexpat)** — the `xml` package and `pyexpat` (CPython 3.10.4, PSF license; expat, MIT) that the PortMaster app adds to the stock Python
- **[josegonzalez](https://github.com/josegonzalez)** — MinUI / Trimui Paks:
  - [minui-ftpserver-pak](https://github.com/josegonzalez/minui-ftpserver-pak) (FTP Server)
  - [trimui-brick-moonlight-pak](https://github.com/josegonzalez/trimui-brick-moonlight-pak) (Moonlight)
  - [minui-pico-8-pak](https://github.com/josegonzalez/minui-pico-8-pak) (PICO-8)
  - [minui-filebrowser-pak](https://github.com/josegonzalez/minui-filebrowser-pak) (HTTP Filebrowser)
  - [minui-dufs-server-pak](https://github.com/josegonzalez/minui-dufs-server-pak) (HTTP Server)
  - [minui-syncthing-pak](https://github.com/josegonzalez/minui-syncthing-pak) (Syncthing)
  - [minui-dropbear-server-pak](https://github.com/josegonzalez/minui-dropbear-server-pak) (SSH Server)
- **[ExpandedPlum](https://github.com/ExpandedPlum)**:
  - [another-nextui-cheat-downloader](https://github.com/ExpandedPlum/another-nextui-cheat-downloader) (Cheat Downloader)
  - [ABS-NextUi](https://github.com/ExpandedPlum/ABS-NextUi) (Audiobookshelf Player)
- **[rommapp/grout](https://github.com/rommapp/grout)** — Grout (RomM client)
- **[carroarmato0/NextUI-Itchio-Pak](https://github.com/carroarmato0/NextUI-Itchio-Pak)** — itch.io client
- **[fnune/pocket-controller](https://github.com/fnune/pocket-controller)** — Pocket Controller
