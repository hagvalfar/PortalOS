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
  mkdir -p "${ROOT_DIR}/portal_data/PortalOS"
  cp "${ROOT_DIR}/target/tg5050/app_runner.sh" "${ROOT_DIR}/portal_data/PortalOS/app_runner.sh"

  export PORTAL_RUNNER=1
  EXTRA_ARGS=""
  rm -f /tmp/portal_launch_game /tmp/portal_launch_app

  while true; do
    set +e
    "${BUILD_DIR}/portal-xmb" --data-root "${ROOT_DIR}/portal_data" --assets "${ROOT_DIR}/assets" ${EXTRA_ARGS}
    rc=$?
    set -e

    if [[ "${rc}" -eq 42 ]] && [[ -f /tmp/portal_launch_game ]]; then
      GAME_PATH="$(cat /tmp/portal_launch_game)"
      rm -f /tmp/portal_launch_game /tmp/portal_launch_app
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

    # Exit code 43: run an installed app (request: app dir, script, language).
    if [[ "${rc}" -eq 43 ]] && [[ -f /tmp/portal_launch_app ]]; then
      APP_DIR="$(sed -n 1p /tmp/portal_launch_app)"
      APP_SCRIPT="$(sed -n 2p /tmp/portal_launch_app)"
      APP_LANG="$(sed -n 3p /tmp/portal_launch_app)"
      rm -f /tmp/portal_launch_app
      PORTAL_SDCARD="${ROOT_DIR}/portal_data" PORTAL_LANG="${APP_LANG}" \
        sh "${ROOT_DIR}/portal_data/PortalOS/app_runner.sh" run "${APP_DIR}" "${APP_SCRIPT}" || true
      touch /tmp/portal_return_myapps
      EXTRA_ARGS="--skip-coldboot"
      continue
    fi
    break
  done
else
  echo "[PortalOS] Note: portal-xmb GUI target was skipped (missing SDL2/GLES dev headers)."
  echo "[PortalOS] Run ./scripts/setup-dev-ubuntu.sh first, then re-run ./scripts/build-pc.sh."
fi
