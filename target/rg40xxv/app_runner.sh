#!/usr/bin/env bash
set -euo pipefail

CMD="${1:-}"
APP_ID="${2:-}"
SDCARD="${PORTAL_SDCARD:-/mnt/mmc}"
PORTAL_DIR="${SDCARD}/PortalOS"
APP_DIR="${PORTAL_DIR}/apps/${APP_ID}"
APPDATA_DIR="${PORTAL_DIR}/appdata/${APP_ID}"
LOG_FILE="${PORTAL_DIR}/logs/${APP_ID}.log"

export PORTAL_PLATFORM="rg40xxv"
export PORTAL_DEVICE="rg40xxv"
export PORTAL_SDCARD="${SDCARD}"
export PORTAL_APPDATA="${APPDATA_DIR}"
export PORTAL_MESSAGE_FILE="/tmp/portal_app_message"

if [ -z "${APP_ID}" ] || [ ! -d "${APP_DIR}" ]; then
  echo "[PortalOS RG40XXV] Unknown app: ${APP_ID}" >&2
  exit 1
fi

mkdir -p "${APPDATA_DIR}" "${PORTAL_DIR}/logs"

case "${CMD}" in
  run)
    cd "${APP_DIR}"
    exec ./launch.sh >> "${LOG_FILE}" 2>&1
    ;;
  start)
    cd "${APP_DIR}"
    setsid ./launch.sh >> "${LOG_FILE}" 2>&1 &
    echo $! > "/tmp/portal_svc_${APP_ID}.pid"
    ;;
  stop)
    if [ -f "/tmp/portal_svc_${APP_ID}.pid" ]; then
      PID="$(cat "/tmp/portal_svc_${APP_ID}.pid")"
      kill -TERM "-${PID}" 2>/dev/null || kill -TERM "${PID}" 2>/dev/null || true
      rm -f "/tmp/portal_svc_${APP_ID}.pid"
    fi
    ;;
  status)
    if [ -f "/tmp/portal_svc_${APP_ID}.pid" ] && kill -0 "$(cat "/tmp/portal_svc_${APP_ID}.pid")" 2>/dev/null; then
      echo "running"
    else
      echo "stopped"
    fi
    ;;
  *)
    echo "Usage: $0 {run|start|stop|status} <app-id>" >&2
    exit 1
    ;;
esac
