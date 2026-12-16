#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLCHAIN_IMAGE="${TG5040_TOOLCHAIN_IMAGE:-ghcr.io/loveretro/tg5040-toolchain:latest}"
BUILD_DIR="build/tg5040"

if ! command -v docker >/dev/null 2>&1; then
  echo "[PortalOS] Error: docker is required for TG5040 cross-compilation."
  echo "Install docker and ensure ${TOOLCHAIN_IMAGE} is pullable."
  exit 1
fi

echo "[PortalOS] Cross-compiling portal-xmb & portal-powerd for Trimui Smart Pro (TG5040 / aarch64)..."
docker run --rm \
  -v "${ROOT_DIR}:/workspace" \
  -w /workspace \
  "${TOOLCHAIN_IMAGE}" \
  bash -lc "
    rm -f ${BUILD_DIR}/CMakeCache.txt && \
    cmake -S . -B ${BUILD_DIR} -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DPORTAL_TARGET_TG5040=ON \
      -DCMAKE_TOOLCHAIN_FILE=/opt/aarch64-nextui-linux-gnu/Toolchain.cmake && \
    grep -q 'PORTAL_TARGET_TG5040:BOOL=ON' ${BUILD_DIR}/CMakeCache.txt && \
    cmake --build ${BUILD_DIR} --target portal-xmb portal-powerd -j\$(nproc)
  "

echo "[PortalOS] TG5040 binaries ready at: ${ROOT_DIR}/${BUILD_DIR}/portal-xmb & portal-powerd"
