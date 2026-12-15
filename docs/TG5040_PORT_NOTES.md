# Trimui Smart Pro (`TG5040`) — Port Reference & PPSSPP 2.0 Notes

Reference document for the upcoming **PortalOS `v0.6` (`TG5040` / Trimui Smart Pro)** port.

## Primary PPSSPP 2.0 Upstream Reference (PowerVR GE8300)

- **Repository:** [JuggyMcNutty/ppsspp-powervr-handhelds](https://github.com/JuggyMcNutty/ppsspp-powervr-handhelds) (default branch: `trimui`)
- **Trimui README:** [trimui/README.md](https://github.com/JuggyMcNutty/ppsspp-powervr-handhelds/blob/trimui/trimui/README.md)
- **Prebuilt Releases:** [GitHub Releases](https://github.com/JuggyMcNutty/ppsspp-powervr-handhelds/releases)

### Target Hardware & OS (`TG5040`)
- **SoC:** Allwinner A133P (4x Cortex-A53)
- **GPU:** PowerVR Rogue GE8300
- **OS / ABI:** TinaLinux, `glibc 2.33` (max symbol version `GLIBC_2.33`), **fbdev only (no KMS)**
- **RAM:** 1 GB on retail Trimui Smart Pro units (**zram is important** — PPSSPP 2.0 frontend peak RSS + GPU share can reach ~1.2 GB in heavy scenes and swaps into zram)

### Deliverables from `ppsspp-powervr-handhelds`
- **`PPSSPPSDL_TrimUI`**: single binary with SDL3 (`3.4.22` + `pvrfb` driver patch), `SDL3_ttf`, FreeType, HarfBuzz, and `libstdc++`/`libgcc` statically linked.
  - Only dynamic dependencies: `glibc` (`<= GLIBC_2.33`), `libEGL.so.1`, `libGLESv2.so.2` (Vulkan loaded at runtime via `dlopen` using `VK_KHR_display`).
- **`assets/`**: PPSSPP 2.0 assets (required; older 1.x assets lack the 2.0 UI atlas and fonts).
- **Vulkan stutter fix included:** Fixes the Vulkan stutter seen in older spruceOS 1.20 builds; Vulkan is the default backend.

### Build Flow (No Container Required)
Host requirements: `cmake`, `ninja`, `git`, `curl`, `sshpass`.

```sh
git clone --recurse-submodules -b trimui https://github.com/JuggyMcNutty/ppsspp-powervr-handhelds
cd ppsspp-powervr-handhelds
trimui/setup-sysroot.sh   # Bootlin aarch64 GCC 10.3 / glibc 2.33 + TrimUI tg5040 SDK (EGL/GLES/ALSA)
trimui/build-sdl3.sh      # Static SDL3 + pvrfb driver + SDL3_ttf into sysroot
trimui/build-ppsspp.sh    # Builds PPSSPP 2.0 with LTO -> trimui/work/dist/
```

Key CMake flags used:
- `USING_GLES2=ON USING_EGL=OFF USING_FBDEV=ON` (GLES via SDL's EGL / `pvrfb`)
- `VULKAN=ON USE_VULKAN_DISPLAY_KHR=ON` (Vulkan via `VK_KHR_display`)
- `USING_X11_VULKAN=OFF USE_WAYLAND_WSI=OFF PPSSPP_NO_X11=ON`
- `HANDHELD_SIGNALS=ON` (`SIGUSR1` save-and-quit ~1 s, `SIGUSR2` pause menu)
- `-static-libstdc++ -static-libgcc`

### Recommended PortalOS `TG5040` Runtime & PPSSPP Defaults
- **CPU Governor:** Always use **Performance** (or Overclock) for PSP — never a "Smart" / powersave governor (heavy games are CPU-bound on Cortex-A53).
- **zram:** Enable zram on 1 GB retail `TG5040` units so heavy games do not OOM.
- **Gamepad:** Detected as `"Xbox 360 Controller"` (same keycodes as SDL2); ALSA audio works out of the box.
- **Recommended `ppsspp.ini` defaults for `TG5040`:**
  - `GraphicsBackend = 3` (`VULKAN` — OpenGL `0` remains available as fallback)
  - `InternalResolution = 1` (1x native PSP resolution; unlike TG5050 which defaults to 2x)
  - `FrameSkip = 0`, `AutoFrameSkip = False`
  - `InflightFrames = 3` (never set to `1` on GL — costs ~25% speed)
  - `CPUSpeed = 0` (auto/accurate — locking to 111 MHz hurts games like Crash Tag Team Racing)
  - `SkipGPUReadbackMode = 0` (accurate — skipping readbacks gives no measured speed gain)
- **Shader cache note:** First-time Vulkan pipeline compiles take 40–400 ms on GE8300 until `PSP/SYSTEM/CACHE/*.vkshadercache` warms up.
