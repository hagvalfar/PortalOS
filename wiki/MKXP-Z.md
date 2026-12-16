# mkxp-z (RPG Maker XP / VX / VX Ace)

**mkxp-z** is a native, hardware-accelerated (`OpenGL ES 2.0`) **RPG Maker XP, VX, and VX Ace (RGSS 1 / 2 / 3)** player available directly in the PortalOS App Store for **Trimui Smart Pro S (`TG5050`)**, **Trimui Smart Pro (`TG5040`)**, and **Trimui Brick (`TG3040`)**.

![mkxp-z Standalone for PortalOS](https://raw.githubusercontent.com/hagvalfar/PortalOS/main/docs/img/mkxp-z-overview.png)

> **Looking for games?** Install the **[RPG Maker Game Catalog](RPG-Maker-Catalog)** from the PortalOS App Store to browse and download 25 curated RPG Maker XP/VX/Ace games (including popular Pokémon Essentials fangames & classic JRPGs/horror hits) directly onto your SD card!

Unlike heavier emulation layers, the PortalOS package ships a standalone `aarch64` binary of **mkxp-z `2.4.2`** with static **Ruby 3.1** and **OpenAL-Soft 1.23.1** (`GLIBC_2.28` compatible) tuned for Trimui handhelds with crisp pixel scaling and gamepad support.

---

## 1. Installation

1. Connect your handheld to Wi-Fi under **Settings → Wi-Fi Settings**.
2. Open **Store → App Store**.
3. Select **mkxp-z (RPG Maker XP/VX)** and install it.

---

## 2. Where to Put Games & RTP Files

Copy your RPG Maker games onto your SD card (via **USB File Transfer (MTP)** or a card reader):

| Path on SD Card | Content |
|---|---|
| `/Roms/RPGMaker/<GameName>/` | One subfolder per RPG Maker XP, VX, or VX Ace game |
| `/Bios/RPGMaker/RTP/` | Optional Run Time Package (RTP) files |
| `/Bios/RPGMaker/RTP/XP/` | Optional RPG Maker XP RTP |
| `/Bios/RPGMaker/RTP/VX/` | Optional RPG Maker VX RTP |
| `/Bios/RPGMaker/RTP/VXAce/` | Optional RPG Maker VX Ace RTP |

### Supported Game Formats

Each game subfolder in `/Roms/RPGMaker/<GameName>/` is recognized automatically if it contains at least one of the standard RPG Maker project/archive files:

- **RPG Maker XP (RGSS 1):** `Game.rxproj`, `Game.rgssad`, `Data/Scripts.rxdata`, or `Game.ini`
- **RPG Maker VX (RGSS 2):** `Game.rvproj`, `Game.rgss2a`, `Data/Scripts.rvdata`, or `Game.ini`
- **RPG Maker VX Ace (RGSS 3):** `Game.rvproj2`, `Game.rgss3a`, `Data/Scripts.rvdata2`, or `Game.ini`

> **Tip:** Many modern indie RPG Maker games (and fan games such as Pokémon Essentials projects) are self-contained and do **not** require an RTP. If a game complains about missing graphics or audio assets, place the matching RTP into `/Bios/RPGMaker/RTP/XP`, `/VX`, or `/VXAce`.

---

## 3. Launching Games (Direct *Game*-Tab Integration)

1. After copying games into `/Roms/RPGMaker/`, open **Store → My Apps → mkxp-z (RPG Maker XP/VX)** once.
2. mkxp-z scans `/Roms/RPGMaker/`:
   - If you have **1 game** installed, it launches immediately.
   - If you have **multiple games**, it automatically creates launch entries in `/Data/ports/<GameName>.sh` so every RPG Maker game appears **directly in the PortalOS *Game* tab**.
   - Stale entries for games you removed from `/Roms/RPGMaker/` are cleaned up automatically on the next scan.
3. From then on, launch any RPG Maker game straight from the **Game** tab.

> **Adding or removing games later?** Just run **Store → My Apps → mkxp-z (RPG Maker XP/VX)** once to refresh your *Game* tab list.

---

## 4. Per-Game Configuration (`mkxp.json`)

By default, PortalOS launches games with a tuned `mkxp.json`:

- Fullscreen with fixed aspect ratio (`fixedAspectRatio: true`)
- Crisp nearest-neighbor scaling (`smoothScaling: 0`, `smoothScalingDown: 0`, `bitmapSmoothScaling: 0`)
- VSync enabled (`vsync: true`) and fast path caching (`pathCache: true`)
- 16 concurrent sound effect channels (`SESourceCount: 16`)
- Automatic RTP search across `/Bios/RPGMaker/RTP` (`XP`, `VX`, `VXAce`)

If a specific game needs custom settings (for example smooth scaling, custom Ruby/RGSS overrides, or keybindings), place your own **`mkxp.json`** inside `/Roms/RPGMaker/<GameName>/mkxp.json` — the launcher detects it automatically and uses it instead of the default config.

---

## 5. Troubleshooting

- **Logs:** Check `PortalOS/logs/mkxp-z.log` and `PortalOS/logs/ports.log` over USB (MTP) if a game fails to start.
- **Missing graphics / audio:** Install the corresponding RPG Maker RTP into `/Bios/RPGMaker/RTP/<XP|VX|VXAce>`.
- **Windows DLL plugins:** Some RPG Maker games rely on Windows-only native `.dll` extensions (via `Win32API`). Pure RGSS / Ruby scripts run natively on Linux, while games that strictly require custom Windows DLLs may not work.
- **Exiting a game:** Press the **MENU** button (or the game's built-in quit option) to return cleanly to PortalOS.
