#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build/pc"

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "${BUILD_DIR}" -j"$(nproc)"

echo "[PortalOS] Running core tests..."
"${BUILD_DIR}/portal-core-tests"

if [[ -x "${BUILD_DIR}/portal-xmb" ]]; then
  echo "[PortalOS] Launching desktop preview (1280x720)..."
  mkdir -p "${ROOT_DIR}/portal_data/ISO" \
           "${ROOT_DIR}/portal_data/PSP/GAME" \
           "${ROOT_DIR}/portal_data/PSP/SAVEDATA" \
           "${ROOT_DIR}/portal_data/Apps" \
           "${ROOT_DIR}/portal_data/Pictures" \
           "${ROOT_DIR}/portal_data/Music" \
           "${ROOT_DIR}/portal_data/Videos" \
           "${ROOT_DIR}/portal_data/Themes"
  cp -rn "${ROOT_DIR}/assets/themes/." "${ROOT_DIR}/portal_data/Themes/" 2>/dev/null || true

  export PORTAL_RUNNER=1
  EXTRA_ARGS=""
  rm -f /tmp/portal_launch_game

  while true; do
    set +e
    "${BUILD_DIR}/portal-xmb" --data-root "${ROOT_DIR}/portal_data" --assets "${ROOT_DIR}/assets" ${EXTRA_ARGS}
    rc=$?
    set -e

    if [[ "${rc}" -eq 42 ]] && [[ -f /tmp/portal_launch_game ]]; then
      GAME_PATH="$(cat /tmp/portal_launch_game)"
      rm -f /tmp/portal_launch_game
      if command -v PPSSPPSDL >/dev/null 2>&1; then
        PPSSPPSDL "${GAME_PATH}" || true
      elif command -v ppsspp >/dev/null 2>&1; then
        ppsspp "${GAME_PATH}" || true
      elif command -v flatpak >/dev/null 2>&1 && flatpak info org.ppsspp.PPSSPP >/dev/null 2>&1; then
        flatpak run org.ppsspp.PPSSPP "${GAME_PATH}" || true
      else
        echo "[PortalOS] Hinweis: Kein PPSSPP auf dem PC installiert (z.B. 'flatpak install org.ppsspp.PPSSPP')."
        echo "[PortalOS] Spielpfad war: ${GAME_PATH}"
      fi
      EXTRA_ARGS="--skip-coldboot"
      continue
    fi
    break
  done
else
  echo "[PortalOS] Note: portal-xmb GUI target was skipped (missing SDL2/GLES dev headers)."
  echo "[PortalOS] Run ./scripts/setup-dev-ubuntu.sh first, then re-run ./scripts/build-pc.sh."
fi
