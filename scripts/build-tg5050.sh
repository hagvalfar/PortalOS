#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLCHAIN_IMAGE="${TG5050_TOOLCHAIN_IMAGE:-ghcr.io/loveretro/tg5050-toolchain:latest}"
BUILD_DIR="build/tg5050"

if ! command -v docker >/dev/null 2>&1; then
  echo "[PortalOS] Error: docker is required for TG5050 cross-compilation."
  echo "Install docker and ensure ${TOOLCHAIN_IMAGE} is pullable."
  exit 1
fi

echo "[PortalOS] Cross-compiling portal-xmb for Trimui Smart Pro S (TG5050 / aarch64)..."
docker run --rm \
  -v "${ROOT_DIR}:/workspace" \
  -w /workspace \
  "${TOOLCHAIN_IMAGE}" \
  bash -lc "
    rm -f ${BUILD_DIR}/CMakeCache.txt && \
    cmake -S . -B ${BUILD_DIR} -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DPORTAL_TARGET_TG5050=ON \
      -DCMAKE_C_COMPILER=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-gcc \
      -DCMAKE_CXX_COMPILER=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-g++ && \
    grep -q 'PORTAL_TARGET_TG5050:BOOL=ON' ${BUILD_DIR}/CMakeCache.txt && \
    cmake --build ${BUILD_DIR} --target portal-xmb portal-powerd -j\$(nproc)
  "

echo "[PortalOS] TG5050 binaries ready at: ${ROOT_DIR}/${BUILD_DIR}/portal-xmb & portal-powerd"
