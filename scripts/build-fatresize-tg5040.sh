#!/usr/bin/env bash
# Builds a static fatresize for the TG5040 (Trimui Smart Pro, Linux 4.9).
# The TG5050 binary is linked against a glibc that requires Linux >= 5.15
# ("FATAL: kernel too old" on the TG5040), so it is rebuilt here with the
# TG5040 toolchain: util-linux libuuid/libblkid -> parted (libparted,
# libparted-fs-resize) -> fatresize. Those libraries are linked statically,
# glibc dynamically: the toolchain's static glibc requires Linux >= 4.19,
# the firmware's own glibc runs on the TG5040's 4.9 kernel.
# Output: target/tg5040/fatresize
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLCHAIN_IMAGE="${TG5040_TOOLCHAIN_IMAGE:-ghcr.io/loveretro/tg5040-toolchain:latest}"
UTIL_LINUX_VER="2.39.3"
PARTED_VER="3.6"
FATRESIZE_VER="1.1.0"

docker run --rm \
  -v "${ROOT_DIR}:/workspace" \
  -w /tmp \
  -e UTIL_LINUX_VER="${UTIL_LINUX_VER}" -e PARTED_VER="${PARTED_VER}" -e FATRESIZE_VER="${FATRESIZE_VER}" \
  "${TOOLCHAIN_IMAGE}" \
  bash -lc '
    set -euo pipefail
    TC=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu
    HOST=aarch64-linux-gnu
    PREFIX=/tmp/fr-prefix
    export CC="${TC}-gcc" AR="${TC}-ar" RANLIB="${TC}-ranlib" STRIP="${TC}-strip"
    export CFLAGS="-O2" CPPFLAGS="-I${PREFIX}/include" LDFLAGS="-L${PREFIX}/lib"
    export PKG_CONFIG_PATH="${PREFIX}/lib/pkgconfig" PKG_CONFIG_LIBDIR="${PREFIX}/lib/pkgconfig"
    mkdir -p /tmp/src "${PREFIX}"
    cd /tmp/src

    wget -q "https://www.kernel.org/pub/linux/utils/util-linux/v${UTIL_LINUX_VER%.*}/util-linux-${UTIL_LINUX_VER}.tar.xz"
    wget -q "https://ftp.gnu.org/gnu/parted/parted-${PARTED_VER}.tar.xz"
    wget -q -O "fatresize-${FATRESIZE_VER}.tar.gz" "https://github.com/ya-mouse/fatresize/archive/refs/tags/v${FATRESIZE_VER}.tar.gz"

    tar -xf "util-linux-${UTIL_LINUX_VER}.tar.xz"
    cd "util-linux-${UTIL_LINUX_VER}"
    ./configure --host="${HOST}" --prefix="${PREFIX}" --disable-all-programs --enable-libuuid --enable-libblkid \
      --enable-static --disable-shared --without-python --without-systemd --disable-nls >/dev/null
    make -j"$(nproc)" >/dev/null
    make install >/dev/null
    cd ..

    tar -xf "parted-${PARTED_VER}.tar.xz"
    cd "parted-${PARTED_VER}"
    ./configure --host="${HOST}" --prefix="${PREFIX}" --enable-static --disable-shared \
      --disable-device-mapper --without-readline --disable-nls >/dev/null
    make -j"$(nproc)" -C lib >/dev/null
    make -j"$(nproc)" -C libparted >/dev/null
    make -C libparted install >/dev/null
    make -C include install >/dev/null 2>&1 || true
    cd ..

    tar -xf "fatresize-${FATRESIZE_VER}.tar.gz"
    cd "fatresize-${FATRESIZE_VER}"
    autoreconf -fi >/dev/null 2>&1 || ./autogen.sh >/dev/null
    PARTED_CFLAGS="-I${PREFIX}/include" PARTED_LIBS="-L${PREFIX}/lib -lparted -lblkid -luuid" \
    PARTED_FS_RESIZE_CFLAGS="-I${PREFIX}/include" PARTED_FS_RESIZE_LIBS="-L${PREFIX}/lib -lparted-fs-resize" \
      ./configure --host="${HOST}" --prefix="${PREFIX}" >/dev/null
    make -j"$(nproc)" LDFLAGS="-Wl,--allow-multiple-definition -L${PREFIX}/lib" \
      LIBS="-lparted-fs-resize -lparted -lblkid -luuid" >/dev/null
    "${STRIP}" fatresize
    cp fatresize /workspace/target/tg5040/fatresize
  '

file "${ROOT_DIR}/target/tg5040/fatresize"
