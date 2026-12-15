#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TG_BIN="${ROOT_DIR}/build/tg5050/portal-xmb"
TG_POWERD="${ROOT_DIR}/build/tg5050/portal-powerd"
STAGE_DIR="/tmp/portalos-ota-stage"
OUT_DIR="${ROOT_DIR}/dist"
OUT_TAR="${PORTAL_OTA_OUT:-${OUT_DIR}/PortalOS-TG5050-OTA.tar.gz}"

if [[ ! -x "${TG_BIN}" ]]; then
  echo "[PortalOS] TG5050 binary not found — running build-tg5050.sh..."
  "${ROOT_DIR}/scripts/build-tg5050.sh"
fi

mkdir -p "${OUT_DIR}"
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/PortalOS/bin" \
         "${STAGE_DIR}/Apps/PortalOS" \
         "${STAGE_DIR}/.tmp_update"

cp "${TG_BIN}" "${STAGE_DIR}/PortalOS/bin/portal-xmb"
chmod +x "${STAGE_DIR}/PortalOS/bin/portal-xmb"

if [[ -x "${TG_POWERD}" ]]; then
  cp "${TG_POWERD}" "${STAGE_DIR}/PortalOS/bin/portal-powerd"
  chmod +x "${STAGE_DIR}/PortalOS/bin/portal-powerd"
fi

# CA bundle for HTTPS (the stock firmware ships none), see scripts/update-cacert.sh.
mkdir -p "${STAGE_DIR}/PortalOS/certs"
cp "${ROOT_DIR}/target/tg5050/certs/cacert.pem" "${STAGE_DIR}/PortalOS/certs/cacert.pem"
# USB file transfer (MTP): uMTP-Responder, GPLv3, built by scripts/build-umtprd.sh.
if [[ -f "${ROOT_DIR}/target/tg5050/umtprd/umtprd" ]]; then
  cp "${ROOT_DIR}/target/tg5050/umtprd/umtprd" "${STAGE_DIR}/PortalOS/bin/umtprd"
  chmod +x "${STAGE_DIR}/PortalOS/bin/umtprd"
  mkdir -p "${STAGE_DIR}/PortalOS/licenses"
  cp "${ROOT_DIR}/target/tg5050/umtprd/LICENSE" "${STAGE_DIR}/PortalOS/licenses/umtprd-GPL-3.0.txt" 2>/dev/null || true
  cp "${ROOT_DIR}/target/tg5050/umtprd/SOURCE" "${STAGE_DIR}/PortalOS/licenses/umtprd-SOURCE.txt" 2>/dev/null || true
fi
if [[ -f "${ROOT_DIR}/target/tg5050/fatresize" ]]; then
  cp "${ROOT_DIR}/target/tg5050/fatresize" "${STAGE_DIR}/PortalOS/bin/fatresize"
  chmod +x "${STAGE_DIR}/PortalOS/bin/fatresize"
fi

cp -r "${ROOT_DIR}/assets" "${STAGE_DIR}/PortalOS/assets"

for script in runportal.sh launch_ppsspp.sh expand_sdcard.sh install_bootlogo.sh usb_mtp.sh time_sync.sh app_runner.sh; do
  if [[ -f "${ROOT_DIR}/target/tg5050/${script}" ]]; then
    cp "${ROOT_DIR}/target/tg5050/${script}" "${STAGE_DIR}/PortalOS/${script}"
    chmod +x "${STAGE_DIR}/PortalOS/${script}"
  fi
done

for hook in updater tg5050.sh; do
  if [[ -f "${ROOT_DIR}/target/tg5050/.tmp_update/${hook}" ]]; then
    cp "${ROOT_DIR}/target/tg5050/.tmp_update/${hook}" "${STAGE_DIR}/.tmp_update/${hook}"
    chmod +x "${STAGE_DIR}/.tmp_update/${hook}"
  fi
done

if [[ -d "${ROOT_DIR}/target/tg5050/Apps/PortalOS" ]]; then
  cp -r "${ROOT_DIR}/target/tg5050/Apps/PortalOS/"* "${STAGE_DIR}/Apps/PortalOS/"
fi

# Note: intentionally excludes portal.conf, keyremap.conf, Emus/PPSSPP, ISO, PSP, Music, Videos, Pictures, Themes
# so user data and PPSSPP edition (1.19.3 vs 2.0) are preserved across OTA updates.
tar -czf "${OUT_TAR}" -C "${STAGE_DIR}" PortalOS Apps .tmp_update
(cd "$(dirname "${OUT_TAR}")" && sha256sum "$(basename "${OUT_TAR}")" > "${OUT_TAR}.sha256")
rm -rf "${STAGE_DIR}"

echo "[PortalOS] OTA package ready: ${OUT_TAR}"
ls -lh "${OUT_TAR}" "${OUT_TAR}.sha256"
