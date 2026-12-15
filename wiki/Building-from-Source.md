# Building from Source & Troubleshooting

PortalOS is written in modern **C++20** with **SDL2**, **SDL2_ttf**, **SDL2_image**, **SDL2_mixer**, and **OpenGL ES 2.0/3.0**. You can preview the XMB directly on an Ubuntu desktop or cross-compile flashable SD images for the Trimui Smart Pro S (`TG5050` / `aarch64`).

---

## 1. Ubuntu PC Preview Build

```bash
git clone https://github.com/hagvalfar/PortalOS.git
cd PortalOS
./scripts/setup-dev-ubuntu.sh
./scripts/build-pc.sh
./build/pc/portal-xmb
```

---

## 2. Cross-Compiling for Trimui Smart Pro S (`TG5050`)

PortalOS uses the `ghcr.io/loveretro/tg5050-toolchain:latest` Docker image for reproducible `aarch64` builds:

```bash
./scripts/setup-cross-ubuntu.sh
newgrp docker

# Cross-compile portal-xmb and portal-powerd -> build/tg5050/
./scripts/build-tg5050.sh
```

---

## 3. Building Both Official SD Card Images

### PPSSPP 1.19.3 Edition (Stock SDL2)
```bash
./scripts/build-sd-image.sh
# Output: dist/PortalOS-TG5050-PPSSPP-1.19.3-SD.img
```

### PPSSPP 2.0 Edition (Static SDL3 + Mali KMSDRM)
```bash
# 1. Cross-compile static SDL3, SDL3_ttf, and PPSSPP v2.0 -> build/tg5050-ppsspp2/
./scripts/build-ppsspp2-tg5050.sh

# 2. Build the PPSSPP 2.0 SD card image
PORTAL_PPSSPP_DIR=build/tg5050-ppsspp2 ./scripts/build-sd-image.sh
# Output: dist/PortalOS-TG5050-PPSSPP-2.0-SD.img
```

### Building the OTA Update Package & Helper Assets
```bash
# Build the lightweight in-place OTA bundle + SHA-256 checksum
./scripts/build-ota-package.sh
# Output: dist/PortalOS-TG5050-OTA.tar.gz & .sha256

# Optional: rebuild uMTP-Responder or refresh Mozilla CA bundle
./scripts/build-umtprd.sh
./scripts/update-cacert.sh
```

### Compressing for Distribution (`.img.xz`)
```bash
xz -T0 -3 -c dist/PortalOS-TG5050-PPSSPP-1.19.3-SD.img > dist/PortalOS-v0.44-TG5050-PPSSPP-1.19.3.img.xz
xz -T0 -3 -c dist/PortalOS-TG5050-PPSSPP-2.0-SD.img > dist/PortalOS-v0.44-TG5050-PPSSPP-2.0.img.xz
```

### Logo, Bootscreens and Website

- `scripts/gen-logo.py` renders the logo set: emblem, launcher icon, README logos, `bootlogo.bmp`, and with `--bootscreens` the five bootscreens. It needs ImageMagick 7 and Firefox (headless screenshots).
- `scripts/build-site.sh` assembles the GitHub Pages site from `site/index.html`, `docs/screenshots/` and the logo; `--publish` pushes it to the `gh-pages` branch.

### Bundled Third-Party Files
```bash
# uMTP-Responder (USB file transfer, GPL-3.0) -> target/tg5050/umtprd/
./scripts/build-umtprd.sh

# Mozilla CA bundle for HTTPS (stock firmware ships none) -> target/tg5050/certs/cacert.pem
./scripts/update-cacert.sh
```
Both are committed, so you only need these scripts to update them. The SD image and OTA package include them automatically.

---

## 4. Troubleshooting & Logs

- **Main runtime log:** `/mnt/SDCARD/PortalOS/portal.log` — records boot flow, audio setup, SDL/GLES initialization, Wi-Fi/Bluetooth calls, NTP time sync, and PPSSPP launch exit codes.
- **Boot log:** `/mnt/SDCARD/PortalOS/logs/boot.log` — one line per boot step with the uptime in seconds (`runportal: start`, `audio ready`, `daemons started`, `wifi started`, `starting portal-xmb`, then `xmb: SDL ready`, `window ready`, `init done`, `first frame`, `library scanned: N games in … ms, … (media + apps … ms)`; `wifi started` runs in parallel and may appear later). If a boot hangs or is slow, the last line or the biggest gap shows the step. Crashes of `portal-xmb` are logged there with their exit code.
- **SD auto-resize log:** `/mnt/UDISK/portal_sd_expand.log` (internal storage, survives unmount/power-off) — automatically copied to `/mnt/SDCARD/PortalOS/sd_expand.log` on the next boot.
- **USB MTP log:** `/mnt/SDCARD/PortalOS/usb_mtp.log` — records configfs gadget setup and `umtprd` startup steps.
- **OTA update log:** `/mnt/SDCARD/PortalOS/ota.log` — every update check, download, checksum, staging and apply step with curl exit code, HTTP status and error text.
- **Clock sync log:** `/tmp/portal_time_sync.log` (lost at reboot).
- **Returning to Stock OS:** Power off and remove the MicroSD card. PortalOS's boot hook in `/usr/trimui/bin/runtrimui.sh` then starts the original launcher (`runtrimui-original.sh`). The internal rootfs is only touched by that small hook.
- **Game fails to start with Vulkan:** PortalOS automatically retries with **OpenGL ES** if Vulkan exits within 3 seconds, or you can switch the default backend in **VSH Menu (`SELECT`) → PPSSPP Backend**.
- **Linux SD card permissions after flashing:** Unplug and re-plug the SD card after flashing with balenaEtcher so your desktop automounter mounts the FAT32 partition with normal user write permissions.
