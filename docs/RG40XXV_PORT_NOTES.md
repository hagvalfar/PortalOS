# Anbernic RG40XXV Port Notes (`rg40xxv` / `muOS`)

PortalOS brings **PortalRetro** as the default home screen to the **Anbernic RG40XXV** on top of **`muOS`** (following the PortalOS 4:3 UI rule).

## Hardware Overview

| Spec | Value |
|---|---|
| SoC | Allwinner H700 (`4× Cortex-A53 @ 1.5 GHz`, `aarch64`) |
| GPU | Mali-G31 MP2 (OpenGL ES 3.2, no Vulkan) |
| RAM | 1 GB LPDDR4 |
| Display | 4.0" IPS, `640×480` (4:3) |
| Controls | D-pad, single left analog stick (+ L3), A/B/X/Y, L1/L2/R1/R2, START, SELECT, MENU, Vol+/Vol−, Power |
| Base OS | **`muOS`** (`/mnt/mmc` OS card, `/mnt/sdcard` optional 2nd card) |
| Default UI | **PortalRetro** (`boot_ui=brick`, logical `1024×768` scaled cleanly to `640×480`) |

## Build & Package

```bash
# 1. Cross-compile portal-xmb & portal-powerd for RG40XXV (H700 / aarch64)
RG40XXV_USE_DOCKER=1 ./scripts/build-rg40xxv.sh

# 2. Package installable muOS bundle
./scripts/package-rg40xxv-muos.sh
```

Output:
- `dist/PortalOS-v1.0.0-RG40XXV-muOS.tar.gz` (+ `.sha256`)

## Installing on `muOS`

1. Extract `PortalOS-v1.0.0-RG40XXV-muOS.tar.gz` directly onto the root of your `muOS` SD card (`/mnt/mmc/`):
   ```sh
   tar -xzf PortalOS-v1.0.0-RG40XXV-muOS.tar.gz -C /mnt/mmc/
   ```
   This installs:
   - `/mnt/mmc/PortalOS/` (`bin/`, `assets/`, `certs/`, `runportal.sh`, `launch_retro.sh`, `app_runner.sh`)
   - `/mnt/mmc/MUOS/application/PortalOS/mux_launch.sh`
2. On the RG40XXV: open **Applications → PortalOS** inside `muOS`.
3. Optional auto-boot: once hardware tests pass, `runportal.sh` can be configured as the startup action in `muOS` settings.

## Logs & Debugging

- UI log: `/mnt/mmc/PortalOS/logs/portal.log`
- RetroArch log: `/mnt/mmc/PortalOS/logs/retro.log`
- Per-app logs: `/mnt/mmc/PortalOS/logs/<app-id>.log`

## Status & Hardware Verification Checklist

- [x] Official base OS decided: **`muOS`**
- [x] CMake target `PORTAL_TARGET_RG40XXV` (`PORTAL_TARGET_H700`, `PORTAL_TARGET_4X3`)
- [x] Device ID (`rg40xxv`), OTA guard, and `640×480` initial window size
- [x] Default home screen set to **PortalRetro** (`boot_ui=brick`)
- [x] `muOS` launcher (`target/rg40xxv/runportal.sh`), RetroArch launcher (`target/rg40xxv/launch_retro.sh`), and `mux_launch.sh`
- [x] `scripts/package-rg40xxv-muos.sh` bundle packager
- [ ] First boot test on RG40XXV (`muOS` Applications → PortalOS): KMSDRM + Mali-G31 GLES2 rendering at `640×480`
- [ ] Verify button mapping (single left stick, no right stick/R3, MENU button code)
- [ ] Verify RetroArch core paths (`/mnt/mmc/MUOS/core/*_libretro.so`) & Quick Resume
- [ ] Verify ALSA audio, headphone jack switching, brightness sysfs, and standby/wake
- [ ] Verify Wi-Fi reconnect and battery indicator
