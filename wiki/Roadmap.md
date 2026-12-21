# PortalOS Roadmap

PortalOS focuses on **Trimui handhelds**: the **Trimui Smart Pro S (`TG5050`)**, the **Trimui Smart Pro (`TG5040`)**, and the **Trimui Brick (`TG3040`)**. Since `v0.53.2` PortalOS has two home screens: the PSP-style **XMB** and the retro launcher **[PortalRetro](PortalRetro)**. Ports to other devices are optional ideas for after `v1.0` (see the end of this page).

Community feedback, bug reports, translations and pull requests are always welcome!

---

## The `v1.0` goal

**`v1.0` = PortalOS is a reliable everyday system across the Trimui lineup.** Concretely:

1. **Three Trimui devices:** `TG5050`, `TG5040`, and `TG3040` (Brick Edition) are fully supported, each with its own SD images and OTA packages. An OTA package for one device is strictly refused by the others.
2. **All hardware verified** on every device: audio including headphone switching, volume and brightness keys, standby and wake with Wi-Fi reconnect, MTP, clock sync, SD resize, OTA.
3. **Safe updates:** every release is built and tested automatically from its tag. An update can be rolled back completely if it fails.
4. **Everyday comfort & media features:** recently played, favorites, playtime, auto-sleep, brightness hotkeys, compressed `.cso` metadata, and a strong built-in Music Player (DAP mode), in both home screens.
5. **Community-ready translations:** UI texts live in per-language files that can be translated without touching C++.
6. **Complete documentation:** installation, updating, themes, apps, building — all up to date.

---

## Released: `v0.53.3` — music styles and fixes

- ✅ **Background music in four styles** (100 own tracks: *16Bit Zen*, *Retro Games 16Bit*, *GB/GBC Retro*, *PSX Retro*), all mixed, or **your own music** from `BGM` on the SD card ([details](PortalRetro-Background-Music)).
- ✅ **PortalRetro System tab** sorted by topic, new *Games & RetroArch* and *Power* pages.
- ✅ **No speaker pops** at boot (Smart Pro S) and after standby (all devices), confirmed on the Brick and Smart Pro S; **Wi-Fi reconnect on the Smart Pro S**.

## Released: `v0.53.2` — PortalRetro

### PortalRetro, the second home screen
- ✅ **Tabs** *Recent, Games, Music, Pictures, Apps, System*; one tile per console, game lists with covers, extra tiles for RPG Maker, Dreamcast, Nintendo DS, PSP and Ports.
- ✅ **Default on the Brick** (native 1024×768), **optional on the Smart Pro / Smart Pro S** (full 16:9 width, *Settings → Display → Boot Interface*).
- ✅ **Covers for 12 consoles** from the libretro-thumbnails archive on GitHub (also for names without a region tag); PSP covers moved there too.
- ✅ **Own loading screen and chiptune jingle** instead of the PSP gameboot.
- ✅ **Retro music player** (5 visualizers, EQ, key lock) and **picture viewer** with zoom.
- ✅ **15 themes** with live preview; every sub-page, the setup and the quick menu follow the theme; the RPG Maker Catalog, PortalOS Sync and PortMaster switch to the PortalRetro look.
- ✅ **Per-game statistics** for retro games (favourite, play time, last played).
- ✅ **Frames for old consoles** at 1024×768 (Brick) and 1280×720 (Smart Pro / Smart Pro S), integer scaling, square pixels.
- ✅ **RetroArch hotkeys** (MENU = RetroArch menu, SELECT combos for quit, save/load state, slots, fast forward, rewind).
- ✅ **Multilingual cover scraper**: full name lists of the archive, German/French/Spanish/Italian/Polish titles, GoodTools region codes.
- ✅ **Background music**: 20 own 16-bit style tracks in random order, on/off, volume, next track (four styles since `v0.53.3`).
- ✅ **Smart Pro / Smart Pro S start retro games through RetroArch** in PortalRetro mode, like the Brick.

### Brick (`TG3040`)
- ✅ Boots about **twice as fast** (first frame after about 12 s instead of 24 s), no speaker pop, about 12 FPS in the idle menu so it stays cool.
- ✅ **Games & RetroArch** settings (CPU for games, show FPS, picture size, filter, rewind, auto resume) without touching `retroarch.cfg`.
- ✅ **Brick lights** (F1/F2 key light, top and back LEDs), **PPSSPP (PSP)** as a Brick-only Store app, launch freeze fixed, boot logo fixed.

### RPG Maker
- ✅ **mkxp-z `2.4.2.22`** *(experimental)*: Ruby 1.8 / Win32 compatibility layer (byte regexes, `Thread.critical`, `GetAsyncKeyState` from the gamepad, RGSS Linker / FmodEx fallback, case-insensitive file names with a per-folder cache), older Pokémon Essentials games (512×384, name entry, speech bubbles, GPU map view), performance governor while playing, no vsync wait, memory use in the log. **Pokémon Uranium is playable on the Smart Pro** (45–49 FPS on the map, about 107 MB RAM).
- ✅ **RPG Maker Game Catalog `1.3.3`** with an **RTP tab** for 2000, 2003, XP, VX and VX Ace.

### Everything else
- ✅ **OldBits Hub** in the App Store (25 apps in total); stand-alone ports start without PortMaster.
- ✅ **15 new bootscreens** (21 in total).
- ✅ Wi-Fi reconnects without asking for the password again (verified on the Smart Pro); a check every 30 s.
- ✅ Firmware SSH server can be turned off; App Store shows MB and percent; apps can be limited to devices.
- ✅ Website, README and wiki rewritten for both home screens, with a full shortcut overview.

### Still open
- 🚧 **Device tests** on the Smart Pro (`TG5040`): PortalRetro, background music styles, the new System tab.
- 🚧 **RTP 2000/2003/VX/VX Ace** from the catalog on the device; **Ao Oni** with the XP RTP installed.

---

## Done (`v0.2.1` → `v0.51.3`)

### Core OS & Hardware (`TG5050`, `TG5040` & `TG3040`)
- ✅ **Trimui Brick (`TG3040`) Brick Edition** (`v0.51.0`–`v0.51.2`): 4:3 (`1024×768`) viewport, classic multi-system retro library (`GB`, `GBC`, `GBA`, `NES`, `SNES`, `PSX`, `MD`, `MS`, `GG`, `SEGACD`, `AMIGA`, `PCE`, `ARCADE`) via RetroArch (`launch_retro.sh`), pre-installed **PortMaster & RetroArch**, optional **JukaHub Boot-UI Switch** (*Settings → Display → Boot Interface*), optional PPSSPP, and dedicated `TG3040` SD image & BusyBox-verified OTA.
- ✅ **Trimui Smart Pro S (`TG5050`) & Trimui Smart Pro (`TG5040`) support** (`v0.50.0`): dedicated build targets, SD images, OTA packages, A133P / PowerVR GE8300 support, fanless VSH/Settings on `TG5040`/`TG3040`, and tuned PPSSPP defaults.
- ✅ **Two PSP editions:** stock PPSSPP 1.19.3 (SDL2) and cross-compiled PPSSPP 2.0 (static SDL3, Mali-G57 KMSDRM / PowerVR).
- ✅ **PPSSPP Performance Tuning** (`v0.51.0`): GPU devfreq boost, **Quality / Balanced / Max Speed** presets in VSH & Settings, and **PPSSPP Game Profiles** in the App Store.
- ✅ **Retro-inspired Bootlogos** (`v0.51.0`): redesigned 24-bit BMP bootlogos for `TG3040` (4:3 Brick Edition), `TG5040` (16:9), and `TG5050` (16:9) with CRT scanlines, classic retro color stripes, and automatic stock backup.
- ✅ **SD card auto-resize**, including 256 GB cards, with a themed PortalOS resize UI.
- ✅ **Audio, volume keys, headphone switching and in-game volume bar** in PortalOS style, FN mute, inverted ALSA mixer handling on `TG5040` (speaker/headphone switching verified repeatedly on device).
- ✅ **USB file transfer (MTP)** in the background while PortalOS keeps running.
- ✅ **Standby, power management & Wi-Fi reconnect** (`main`): suspend with clean wake, long-press shutdown, auto-sleep timer, and automatic Wi-Fi reconnect + DHCP lease renewal after standby on both `TG5040` and `TG5050`.
- ✅ **Automatic clock sync** with time zone setting.
- ✅ **Wi-Fi with DHCP/DNS**, so OTA, App Store and Theme Store reach the internet reliably.
- ✅ **Safe OTA updates & CI release pipeline** (`v0.50.0`): automated tag builds, BusyBox-compatible OTA verification, SHA-256 check, per-device `ota_device.txt` guard, and full BusyBox-safe rollback.

### UI, Everyday Comfort & Media
- ✅ **Restyled XMB**, M PLUS 1p font, VSH menu, 12 PSP monthly themes in the Theme Store.
- ✅ **Fast boot with large libraries** (`v0.45.1`–`v0.45.3`): first frame under 1 s, background library scan, boot log, crash restart, power-cut-safe settings.
- ✅ **Everyday comfort** (`v0.50.0`): recently played, favorites, playtime tracking, `.cso` title & cover metadata, brightness hotkeys (`START + Vol+/Vol−`), in-UI game/port/music deletion, music search & sort.
- ✅ **DAP Music Player & Visualizers** (`v0.50.1`–`v0.51.0`): 64-bit-safe native `.m4a` (AAC-LC), `.flac`, `.mp3` streaming (`dr_mp3`, `dr_flac`, `minimp4`+`maac`) + `.ogg`/`.wav`, 5 real-time audio-reactive visualizers, **5-preset Software EQ**, **Seek ±10s**, **Repeat / Shuffle auto-advance**, and **DAP Screen-Off / Pocket Hold Mode** (see [DAP Music Player](DAP-Music-Player)).
- ✅ **Storage management** with cover and OTA cache cleanup.
- ✅ **Logo, selectable bootscreens & reversible power-on bootlogo** (replaces the stock TRIMUI logo with automatic backup).
- ✅ **Translations in per-language files** (`v0.44`): 8 languages, translatable without touching C++.
- ✅ **Project website, wiki & screenshots.**

### App Store & Ecosystem
- ✅ **App Store with its own package format** (`v0.45`): catalog repository, fullscreen apps and background services, updates, autostart, per-app logs (RetroArch, PortMaster, Moonlight, PICO-8, Syncthing, file servers, and more).
- ✅ **PortMaster and ports** (`v0.45.5`–`v0.45.7`): installed ports start from *Game*, MENU ends them, PortMaster in a PortalOS theme.
- ✅ **Cheat Downloader** (`v0.50.1` / App Store): one-click PSP `cheat.db` updater.
- ✅ **PortalOS Sync** (`v0.51.0` / App Store): native device-to-device (Wi-Fi auto-discovery & USB-C `HOST`↔`DC`) and USB-drive sync for Music, Photos, Saves, and ROMs (see [PortalOS Sync](PortalOS-Sync)).
- ✅ **mkxp-z (`v2.4.2` / App Store):** standalone native `aarch64` OpenGL ES 2.0 player for RPG Maker XP, VX & VX Ace (`RGSS 1/2/3`) with static Ruby 3.1, OpenAL-Soft, RTP support, and direct *Game*-tab integration (see [mkxp-z](MKXP-Z)).
- ✅ **EasyRPG Player (`v0.8.1.1` / App Store):** standalone native `aarch64` (`GLIBC_2.17`) RPG Maker 2000 & 2003 player with FmMidi, OGG/WAV, RTP support, and direct *Game*-tab integration (see [EasyRPG](EasyRPG)).
- ✅ **RPG Maker Game Catalog (`v1.2.0` / App Store):** 65 curated, deduplicated RPG Maker games (32 verified 1-click direct downloads, live progress bar, `SELECT` Direct-DL filter) with auto-install & Game-tab integration (see [RPG Maker Game Catalog](RPG-Maker-Catalog)).
- ✅ **DraStic (`v1.0.0` / App Store):** Optimized Nintendo DS launcher with Threaded 3D, Auto-Frameskip, performance CPU governor, 16:9/4:3 layouts & `/Roms/NDS/` Game-tab integration.
- ✅ **Flycast Standalone (`v2.7.0` / App Store):** Native `aarch64` GLES3 Dreamcast / NAOMI / Atomiswave emulator tuned for Trimui A133P/A523 with CPU/GPU devfreq boost, threaded rendering, auto-frameskip, DSP-off & `/Roms/DC/` Game-tab integration.
- ✅ **JukaHub (`v1.0.0` / App Store):** Controller-first alternative UI, ROM library, media hub & Remote Play client (`1024×768` native on Brick `TG3040`, `1280×720` on Smart Pro/S), plus optional `TG3040` Boot-UI switch.

- ✅ **Speaker / headphone switching:** confirmed working across repeated device tests.

---

## Next up after `v0.53.3`

### PortalRetro
- ✅ **Quick resume:** start straight back into the last game from *Recent* (`Y`) with RetroArch's auto save state and PPSSPP `AutoLoadSaveState`.
- ✅ **Per-game options** (`X` on a game): favourite, delete, and game details.
- ✅ **Favorites tile (`★`) and global search (`Y` in Games)** across all retro consoles, PSP, and Ports.
- ✅ **More systems:** Neo Geo Pocket (`NGP`), Neo Geo Pocket Color (`NGPC`), WonderSwan (`WS`), Atari Lynx (`LYNX`), Virtual Boy (`VB`), and MSX (`MSX`), with libretro thumbnail mappings.
- **Screenshot hotkey** saved straight to *Pictures*.
- **Theme packs for PortalRetro** in the Theme Store (own colours and fonts).

### RPG Maker (mkxp-z, experimental)
- **Compatibility list** in the wiki with results reported by users.
- **More Ruby 1.8 / Win32 gaps:** save folders from `SHGetKnownFolderPath`, `GetPrivateProfileString`, the BOM check with `String#[]`, Windows-only DLLs such as `KleinBitmap.dll`.
- **MIDI music** through a bundled SoundFont.
- **Performance:** more Pokémon Essentials scenes on the GPU, and checking where other XP games spend their time.

### Media
- ✅ **DAP library extras:** `.m3u` playlist scanner and `R2` playlist selector in PortalRetro Music tab, plus `R2` sleep timer (`Off / 15 / 30 / 60 min` with auto-suspend).
- Resume from the last playback position.

---

## Upcoming milestones on the way to `v1.0`

### `v0.7` – `v0.9` — Polish and Beta
- ✅ **PSP Saved Data Utility:** view, delete (with confirmation) and back up `/PSP/SAVEDATA/` folders (*Settings → System → PSP Saved Data* or `Y` in *Storage*).
- ✅ **Quick resume for PSP** (`AutoLoadSaveState` via `Y` from *Recent*).
- **Font coverage check** for Chinese and Korean titles.
- **Public beta across `TG5050`, `TG5040`, and `TG3040`** and a fix round for the `v1.0` criteria.

### `v1.0` — Stable on all three Trimui handhelds
All six goals at the top of this page are met, in both home screens.

---

## Ideas for after `v1.0` (need research first)

- **RetroAchievements:** PPSSPP stores a login token, not a password, so this needs a login flow rather than writing credentials into `ppsspp.ini`.
- **`.chd` games** (needs `libchdr`).
- **Bluetooth controllers:** depend on the stock Bluetooth stack, which does not run while PortalOS replaces the stock launcher.
- **XMB background music** in theme packs.
- **More theme colors** and community theme packs in the Theme Store.
- **RetroAchievements for RetroArch games** in PortalRetro (login flow in the System tab).
- **Netplay / local link** between two PortalOS handhelds for Game Boy and GBA games.
- **Cloud save sync** through Syncthing presets or a WebDAV target in PortalOS Sync.

---

## Optional: devices other than Trimui (not planned at the moment)

These devices run a different base system (mostly ROCKNIX, muOS, or another Linux), not the Trimui firmware PortalOS builds on. They are kept here as ideas only.

**UI rule for 4:3 handhelds:** All 4:3 devices use **PortalRetro (RetroPortal)** as the default home screen (instead of the 16:9 PSP XMB), matching their display aspect ratio and multi-system focus.

- **Anbernic RG40XXV & H700 XX family** (`Allwinner H700`, `4× Cortex-A53 @ 1.5 GHz`, `Mali-G31 MP2` GLES 3.2 / no Vulkan, 1 GB RAM, `640×480` 4:3): default **PortalRetro** UI; covers `RG40XXV`, `RG40XXH`, `RG35XX Plus/H/SP`, and `RG28XX` (best suited for PS1, GBA, SNES, PICO-8, PortMaster, and light N64/Dreamcast via a Linux/muOS base).
- **Anbernic RG Vita Pro** (`RK3576`, 1080p): the 1280×720 layout scales cleanly to 1080p (×1.5); strong enough for **ARMSX2** (native ARM64 PS2).
- **Powkiddy X55 / RGB10 Max 3** (`RK3566`, 720p).
- **Powkiddy RGB10 Max 3 Pro** (`A311D`, 854×480): the UI would need a smaller layout.
- **Retroid Pocket 5** (`SD865`) and **AYN Odin 2 / Odin 2 Mini** (`SD8 Gen 2`) via Linux SD boot (also strong targets for **ARMSX2**).

---

## Want to contribute?
- See community-requested apps in **[User wanted apps](User-wanted-apps)** (DraStic ✅, Flycast ✅, JukaHub ✅, OldBits Hub ✅).
- Report bugs or suggest features in **[GitHub Issues](https://github.com/hagvalfar/PortalOS/issues)**.
- Submit translations, `.ptheme` packs or App Store entries.
- `TG5040` and `TG3040` (Brick) owners: testing help and feedback are especially welcome!
- Tried an RPG Maker XP/VX/Ace game with mkxp-z? Tell us whether it runs, with the device and `PortalOS/logs/ports.log`.
