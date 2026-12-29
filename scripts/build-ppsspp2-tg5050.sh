#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLCHAIN_IMAGE="${TG5050_TOOLCHAIN_IMAGE:-ghcr.io/loveretro/tg5050-toolchain:latest}"
PPSSPP_TAG="${PPSSPP_TAG:-v2.0}"
SRC_DIR="${ROOT_DIR}/vendor/ppsspp-src"
OUT_DIR="${ROOT_DIR}/build/tg5050-ppsspp2"

if ! command -v docker >/dev/null 2>&1; then
  echo "[PortalOS] Error: docker is required for TG5050 cross-compilation."
  exit 1
fi

mkdir -p "${ROOT_DIR}/vendor" "${OUT_DIR}"

if [[ ! -d "${SRC_DIR}/.git" ]]; then
  echo "[PortalOS] Cloning PPSSPP ${PPSSPP_TAG} (with submodules)..."
  git clone --depth 1 --branch "${PPSSPP_TAG}" --recurse-submodules --shallow-submodules \
    https://github.com/hrydgard/ppsspp.git "${SRC_DIR}"
else
  echo "[PortalOS] Using existing PPSSPP source in ${SRC_DIR}"
fi

echo "[PortalOS] Cross-compiling SDL3 + SDL3_ttf + PPSSPP ${PPSSPP_TAG} for TG5050 (aarch64)..."
docker run --rm \
  -v "${ROOT_DIR}:/workspace" \
  -w /tmp \
  "${TOOLCHAIN_IMAGE}" \
  bash -lc '
    set -euo pipefail
    SYSROOT=/opt/aarch64-nextui-linux-gnu/aarch64-nextui-linux-gnu/libc
    PREFIX=/tmp/sdl3-prefix
    mkdir -p "${PREFIX}/include" "${PREFIX}/lib/pkgconfig"

    # Provide standard gbm.h + gbm.pc + libEGL.so symlink inside sysroot backed by libmali.so.0
    ln -sf libmali.so "${SYSROOT}/usr/lib/libEGL.so"
    wget -q -O "${SYSROOT}/usr/include/gbm.h" \
      https://gitlab.freedesktop.org/mesa/mesa/-/raw/main/src/gbm/main/gbm.h
    cat > "${PREFIX}/lib/pkgconfig/gbm.pc" <<EOF
prefix=/usr
includedir=\${prefix}/include
libdir=\${prefix}/lib

Name: gbm
Description: Mali GBM wrapper for TG5050
Version: 21.0.0
Libs: -lmali
Cflags: -I\${includedir}
EOF
    cat > "${PREFIX}/lib/pkgconfig/libdrm.pc" <<EOF
prefix=/usr
includedir=\${prefix}/include
libdir=\${prefix}/lib

Name: libdrm
Description: Userspace interface to kernel DRM services
Version: 2.4.110
Libs: -ldrm
Cflags: -I\${includedir} -I\${includedir}/drm
EOF

    export PKG_CONFIG_PATH="${PREFIX}/lib/pkgconfig:${SYSROOT}/usr/lib/pkgconfig"
    export PKG_CONFIG_LIBDIR="${PREFIX}/lib/pkgconfig:${SYSROOT}/usr/lib/pkgconfig"

    CC_BIN=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-gcc
    CXX_BIN=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-g++
    STRIP_BIN=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-strip

    COMMON_CMAKE=(
      -G Ninja
      -DCMAKE_BUILD_TYPE=Release
      -DCMAKE_SYSTEM_NAME=Linux
      -DCMAKE_SYSTEM_PROCESSOR=aarch64
      -DCMAKE_C_COMPILER="${CC_BIN}"
      -DCMAKE_CXX_COMPILER="${CXX_BIN}"
      -DCMAKE_SYSROOT="${SYSROOT}"
      -DCMAKE_FIND_ROOT_PATH="${SYSROOT};${PREFIX}"
      -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER
      -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY
      -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY
      -DCMAKE_PREFIX_PATH="${PREFIX}"
      -DCMAKE_INSTALL_PREFIX="${PREFIX}"
    )

    echo "=== 1. Building static SDL3 (KMSDRM/Mali + ALSA + GLES + Vulkan) ==="
    git clone --depth 1 --branch release-3.2.8 https://github.com/libsdl-org/SDL.git /tmp/sdl3
    sed -i "/SDL_KMSDRM_SYM_OPT/s/KMSDRM_##fn = fn;/KMSDRM_##fn = NULL;/" /tmp/sdl3/src/video/kmsdrm/SDL_kmsdrmdyn.c
    cmake -S /tmp/sdl3 -B /tmp/sdl3-build "${COMMON_CMAKE[@]}" \
      -DSDL_UNIX_CONSOLE_BUILD=ON \
      -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
      -DSDL_KMSDRM=ON -DSDL_KMSDRM_SHARED=OFF \
      -DSDL_ALSA=ON -DSDL_ALSA_SHARED=OFF \
      -DSDL_OPENGLES=ON -DSDL_VULKAN=ON \
      -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF \
      -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_LIBUDEV=OFF \
      -DCMAKE_C_FLAGS="-I${PREFIX}/include -I${SYSROOT}/usr/include/drm"
    cmake --build /tmp/sdl3-build -j$(nproc)
    cmake --install /tmp/sdl3-build
    cp -r /tmp/sdl3/src/video/khronos/KHR /tmp/sdl3/src/video/khronos/EGL "${SYSROOT}/usr/include/"

    echo "=== 2. Building static SDL3_ttf ==="
    git clone --depth 1 --branch release-3.2.2 https://github.com/libsdl-org/SDL_ttf.git /tmp/sdl3_ttf
    cmake -S /tmp/sdl3_ttf -B /tmp/sdl3_ttf-build "${COMMON_CMAKE[@]}" \
      -DBUILD_SHARED_LIBS=OFF -DSDLTTF_SAMPLES=OFF -DSDLTTF_HARFBUZZ=OFF -DSDLTTF_PLUTOSVG=OFF \
      -DFREETYPE_INCLUDE_DIRS="${SYSROOT}/usr/include/freetype2" \
      -DFREETYPE_LIBRARY="${SYSROOT}/usr/lib/libfreetype.so"
    cmake --build /tmp/sdl3_ttf-build -j$(nproc)
    cmake --install /tmp/sdl3_ttf-build

    echo "=== 3. Building PPSSPP v2.0 (GLES + Vulkan VK_KHR_display) ==="
    git config --global --add safe.directory /workspace/vendor/ppsspp-src
    cd /workspace/vendor/ppsspp-src
    # Fix PPSSPP v2.0 SDL3 regression: DetermineVulkanWindowSystem() omits VK_USE_PLATFORM_DISPLAY_KHR
    if ! grep -q "WINDOWSYSTEM_DISPLAY" SDL/SDLUtil.cpp; then
      sed -i "/if (errorMessage) {/i #if defined(VK_USE_PLATFORM_DISPLAY_KHR)\n\tdesc->winsys = WINDOWSYSTEM_DISPLAY;\n\tdesc->data1 = nullptr;\n\tdesc->data2 = nullptr;\n\treturn true;\n#endif" SDL/SDLUtil.cpp
    fi
    if [ ! -f build-tg5050/build.ninja ] || ! grep -q "USE_VULKAN_DISPLAY_KHR:BOOL=ON" build-tg5050/CMakeCache.txt 2>/dev/null; then
      rm -rf build-tg5050
      cmake -S . -B build-tg5050 "${COMMON_CMAKE[@]}" \
        -DARM64=ON \
        -DUSING_GLES2=ON \
        -DUSING_EGL=OFF \
        -DUSING_X11_VULKAN=OFF \
        -DUSE_WAYLAND_WSI=OFF \
        -DUSE_VULKAN_DISPLAY_KHR=ON \
        -DUSE_FFMPEG=ON \
        -DUSE_DISCORD=OFF \
        -DOPENXR=OFF \
        -DUNITTEST=OFF \
        -DHEADLESS=OFF \
        -DUSE_SYSTEM_ZSTD=OFF \
        -DUSE_SYSTEM_SNAPPY=OFF \
        -DUSE_SYSTEM_LIBZIP=OFF \
        -DUSE_SYSTEM_LIBPNG=OFF \
        -DCMAKE_EXE_LINKER_FLAGS="-lmali -ldrm -lasound -lfreetype"
    fi
    cmake --build build-tg5050 --target PPSSPPSDL -j$(nproc)
    "${STRIP_BIN}" build-tg5050/PPSSPPSDL
    rm -rf /workspace/build/tg5050-ppsspp2/assets
    cp build-tg5050/PPSSPPSDL /workspace/build/tg5050-ppsspp2/PPSSPPSDL
    cp -r build-tg5050/assets /workspace/build/tg5050-ppsspp2/assets
    chmod +x /workspace/build/tg5050-ppsspp2/PPSSPPSDL
  '

echo "[PortalOS] PPSSPP ${PPSSPP_TAG} ready at: ${OUT_DIR}/PPSSPPSDL"
ls -lh "${OUT_DIR}/PPSSPPSDL"
