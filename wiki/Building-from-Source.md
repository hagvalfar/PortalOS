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

### Compressing for Distribution (`.img.xz`)
```bash
xz -T0 -3 -c dist/PortalOS-TG5050-PPSSPP-1.19.3-SD.img > dist/PortalOS-v0.2.0-TG5050-PPSSPP-1.19.3.img.xz
xz -T0 -3 -c dist/PortalOS-TG5050-PPSSPP-2.0-SD.img > dist/PortalOS-v0.2.0-TG5050-PPSSPP-2.0.img.xz
```

---

## 4. Troubleshooting & Logs

- **Main runtime log:** `/mnt/SDCARD/PortalOS/portal.log` — records boot flow, SDL/GLES initialization, Wi-Fi/Bluetooth calls, `fatresize` status, and PPSSPP launch exit codes.
- **Returning to Stock OS:** Simply power off and remove the MicroSD card — PortalOS never modifies the internal eMMC rootfs.
- **Game fails to start with Vulkan:** PortalOS automatically retries with **OpenGL ES** if Vulkan exits within 3 seconds, or you can switch the default backend in **VSH Menu (`SELECT`) → PPSSPP Backend**.
- **Linux SD card permissions after flashing:** Unplug and re-plug the SD card after flashing with balenaEtcher so your desktop automounter mounts the FAT32 partition with normal user write permissions.
