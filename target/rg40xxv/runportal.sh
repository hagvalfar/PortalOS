#!/usr/bin/env bash
set -u

# PortalOS launcher for Anbernic RG40XXV (Allwinner H700 / Mali-G31 MP2 / 640x480)
# Official base OS: muOS (aarch64)

SDCARD="${PORTAL_SDCARD:-}"
if [ -z "${SDCARD}" ]; then
  if [ -d "/mnt/mmc/PortalOS" ]; then
    SDCARD="/mnt/mmc"
  elif [ -d "/mnt/sdcard/PortalOS" ]; then
    SDCARD="/mnt/sdcard"
  elif [ -d "/mnt/SDCARD/PortalOS" ]; then
    SDCARD="/mnt/SDCARD"
  else
    SDCARD="$(cd "$(dirname "$0")/.." && pwd)"
  fi
fi

PORTAL_DIR="${SDCARD}/PortalOS"
LOG_DIR="${PORTAL_DIR}/logs"
mkdir -p "${LOG_DIR}"
LOG_FILE="${LOG_DIR}/portal.log"

export PORTAL_SDCARD="${SDCARD}"
export PORTAL_DEVICE="rg40xxv"
export PORTAL_PLATFORM="muos"
export HOME="${PORTAL_DIR}/home"
mkdir -p "${HOME}"
export LD_LIBRARY_PATH="/usr/lib:/lib:/usr/local/lib:${PORTAL_DIR}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-alsa}"

# Prefer PortalOS controller DB if shipped, otherwise muOS default
if [ -f "${PORTAL_DIR}/assets/gamecontrollerdb.txt" ]; then
  export SDL_GAMECONTROLLERCONFIG_FILE="${PORTAL_DIR}/assets/gamecontrollerdb.txt"
fi

if [ -f "${PORTAL_DIR}/certs/cacert.pem" ]; then
  export CURL_CA_BUNDLE="${PORTAL_DIR}/certs/cacert.pem"
fi

# Ensure muOS symlink helpers exist for ROM discovery if user stores ROMs on SD2
if [ ! -e "${SDCARD}/Roms" ] && [ -d "/mnt/sdcard/ROMS" ]; then
  ln -s /mnt/sdcard/ROMS "${SDCARD}/Roms" 2>/dev/null || true
elif [ ! -e "${SDCARD}/Roms" ] && [ -d "${SDCARD}/ROMS" ]; then
  ln -s "${SDCARD}/ROMS" "${SDCARD}/Roms" 2>/dev/null || true
fi

echo "[PortalOS RG40XXV/muOS] Starting on ${SDCARD} ($(date))" >> "${LOG_FILE}"

# Apply pending OTA update if verified for rg40xxv
PENDING_OTA="${PORTAL_DIR}/updates/pending_ota.tar.gz"
if [ -f "${PENDING_OTA}" ]; then
  PKG_DEV="$(gzip -dc "${PENDING_OTA}" 2>/dev/null | tar -xOf - PortalOS/ota_device.txt 2>/dev/null | tr -d '[:space:]')"
  if [ "${PKG_DEV}" = "rg40xxv" ]; then
    echo "[PortalOS RG40XXV/muOS] Applying verified OTA package..." >> "${LOG_FILE}"
    gzip -dc "${PENDING_OTA}" | tar -xf - -C "${SDCARD}" >> "${LOG_FILE}" 2>&1 || true
    rm -f "${PENDING_OTA}" "${PORTAL_DIR}/updates/pending_version.txt"
  else
    echo "[PortalOS RG40XXV/muOS] Rejecting OTA for wrong device: ${PKG_DEV:-unknown}" >> "${LOG_FILE}"
    rm -f "${PENDING_OTA}" "${PORTAL_DIR}/updates/pending_version.txt"
  fi
fi

# Optionally pause muOS frontend while PortalOS owns KMSDRM
if [ -f /tmp/muos_frontend_pause ]; then
  killall -STOP muxfrontend 2>/dev/null || true
fi

BIN="${PORTAL_DIR}/bin/portal-xmb"
EXTRA_ARGS=""
CRASH_COUNT=0

while true; do
  if [ ! -x "${BIN}" ]; then
    echo "[PortalOS RG40XXV/muOS] Missing binary: ${BIN}" >> "${LOG_FILE}"
    exit 1
  fi

  "${BIN}" ${EXTRA_ARGS} >> "${LOG_FILE}" 2>&1
  RC=$?
  EXTRA_ARGS="--skip-coldboot"
  echo "[PortalOS RG40XXV/muOS] portal-xmb exited with code ${RC}" >> "${LOG_FILE}"

  if [ "${RC}" -eq 42 ] && [ -f /tmp/portal_launch_game ]; then
    GAME_PATH="$(cat /tmp/portal_launch_game)"
    rm -f /tmp/portal_launch_game
    if [ -f /tmp/portal_launch_retro ] && [ -x "${PORTAL_DIR}/launch_retro.sh" ]; then
      CORE="$(sed -n '1p' /tmp/portal_launch_retro)"
      HIGH_PERF="$(sed -n '2p' /tmp/portal_launch_retro)"
      rm -f /tmp/portal_launch_retro
      "${PORTAL_DIR}/launch_retro.sh" "${CORE}" "${GAME_PATH}" "${HIGH_PERF}" >> "${LOG_DIR}/retro.log" 2>&1 || true
    elif [ -x "${GAME_PATH}" ]; then
      "${GAME_PATH}" >> "${LOG_DIR}/ports.log" 2>&1 || true
    fi
    CRASH_COUNT=0
    continue
  fi

  if [ "${RC}" -eq 43 ] && [ -f /tmp/portal_launch_app ]; then
    APP_ID="$(cat /tmp/portal_launch_app)"
    rm -f /tmp/portal_launch_app
    "${PORTAL_DIR}/app_runner.sh" run "${APP_ID}" >> "${LOG_DIR}/${APP_ID}.log" 2>&1 || true
    CRASH_COUNT=0
    continue
  fi

  if [ -f /tmp/portal_power_action ]; then
    ACTION="$(cat /tmp/portal_power_action)"
    rm -f /tmp/portal_power_action
    case "${ACTION}" in
      reboot)    sync; reboot; exit 0 ;;
      shutdown)  sync; poweroff; exit 0 ;;
      apply_ota) continue ;;
    esac
  fi

  if [ "${RC}" -eq 0 ]; then
    exit 0
  fi

  CRASH_COUNT=$((CRASH_COUNT + 1))
  if [ "${CRASH_COUNT}" -ge 3 ]; then
    echo "[PortalOS RG40XXV/muOS] Too many crashes (${CRASH_COUNT}), exiting." >> "${LOG_FILE}"
    exit "${RC}"
  fi
  sleep 1
done
