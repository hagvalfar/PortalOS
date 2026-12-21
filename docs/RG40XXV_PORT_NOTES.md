# Anbernic RG40XXV Port Notes (`rg40xxv`)

PortalOS brings **PortalRetro** as the default home screen to the **Anbernic RG40XXV** (following the PortalOS 4:3 UI rule).

## Hardware Overview

| Spec | Value |
|---|---|
| SoC | Allwinner H700 (`4× Cortex-A53 @ 1.5 GHz`, `aarch64`) |
| GPU | Mali-G31 MP2 (OpenGL ES 3.2, no Vulkan) |
| RAM | 1 GB LPDDR4 |
| Display | 4.0" IPS, `640×480` (4:3) |
| Controls | D-pad, single left analog stick (+ L3), A/B/X/Y, L1/L2/R1/R2, START, SELECT, MENU, Vol+/Vol−, Power |
| Storage | Dual microSD (`/mnt/mmc` OS card, `/mnt/sdcard` optional 2nd card) |
| Target UI | **PortalRetro** (`boot_ui=brick`, logical `1024×768` scaled cleanly to `640×480`) |

## Build Target

```bash
./scripts/build-rg40xxv.sh
```

CMake option: `-DPORTAL_TARGET_RG40XXV=ON` (defines `PORTAL_TARGET_RG40XXV=1`, `PORTAL_TARGET_H700=1`, `PORTAL_TARGET_4X3=1`).

- `portal_device_id()` returns `"rg40xxv"`.
- OTA verification expects `PortalOS-RG40XXV-OTA.tar.gz` and `PortalOS/ota_device.txt` = `rg40xxv`.
- `target/rg40xxv/runportal.sh` launches `portal-xmb` on top of a Linux / muOS base and handles exit `42` (RetroArch / ports) and `43` (apps).

## What Works / Next Verification Steps on Hardware

- [x] CMake target `PORTAL_TARGET_RG40XXV` & cross-compile script (`scripts/build-rg40xxv.sh`)
- [x] Device ID (`rg40xxv`), OTA guard, and `640×480` initial window size
- [x] Default home screen set to **PortalRetro** (`boot_ui=brick`)
- [x] Launcher & app runner skeleton (`target/rg40xxv/`)
- [ ] Verify KMSDRM / SDL2 video + Mali-G31 GLES2 context on RG40XXV hardware (muOS / Stock OS)
- [ ] Verify button mapping (single left stick, no right stick / R3, MENU button evdev code)
- [ ] Verify RetroArch binary & core paths on muOS / Stock OS
- [ ] Verify audio mixer (`alsa`), speaker/headphone jack switch, brightness sysfs, and standby/wake
- [ ] Verify Wi-Fi reconnect and battery percentage sysfs
- [ ] Build dedicated RG40XXV OTA & SD package once hardware tests pass
