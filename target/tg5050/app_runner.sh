#!/bin/sh
# PortalOS app runner: runs a script of an installed app with the PortalOS
# app environment (see docs/APP_FORMAT.md).
#
#   app_runner.sh run    <app_dir> <script>   fullscreen app (XMB is unloaded)
#   app_runner.sh start  <app_dir> <script>   start a service, must return
#   app_runner.sh stop   <app_dir> <script>   stop a service
#   app_runner.sh status <app_dir> <script|->  exit 0 if the service runs
#
# Used by portal-xmb (services), runportal.sh (apps, autostart services) and
# scripts/build-pc.sh. Output of the script goes to PortalOS/logs/<id>.log.

MODE="${1:-}"
APP_DIR="${2:-}"
SCRIPT="${3:-}"
[ -n "${MODE}" ] && [ -d "${APP_DIR}" ] && [ -n "${SCRIPT}" ] || {
  echo "usage: app_runner.sh run|start|stop|status <app_dir> <script>" >&2
  exit 2
}

SDCARD="${PORTAL_SDCARD:-/mnt/SDCARD}"
PORTAL_DIR="${SDCARD}/PortalOS"
APP_ID="$(basename "${APP_DIR}")"
FLAG_DIR="/tmp/portal_services"
FLAG="${FLAG_DIR}/${APP_ID}.running"

if [ -z "${PORTAL_LANG:-}" ] && [ -f "${PORTAL_DIR}/portal.conf" ]; then
  case "$(sed -n 's/^language=//p' "${PORTAL_DIR}/portal.conf" | head -n 1)" in
    German) PORTAL_LANG=de ;;
    Spanish) PORTAL_LANG=es ;;
    French) PORTAL_LANG=fr ;;
    Italian) PORTAL_LANG=it ;;
    Portuguese) PORTAL_LANG=pt ;;
    Polish) PORTAL_LANG=pl ;;
    Japanese) PORTAL_LANG=ja ;;
    *) PORTAL_LANG=en ;;
  esac
fi

PORTAL_APP_ID="${APP_ID}"
PORTAL_APP_DIR="${APP_DIR}"
PORTAL_DATA_DIR="${PORTAL_DIR}/appdata/${APP_ID}"
PORTAL_LOG_DIR="${PORTAL_DIR}/logs"
PORTAL_LOG_FILE="${PORTAL_LOG_DIR}/${APP_ID}.log"
PORTAL_PLATFORM="tg5050"
# NextUI device name for NextUI-based paks (DEVICE=...).
PORTAL_NEXTUI_DEVICE="smartpros"
PORTAL_VERSION="$(cat "${PORTAL_DIR}/version.txt" 2>/dev/null || echo unknown)"
mkdir -p "${PORTAL_DATA_DIR}" "${PORTAL_LOG_DIR}" 2>/dev/null
export PORTAL_SDCARD="${SDCARD}" PORTAL_LANG PORTAL_APP_ID PORTAL_APP_DIR PORTAL_DATA_DIR \
  PORTAL_LOG_DIR PORTAL_LOG_FILE PORTAL_PLATFORM PORTAL_NEXTUI_DEVICE PORTAL_VERSION
# An app can leave a message (up to 3 lines) for PortalOS to show when it
# returns, e.g. which files are missing.
PORTAL_MESSAGE_FILE="/tmp/portal_app_message"
export PORTAL_MESSAGE_FILE
export HOME="${PORTAL_DATA_DIR}"
export PATH="${APP_DIR}/bin:${PATH:-/usr/bin:/bin}"
export LD_LIBRARY_PATH="${APP_DIR}/lib:${LD_LIBRARY_PATH:-}"
if [ -f "${PORTAL_DIR}/certs/cacert.pem" ]; then
  export CURL_CA_BUNDLE="${PORTAL_DIR}/certs/cacert.pem"
  export SSL_CERT_FILE="${PORTAL_DIR}/certs/cacert.pem"
fi

# Apps without app.json (stock TrimUI apps, packages of the old NextUI-based
# store) get the variables NextUI paks expect.
if [ ! -f "${APP_DIR}/app.json" ]; then
  export SDCARD_PATH="${SDCARD}" PLATFORM="${PORTAL_PLATFORM}" DEVICE="${PORTAL_NEXTUI_DEVICE}"
  export USERDATA_PATH="${SDCARD}/.userdata/${PORTAL_PLATFORM}"
  export SHARED_USERDATA_PATH="${SDCARD}/.userdata/shared"
  export LOGS_PATH="${PORTAL_LOG_DIR}"
  mkdir -p "${USERDATA_PATH}" "${SHARED_USERDATA_PATH}" 2>/dev/null
fi

# Keep each log small: start over when it passes 512 KB.
if [ -f "${PORTAL_LOG_FILE}" ] && [ "$(wc -c < "${PORTAL_LOG_FILE}")" -gt 524288 ]; then
  mv -f "${PORTAL_LOG_FILE}" "${PORTAL_LOG_FILE}.old" 2>/dev/null
fi

cd "${APP_DIR}" || exit 1

case "${MODE}" in
  run)
    rm -f "${PORTAL_MESSAGE_FILE}"
    echo "=== $(date '+%Y-%m-%d %H:%M:%S') run ${SCRIPT}" >>"${PORTAL_LOG_FILE}"
    sh "./${SCRIPT}" >>"${PORTAL_LOG_FILE}" 2>&1
    rc=$?
    echo "=== exit ${rc}" >>"${PORTAL_LOG_FILE}"
    exit "${rc}"
    ;;
  start)
    echo "=== $(date '+%Y-%m-%d %H:%M:%S') start ${SCRIPT}" >>"${PORTAL_LOG_FILE}"
    sh "./${SCRIPT}" </dev/null >>"${PORTAL_LOG_FILE}" 2>&1
    rc=$?
    echo "=== start exit ${rc}" >>"${PORTAL_LOG_FILE}"
    if [ "${rc}" -eq 0 ]; then
      mkdir -p "${FLAG_DIR}" && : >"${FLAG}"
    fi
    exit "${rc}"
    ;;
  stop)
    echo "=== $(date '+%Y-%m-%d %H:%M:%S') stop ${SCRIPT}" >>"${PORTAL_LOG_FILE}"
    sh "./${SCRIPT}" </dev/null >>"${PORTAL_LOG_FILE}" 2>&1
    rc=$?
    rm -f "${FLAG}"
    exit "${rc}"
    ;;
  status)
    if [ "${SCRIPT}" = "-" ]; then
      [ -f "${FLAG}" ]
      exit $?
    fi
    sh "./${SCRIPT}" </dev/null >/dev/null 2>&1
    exit $?
    ;;
  *)
    echo "app_runner.sh: unknown mode ${MODE}" >&2
    exit 2
    ;;
esac
