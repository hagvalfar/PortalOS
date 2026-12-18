# PortalRetro

**PortalRetro** is the second home screen of PortalOS (new in `v0.53.2`). It is a light, tabbed launcher in the style of classic consoles. It is the default on the **Trimui Brick (`TG3040`)** and an optional interface on the **Trimui Smart Pro (`TG5040`)** and **Smart Pro S (`TG5050`)**, where the PSP-style XMB stays the default.

| Brick (1024×768) | Smart Pro (1280×720) |
|---|---|
| ![PortalRetro Games tab on the Brick](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-games.png) | ![PortalRetro Games tab on the Smart Pro](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-wide-games.png) |

*The games in these screenshots are made up.*

---

## 1. Switching between XMB and PortalRetro

| Device | Where | Default |
|---|---|---|
| Trimui Brick (`TG3040`) | **System → Interface & Music → Boot Interface** | PortalRetro |
| Trimui Smart Pro / Smart Pro S | **Settings → Display → Boot Interface** (first row) | XMB |

The change applies at once. On the Brick, **JukaHub** can also be the start screen once it is installed from the App Store; its *PortalOS* entry returns to PortalRetro, and PortalOS apps appear in JukaHub's Apps screen.

---

## 2. Tabs

| Tab | What it shows |
|---|---|
| **Recent** | A cover carousel of the games you played last, with play time and the day you last played. |
| **Games** | One tile per console that has games on the card, with its game count. Then the console's game list with the cover of the selected game. Extra tiles: *RPG Maker* (mkxp-z and EasyRPG games), *Dreamcast* (Flycast), *Nintendo DS* (DraStic), *PSP* (with PPSSPP) and *Ports* (PortMaster, OldBits and other scripts in `/Data/ports`). |
| **Music** | Your songs with search (on-screen keyboard), sorting and delete; opens the retro music player. |
| **Pictures** | A thumbnail grid of `/Pictures`; the viewer zooms and pans. |
| **Apps** | App Store, installed apps and services with their state, input tester and key mapper. The big-icon carousel is still available under *Interface & Music → Apps Tab*. |
| **System** | Twelve tiles, two per row: Wi-Fi · Bluetooth, Themes · Interface & Music, Controls · Lights, Games & RetroArch · Performance, System Update · Storage, System · Power. |

| | | |
|---|---|---|
| ![Recent](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-recent.png) | ![Game list](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-list.png) | ![Music](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-music.png) |
| Recent | Game list (Green LCD) | Music (Outrun) |
| ![Player](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-player.png) | ![Pictures](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-photos.png) | ![Apps](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-apps.png) |
| Music player (Arcade Neon) | Pictures (Woodgrain) | Apps |
| ![System](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-system.png) | ![Themes](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-themes.png) | ![Quick menu](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-vsh.png) |
| System (Super Lilac) | Theme picker (Pixel 16) | Quick menu |

---

## 3. Controls

| Button | Action |
|---|---|
| **L1 / R1** | Previous / next tab |
| **D-pad** | Move; in long lists **Left / Right** jump a page |
| **A** | Open / start (Confirm and Back can be swapped under Controls) |
| **B** | Back |
| **X** | Options: app menu (update, autostart, uninstall), delete a song, reload a cover |
| **Y** | Sort the music list |
| **MENU** | Quick menu: CPU profile, USB file transfer, restart, power off |

**Music player:** **L1 / R1** previous / next track, **Left / Right** seek ±10 s, **X** repeat / shuffle, **Y** EQ preset, **Up / Down** change the visualizer (LED spectrum, mirror, oscilloscope, pulse, pixel rain), **SELECT** key lock with the screen off.

**Picture viewer:** **L1 / R1** zoom, **D-pad** pan.

For the keys that work everywhere (power, volume, brightness) and inside games, see **[Controls & Shortcuts](Controls-and-Usage)**.

---

## 4. Retro systems and folders

PortalRetro starts these systems straight into RetroArch with the listed core. Put games into one of the folders; a tile appears as soon as it holds a game.

| Tile | Folder(s) on the SD card | Formats | RetroArch core |
|---|---|---|---|
| Game Boy | `/Roms/GB` | `.gb .zip .7z` | Gambatte |
| Game Boy Color | `/Roms/GBC` | `.gbc .zip .7z` | Gambatte |
| Game Boy Advance | `/Roms/GBA` | `.gba .zip .7z` | mGBA |
| NES / Famicom | `/Roms/FC`, `/Roms/NES` | `.nes .fds .zip .7z` | FCEUmm |
| Super Nintendo | `/Roms/SFC`, `/Roms/SNES` | `.sfc .smc .zip .7z` | Snes9x |
| PlayStation | `/Roms/PS`, `/Roms/PSX` | `.chd .pbp .cue .m3u .iso` | PCSX ReARMed |
| Sega Mega Drive | `/Roms/MD`, `/Roms/GENESIS` | `.md .gen .smd .bin .zip .7z` | Genesis Plus GX |
| Sega Master System | `/Roms/MS`, `/Roms/SMS` | `.sms .zip .7z` | Genesis Plus GX |
| Sega Game Gear | `/Roms/GG` | `.gg .zip .7z` | Genesis Plus GX |
| Sega CD | `/Roms/SEGACD`, `/Roms/MDCD` | `.chd .cue .iso .m3u` | Genesis Plus GX |
| Commodore Amiga | `/Roms/AMIGA` | `.adf .lha .hdf .ipf .m3u .zip` | PUAE |
| PC Engine | `/Roms/PCE` | `.pce .chd .cue .zip` | Mednafen PCE Fast |
| Arcade / Neo Geo | `/Roms/FBNEO`, `/Roms/NEOGEO`, `/Roms/ARCADE` | `.zip .7z` | FinalBurn Neo |

BIOS files go where RetroArch expects them (`/Bios`). PortalOS ships no games and no BIOS files.

**PSP on the Brick:** install **PPSSPP (PSP)** (`ppsspp-powervr`, Brick only) from the App Store; PortalRetro then lists `/Roms/PSP`. On the Smart Pro, PSP games work as on the XMB.

---

## 5. Covers

Missing box art is fetched in the background (needs Wi-Fi; switch: *Auto Boxart Scraper*) from the [libretro-thumbnails](https://github.com/libretro-thumbnails) archive on GitHub, for Game Boy, Game Boy Color, Game Boy Advance, NES, SNES, PlayStation, Mega Drive, Master System, Game Gear, Mega-CD, Amiga and PC Engine. Covers are saved to `/Imgs/<console>/`. The scraper loads the archive's full list of names once per console (cached for 14 days) and picks the closest one, in any language: *Pokemon Blaue Edition* finds *Pokemon - Blaue Edition (Germany)*, *Pokemon - Version Bleue (France)* its French cover. Accents, region tags (also GoodTools codes like `(G)`), and the words for "Edition"/"Version" are taken into account; Game Boy and Game Boy Color games are looked up in both archives. Arcade games have no covers. **X → Reload Cover** on a game looks it up again.

You can also copy your own covers into `/Imgs/<console>/<rom name without extension>.png`.

---

## 6. Starting a game

Starting a game shows PortalRetro's own loading screen in the colours of your theme: cover, title, console and a block progress bar, with a short chiptune jingle. (The XMB keeps its PSP-style gameboot.) Play time, last-played day and favourites are stored per game in `PortalOS/game_stats.tsv`.

![PortalRetro loading screen](https://hagvalfar.github.io/PortalOS/img/screenshots/retro-gameboot.png)

---

## 7. Themes

**System → Themes** lists 15 themes with a live preview. Every page (App Store, Wi-Fi with its on-screen keyboard, Bluetooth, storage, update, key mapper, setup, quick menu, toasts and volume bars) follows the theme. The RPG Maker Game Catalog, PortalOS Sync and PortMaster also switch to the PortalRetro colours.

| Theme | Look |
|---|---|
| Portal | Dark blue-black with the PortalOS colour stripe (default) |
| Pixel 16 | 16-colour pixel palette **with a pixel font** |
| Green LCD | Classic green handheld screen |
| Pocket Grey | Grey handheld with burgundy and blue |
| Red & Cream | Cream console with red and gold |
| Super Lilac | Purple with the four coloured face buttons |
| Mega Black | Black with red and gold |
| Grey Disc | Grey disc console with green, red, blue and pink |
| Swirl Orange | Dark blue with orange |
| Red Vision | Red on black |
| Arcade Neon | Neon magenta, cyan and yellow |
| Outrun | 80s sunset purple and pink |
| CRT Amber | Amber monitor |
| CRT Phosphor | Green phosphor monitor |
| Woodgrain | Brown wood with orange |

---

## 8. Settings that only PortalRetro has

- **Games & RetroArch:** *Frames for old consoles*, *Picture size* (original aspect, pixel-perfect, fill the screen), *Picture filter* (sharp / smooth), *SELECT hotkeys*, *Rewind*, *Resume where you left off* (auto save state), *Show FPS* and the *Auto Boxart Scraper*. These apply to every RetroArch game; `retroarch.cfg` stays untouched.
- **Performance:** on the Brick *CPU for games* (Power saving, Auto by system, Performance, Maximum); on the Smart Pro / Smart Pro S the CPU profile, fan and PPSSPP options.
- **Interface & Music:** boot interface, background music (on/off, style, volume, next track), Apps tab view, battery percentage and bootscreen. Clock, time zone and time sync are under *System*.
- **Power:** *Restart System* and *Shut Down* on one page.
- **Background music** (*Interface & Music*): 100 of PortalOS's own tracks in four styles (*16Bit Zen*, *Retro Games 16Bit*, *GB/GBC Retro*, *PSX Retro*), all of them mixed, or your own music from the `BGM` folder on the SD card. See **[PortalRetro Background Music](PortalRetro-Background-Music)** for the styles and the file requirements for your own music.
- **Lights:** the Brick's F1/F2 key light, top and back LEDs: mode, colour and brightness. Standby turns them all off.
- **Status bar:** Wi-Fi signal bars (crossed out when offline), Bluetooth (accent colour while a device is connected), battery, clock.

PortalRetro draws about 12 instead of 60 frames per second after two seconds without input, so the Brick stays cool; the next button press is drawn at full rate again.

---

## 9. In games

| Keys | Action in RetroArch games (Brick) |
|---|---|
| **MENU** | Open / close the RetroArch menu (save states, options, *Close Content* to return) |
| **SELECT + START** | Quit the game and return to PortalRetro |
| **SELECT + R1** / **SELECT + L1** | Save state / load state |
| **SELECT + Right** / **SELECT + Left** | Next / previous save slot |
| **SELECT + R2** | Fast forward on / off |
| **SELECT + L2** (hold) | Rewind (switch *Rewind* on first) |

The SELECT combos can be switched off under *Games & RetroArch → SELECT hotkeys*.

PortalOS adds these settings for each start only (`--appendconfig`); `retroarch.cfg` itself stays untouched. Power, volume and brightness keys work in games too.

### Frames for the old consoles

With *Games & RetroArch → Frames for old consoles* (on by default), Game Boy, Game Boy Color, Game Gear, Game Boy Advance, NES, SNES, Mega Drive and PC Engine games are shown pixel-exact in a PortalOS frame in the console's colours. RetroArch then shows the game at a whole-number scale with square pixels, centred in the frame; this replaces *Picture size* for these systems. The frames are PortalOS's own designs (`assets/retro_frames/`, drawn by `scripts/gen-retro-frames.sh`).

| System | Brick (1024×768) | Smart Pro / Smart Pro S (1280×720) |
|---|---|---|
| GB, GBC, GG | 800×720 (5×) | 800×720 (5×) |
| GBA | 960×640 (4×) | 960×640 (4×) |
| NES, PC Engine | 768×720 (3×) | 768×720 (3×) |
| SNES | 768×672 (3×) | 768×672 (3×) |
| Mega Drive | 960×672 (3×) | 960×672 (3×) |
| Master System | — (no room for a frame) | 768×576 (3×) |
