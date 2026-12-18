# Controls, Shortcuts & Daily Usage

PortalOS is designed around the Nintendo-style diamond layout of the Trimui handhelds (`A` East, `B` South, `X` North, `Y` West), with an optional PlayStation icon mode (`✕ / ○ / △ / □`) under **Settings → Controls → Button Prompt Icons**. Confirm and Back can be swapped, and every menu action can be remapped in the **Button Remapper**.

The same keys work in both home screens, the **XMB** and **[PortalRetro](PortalRetro)**.

---

## Shortcut overview

### Everywhere (menu and games)

| Keys | Action |
|---|---|
| **Power** (short press) | **Standby:** screen, lights and Wi-Fi off, the device sleeps. Press again to wake; Wi-Fi reconnects on its own. |
| **Power** (hold 2.5 s) | **Clean shutdown**, also out of a game that hangs. |
| **Vol + / Vol −** | Volume in 20 steps with an on-screen bar, remembered across reboots. |
| **START + Vol + / Vol −** | Brightness in 10 steps. |
| **FN switch** (Smart Pro S / Smart Pro) | Your quick action (mute, performance, RGB off, …), set under **Controls**. |

### In the menu (XMB and PortalRetro)

| Keys | XMB | PortalRetro |
|---|---|---|
| **D-pad / left stick** | Move through categories and items | Move; in long lists **Left / Right** jump a page |
| **A** / **B** | Confirm / back | Confirm / back |
| **L1 / R1** | Previous / next category | Previous / next tab |
| **X** | Options: reload cover, refresh store, set wallpaper, app menu | Options: app menu, delete a song, reload cover |
| **Y** | Secondary action | Sort the music list |
| **SELECT** / **MENU** | **VSH quick menu** from any screen | **Quick menu** (MENU) from any tab |
| **START** | Quick launch / play-pause | — |
| **HOME** (Smart Pro S) | Back to the home screen | — |
| **SELECT + START** (hold) | Leave the input tester | Leave the input tester |

### Music player (both home screens)

| Keys | Action |
|---|---|
| **L1 / R1** | Previous / next track |
| **Left / Right** | Seek −10 s / +10 s |
| **X** | Repeat / shuffle |
| **Y** | EQ preset (5 presets) |
| **Up / Down** | Change the visualizer |
| **SELECT** | Key lock with the screen off (pocket mode) |

### Photo viewer

| Keys | Action |
|---|---|
| **L1 / R1** | Zoom out / in (PortalRetro) |
| **D-pad** | Pan |
| **X** | Set as wallpaper (XMB) |

### In games and apps

| Where | Keys | Action |
|---|---|---|
| **PSP (PPSSPP)** | **MENU** | PPSSPP pause menu |
| **PSP (PPSSPP)** | **MENU** (hold 1.5 s) | Save a state and return to PortalOS |
| **PSP (PPSSPP)** | **HOME** (Smart Pro S) | PPSSPP pause / exit menu |
| **Ports (PortMaster, OldBits)** | **MENU** | End the port and return to PortalOS |
| **Ports (PortMaster)** | **SELECT + START** | Quits most ports; other buttons depend on the port |
| **RPG Maker XP/VX/Ace ([mkxp-z](MKXP-Z))** | **START** / **SELECT** | Game menu / F5 |
| **RPG Maker (mkxp-z, EasyRPG)** | **MENU** | End the game and return to PortalOS |
| **RetroArch (PortalRetro games)** | **MENU** | RetroArch menu |
| **RetroArch** | **SELECT + START** | Quit the game |
| **RetroArch** | **SELECT + R1 / L1** | Save / load state |
| **RetroArch** | **SELECT + Right / Left** | Save slot + / − |
| **RetroArch** | **SELECT + R2** / **SELECT + L2** | Fast forward / rewind |
| **Pocket Controller** | **SELECT + START** | Quit |
| **PICO-8** | **START** → *shutdown pico-8* | Quit |

---

## 1. Button Mapping in the XMB (Trimui Smart Pro S)

| Trimui Button | XMB Action | In-Game (PPSSPP) |
|---|---|---|
| **D-Pad / Left Stick** | Navigate categories & items | PSP D-Pad / Analog Stick |
| **A** (East) | Confirm / Launch Game / Play | PSP Circle / Confirm (respects `Swap X/O`) |
| **B** (South) | Back / Cancel / Close Overlay | PSP Cross / Back |
| **X** (North) | Options (Reload Cover / Refresh Store / Set Wallpaper) | PSP Triangle |
| **Y** (West) | Secondary action | PSP Square |
| **L1 / R1** | Switch XMB Category | PSP L / R Triggers |
| **SELECT** | Open **VSH Menu** (ARK-4 style) from any screen | PSP Select |
| **START** | Quick Launch / Play-Pause | PSP Start |
| **MENU** | Open **VSH Menu** from any screen | PPSSPP pause menu; hold 1.5 s: save state and quit |
| **HOME** | Return to Home Screen (`OK` / `Cancel` popup) | Open PPSSPP Pause / Exit Menu (`--pause-menu-exit`) |
| **FN Switch** | Configurable quick action (Mute, Performance, RGB Off, etc.) | Configurable quick action |
| **Power (Short Press)** | **Standby / Suspend** (blanks screen, turns off RGB rings and Wi-Fi, suspends SoC; press again to wake) | **Standby / Suspend** |
| **Power (Hold ≥ 2.5s)** | **Clean Shutdown** | **Clean Shutdown** |
| **Volume + / −** | Volume (20 steps, on-screen bar, remembered across reboots) | Volume (same bar as in the XMB) |

> **Tip:** You can switch the bottom navigation bar symbols between **Trimui (`A / B / X / Y`)** and **PlayStation (`✕ / ○ / △ / □`)** under **Settings → Controls → Button Prompt Icons**.

---

## 2. XMB Categories

PortalOS uses a streamlined 6-category PSP XMB layout with zero legacy PSN/UMD clutter:

1. **Settings** — grouped like the PS3/PSP settings column. Entries marked *(page)* open a list where **Left/Right** (or **Confirm**) changes the focused value:
   - **Theme & Display** *(page)* — monthly XMB colors, game background (`PIC1.PNG`), skip coldboot / gameboot, 12h/24h clock, **time zone** and **Sync Time Now**, battery percentage, CPU profile in the status bar
   - **Controls** *(page)* — swap Confirm/Back, button prompt icons (Trimui `A / B / X / Y` or PlayStation `✕ / ○ / △ / □`), FN switch action
   - **Performance & PPSSPP** *(page)* — CPU profile, fan mode, PPSSPP graphics backend & render resolution, automatic cover scraper
   - **RGB Lighting** *(page)* — joystick ring mode, color preset and brightness
   - **Wi-Fi** (with On-Screen Keyboard), **Bluetooth**, **System Update**, **Storage**
   - **System** *(page)* — language (8 languages: English, Deutsch, Español, Français, Italiano, Português, Polski, 日本語), **Boot Interface** (XMB or PortalRetro), **USB File Transfer (MTP)**, System Information (version, IP, MAC, storage), rescan media & games, run the first-time setup again
   - **Restart** and **Shut Down**
2. **Photo** — Browse `/Pictures/` with thumbnails, fullscreen viewer with zoom/pan, and press **`X`** to **Set as Wallpaper**.
3. **Music** — Browse `/Music/` with folder/ID3 `APIC` album art, live spectrum visualizer, and background playback while navigating the XMB.
4. **Video** — Fullscreen hardware-accelerated video playback via `mpv` from `/Videos/`.
5. **Game** — Your PSP library (`/ISO` and `/PSP/GAME`), followed by installed ports (`/Data/ports`: PortMaster, OldBits Hub, RPG Maker games, Dreamcast and NDS stubs).
6. **Store** — Built-in **Theme Store** (including 12 themes in the original PSP monthly colors), **App Store** (online catalog, `X` refreshes), **My Apps** (installed apps and services, Input Tester, Button Remapper; `X` opens the options of an app), and **Bootscreens** to choose the screen shown during the coldboot (21 designs, from *Emblem*, *Silhouette*, *Glass*, *Wave* and *Classic* to *CRT Scanline Rainbow*, *80s Synthwave*, *Pocket Olive* and *Arcade Neon*).

| | |
|---|---|
| ![Settings](https://hagvalfar.github.io/PortalOS/img/screenshots/settings.png) | ![Theme & Display page](https://hagvalfar.github.io/PortalOS/img/screenshots/display.png) |
| Settings category | A settings page (Theme & Display) |
| ![Theme Store](https://hagvalfar.github.io/PortalOS/img/screenshots/themestore.png) | ![Bootscreens](https://hagvalfar.github.io/PortalOS/img/screenshots/bootscreens.png) |
| Theme Store | Store → Bootscreens |
| ![App Store](https://hagvalfar.github.io/PortalOS/img/screenshots/appstore.png) | ![My Apps](https://hagvalfar.github.io/PortalOS/img/screenshots/myapps.png) |
| Store → App Store | Store → My Apps (with a running service) |

---

## 3. VSH Menu (`SELECT` / `MENU`)

![VSH menu](https://hagvalfar.github.io/PortalOS/img/screenshots/vsh.png)

Press **`SELECT`** or **`MENU`** on any XMB screen (including Settings pages and stores) to open the ARK-4-inspired VSH overlay. The help bar at the bottom shows `MENU / SELECT: VSH`.

- **CPU Profile:** `Powersave`, `Balanced`, `Performance`, `Max`
- **Fan Mode:** `Quiet`, `Auto`, `Performance`
- **PPSSPP Backend:** `Vulkan` (default, with automatic OpenGL ES fallback) or `OpenGL ES`
- **Internal Resolution:** `1× PSP`, `2× PSP`, `3× PSP`
- **Swap Confirm/Cancel (`A`/`B`):** Toggle confirm/back orientation
- **Skip Coldboot:** Toggle the boot animation
- **USB File Transfer:** Connect to a PC over MTP (see below)
- **Restart / Shut Down:** Clean power management

---

## 4. Built-in Input Tester & Button Remapper

Both utilities are located under **Store → My Apps**:

- **Input Tester:** Visual layout of the Trimui Smart Pro S showing live presses for D-Pad, `A/B/X/Y`, `L1/R1/L2/R2/L3/R3`, both analog sticks, `SELECT`, `START`, `MENU`, `HOME`, plus raw SDL button IDs.
- **Button Remapper:** Rebind any XMB action (`Confirm`, `Cancel`, `Options`, `Square`, `L1`, `R1`, `VSH Menu`, `Start`, `Home`, `Menu`, `FN`) interactively. Custom bindings are saved persistently to `/mnt/SDCARD/PortalOS/keyremap.conf`.

---

## 5. Wi-Fi, Bluetooth, Storage Management & OTA Updates

- **Wi-Fi:** Open **Settings → Wi-Fi**, scan for networks, and enter the password using the built-in On-Screen Keyboard. Your IP and MAC address are displayed under **Settings → System → System Information**.
- **Bluetooth:** Pair Bluetooth headphones or controllers under **Settings → Bluetooth**.
- **Storage Management:** Open **Settings → Storage** for a color-coded breakdown of your SD card (PSP Games, Music, Videos, Photos, Apps & Emulators, System & Themes, Cover Cache, Other, and Free Space) with one-click **Rescan**, **Clear Cover Cache**, and **Clear OTA Cache** actions.
- **In-Place OTA Updates:** Open **Settings → System Update**, check for updates, and select **Download & Install**. PortalOS downloads `PortalOS-TG5050-OTA.tar.gz` (~4 MB), verifies its SHA-256 checksum and archive integrity, applies the update safely with automatic rollback protection, and restarts straight into the new version — preserving all your ROMs, saves, settings, and PPSSPP edition (`1.19.3` or `2.0`). If the check fails, the message says why (no internet, certificate problem, release not found, GitHub rate limit). Devices still on v0.2.1 lack the CA certificates for HTTPS and need the new SD image flashed once.

---

## 6. Audio & Volume

- The **volume keys** work everywhere. In the XMB a volume bar appears at the top; during games the same bar is shown over the game. The level is remembered across reboots.
- Plugging in **headphones** turns the speaker off; unplugging turns it back on.

---

## 7. USB File Transfer (MTP)

1. Open **Settings → System → USB File Transfer (MTP)** (or the VSH menu) and switch it on. The entry shows *Please wait…* while the connection is set up.
2. Connect the device to your PC or laptop with a USB-C data cable. It appears as **Smart Pro S** with the storage **SD Card**.
   - Windows: Explorer, no driver needed. Linux: any file manager (GVFS/KDE). macOS: Android File Transfer or OpenMTP.
3. Switch it off again before unplugging. Standby is disabled while MTP is on.

The SD card stays mounted, so PortalOS keeps running while you copy files. If it does not start, `PortalOS/usb_mtp.log` on the card shows the last step reached.

---

## 8. Date & Time

- As soon as the device has internet (Wi-Fi), PortalOS sets the clock over NTP and stores it in the hardware clock. It retries every minute until it succeeds and resyncs every 6 hours.
- Choose your **time zone** under **Settings → Theme & Display → Time Zone** (default: Berlin; daylight saving is automatic). **Sync Time Now** forces a sync.
- The stock firmware keeps local time in the clock, so the time zone takes effect after the first successful sync; until then the clock is shown unchanged.
