# PortalOS Patch Notes

## v0.42.1 (OTA Update)

### Volume bar in games
- Changing the volume in PPSSPP or another app now shows the volume bar. Before, the keys changed the volume but nothing appeared, because the bar was drawn only by the XMB.
- PortalOS now starts the stock on-screen display service (`trimui_osdd`) at boot. `portal-powerd` sends it the new level whenever the XMB is not running.
- In games it shows the PortalOS volume bar, the same one as in the XMB. *Not yet tested on device;* the first test version showed the stock Trimui bar instead.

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
- **Automatic date and time sync** over the internet, with a time zone setting. *Not yet tested on device.*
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
- The setting runs in the background and shows "Please wait…". Before, the UI could freeze while MTP was starting. *Not yet tested on device.*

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
