# Installation & Flashing

This guide covers flashing a ready-made PortalOS SD card image for the **Trimui Smart Pro (`TG5040`)** or **Trimui Smart Pro S (`TG5050`)**, as well as preparing a brand-new `TG5050` that has no stock OS installed yet.

> **Warning:** Always match the image to your hardware — use `TG5040` images on the **Trimui Smart Pro** and `TG5050` images on the **Trimui Smart Pro S**. Never flash one device's image onto the other.

---

## 1. Prerequisites (If Your TSPS Has No Internal OS)

PortalOS boots directly from your MicroSD card on top of Trimui's official `TG5050` eMMC Linux base (`v1.0.1`). If your device is completely empty or won't boot:

1. Download the official Trimui Smart Pro S **SD Recovery Image** (`sd_recovery_tg5050_smart_pro_S_v1.0.1_20251218.7z`).
2. Extract it and flash the `.img` onto a spare MicroSD card using **balenaEtcher** or `dd`.
3. Power off the TSPS completely (hold Power for **20 seconds**).
4. Insert the recovery SD card and plug in a **USB-C power cable** (do not press any buttons).
5. Wait for the green progress bar to finish and the device to power off automatically.
6. Remove the recovery card — the `TG5050` base OS is now installed on internal eMMC.

---

## 2. Flashing PortalOS to Your Main MicroSD Card

1. Download the matching edition for your device from **[GitHub Releases](https://github.com/hagvalfar/PortalOS/releases)**:
   - **Trimui Smart Pro (`TG5040`):** `PortalOS-v0.50.0-TG5040-PPSSPP-2.0.img.xz`
   - **Trimui Smart Pro S (`TG5050`):** `PortalOS-v0.44-TG5050-PPSSPP-1.19.3.img.xz` or `PortalOS-v0.44-TG5050-PPSSPP-2.0.img.xz` (then update via **Settings → System Update** to `v0.50.0`)
2. Open **[balenaEtcher](https://etcher.balena.io/)**, select the `.img.xz` file directly (no need to extract it first), select your MicroSD card, and click **Flash**.
3. **Linux Users:** Unplug and re-plug the SD card after flashing so your desktop automounter mounts the FAT32 partition with normal user write permissions (no `sudo` required to copy ROMs/media).
4. Insert the SD card into your Trimui Smart Pro S and power it on. PortalOS boots automatically via `.tmp_update/updater`.
   - On the first boot PortalOS installs a small boot hook as `/usr/trimui/bin/runtrimui.sh` (the original is kept as `runtrimui-original.sh`). Without a PortalOS card, the hook starts the original stock launcher, so removing the card returns to Stock OS.
   - PortalOS also stores the volume level and the clock-sync marker in the internal `/mnt/UDISK` storage.

---

## 3. First-Run Setup Wizard & Automatic SD Resize

On the very first boot, PortalOS guides you through a 7-step Setup Wizard:

1. **Language:** English (default) or German
2. **Wi-Fi (Optional):** Scan nearby networks and enter passwords with the built-in On-Screen Keyboard
3. **OTA Update Check:** Check GitHub Releases for newer PortalOS versions
4. **Date, Time & Clock Format:** Set date/time and choose 24h or 12h clock
5. **Theme:** Choose your starting XMB wave theme
6. **Optional Apps:** Optionally pre-install **PortMaster** and **RetroArch** (can also be installed later in **Store → App Store**)
7. **Controls Overview:** Quick summary of all Trimui Smart Pro S buttons

### Automatic FAT32 Partition Expansion (SD Card Resize)
Immediately after finishing the Setup Wizard, PortalOS displays a visual progress overlay and runs a bundled static `aarch64` `fatresize` to expand the FAT32 partition from 2.2 GB to **100% of your SD card** (e.g., 32 GB, 64 GB, 128 GB, 256 GB):

- **Safe RAM execution:** Boot scripts re-exec from `/tmp` and stop input, power, and Wi-Fi daemons before unmounting the card, ensuring the card is never busy during resize.
- **Symlink & libparted-safe sizing:** Automatically resolves `/mnt/SDCARD` → `/mnt/sdcard/mmcblkXp1` and aligns the partition end to the last full MiB strictly below the last sector of the card.
- **No timeout on large cards:** The progress overlay stays visible until `fatresize` finishes (even on 256 GB cards where writing the new FAT takes longer). Do **not** power off during resize!
- **Robust remount & persistent log:** After resizing, PortalOS recreates the device node (`mdev -s`), retries mounting up to 10 times, and reboots cleanly if the kernel needs a fresh partition table read. During unmount, the log is written to internal storage (`/mnt/UDISK/portal_sd_expand.log`) and copied to `/mnt/SDCARD/PortalOS/sd_expand.log` on the next boot.
- **Re-running the resize:** The result is logged to `PortalOS/sd_expand.log`. To run it again (e.g. after moving to a bigger card), delete `PortalOS/.sd_expanded` and run **Settings → System → Run First-Time Setup**.

---

## 3b. Copying Games & Media via USB File Transfer (MTP)

Starting with **`v0.42`**, you don't even have to remove the SD card to copy games, music, videos, or themes:

1. Plug your Trimui Smart Pro S into your PC/laptop via USB-C.
2. Enable **Settings → System → USB File Transfer (MTP)** (or toggle it in the **VSH Menu**).
3. Browse the SD card directly in **Windows Explorer** or **Linux File Managers** (on macOS, use *Android File Transfer* or *OpenMTP*) while PortalOS keeps running!
4. Standby is automatically paused while MTP is active. If anything fails, check `/mnt/SDCARD/PortalOS/usb_mtp.log`.

---

## 4. SD Card Folder Layout

Copy your games, media, and custom themes into the following folders on the SD card root (`/mnt/SDCARD/`):

| Folder | Contents |
|---|---|
| `/ISO/` | PSP games (`.iso`, `.cso`, `.chd`) |
| `/PSP/GAME/` | PSP Homebrew / EBOOT games (`EBOOT.PBP`) |
| `/PSP/SAVEDATA/` | PSP game save files |
| `/Music/` | Audio files (`.mp3`, `.flac`, `.ogg`, `.wav`, `.m4a`) |
| `/Videos/` | Video files (`.mp4`, `.mkv`, `.avi`, `.mov`, `.webm`) |
| `/Pictures/` | Photos & wallpapers (`.png`, `.jpg`, `.jpeg`, `.bmp`) |
| `/Themes/` | Local custom themes (`/Themes/<id>/theme.json`) |
| `/PortalOS/apps/` | Apps installed from the App Store (`/PortalOS/appdata/` holds their data, `/PortalOS/logs/` their logs) |
| `/Apps/` | Stock TrimUI apps and apps of the old (v0.44.1 and earlier) store |
| `/PortalOS/` | PortalOS binaries, `portal.conf`, `keyremap.conf`, `portal.log` |

> **Tip:** PortalOS automatically reads `PARAM.SFO`, `ICON0.PNG`, and `PIC1.PNG` directly from PSP `.iso` files and scrapes missing cover art in the background when connected to Wi-Fi.

---

## 5. Bootscreens and the Device Boot Logo

**PortalOS bootscreen (no setup needed):** *Store → Bootscreens* chooses the screen PortalOS shows during its coldboot: *Emblem* (default), *Silhouette*, *Glass*, *Wave* or *Classic*. The choice is stored as `bootscreen=` in `portal.conf`. It is not shown when *Skip Coldboot* is on.

**Power-on logo (optional):** the very first logo after switching on comes from the bootloader, not from PortalOS. It is `bootlogo.bmp` on the internal **boot-resource** partition (`/dev/mmcblk0p1`, FAT); the stock one is the 396×66 TRIMUI logo. **Settings → System → Power-On Logo** switches between *PortalOS* and *Original (Trimui)*; press **A** twice to confirm. The new logo appears at the next power-on.

What the switch does (`PortalOS/install_bootlogo.sh install | restore | status`):
- touches only `bootlogo.bmp` and only on the partition named `boot-resource`
- copies the stock logo to `PortalOS/backup/bootlogo.stock.bmp` on the SD card before the first change
- accepts only 24-bit uncompressed BMPs up to 1280×720 (the PortalOS logo is 448×252)
- writes the new file next to the old one, verifies it, then renames it; if anything is off, nothing is changed
- logs to `PortalOS/bootlogo.log`

Keep the backup file: it is what *Original* restores. A logo the bootloader cannot show only leaves the screen black for a moment; the device still boots.
