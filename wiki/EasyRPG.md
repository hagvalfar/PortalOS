# EasyRPG Player (RPG Maker 2000 / 2003)

**EasyRPG Player `0.8.1.1` (Standalone)** is a native, ultra-fast open-source interpreter for **RPG Maker 2000 (`RM2k`)** and **RPG Maker 2003 (`RM2k3`)** games, available in the PortalOS App Store for **Trimui Smart Pro S (`TG5050`)**, **Trimui Smart Pro (`TG5040`)**, and **Trimui Brick (`TG3040`)**.

![EasyRPG Player Standalone for PortalOS](https://raw.githubusercontent.com/hagvalfar/PortalOS/main/docs/img/easyrpg-overview.png)

---

## 1. Why Standalone EasyRPG?

- Built specifically for PortalOS (`aarch64`, max `GLIBC_2.17`, bundled `libpng12`, `libpixman`, `libsamplerate`, `libvorbis`, `libexpat`) so it runs identically on **TG5050, TG5040, and TG3040** — unlike generic nightly Libretro cores that require newer glibc (`2.38+`).
- Boots instantaneously with minimal RAM footprint, built-in **FmMidi** synthesizer (no external SoundFont needed), OGG/WAV audio, and an integrated game browser.

---

## 2. Installation

1. Connect to Wi-Fi under **Settings → Wi-Fi Settings**.
2. Open **Store → App Store**.
3. Install **EasyRPG Player (RM 2000/2003)**.
4. *(Optional)* Also install **[RPG Maker Game Catalog](RPG-Maker-Catalog)** to browse & download **20 German + 20 English RM2k/2k3 classics** directly on the device!

---

## 3. Folder Structure & RTP

Copy your unpacked RPG Maker 2000 / 2003 games into `/Roms/RPG2000/` on the SD card:

| Path on SD Card | Content |
|---|---|
| `/Roms/RPG2000/<GameName>/` | One subfolder per RM2k / RM2k3 game (must contain `RPG_RT.ldb` or `RPG_RT.ini`) |
| `/Bios/RPGMaker/RTP/2000/` | Optional RPG Maker 2000 Run Time Package (RTP) |
| `/Bios/RPGMaker/RTP/2003/` | Optional RPG Maker 2003 Run Time Package (RTP) |

---

## 4. Launching Games (Game-Tab Integration)

1. Open **Store → My Apps → EasyRPG Player (RM 2000/2003)** once.
2. EasyRPG scans `/Roms/RPG2000/`, registers every detected game as a direct launcher in `/Data/ports/<GameName>.sh` (so it appears right in PortalOS's **Game** tab), and opens EasyRPG's built-in game list.
3. From then on, launch any RM2k/RM2k3 game either directly from the **Game** tab or via EasyRPG's game browser.

---

## 5. Controls

| Button | Action |
|---|---|
| **D-Pad / Left Stick** | Move / Navigate menus |
| **A (Confirm)** | Decision / Interact |
| **B (Cancel)** | Cancel / Open in-game menu |
| **X / Y** | Shift / Fast-forward (configurable in EasyRPG settings) |
| **START / SELECT** | EasyRPG Quick Menu (Settings, Save/Load, Quit) |
| **MENU** | Exit back to PortalOS |

---

## 6. Troubleshooting

- **Missing sprites, tilesets, or music:** Many older RM2k/RM2k3 games (especially classic German games like *Vampires Dawn* or *Unterwegs in Düsterburg*) rely on the standard RPG Maker 2000/2003 RTP. Copy the RTP folders into `/Bios/RPGMaker/RTP/2000/` and `/Bios/RPGMaker/RTP/2003/`.
- **Garbled umlauts (`ä/ö/ü`):** Open EasyRPG's in-game menu (`F1` / `START`) → **Settings → Engine → Encoding** and select **Western European (1252)** for German/English games or **Japanese (932)** for Japanese titles.
