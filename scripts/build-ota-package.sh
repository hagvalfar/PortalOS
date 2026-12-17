#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEVICE="${PORTAL_DEVICE:-tg5050}"
DEVICE_UPPER="$(printf '%s' "${DEVICE}" | tr '[:lower:]' '[:upper:]')"
TG_BIN="${ROOT_DIR}/build/${DEVICE}/portal-xmb"
TG_POWERD="${ROOT_DIR}/build/${DEVICE}/portal-powerd"
TARGET_DIR="${ROOT_DIR}/target/${DEVICE}"
STAGE_DIR="/tmp/portalos-ota-stage-${DEVICE}"
OUT_DIR="${ROOT_DIR}/dist"
OUT_TAR="${PORTAL_OTA_OUT:-${OUT_DIR}/PortalOS-${DEVICE_UPPER}-OTA.tar.gz}"

if [[ ! -d "${TARGET_DIR}" ]]; then
  echo "[PortalOS] Error: unknown device target '${DEVICE}' (${TARGET_DIR} not found)"
  exit 1
fi

if [[ ! -x "${TG_BIN}" ]]; then
  echo "[PortalOS] ${DEVICE_UPPER} binary not found — running build-${DEVICE}.sh..."
  "${ROOT_DIR}/scripts/build-${DEVICE}.sh"
fi

VERSION="$(grep -oE 'project\(PortalOS VERSION [0-9]+\.[0-9]+(\.[0-9]+)?' "${ROOT_DIR}/CMakeLists.txt" | awk '{print $3}')"
VERSION="${VERSION:-0.0.0}"

mkdir -p "${OUT_DIR}"
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/PortalOS/bin" \
         "${STAGE_DIR}/Apps/PortalOS" \
         "${STAGE_DIR}/.tmp_update"

# Device ID and version manifest (checked by portal-xmb & runportal.sh before applying OTA)
printf '%s\n' "${DEVICE}" > "${STAGE_DIR}/PortalOS/ota_device.txt"
printf '%s\n' "${VERSION}" > "${STAGE_DIR}/PortalOS/ota_version.txt"
# Build time: lower bound for the clock at boot (TG5040 has no synced clock).
date +%s > "${STAGE_DIR}/PortalOS/build_epoch.txt"

cp "${TG_BIN}" "${STAGE_DIR}/PortalOS/bin/portal-xmb"
chmod +x "${STAGE_DIR}/PortalOS/bin/portal-xmb"

if [[ -x "${TG_POWERD}" ]]; then
  cp "${TG_POWERD}" "${STAGE_DIR}/PortalOS/bin/portal-powerd"
  chmod +x "${STAGE_DIR}/PortalOS/bin/portal-powerd"
fi

# CA bundle for HTTPS (the stock firmware ships none), see scripts/update-cacert.sh.
mkdir -p "${STAGE_DIR}/PortalOS/certs"
cp "${TARGET_DIR}/certs/cacert.pem" "${STAGE_DIR}/PortalOS/certs/cacert.pem"
# USB file transfer (MTP): uMTP-Responder, GPLv3, built by scripts/build-umtprd.sh.
if [[ -f "${TARGET_DIR}/umtprd/umtprd" ]]; then
  cp "${TARGET_DIR}/umtprd/umtprd" "${STAGE_DIR}/PortalOS/bin/umtprd"
  chmod +x "${STAGE_DIR}/PortalOS/bin/umtprd"
  mkdir -p "${STAGE_DIR}/PortalOS/licenses"
  cp "${TARGET_DIR}/umtprd/LICENSE" "${STAGE_DIR}/PortalOS/licenses/umtprd-GPL-3.0.txt" 2>/dev/null || true
  cp "${TARGET_DIR}/umtprd/SOURCE" "${STAGE_DIR}/PortalOS/licenses/umtprd-SOURCE.txt" 2>/dev/null || true
fi
if [[ -f "${TARGET_DIR}/fatresize" ]]; then
  cp "${TARGET_DIR}/fatresize" "${STAGE_DIR}/PortalOS/bin/fatresize"
  chmod +x "${STAGE_DIR}/PortalOS/bin/fatresize"
fi

cp -r "${ROOT_DIR}/assets" "${STAGE_DIR}/PortalOS/assets"
if [[ "${PORTAL_DEVICE:-}" == "tg3040" ]]; then
  # The Brick has no XMB: no XMB themes or theme store catalog.
  rm -rf "${STAGE_DIR}/PortalOS/assets/themes" "${STAGE_DIR}/PortalOS/assets/theme_store"
fi

for script in runportal.sh launch_ppsspp.sh launch_retro.sh expand_sdcard.sh install_bootlogo.sh usb_mtp.sh time_sync.sh app_runner.sh udhcpc_portal.sh; do
  if [[ -f "${TARGET_DIR}/${script}" ]]; then
    cp "${TARGET_DIR}/${script}" "${STAGE_DIR}/PortalOS/${script}"
    chmod +x "${STAGE_DIR}/PortalOS/${script}"
  fi
done

for hook in updater "${DEVICE}.sh"; do
  if [[ -f "${TARGET_DIR}/.tmp_update/${hook}" ]]; then
    cp "${TARGET_DIR}/.tmp_update/${hook}" "${STAGE_DIR}/.tmp_update/${hook}"
    chmod +x "${STAGE_DIR}/.tmp_update/${hook}"
  fi
done

if [[ -d "${TARGET_DIR}/Apps/PortalOS" ]]; then
  cp -r "${TARGET_DIR}/Apps/PortalOS/"* "${STAGE_DIR}/Apps/PortalOS/"
fi

# Note: intentionally excludes portal.conf, keyremap.conf, Emus/PPSSPP, ISO, PSP, Music, Videos, Pictures, Themes
# so user data and PPSSPP edition are preserved across OTA updates.
tar -czf "${OUT_TAR}" -C "${STAGE_DIR}" PortalOS Apps .tmp_update
(cd "$(dirname "${OUT_TAR}")" && sha256sum "$(basename "${OUT_TAR}")" > "${OUT_TAR}.sha256")
rm -rf "${STAGE_DIR}"

echo "[PortalOS] ${DEVICE_UPPER} OTA package ready: ${OUT_TAR} (device=${DEVICE}, version=${VERSION})"
ls -lh "${OUT_TAR}" "${OUT_TAR}.sha256"
