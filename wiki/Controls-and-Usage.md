# Controls & Daily Usage

PortalOS is designed around the physical Nintendo-style diamond layout of the **Trimui Smart Pro S** (`A` East, `B` South, `X` North, `Y` West), with an optional PlayStation icon mode (`✕ / ○ / △ / □`) in **Settings**.

---

## 1. Button Mapping (Trimui Smart Pro S)

| Trimui Button | XMB Action | In-Game (PPSSPP) |
|---|---|---|
| **D-Pad / Left Stick** | Navigate categories & items | PSP D-Pad / Analog Stick |
| **A** (East) | Confirm / Launch Game / Play | PSP Circle / Confirm (respects `Swap X/O`) |
| **B** (South) | Back / Cancel / Close Overlay | PSP Cross / Back |
| **X** (North) | Options (Scrape Cover / Refresh Store / Set Wallpaper) | PSP Triangle |
| **Y** (West) | Secondary action | PSP Square |
| **L1 / R1** | Switch XMB Category | PSP L / R Triggers |
| **SELECT** | Open **VSH Menu** (ARK-4 style) from any screen | PSP Select |
| **START** | Quick Launch / Play-Pause | PSP Start |
| **MENU** | Open **VSH Menu** from any screen | Open PPSSPP Pause / Settings Menu |
| **HOME** | Return to Home Screen (`OK` / `Cancel` popup) | Open PPSSPP Pause / Exit Menu (`--pause-menu-exit`) |

**Ports (PortMaster):** **MENU** ends a running port and returns to PortalOS. Most ports also quit with **SELECT + START**; the other buttons depend on the port.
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
   - **System** *(page)* — language (`English` / `Deutsch`), **USB File Transfer (MTP)**, System Information (version, IP, MAC, storage), rescan media & games, run the first-time setup again
   - **Restart** and **Shut Down**
2. **Photo** — Browse `/Pictures/` with thumbnails, fullscreen viewer with zoom/pan, and press **`X`** to **Set as Wallpaper**.
3. **Music** — Browse `/Music/` with folder/ID3 `APIC` album art, live spectrum visualizer, and background playback while navigating the XMB.
4. **Video** — Fullscreen hardware-accelerated video playback via `mpv` from `/Videos/`.
5. **Game** — Your PSP library (`/ISO` and `/PSP/GAME`), followed by installed PortMaster ports (`/Data/ports`).
6. **Store** — Built-in **Theme Store** (including 12 themes in the original PSP monthly colors), **App Store** (online catalog, `X` refreshes), **My Apps** (installed apps and services, Input Tester, Button Remapper; `X` opens the options of an app), and **Bootscreens** to choose the screen shown during the coldboot (*Emblem*, *Silhouette*, *Glass*, *Wave*, *Classic*).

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
