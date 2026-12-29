# PortalOS Patch Notes

## v1.0.2 (Hotfix OTA — TG5050 Verified Fixes & PPSSPP 2.0 Vulkan)

- **Hard-lock / Black Screen on PPSSPP Exit Fixed (#9):** Removed Allwinner A523 GPU/DRAM `devfreq` governor toggling (`performance` ↔ `simple_ondemand`) around PPSSPP exit, dropped blocking `sync` on exit, and detached fan/CPU restore jobs from stdio/log FDs. Verified cleanly returning to XMB on `TG5050`.
- **Live Fan Control in VSH Menu & Settings (#11):** Added central `apply_fan_mode(FanMode)` in `hardware.cpp` invoked immediately when switching *Quiet / Auto / Performance* in the VSH Menu, Settings, or via FN button. Verified on `TG5050`.
- **Vulkan Backend Fixed (#12):**
  - `launch_ppsspp.sh` now writes `GraphicsBackend` & `InternalResolution` under **`[Graphics]`** (not `[General]`) in **both** `.config/ppsspp/PSP/SYSTEM/ppsspp.ini` and `/mnt/SDCARD/PSP/SYSTEM/ppsspp.ini`.
  - Patched **PPSSPP v2.0** (`SDL/SDLUtil.cpp`) + enabled `-DUSE_VULKAN_DISPLAY_KHR=ON` so `DetermineVulkanWindowSystem()` returns `WINDOWSYSTEM_DISPLAY` for KMSDRM/Mali-G57 Vulkan. Verified running real Vulkan on `TG5050`!
- **PPSSPP Pause / MENU Bindings:** Applied to both `.config/ppsspp/PSP/SYSTEM/controls.ini` and `/mnt/SDCARD/PSP/SYSTEM/controls.ini`.
- **Separate Asset:** Also attached `PPSSPP-2.0-TG5050-Vulkan.tar.gz` for users upgrading an older `TG5050` SD card from PPSSPP 1.19.3 to patched PPSSPP 2.0 with working Vulkan.

## v1.0.1 (Hotfix OTA — TG5050 & TG5040 Fixes)

- **PSP Save Location (#10):** `launch_ppsspp.sh` (`TG5050` & `TG5040`) now explicitly sets `MemStickDirectory = /mnt/SDCARD/` so PPSSPP saves directly to `/mnt/SDCARD/PSP/SAVEDATA/` (matching *PSP Saved Data Utility*). Existing saves in `.config/ppsspp/PSP/SAVEDATA/` are migrated non-destructively on launch.
- **Vulkan Backend Selection (#12):** Clears stale `FailedGraphicsBackends.txt`, creates/updates `GraphicsBackend` cleanly under `[General]`, and no longer permanently overwrites `ppsspp.ini` back to OpenGL ES after a single-launch fallback.
- **XMB / Menu Fan Control (#11):** `target/tg5050/runportal.sh` now applies `fan_mode` at boot and on every return to XMB; toggling via the FN button writes `pwm1` immediately.
- **PPSSPP Exit Cleanup (#9):** Terminates lingering `PPSSPPSDL` processes cleanly after exit (`TERM` + `KILL` + `sync`) so the display returns cleanly to XMB.
- **Release Naming (#8):** Standardized TG5050 release image name to `PortalOS-<tag>-TG5050-SD.img.xz`.

## v1.0.0 (Stable Trimui Lineup Release — Smart Pro S, Smart Pro & Brick)

- **PSP Saved Data Utility:** View, back up (`/PortalOS/save_backups/`) and delete `/PSP/SAVEDATA/` folders with `ICON0.PNG`, title, subtitle and size (*Settings → System → PSP Saved Data* or **`Y`** in *Storage*).
- **DAP Sleep Timer & `.m3u` Playlists:** Press **`R2`** inside the Music Player (both XMB and PortalRetro) to cycle `Off / 15 / 30 / 60 min` sleep timer with automatic suspend; press **`R2`** in the PortalRetro Music tab to cycle `.m3u`/`.m3u8` playlists.
- **Analog `L2`/`R2` Trigger Edge Detection:** Analog triggers now properly emit `pressed` events on hardware.
- **PortalRetro Global Game Search, Favorites & More Systems:** Press **`Y`** in *Games* to search across all consoles, PSP and Ports (`SEARCH` tile); **`★` Favorites** tile at the front of the console grid; per-game options (**`X`**) and **Quick Resume** (**`Y`** in *Recent* for RetroArch & PPSSPP `AutoLoadSaveState`); 6 new retro systems (`NGP`, `NGPC`, `WS`, `LYNX`, `VB`, `MSX`) with libretro thumbnail mappings.
- **TG5050 PPSSPP 2.0-only:** Smart Pro S SD images now ship with **PPSSPP 2.0** by default (1.19.3 dropped).
- **Verified Hardware:** Speaker/headphone switching, Wi-Fi reconnect, standby/wake, MTP, SD auto-resize, clock sync, and safe device-checked OTA rollback across the Trimui lineup.

## v0.53.4 (Recursive ROM Sub-Folder Scanner)

- **Recursive ROM scanning in PortalRetro:** ROM folders now search up to **3 sub-folder levels deep** (e.g. `Roms/GBA/Pokemon/...`) across all retro systems. Asset/cover folders (`Imgs`, `images`, `media`, `boxart`, `covers`, and hidden folders) are skipped, `.m3u` playlists still list multi-disc games once, and covers are also looked up in `<rom-folder>/Imgs/`.

## v0.53.3 (Background Music Styles, Own Music, Reorganized System Tab & Pop Fixes)

- **PortalRetro background music in four styles:** besides the 20 calm tracks (now called *16Bit Zen*) there are 80 new tracks of PortalOS's own: **Retro Games 16Bit** (30, Super Nintendo era: overworld, village, dungeon, battle, racing and emotional themes with brass, strings, harp and SNES-style echo), **GB/GBC Retro** (30, Game Boy sound with two square channels, wave bass and noise drums) and **PSX Retro** (20, waltzes, Celtic jigs, bouncy platformer tunes, ambient and gothic pieces, still with 16-bit voices). The new *Music style* row under *System → Interface & Music* picks a style, *All mixed*, or **your own music** from the new `BGM` folder on the SD card (OGG, MP3, WAV or FLAC; sub-folders allowed). All tracks are composed by `scripts/retro-bgm/synth.c`; no melodies are taken from games. Wiki: *PortalRetro Background Music*.
- **PortalRetro System tab reorganized:** twelve tiles, two per row: Wi-Fi · Bluetooth, Themes · Interface & Music, Controls · Lights, **Games & RetroArch** (frames, picture, hotkeys, rewind, auto save, FPS, cover scraper) · Performance (CPU; on the Smart Pro also fan and PPSSPP), Update · Storage, System (now with clock, time zone and time sync) · **Power** (restart or shut down). Shorter tile subtitles. Selecting the last row no longer shifts the whole grid up by one row.
- **No more speaker pops:** the Smart Pro S (`TG5050`) no longer pops at boot just before the interface appears; the speaker amplifier now stays off until the interface is up, as on the Brick. Waking any device from standby no longer pops either: the amplifier stays off across standby and comes back a quarter second after wake-up.
- **Wi-Fi on the Smart Pro S (`TG5050`):** the automatic reconnect (stopping a second, stock `wpa_supplicant` and bringing `wlan0` back up when it went down) now runs on the Smart Pro S too; before it only ran on the Brick and the Smart Pro. The PortalRetro status bar also counts Wi-Fi as connected when the driver reports its state as "unknown" but has a carrier.

## v0.53.2 (PortalRetro, Retro Frames & Hotkeys, 16-bit BGM, Multilingual Cover Scraper & 25 Apps)

- **Boot logo fixed on Trimui Brick (`TG3040`) and Smart Pro (`TG5040`):** the logo installer looks the partition up by name (`bootloader` on the Brick, `boot-resource` on the Smart Pro S) and no longer needs `od`, which the Brick firmware lacks. The logos fill the screen on the Brick (1024×768) and the Smart Pro S (1280×720); the Smart Pro's boot partition holds only 4 MB, so its logo is centred on black. The installer now checks the real partition size, replaces a damaged logo and verifies it on the partition itself.
- **PortalRetro, the new home screen of the Trimui Brick (`TG3040`):** the Brick no longer has the XMB. PortalRetro is a light, tabbed launcher in the style of retro consoles, drawn in the Brick's native 1024×768: **Recent** (cover carousel with play time), **Games** (one tile per console, then its game list with covers), **Apps** (App Store, apps and services) and **System** (Wi-Fi, Bluetooth, themes, settings, update, power). It starts in under a second and does no background work. **15 themes** with live preview under *System → Themes*, among them *Pixel 16* with a pixel font. The settings pages use the same look; XMB-only options are hidden and the bootscreen is picked under *Display & Clock*. JukaHub stays available from the App Store and can still be the start screen (*Display & Clock → Boot Interface*); **PortalOS apps appear in JukaHub's Apps screen**, and its *PortalOS* entry returns to PortalRetro.
- **Brick SD image:** without XMB themes, without JukaHub and without PPSSPP (both in the App Store). The Brick focuses on 8-, 16- and 32-bit systems.
- **Brick: PSP only with the PPSSPP app:** the new Store app *PPSSPP (PSP)* (`ppsspp-powervr` 2.0.0, PowerVR build, Brick only) brings PSP back; PortalRetro then lists `/Roms/PSP`. Without it, no PSP tile and no PPSSPP settings.
- **Brick: Performance & RetroArch:** the settings page replaces *Performance & PPSSPP*. *CPU for games* (Power saving, Auto by system, Performance, Maximum), *Show FPS*, *Picture size* (original aspect ratio, pixel-perfect, fill the screen), *Picture filter* (sharp/smooth), *Rewind* and *Resume where you left off* (auto save state) apply to every RetroArch game; `retroarch.cfg` stays untouched. The quick menu shows the CPU row without the PPSSPP rows.
- **PortalRetro sub-pages:** App Store, My Apps, Wi-Fi (with an on-screen keyboard in the theme), Bluetooth, storage, system information, update, key mapper, input tester (without sticks on the Brick), the first-time setup (which now offers the PortalRetro themes), the VSH quick menu, toasts and the volume/brightness bars now use the PortalRetro look in every theme instead of XMB panels.
- **Brick lights:** the Brick has no joystick rings. *System → Lights* now drives its F1/F2 key, top and back LEDs (mode, colour, brightness), and standby turns all of them off.
- **SSH server of the firmware can be turned off** (*System → System → SSH Server (Firmware)*): stops the stock `sshd` at once and at every boot. Some apps (OldBits Hub) refuse to run while it listens.
- **Faster lists:** text that has to be cut with "..." is measured once and cached instead of every frame (scrolling the Apps tab stuttered on the Brick).
- **Brick runs cooler in the menu:** PortalRetro draws about 12 instead of 60 frames per second after two seconds without input (it has no idle animations; the first button press is drawn at full rate again), and returning from a game or an app puts the CPU back to `ondemand` (launch scripts left it at full clock, so the Brick stayed hot in the menu). Logs are copied to the card every five seconds.
- **Wi-Fi reconnects on its own (Smart Pro, Brick):** after a start the firmware's second Wi-Fi supplicant was ended so that it took Wi-Fi down; PortalOS then did not reconnect to the saved network until its password was entered again. It is now ended without that, Wi-Fi comes back up at once, and a check every 30 s brings Wi-Fi back if it went down.
- **PortalRetro status bar:** shows Wi-Fi (signal bars; crossed out when not connected) and Bluetooth (while it is on; in the accent colour while a device is connected).
- **PortalRetro: Music and Pictures tabs:** PortalRetro has the XMB's media again. *Music* lists your songs with search (on-screen keyboard), sorting (Y) and delete (X). *Pictures* shows a thumbnail grid; the viewer zooms with L1/R1 and pans with the D-pad.
- **PortalRetro music player:** a new player in the theme's colours. It shows the cover (or a spinning record), an LED progress bar, EQ/repeat badges and five retro visualizers: LED spectrum with peaks, mirror, oscilloscope, pulse and pixel rain. Everything from the XMB player works: L1/R1 track, Left/Right ±10 s, X repeat/shuffle, Y EQ, Up/Down visualizer, SELECT key lock with the screen off.
- **PortalRetro: the Apps tab replaces My Apps:** the Apps tab is now a list like My Apps: App Store, apps, services with their state (A starts/stops them), input tester and key mapper; X opens an app's menu (update, autostart, uninstall). The separate *My Apps* entry is gone in PortalRetro. The big-icon carousel stays available (*Display & Clock → Apps Tab*).
- **PortalRetro background music:** 20 calm 16-bit style tracks of PortalOS's own (composed by `scripts/retro-bgm/synth.c`) play in random order on the PortalRetro screens. *Display & Clock* has *Background music* on/off, *Music volume* and *Next track*. The music pauses for the music player, games and apps; own tracks can be added to `PortalOS/assets/retro_bgm/`.
- **Frames and RetroArch games on the Smart Pro / Smart Pro S:** in PortalRetro mode the Smart Pros start retro games through the same RetroArch launcher as the Brick, with frames for 1280×720 (also Master System) and the RetroArch options on *Performance*.
- **PortalRetro: ports are games:** scripts in `/Data/ports` now appear in the **Games** tab instead of Apps, with their own tiles: *RPG Maker* (games of mkxp-z and EasyRPG), *Dreamcast*/*Nintendo DS* (stubs of Flycast and DraStic) and *Ports* (PortMaster, OldBits and the rest).
- **PortalRetro: covers for all consoles:** the cover search (background scraper and *Search cover*) now also finds box art for Game Boy, Game Boy Color, Game Boy Advance, NES, SNES, PlayStation, Mega Drive, Master System, Game Gear, Mega-CD, Amiga and PC Engine games (saved to `/Imgs/<console>/`). The search picks the closest name from the archive's full list, so games named in German, French, Spanish, Italian or other languages find their regional cover too ("Pokemon Blaue Edition" → *Pokemon - Blaue Edition (Germany)*); accents, region tags, GoodTools codes such as `(G)` and the words for "Edition"/"Version" are taken into account, and Game Boy games in the GBC folder (and the other way round) are looked up in both archives. Games that found no cover before are searched again once. Arcade games have no covers. The libretro thumbnail server no longer answers, so covers (PSP too) now come from the libretro-thumbnails archive on GitHub.
- **PortalRetro: own loading screen and start sound:** starting a game in PortalRetro no longer shows the PSP-style gameboot with the PSP sound. A loading screen in the theme's colours shows the cover, the title, the console and a block progress bar, with a short retro jingle. The XMB keeps its gameboot and sound.
- **PortalRetro: frames for the old consoles:** Game Boy, Game Boy Color, Game Gear, Game Boy Advance, NES, SNES, Mega Drive and PC Engine games are shown pixel-exact in a PortalOS frame in the console's colours (*Performance & RetroArch → Frames for old consoles*, on by default).
- **RetroArch hotkeys on the Brick:** MENU opens RetroArch's menu as before; with SELECT held, START quits the game, R1/L1 save/load the state, Right/Left pick the slot, R2 fast forwards and L2 rewinds (*SELECT hotkeys*, on by default). `retroarch.cfg` stays untouched.
- **Fixed on the Brick:** starting an app or a game ended PortalOS and left the screen frozen (the launcher lost the exit code of the menu).
- **PortalRetro on the Smart Pro (`TG5040`/`TG5050`):** PortalRetro can now also be picked there, as a second interface next to the XMB (*Settings → Display → Boot Interface*, first row; applies at once). On the 16:9 screen it uses the full width: five consoles per row and a wider game list. PSP games, PPSSPP options and the fan stay as on the XMB; the XMB remains the default.
- **Brick boots about twice as fast (first frame after about 12 instead of 24 seconds):** the stock firmware mounts the SD card with `sync`, so every log line waited for the card. PortalOS now writes its logs to RAM and copies them to `PortalOS/logs` every few seconds. Also: no fixed one-second wait for the input daemon, `portal-powerd` is copied in the background, Wi-Fi starts after the first frame, the CPU runs at full clock while booting, and the bootscreen is shown only briefly (about 1.3 instead of 3 seconds).
- **No speaker click at boot on the Brick:** the speaker stays muted until PortalRetro shows its first frame, so opening the audio device no longer pops.
- **App Store:** an app can be limited to devices (`"devices"` in `app.json`); entries for other devices are hidden.
- **Game statistics of retro games:** each game now has its own favourite, play time and last-played entry (before, all games of a console shared one).
- **15 new bootscreens** (*Store → Bootscreens*): Brick Minimal, Neon Grid, Dot Matrix, Glass; Smart Pro Wave, Cyber Glow, Matte Carbon, Horizon; CRT Rainbow, 80s Synthwave, Polygon Era, Warp, Quad Stripe, Pocket Olive, Arcade Neon.
- **App Store:** shows MB and percent while an app downloads.
- **Ports:** stand-alone ports (such as OldBits Hub) start without PortMaster.
- **USB (MTP):** the Brick and the Smart Pro report their own names instead of "Smart Pro S".
- **Releases:** a release is published as *Latest* directly (devices only see the latest release), and the Brick OTA is built and verified in CI.
- **App Store (PortalOS-Apps):**
  - **RPG Maker Game Catalog `1.2.4`+ and PortalOS Sync `1.1.1`:** use the PortalRetro look (colours of the PortalRetro theme, CRT lines, colour stripe, pixel font with *Pixel 16*) when PortalOS runs PortalRetro; with the XMB they keep their look.
  - **PortMaster `2026.12.22`:** new *PortalRetro* theme for PortMaster in the colours of the PortalRetro theme picked in PortalOS (pixel font with *Pixel 16*); PortMaster switches between it and the XMB theme with the PortalOS interface. A theme picked in PortMaster itself stays.
  - **mkxp-z `2.4.2.22`:** starts on the TrimUI firmware (mkxp-z picked the missing KMSDRM video driver; now the firmware's `mali` driver), runs games with their own file names such as *Pokémon Uranium* (`Uranium.ini`), no longer quits when no RTP is installed, unpacks games that RPG Maker XP packed into one `.exe` (*Ao Oni*; 7-Zip included). Win32API is built in, with mkxp-z's `win32_wrap` for Windows-only game scripts, and scripts written for RPG Maker XP's Ruby 1.8 are adapted (byte escapes in regexes, `Thread.critical`, `Array#nitems`, Windows temp paths, keys read through Win32API also from the gamepad (with the game's own key settings; START opens the menu, SELECT is F5), Windows DLL loaders such as RGSS Linker and FmodEx, binary game data and audio file lengths read byte by byte, `return` in event handlers (`proc`), file names whose case differs from the files on the card (Uranium's speech bubbles and pause menu), the 512×384 screen of Pokémon Essentials, its on-screen keyboard instead of PC keyboard entry) — needed by older Pokémon Essentials games such as Uranium. Game error messages, which the handheld could not show, are logged and shown by PortalOS; a game that needs the RTP says so. While a game runs, the CPU and GPU use the performance governor; games no longer wait for the display refresh (an RPG Maker XP game at 40 FPS on the 60 Hz screen dropped to 30). Pokémon Essentials maps are drawn by mkxp-z on the GPU instead of in Ruby (faster outdoors, no black lines below houses; Essentials left paths black there). The log shows how much memory a game used. Only the RTP of the game's engine is loaded (`/Bios/RPGMaker/RTP/XP`, `VX`, `VXAce`).
  - **RPG Maker Game Catalog `1.3.3`:** new *RTP* tab: the official Run Time Packages for RPG Maker 2000, 2003, XP, VX and VX Ace download from rpgmakerweb.com and install in one step into `/Bios/RPGMaker/RTP/<version>`, where EasyRPG and mkxp-z find them (7-Zip and innoextract included).
  - **OldBits Hub `1.0.0` (new):** installs the official OldBits Hub from oldbits.net (SHA-256 checked) into `/Data/ports`; it then shows up in the Game tab and in JukaHub.
  - **RPG Maker Game Catalog `1.2.3`:** ZIP64 archives (Pokémon Infinite Fusion), Japanese and Spanish/Portuguese file names (.flow, Mogeko Castle, Opalo, Realidea, Uranium, Vanguard), files such as `etc..png` no longer skipped, CRC check, progress while unpacking.
  - **JukaHub `1.0.0.1`:** PortalOS apps in JukaHub's Apps screen.
  - **itchio `1.1.1.1`, grout `5.4.1.1`, audiobookshelf `0.4.1.1`, pocket-controller `0.3.0.1`:** correct libraries on the Smart Pro and the Brick.

## v0.51.3 (Native C++/zlib App Store ZIP Extractor — Fixes TG3040 App Installs)

- **Native ZIP reader & streaming `zlib` extractor in App Store ([apps.cpp](src/apps/apps.cpp)):** Replaced the external `unzip` shell dependency with a built-in C++/zlib ZIP Central Directory parser and streaming Deflate/Store extractor. Fixes App Store installations failing with `not a valid zip package` on Trimui Brick (`TG3040`) and speeds up installs across all devices.

## v0.51.2 (TG3040 JukaHub Boot-UI Switch & App Store Expansion — 23 Apps)

- **Trimui Brick (`TG3040`) Boot-UI Switch:** New setting under **Settings → Display → Boot Interface** (`Start-Oberfläche`) lets Brick users boot directly into **JukaHub** (if installed from the App Store) or **PortalOS XMB**. Pressing **Select + Start** in JukaHub returns cleanly to PortalOS XMB; if JukaHub is not installed, PortalOS safely falls back to XMB.
- **New App Store Releases (23 apps total):**
  - **JukaHub `v1.0.0`:** Controller-first alternative UI, ROM library, media hub & PS/PC Remote Play client (`1024×768` native on Brick `TG3040`, `1280×720` on Smart Pro/S), patched for clean PortalOS handoff.
  - **Flycast Standalone `v2.7.0`:** Native `aarch64` GLES3 Dreamcast / NAOMI / Atomiswave emulator tuned for Trimui A133P/A523 with CPU/GPU devfreq boost, threaded rendering, auto-frameskip, DSP-off, and `/Roms/DC/` Game-tab integration.
  - **DraStic `v1.0.0` (NDS Optimized):** Optimized launcher for stock Trimui DraStic with Threaded 3D, Auto-Frameskip, performance CPU governor, 16:9/4:3 layouts, and `/Roms/NDS/` Game-tab integration.

## v0.51.1 (DAP Music Player UI Polish & App Store Updates)

- **DAP Music Player layout & button hints:** Enlarged the player card so the progress bar, `MM:SS` timestamp, EQ/Repeat badges and a dedicated key legend (`X`/`△` Repeat/Shuffle, `Y`/`□` Software EQ, `↑/↓` Visualizer, `SELECT` Pocket Hold) fit cleanly inside the dark panel.
- **Bundled App Store catalog updated:** Includes **PortalOS Sync `v1.1.0`** (with smart RPG Maker Saves sync) and **RPG Maker Game Catalog `v1.2.0`** (SD-card download staging, CA bundle fix, live download/extract progress bar, `SELECT` Direct-DL filter, and 32 verified 1-click direct downloads).

## v0.51.0 (Trimui Brick TG3040, DAP Music Player, Retro Bootlogos & RPG Maker Ecosystem)

- **Trimui Brick (`TG3040`) Brick Edition:**
  - Dedicated `TG3040` target (`1024×768` 4:3 viewport, Allwinner A133P / PowerVR GE8300) with ready-to-flash SD image (`PortalOS-v0.51.0-TG3040-Brick-SD.img.xz`) and BusyBox-verified OTA (`PortalOS-TG3040-OTA.tar.gz`).
  - Focus on classic retro systems (`GB`, `GBC`, `GBA`, `NES`, `SNES`, `PSX`, `MD`, `MS`, `GG`, `SEGACD`, `AMIGA`, `PCE`, `ARCADE`) launched via RetroArch (`launch_retro.sh` with automatic `ondemand`/`performance` CPU governor).
  - **PortMaster pre-installed** directly in the Brick SD image; PPSSPP is kept optional (PPSSPP settings stay hidden unless installed).
- **DAP Music Player Upgrade (TG5050, TG5040 & TG3040):**
  - **5-preset real-time Software EQ** (*Flat, Bass Boost, Vocal, Warm, Treble*) in `Mix_SetPostMix` across all audio formats.
  - **Seek (±10s)**, elapsed/total time progress bar (`MM:SS / MM:SS`), and **Auto-Advance** with *Repeat Off / Repeat All / Repeat One / Shuffle*.
  - **DAP Screen-Off / Pocket Hold Mode** (`SELECT` / `START`): blanks the display backlight and locks buttons while music & hardware volume keys continue uninterrupted.
- **Retro-Inspired Bootlogos (all 3 devices):**
  - New 24-bit BMP bootlogos (`bootlogo-tg3040.bmp` 4:3 Brick Edition, `bootlogo-tg5040.bmp`, `bootlogo-tg5050.bmp`) with dark CRT scanlines, classic retro color stripes, and device silhouettes (plus `retro` bootscreen).
- **PPSSPP Performance & Wi-Fi Standby Fixes:**
  - GPU devfreq boost + **Quality / Balanced / Max Speed** presets in VSH & Settings + **PPSSPP Game Profiles** in the App Store.
  - Automatic Wi-Fi reconnect & DHCP lease renewal after standby wake on both `TG5040` and `TG5050`.
- **New App Store Releases (20 apps total):**
  - **PortalOS Sync `v1.0.0`:** Device-to-device (Wi-Fi / USB-C) & USB flash drive sync.
  - **mkxp-z `v2.4.2`:** Standalone native `aarch64` OpenGL ES 2.0 player for RPG Maker XP / VX / VX Ace.
  - **EasyRPG Player `v0.8.1.1`:** Standalone native `aarch64` (`GLIBC_2.17`) player for RPG Maker 2000 / 2003.
  - **RPG Maker Game Catalog `v1.0.0`:** 65 curated, deduplicated games (25 XP/VX/Ace Pokémon fangames & classics + 20 German & 20 English RM2k/2k3 classics) with 1-click download & Game-tab integration.

## v0.50.1 (M4A/FLAC Audio, 5 Real-Time Visualizers & Cheat Downloader)

- **Native `.m4a` (AAC-LC), `.flac` & `.mp3` playback on both devices:** Unified 64-bit-safe streaming audio engine (`minimp4` + `miniaac` + `dr_flac` + `dr_mp3`) with automatic resampling — `.m4a` and `.flac` now play natively on both Trimui Smart Pro S (`TG5050`) and Trimui Smart Pro (`TG5040`).
- **5 real-time audio-reactive music visualizations:** Driven by live PCM analysis (`Mix_SetPostMix`, 24-band Goertzel spectrum + 64-point oscilloscope). Press `X`/`△`, `Y`/`□`, or `Up`/`Down` in the Music Player to switch between **Spectrum** (with peak-hold caps), **Mirror EQ**, **Waveform**, **Radial Pulse**, and **Aurora**. Also shows album art and artist/album metadata in the player.
- **Cheat Downloader `v1.0.0` in the App Store:** Bundled catalog updated — downloads the PSP CWCheat database (`cheat.db`, 2,680 games) over Wi-Fi and enables cheats in PPSSPP on both `TG5050` and `TG5040`.

## v0.50.0 (Trimui Smart Pro TG5040, Comfort Features & OTA Hardening)

- **Trimui Smart Pro (`TG5040`) support:** Full port for the Allwinner A133P / PowerVR GE8300 handheld alongside the Trimui Smart Pro S (`TG5050`).
  - Ships as a ready-to-flash SD image with **PPSSPP 2.0 PowerVR** (`PortalOS-v0.50.0-TG5040-PPSSPP-2.0.img.xz`) plus dedicated `PortalOS-TG5040-OTA.tar.gz` updates.
  - Tuned for TG5040 hardware: inverted ALSA `digital volume` audio fix, 64-bit-safe `dr_mp3` MP3 player, XR829 2.4 GHz Wi-Fi + custom `udhcpc` DHCP/DNS/route handler, clock restore + busybox `ntpd`, kernel 4.9-compatible `fatresize`, MENU button in PPSSPP (short press = pause menu, hold 1.5 s = save state & quit), A133P PPSSPP defaults, and fan / Home / L3 / R3 options hidden automatically.
- **v0.50 comfort features (both devices):**
  - **CSO metadata:** reads title, game ID and icon straight from compressed `.cso` images.
  - **Game favorites, recent list & playtime tracking** with quick filtering.
  - **Delete support** for Games, Ports and Music tracks (with confirmation).
  - **Music search & sort** (by title, artist or album).
  - **Auto-sleep timer & brightness hotkeys**, plus green battery percentage while charging.
  - **Themed SD resize & OTA screens:** keep your active theme, custom wallpaper and language even while the SD card is unmounted.
- **OTA safety & CI:** Device ID verification (`ota_device.txt`) prevents cross-device flashing, full BusyBox-compatible rollback archive restores all overwritten files on failure, and automated BusyBox OTA verification runs in GitHub Actions.

## v0.45.7 (Ports: MENU and Theme)

- **MENU ends a running port** and brings you back to PortalOS, like on the stock firmware. Before, only the port's own exit (often SELECT + START) worked.
- **PortalOS theme for PortMaster** (PortMaster app 2026.12.19): blue XMB waves, the PortalOS font and sound. It is chosen once when the app updates, as long as PortMaster still uses its default theme; switch under *Options → Themes* in PortMaster.
- `ports.log` now records the input devices when a port starts, to track down ports that get no button presses.

## v0.45.6 (PortMaster Fixes)

- **Ports start through the PortMaster app.** PortalOS now runs ports with `run_port.sh` of the PortMaster app, which adds what ports expect from a TrimUI system but the stock firmware lacks: `pkill`, the launch splash and **RetroArch** (the TrimUI RetroArch in `/RetroArch`) for RetroArch based ports such as 2048. Before, those went back to the menu after a black screen. If RetroArch is missing, PortalOS says so.
- **PortMaster app 2026.12.18** (App Store) makes PortMaster itself work on the stock firmware, whose Python lacks some modules: it adds the `xml` package and `pyexpat`, unpacks PortMaster's fonts itself and fixes a PortMaster bug that stopped every port install on TrimUI.

## v0.45.5 (PortMaster)

- **PortMaster in the App Store.** It installs the official TrimUI edition of PortMaster to `/Apps/PortMaster` on first start and adds the files it expects from the TrimUI firmware (`/System/etc/ex_config`). Install ports there as usual; PortMaster keeps itself up to date.
- **Ports in the Game list:** installed ports (`/Data/ports`) appear after the PSP games, with name and picture from the port. Confirm starts them; PortalOS unloads itself while a port runs and comes back afterwards. Output goes to `PortalOS/logs/ports.log`.
- *My Apps* no longer lists the PortMaster folder in `/Apps` as an old app.

## v0.45.4 (New Apps)

- **Three new apps in the App Store:**
  - **Moonlight:** stream games from your PC (Sunshine / GameStream) with the client built into the TrimUI firmware.
  - **Pocket Controller:** use the handheld as a USB gamepad for a PC (quit with SELECT + START).
  - **PICO-8:** Splore and your carts with your own PICO-8 (`pico8_64` and `pico8.dat` in `/Bios/PICO`).
- **App messages:** an app that cannot start (for example because files are missing) can leave up to three lines that PortalOS shows when you return to *My Apps* (`PORTAL_MESSAGE_FILE`, see `docs/APP_FORMAT.md`). Toasts can now have several lines.
- The bundled app catalog lists the new apps.

## v0.45.3 (Music Scan)

- **Large music folders scan much faster.** The size of each song is no longer read during the scan, only when the song is shown. On FAT/exFAT every size lookup searches the whole folder, which made folders with thousands of files slow (a test device spent 4.8 s on 2,788 songs in one folder).
- `boot.log` shows the music scan time separately.

## v0.45.2 (Boot Tuning)

- **Up to 4 s faster to the menu:** Wi-Fi is brought up alongside the XMB instead of before it (the driver and `wpa_supplicant` took 3.7 s on a test device). The connection comes up a moment after the menu, as before.
- **Games first:** the *Game* list appears as soon as the games are read, without waiting for the music, photo and video scan.
- `boot.log` now shows the game scan and the media/app scan separately.

## v0.45.1 (Faster Boot, Stability & Performance)

### Faster, more reliable boot
- **The XMB appears right away, even with many games.** The game, music, photo and video libraries are scanned in the background; categories show *Loading...* for a moment instead of the screen staying black.
- **Games are only read once.** Title, disc ID and icons of every ISO/CSO are kept in `PortalOS/cache/games.idx`; a game is opened again only when its file changes. Before, every boot read every game.
- **Boot log:** each boot step is written with its time to `PortalOS/logs/boot.log` (runportal and portal-xmb). If a boot hangs, the last line shows where.
- **No more black screen after a crash:** if PortalOS ends unexpectedly it is started again (three crashes within a minute end the loop as before). An unknown power action no longer leaves the device without its power-key handler.
- A folder that disappears while it is scanned (MTP copy, app install) can no longer crash PortalOS.

### Performance
- Covers and text are cached by recent use instead of clearing the whole cache when it is full (no more stutter when scrolling long lists); missing covers no longer hit the SD card every frame.
- The battery level is read every 5 s instead of every frame.
- Wi-Fi scan, Wi-Fi and Bluetooth connect, Bluetooth scan, theme downloads, the theme catalog refresh and manual cover search run in the background; the screen no longer freezes for seconds.
- The music scan lists each folder once instead of checking up to 13 cover names per song, and remembers MP3s without embedded artwork.

### Fixes
- **Settings survive a power cut:** `portal.conf`, the key mapping and the autostart list are written to a temp file and renamed, so they can no longer end up empty.
- Settings changed in the VSH menu are saved before *Reboot* / *Shutdown*.
- Shutdown, reboot or game start wait until a running app install, theme download or update download is done instead of cutting it off.
- Shutdown stops running app services first, so the SD card unmounts cleanly. Holding the power key closes PortalOS and PPSSPP and switches the card to read-only before power-off.
- Wi-Fi networks with an apostrophe or quotes in their name can be joined; failed attempts no longer pile up in `wpa_supplicant.conf`.
- Box art is no longer marked "not found" for every game when PortalOS starts without internet; it is fetched once Wi-Fi is connected.
- Theme downloads are checked for unsafe paths; a cut-off catalog download no longer replaces the cached catalog.
- OTA: the rollback copy is only used when it was written completely; services are not started twice after an update.
- Setup wizard: the day is limited to the length of the month.

## v0.45.0 (App Store, My Apps & Update Screen)

### Updates you can see
- **Download progress:** *Settings → System Update* and the setup wizard check and download in the background and show a progress bar with megabytes. Before, the screen froze until the download was done. A stalled download (under 2 KB/s for 45 s) is stopped; slow Wi-Fi no longer fails after 3 minutes.
- **Install screen:** while an update is installed after the restart, PortalOS shows *Installing Update...* with a progress bar instead of a black screen, and a message if the package is damaged (the previous version is kept). The screen comes from the new package, so it already appears when updating from v0.45 to a later version.

### New App Store and My Apps
- **The App Store no longer installs NextUI `.pak` bundles.** Most of them needed NextUI libraries that the stock firmware does not have, so they did not start or showed a black screen. PortalOS now has its own catalog and package format (`docs/APP_FORMAT.md`).
- **Fix: black screen when starting an app.** Apps ran while the XMB still held the display. PortalOS now unloads itself before an app starts, as it does for games, and returns to *My Apps* when the app exits.
- **Store → My Apps** lists installed apps. Apps start fullscreen; background services are switched on and off with Confirm, show their address and password while they run and can start at boot. Options (`X` / `△`) offer update, start/stop, autostart, **uninstall** and **uninstall with data**. Apps of the old store (and anything else in `/Apps`) can be removed there too.
- **10 apps at launch**, packaged by PortalOS: Wi-Fi File Server (dufs), File Browser, FTP Server, Syncthing, SSH Server (with SFTP), the new **Web Terminal**, Grout (RomM), itch.io, Audiobookshelf and RetroArch. Services protect themselves with a password generated on first start (shown in *My Apps*, kept in `PortalOS/appdata/<id>/password`). PortMaster, Moonlight, PICO-8, Cheat Downloader and Pocket Controller are listed as *Coming soon*.
- **Input Tester and Button Remapper** moved from *Game* to *My Apps*. The *Game* category now only lists games.
- Installs and updates run in the background and are checked with SHA-256; a failed install keeps the previous version. Each app gets a data folder that survives updates (`PortalOS/appdata/<id>/`) and a log (`PortalOS/logs/<id>.log`); store activity goes to `PortalOS/logs/appstore.log`.
- The selection bar of App Store and My Apps is taller, so the third line of an entry fits.
- The setup wizard offers the catalog's featured apps and installs them in the background.
- The online catalog lives in [hagvalfar/PortalOS-Apps](https://github.com/hagvalfar/PortalOS-Apps); developers add their apps there with a pull request.

### License
- PortalOS is now under the **MIT License** (free to use, change and share).

## v0.44.1 (OTA Hotfix — Category Icon Texture Eviction Fix)

### Bug Fixes
- **Fixed corrupted/garbled XMB category icons with large game libraries (>96 images):** The 6 XMB category icons (`Settings`, `Photo`, `Music`, `Video`, `Game`, `Store`) were previously stored inside the bounded `image_cache_` (`kImageCacheLimit = 96`). Scrolling through large PSP libraries triggered cache eviction and deleted those OpenGL textures while `cat_icons_` kept dangling texture IDs that OpenGL immediately reused for newly rendered text or game covers. Category icons are now loaded outside `image_cache_` via `load_texture_uncached()` and cleanly freed on shutdown.

## v0.44 (8 Languages, File-Based Translations + Full Images & OTA)

### Multi-Language Support (8 Languages)
- **File-based translations (`assets/lang/<code>.lang`):** UI translations now live in simple UTF-8 `key=value` files so new languages can be added or edited without touching C++ (with built-in English fallback for missing keys).
- **6 new languages added** alongside **English** and **Deutsch**: **Español**, **Français**, **Italiano**, **Português**, **Polski**, and **日本語** (Japanese, rendered natively by the bundled `M PLUS 1p` font).
- **Scrolling language picker** in Step 1 of the Setup Wizard (with live preview and position counter) and left/right/A cycling under *Settings → System → Language*.
- **PPSSPP language sync:** `launch_ppsspp.sh` now maps all 8 PortalOS languages directly into `ppsspp.ini` (both UI locale and PSP system language).

## v0.43.2 (OTA fix — install once by hand)

> **Devices on v0.42 to v0.43 cannot install this version over the air** (see below). Install it once by hand, then later updates work over the air again:
> - **Keep your SD card:** extract `PortalOS-TG5050-OTA.tar.gz` into the root of the SD card (over USB file transfer or a card reader) and overwrite existing files, then restart. Games, saves and settings stay.
> - **Or flash a fresh SD image** (erases the card).

### OTA updates
- **Fix: "Invalid OTA package archive".** The stock busybox `tar` cannot unpack gzip archives (it has no `-z`), so every downloaded package failed the check, and unpacking would have failed as well. PortalOS now decompresses with `gzip` first; gzip errors go to `ota.log`. Tested on device: update from a build with this fix to v0.43 worked.

### Known issues
- Switching audio between speaker and headphones does not work yet.

## v0.43 (Full SD Images + OTA Update)

### SD card resize on large cards
- **The resize was skipped on a 256 GB card** with "card busy". Two shell processes, the clock sync loop and its ntpd watchdog, had inherited open files on the SD card from the boot scripts, so the card could not be unmounted. The 32 GB test passed because it ran before the clock sync existed.
- Background services started at boot no longer inherit open SD card files.
- Before unmounting, the resize also stops the clock sync, the on-screen display service and ntpd. If the card is still busy, it ends the remaining processes that hold it and tries again. Tested on device with a 256 GB card.

### OTA updates and Wi-Fi
- **Fix: OTA updates failed with "could not resolve host".** PortalOS never started a DHCP client at boot (the stock Wi-Fi service did that), so Wi-Fi connected without an IP address or DNS server. This also affected the App/Theme Store and the clock sync. PortalOS now starts a background DHCP client at boot that retries until the network is up and renews the lease; connecting in the Wi-Fi menu asks it to renew. Tested on device.
- Every update step is now logged to `PortalOS/ota.log`: check, download, checksum, staging and apply, with curl's exit code, HTTP status and error text. A failed update can now be read over USB file transfer.

### New logo and bootscreens
- **New PortalOS logo:** a stylised landscape handheld above the wordmark. It is the new boot logo, the PortalOS icon in the stock Apps menu, and the logo of the README and website.
- **Store → Bootscreens:** choose the screen shown during the PortalOS coldboot: *Emblem* (default), *Silhouette*, *Glass*, *Wave* or *Classic*, each with a preview.
- The logo set is generated by `scripts/gen-logo.py`, which replaces `make-bootlogo.py`.
- The bootscreen appears on every boot. With *Skip Coldboot* on, the animation is skipped but the bootscreen is shown for about a second.
- **Fix:** *Skip Coldboot* turned itself on. After every game PortalOS restarts the XMB with a skip flag, and that flag was saved into `portal.conf`. It now only applies to that one restart. Turn *Skip Coldboot* off again in *Settings → Theme & Display* if you want the full animation.

### Power-on logo
- **Settings → System → Power-On Logo** replaces the TRIMUI logo shown right after switching on with the PortalOS logo, and back (press A twice). Tested on device.
- **Fix:** in the first test build pressing A on this row did nothing.
- A read-only check on the device showed where it lives: `bootlogo.bmp` on the internal boot-resource partition, a 396×66 24-bit image. The PortalOS logo uses the same format (448×252).
- The stock logo is backed up to `PortalOS/backup/bootlogo.stock.bmp` first; the new file is verified before it replaces the old one. The old install script, which expected a 1280×720 image and never ran, is replaced.

### Setup wizard
- **The theme list scrolls.** With 16 themes it ran out of the panel and the selection disappeared. Five rows are shown, with a position indicator.

### Website and screenshots
- New project website (GitHub Pages, `site/`, published with `scripts/build-site.sh --publish`) and screenshots in the README and wiki (`docs/screenshots/`).

## v0.42.1 (OTA Update)

### Volume bar in games
- Changing the volume in PPSSPP or another app now shows the volume bar. Before, the keys changed the volume but nothing appeared, because the bar was drawn only by the XMB.
- PortalOS now starts the stock on-screen display service (`trimui_osdd`) at boot. `portal-powerd` sends it the new level whenever the XMB is not running.
- In games it shows the PortalOS volume bar, the same one as in the XMB. Tested on device.

### VSH menu on SELECT
- SELECT opens and closes the VSH menu from every screen, like MENU. Before, it only worked on the main menu.
- The help bar at the bottom now says *MENU / SELECT: VSH*.

### Theme Store: PSP color themes
- **12 new themes based on the original PSP system colors**, one per month, from *PSP January Silver* to *PSP December Crimson*. Each keeps its month's color all year round. Background and wave are derived the same way the XMB does for the monthly colors. Only the colors are taken over; no Sony theme graphics.
- **The store list scrolls.** Before, entries beyond the fourth ran off the panel and the selection was not visible. A position indicator shows how far down you are.
- **Online catalog.** The catalog URL pointed to a repository that does not exist. It now points to `assets/theme_store/catalog.json` in this repository, so themes added there appear without an OTA update; existing configs are migrated. Online entries now add to the bundled catalog instead of replacing it.
- **Online App Store catalog:** The App Store catalog URL now also points to `assets/app_store/catalog.json` in this repository (migrating existing `portal.conf` entries automatically).

### FN Mute action
- The **Mute Audio** FN switch action is now wired to `portal-powerd` via `/tmp/portal_volume_cmd`, toggling hardware volume mute/restore cleanly with the on-screen volume bar.

## v0.42 (Release after v0.2.1)

All changes below were tested on a Trimui Smart Pro S (TG5050) unless marked *not yet tested on device*.

### Highlights
- **SD card auto-resize finally works.** The resize after the setup wizard ran on no card before. Tested with a 32 GB card.
- **Sound and volume keys.** The device was silent under PortalOS and the volume keys did nothing. Sound works now; volume keys and headphone switching are *not yet confirmed on device*.
- **USB file transfer (MTP).** Connect the device to a PC or laptop and browse the SD card while PortalOS keeps running.
- **OTA updates and online stores work on the device.** HTTPS failed on every request before.
- **Automatic date and time sync** over the internet, with a time zone setting. Tested on device.
- **Clean wake from standby.**
- **Restyled XMB** closer to the xmb-menu-es-de reference, with a reorganised Settings menu.

### SD card resize
The resize had four separate faults, each hiding the next one:
- **The card was never found.** On the stock firmware `/mnt/SDCARD` is a symlink to `/mnt/sdcard/mmcblk1p1`, so the lookup in `/proc/mounts` failed and the script quit without a log. It now resolves the link.
- **fatresize refused the target size.** libparted only allows the partition to end at the second-to-last sector of the card. Rounding the target to whole MiB put the end exactly on the last sector, so fatresize exited with code 1 and no message. The partition now ends on the last full MiB before that, which loses at most 1 MiB.
- **The card was busy.** Boot scripts and daemons kept files open on it. Boot scripts now run from RAM, and the input, power and Wi-Fi daemons are stopped before unmounting and restarted afterwards.
- **The card did not come back after the resize.** The partition device node can disappear, so it is recreated (`mdev -s`) and mounting is retried up to 10 times. If the card still cannot be mounted, the device reboots instead of showing a black screen.

Also:
- The resize screen stays up until the resize has finished, with a hint on long runs. Before, it quit after 260 s and left a black screen while the card was still being written.
- The resize log is written to internal storage while the card is unmounted, so it survives a forced power-off. It is copied to `PortalOS/sd_expand.log` at the next boot.

### Audio
- PortalOS replaces the stock launcher, and with it the code that set up the audio path and unmuted the speaker. `runportal.sh` now does this at boot.
- **Volume keys** *(not yet confirmed on device)* are handled by `portal-powerd` and work in the XMB and in PPSSPP. They use 20 steps on the same mixer control and scale as the stock `keymon`, are remembered across reboots and show an on-screen volume bar.
- The speaker turns off while headphones are plugged in.

### USB file transfer (MTP)
- Turn it on in *Settings → System → USB File Transfer (MTP)* or in the VSH menu.
- The SD card stays mounted, so PortalOS keeps running while connected.
- Works with Windows Explorer and Linux file managers; on macOS use Android File Transfer or OpenMTP.
- Powered by uMTP-Responder (GPL-3.0). It is shipped unmodified as `PortalOS/bin/umtprd`, with its license and source revision in `PortalOS/licenses/`.
- Standby is skipped while MTP is on.
- The setting runs in the background and shows "Please wait…". Before, the UI could freeze while MTP was starting. Tested on device.

### OTA updates, stores, cover art
- **HTTPS fix.** The stock firmware ships no CA certificates (`/etc/ssl/certs` is empty), so every HTTPS request failed and the updater reported the repository as unreachable. PortalOS now ships Mozilla's CA bundle (`PortalOS/certs/cacert.pem`).
- **Clearer errors.** The update check now tells apart no internet, timeout, certificate problems, 404 (no release) and the GitHub rate limit.
- **Complete OTA packages.** They now also contain `.tmp_update/tg5050.sh`, `usb_mtp.sh`, `time_sync.sh`, the CA bundle and `umtprd`.
- **Note:** devices still on v0.2.1 cannot download this update over the air, because they lack the certificates. Flash the new SD image once; OTA works from then on.

### Date and time *(not yet tested on device)*
- The clock syncs over NTP as soon as there is internet. It retries every minute until it works, then resyncs every 6 hours, and the time is stored in the hardware clock.
- **Time zone setting** in *Settings → Theme & Display*. The default is Europe/Berlin, and daylight saving switches automatically.
- *Sync Time Now* triggers a sync manually.
- The stock firmware keeps local time in the system clock, so the time zone only takes effect after the first successful sync. Until then the clock is shown unchanged.

### Standby
- A short press on Power suspends to RAM. The next press wakes the device and is no longer taken as a second standby request.
- Holding Power for 2.5 s shuts down.
- The RGB LEDs, Wi-Fi and backlight are switched off for standby and restored on wake.

### UI and style
- **Background** redrawn as a wave gradient after xmb-menu-es-de, with layout constants taken from it.
- **Settings menu** reorganised into Theme & Display, Controls, Performance, RGB Lighting, Wi-Fi, Bluetooth, System Update, Storage, System, Restart and Shut Down. Value rows are changed with ←/→ or A.
- **Panels, dialogs and the VSH menu** restyled: dark surfaces, white focus highlight, rounded corners.
- **New font:** M PLUS 1p (SIL Open Font License). It replaces the bundled FOT-NewRodin font, which is proprietary and could not be redistributed.
- **Status bar:** sharp Wi-Fi, Bluetooth and battery icons; the letters in the help-bar buttons are centred.
- **New 128 px Wi-Fi and Bluetooth icons** in Settings, matching the other icons. Before, they were upscaled status bar icons, blurry and cut off.
- The theme is now applied at startup.

### For developers
- `scripts/build-umtprd.sh` cross-builds uMTP-Responder at a pinned revision.
- `scripts/update-cacert.sh` refreshes the CA bundle and checks its checksum.
- Vector sources for the new icons are in `assets-src/icons/`.
