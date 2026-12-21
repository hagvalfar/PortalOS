#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="build/rg40xxv"
TOOLCHAIN_IMAGE="${RG40XXV_TOOLCHAIN_IMAGE:-${TG5050_TOOLCHAIN_IMAGE:-ghcr.io/loveretro/tg5050-toolchain:latest}}"

echo "[PortalOS] Cross-compiling portal-xmb & portal-powerd for Anbernic RG40XXV (H700 / aarch64)..."

if command -v aarch64-linux-gnu-g++ >/dev/null 2>&1 && [[ "${RG40XXV_USE_DOCKER:-0}" != "1" ]]; then
  rm -f "${BUILD_DIR}/CMakeCache.txt"
  cmake -S "${ROOT_DIR}" -B "${ROOT_DIR}/${BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DPORTAL_TARGET_RG40XXV=ON \
    -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc \
    -DCMAKE_CXX_COMPILER=aarch64-linux-gnu-g++
  cmake --build "${ROOT_DIR}/${BUILD_DIR}" --target portal-xmb portal-powerd -j"$(nproc)"
elif command -v docker >/dev/null 2>&1; then
  docker run --rm \
    -v "${ROOT_DIR}:/workspace" \
    -w /workspace \
    "${TOOLCHAIN_IMAGE}" \
    bash -lc "
      rm -f ${BUILD_DIR}/CMakeCache.txt && \
      cmake -S . -B ${BUILD_DIR} -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DPORTAL_TARGET_RG40XXV=ON \
        -DCMAKE_C_COMPILER=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-gcc \
        -DCMAKE_CXX_COMPILER=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-g++ && \
      grep -q 'PORTAL_TARGET_RG40XXV:BOOL=ON' ${BUILD_DIR}/CMakeCache.txt && \
      cmake --build ${BUILD_DIR} --target portal-xmb portal-powerd -j\$(nproc)
    "
else
  echo "[PortalOS] Error: install aarch64-linux-gnu-g++ or Docker to cross-compile for RG40XXV."
  exit 1
fi

echo "[PortalOS] RG40XXV binaries ready at: ${ROOT_DIR}/${BUILD_DIR}/portal-xmb & portal-powerd"
