# PortalOS Sync

**PortalOS Sync `v1.1.1`** is an official App Store app for the **Trimui Smart Pro S (`TG5050`)**, **Trimui Smart Pro (`TG5040`)**, and **Trimui Brick (`TG3040`)** that lets you synchronize **PSP saves & states, RPG Maker saves (`XP`/`VX`/`VXAce`/`2000`/`2003`), music, pictures, themes, and PSP games/ISOs** directly between two PortalOS handhelds — or from a USB flash drive — with **no PC required**.

| Main Menu | Category Selection |
|---|---|
| ![PortalOS Sync Main Menu](https://hagvalfar.github.io/PortalOS/img/screenshots/portalsync-home.png) | ![PortalOS Sync Categories](https://hagvalfar.github.io/PortalOS/img/screenshots/portalsync-cats.png) |

---

## Installation

1. Open **Store → App Store** on both PortalOS devices.
2. Select **PortalOS Sync** and install it.
3. Launch it anytime from **Store → My Apps → PortalOS Sync** (PortalRetro: **Apps → PortalOS Sync**). With PortalRetro it uses the colours of your PortalRetro theme.

---

## Three Ways to Sync

### 1. Device-to-Device over Wi-Fi (Auto-Discovery — No IP Typing)
1. Make sure both handhelds are on the same Wi-Fi network.
2. On the **source handheld**, open **PortalOS Sync** and select **1. Share This Handheld (Host / Server)**.
   - It starts a streaming HTTP server on port `8765` and broadcasts a discovery beacon on UDP port `8766`.
3. On the **target handheld**, open **PortalOS Sync** and select **2. Sync From Another Handheld (Wi-Fi / USB-C)**.
   - Your other handheld appears automatically in the list. Press `A` to select it, toggle the categories you want, and choose **Start Sync Now**.

### 2. Direct USB-C Cable (`HOST` ↔ `DC`) — No Wi-Fi Needed
Both the Trimui Smart Pro (`TG5040`) and Smart Pro S (`TG5050`) have two USB-C ports:
- **Top port (`HOST`):** USB Host (for sticks, controllers, and acting as the host in a cable sync; does not charge).
- **Bottom port (`DC`):** Charging & USB Device/Gadget (OTG).

To sync directly over a USB-C cable:
1. Disable **USB File Transfer (MTP)** on both devices if active.
2. Connect a USB-C data cable from the **top `HOST` port** of the receiving handheld to the **bottom `DC` port** of the sharing handheld *(never `HOST` ↔ `HOST`)*.
3. On the **sharing handheld (`DC` port)**, select **1. Share This Handheld**. PortalOS Sync configures USB Ethernet (`10.77.0.2`) automatically when supported by the kernel.
4. On the **receiving handheld (`HOST` port)**, select **2. Sync From Another Handheld** — the peer shows up as **`USB-C: ... (10.77.0.2)`**.

### 3. Sync From a USB Flash Drive (Top `HOST` Port)
1. Plug a FAT32 or exFAT USB flash drive into the **top `HOST` port** (with standard PortalOS folders such as `ISO/`, `Music/`, `Pictures/`, `Themes/`, `PSP/SAVEDATA/`).
2. Open **PortalOS Sync** and select **3. Sync From USB Drive (Top HOST Port)**.
3. The drive is mounted read-only automatically, synced incrementally, and cleanly unmounted afterwards.

---

## What Gets Synced & Safety

| Category | Folders Synced | Default |
|---|---|---|
| **PSP Saves & States** | `/PSP/SAVEDATA`, `/PSP/PPSSPP_STATE`, `/.config/ppsspp/PSP/SAVEDATA`, `/.config/ppsspp/PSP/PPSSPP_STATE` | Enabled |
| **RPG Maker Saves (XP/VX/2K3)** | `/Roms/RPGMaker`, `/Roms/RPG2000`, `/Data/home/.local/share` *(smart filter: only `Save*.rxdata`, `Game*.rxdata`, `*.rvdata`, `*.rvdata2`, `*.lsd`, `*.sav`, `*.rpgsave` — skips `/Data/` engine assets)* | Enabled |
| **Music** | `/Music` | Enabled |
| **Pictures** | `/Pictures` | Enabled |
| **Themes** | `/Themes` | Enabled |
| **PSP Games / ISOs** | `/ISO`, `/PSP/GAME` | Optional (off by default) |

- **Incremental only:** PortalOS Sync compares file size and modification timestamp and only transfers **missing or newer** files.
- **Non-destructive:** It **never deletes** existing files on the receiving handheld.
- **Atomic writes:** Every file is downloaded to a `.part` temporary file first and renamed only after completing, so an interrupted transfer never corrupts saves or ROMs.
