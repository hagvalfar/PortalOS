# Supported ROM & Media File Formats

This page lists every file format automatically recognized by **PortalOS** across PSP games, media players, themes, and apps.

---

## 1. PSP Games (ROMs)

PortalOS scans `/ISO/` and `/Roms/PSP/` **recursively** (subfolders are supported) as well as `/PSP/GAME/` for EBOOT packages.

| Format | Extension | SD Card Folder(s) | Embedded Metadata & Artwork | Notes |
|---|---|---|---|---|
| **Uncompressed UMD ISO** | `.iso` | `/ISO/` or `/Roms/PSP/` | Reads `PARAM.SFO` (real title & Disc ID), `ICON0.PNG`, and fullscreen `PIC1.PNG` directly from the ISO | Best overall experience (instant metadata + full background art) |
| **Compressed ISO** | `.cso` | `/ISO/` or `/Roms/PSP/` | Title from filename; cover art fetched via background Libretro boxart scraper | Great space savings; fully supported by PPSSPP 1.19.3 & 2.0 |
| **Compressed Hunks of Data** | `.chd` | `/ISO/` or `/Roms/PSP/` | Title from filename; cover art fetched via background Libretro boxart scraper | Best compression ratio; fully supported by PPSSPP 1.19.3 & 2.0 |
| **PSP EBOOT / Homebrew** | `EBOOT.PBP` | `/PSP/GAME/<Folder>/EBOOT.PBP` | Title from parent folder name; cover art via background scraper | Ideal for PSP homebrew, demos, and PSN/PBP packages |

> **Tip (Boxart Scraper):** For `.cso`, `.chd`, or `.iso` games without an embedded `ICON0.PNG`, PortalOS automatically queries [Libretro Thumbnails](https://github.com/libretro-thumbnails/Sony_-_PlayStation_Portable) in the background when connected to Wi-Fi and caches the result under `/cache/<id>/boxart.png`. You can also press **`X`** on any game to trigger a manual cover scrape.

> **Other Systems:** Want to play PS1, GBA, SNES, N64, or native Linux ports? Install **RetroArch** or **PortMaster** directly from **Store → App Store**.

---

## 2. Media Players (Photo, Music, Video)

| Category | SD Card Folder | Supported Extensions | Artwork / Extra Features |
|---|---|---|---|
| **Photo** | `/Pictures/` | `.png`, `.jpg`, `.jpeg`, `.bmp`, `.webp` | Thumbnail preview in XMB, fullscreen zoom/pan, **Set as Wallpaper (`X`)** |
| **Music** | `/Music/` | `.mp3`, `.flac`, `.ogg`, `.wav`, `.m4a` | Embedded MP3 ID3v2.3/2.4 `APIC` album art, sidecar `<track>.jpg/png`, folder `cover/folder/album.jpg/png`, spectrum visualizer, background playback |
| **Video** | `/Videos/` | `.mp4`, `.mkv`, `.avi`, `.mov`, `.webm` | Fullscreen playback via `mpv` |

---

## 3. Themes & Apps

| Category | SD Card Folder | Supported Formats | Details |
|---|---|---|---|
| **Themes** | `/Themes/` | `.ptheme` (ZIP) or `/Themes/<id>/theme.json` | See [Theme Creation Guide](Theme-Creation-Guide) |
| **Ports** | `/Data/ports/` | `<name>.sh` + folder, installed by **PortMaster** | Listed in *Game* after the PSP games, with name and picture from the port's `gameinfo.xml` |
| **RPG Maker XP / VX / VX Ace** | `/Roms/RPGMaker/<Game>/` | RGSS 1/2/3 games (`Game.ini`, `.rxproj`/`.rvproj`/`.rvproj2`, `.rgssad`/`.rgss2a`/`.rgss3a`), optional RTP in `/Bios/RPGMaker/RTP` | Run natively via **mkxp-z** from the App Store; auto-registered in *Game* (see [mkxp-z](MKXP-Z)) |
| **Apps** | `/Apps/` | `.zip` or NextUI `.pak.zip` (`<AppId>/launch.sh` or `PortMaster.sh`) | See [App Store & App Packaging](App-Store-and-Packaging) |
