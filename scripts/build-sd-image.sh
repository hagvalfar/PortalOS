#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SD_STAGE="${ROOT_DIR}/dist/PortalOS-SD"
PORTAL_PPSSPP_DIR="${PORTAL_PPSSPP_DIR:-${ROOT_DIR}/build/tg5050-ppsspp2}"
OUT_IMG="${PORTAL_OUT_IMG:-${ROOT_DIR}/dist/PortalOS-TG5050-PPSSPP-2.0-SD.img}"
STOCK_BASE="${ROOT_DIR}/vendor/tsps-stock/trimui_smartpro_S_tg5050_sd_base_20251222.7z"
TG_BIN="${ROOT_DIR}/build/tg5050/portal-xmb"

if [[ ! -x "${TG_BIN}" ]]; then
  echo "[PortalOS] TG5050 binary not found — running build-tg5050.sh..."
  "${ROOT_DIR}/scripts/build-tg5050.sh"
fi

if [[ ! -x "${PORTAL_PPSSPP_DIR}/PPSSPPSDL" ]]; then
  echo "[PortalOS] PPSSPP 2.0 binary not found — running build-ppsspp2-tg5050.sh..."
  "${ROOT_DIR}/scripts/build-ppsspp2-tg5050.sh"
fi

if [[ ! -f "${STOCK_BASE}" ]]; then
  echo "[PortalOS] Stock SD base not found — running fetch-tsps-base.sh..."
  "${ROOT_DIR}/scripts/fetch-tsps-base.sh"
fi

echo "[PortalOS] Staging SD card filesystem in ${SD_STAGE}..."
rm -rf "${SD_STAGE}"
mkdir -p "${SD_STAGE}"
7z x -y -o"${SD_STAGE}" "${STOCK_BASE}" >/dev/null
rm -rf "${SD_STAGE}/Apps/user_guide" "${SD_STAGE}/Apps/BootRetroArch"
chmod +x "${SD_STAGE}/Emus/PPSSPP/PPSSPPSDL" "${SD_STAGE}/Emus/PPSSPP/"*.sh 2>/dev/null || true
if [[ -f "${SD_STAGE}/.config/ppsspp/PSP/SYSTEM/ppsspp.ini" ]]; then
  sed -i 's/^Language = zh_CN/Language = en_US/' "${SD_STAGE}/.config/ppsspp/PSP/SYSTEM/ppsspp.ini"
fi
if [[ -n "${PORTAL_PPSSPP_DIR:-}" && -x "${PORTAL_PPSSPP_DIR}/PPSSPPSDL" ]]; then
  echo "[PortalOS] Overriding Emus/PPSSPP with custom build from ${PORTAL_PPSSPP_DIR}..."
  cp "${PORTAL_PPSSPP_DIR}/PPSSPPSDL" "${SD_STAGE}/Emus/PPSSPP/PPSSPPSDL"
  chmod +x "${SD_STAGE}/Emus/PPSSPP/PPSSPPSDL"
  if [[ -d "${PORTAL_PPSSPP_DIR}/assets" ]]; then
    cp "${SD_STAGE}/Emus/PPSSPP/assets/gamecontrollerdb.txt" /tmp/portal_gcdb.txt 2>/dev/null || true
    rm -rf "${SD_STAGE}/Emus/PPSSPP/assets"
    cp -r "${PORTAL_PPSSPP_DIR}/assets" "${SD_STAGE}/Emus/PPSSPP/assets"
    if [[ -f /tmp/portal_gcdb.txt && ! -f "${SD_STAGE}/Emus/PPSSPP/assets/gamecontrollerdb.txt" ]]; then
      cp /tmp/portal_gcdb.txt "${SD_STAGE}/Emus/PPSSPP/assets/gamecontrollerdb.txt"
    fi
    rm -f /tmp/portal_gcdb.txt
  fi
fi

mkdir -p "${SD_STAGE}/PortalOS/bin" \
         "${SD_STAGE}/Apps/PortalOS" \
         "${SD_STAGE}/.tmp_update" \
         "${SD_STAGE}/trimui/app" \
         "${SD_STAGE}/ISO" \
         "${SD_STAGE}/PSP/GAME" \
         "${SD_STAGE}/PSP/SAVEDATA" \
         "${SD_STAGE}/Music" \
         "${SD_STAGE}/Pictures" \
         "${SD_STAGE}/Videos" \
         "${SD_STAGE}/Themes"

cp "${TG_BIN}" "${SD_STAGE}/PortalOS/bin/portal-xmb"
chmod +x "${SD_STAGE}/PortalOS/bin/portal-xmb"
if [[ -x "${ROOT_DIR}/build/tg5050/portal-powerd" ]]; then
  cp "${ROOT_DIR}/build/tg5050/portal-powerd" "${SD_STAGE}/PortalOS/bin/portal-powerd"
  chmod +x "${SD_STAGE}/PortalOS/bin/portal-powerd"
fi
# CA bundle for HTTPS (the stock firmware ships none), see scripts/update-cacert.sh.
mkdir -p "${SD_STAGE}/PortalOS/certs"
cp "${ROOT_DIR}/target/tg5050/certs/cacert.pem" "${SD_STAGE}/PortalOS/certs/cacert.pem"
# USB file transfer (MTP): uMTP-Responder, GPLv3, built by scripts/build-umtprd.sh.
if [[ -f "${ROOT_DIR}/target/tg5050/umtprd/umtprd" ]]; then
  cp "${ROOT_DIR}/target/tg5050/umtprd/umtprd" "${SD_STAGE}/PortalOS/bin/umtprd"
  chmod +x "${SD_STAGE}/PortalOS/bin/umtprd"
  mkdir -p "${SD_STAGE}/PortalOS/licenses"
  cp "${ROOT_DIR}/target/tg5050/umtprd/LICENSE" "${SD_STAGE}/PortalOS/licenses/umtprd-GPL-3.0.txt" 2>/dev/null || true
  cp "${ROOT_DIR}/target/tg5050/umtprd/SOURCE" "${SD_STAGE}/PortalOS/licenses/umtprd-SOURCE.txt" 2>/dev/null || true
fi
if [[ -x "${ROOT_DIR}/target/tg5050/fatresize" ]]; then
  cp "${ROOT_DIR}/target/tg5050/fatresize" "${SD_STAGE}/PortalOS/bin/fatresize"
  chmod +x "${SD_STAGE}/PortalOS/bin/fatresize"
fi
cp -r "${ROOT_DIR}/assets" "${SD_STAGE}/PortalOS/"
cp "${ROOT_DIR}/target/tg5050/"*.sh "${SD_STAGE}/PortalOS/"
chmod +x "${SD_STAGE}/PortalOS/"*.sh
cp "${ROOT_DIR}/target/tg5050/.tmp_update/updater" "${SD_STAGE}/.tmp_update/updater"
cp "${ROOT_DIR}/target/tg5050/.tmp_update/tg5050.sh" "${SD_STAGE}/.tmp_update/tg5050.sh"
chmod +x "${SD_STAGE}/.tmp_update/updater" "${SD_STAGE}/.tmp_update/tg5050.sh"
cp "${ROOT_DIR}/target/tg5050/trimui/app/MainUI" "${SD_STAGE}/trimui/app/MainUI"
cp "${ROOT_DIR}/target/tg5050/trimui/app/runtrimui.sh" "${SD_STAGE}/trimui/app/runtrimui.sh"
chmod +x "${SD_STAGE}/trimui/app/MainUI" "${SD_STAGE}/trimui/app/runtrimui.sh"
cp -r "${ROOT_DIR}/target/tg5050/Apps/." "${SD_STAGE}/Apps/"
chmod +x "${SD_STAGE}/Apps/"*"/launch.sh" 2>/dev/null || true
cp -rn "${ROOT_DIR}/assets/themes/." "${SD_STAGE}/Themes/" 2>/dev/null || true

# Ensure all staged files/directories are readable & writable by any user
chmod -R a+rwX "${SD_STAGE}"
if [[ -n "${SUDO_UID:-}" && -n "${SUDO_GID:-}" ]]; then
  chown -R "${SUDO_UID}:${SUDO_GID}" "${SD_STAGE}"
fi

# Compute required size (+512 MiB headroom, or override with PORTAL_SD_SIZE_GB=64)
USED_MB="$(du -sm "${SD_STAGE}" | awk '{print $1}')"
if [[ -n "${PORTAL_SD_SIZE_GB:-}" ]]; then
  IMG_MB=$((PORTAL_SD_SIZE_GB * 1024 - 64))
else
  IMG_MB=$((USED_MB + 512))
  if (( IMG_MB < 2200 )); then IMG_MB=2200; fi
fi
PART_OFFSET=$((1024 * 1024)) # 1 MiB alignment

echo "[PortalOS] Creating ${IMG_MB} MiB FAT32 SD image at ${OUT_IMG}..."
rm -f "${OUT_IMG}"
truncate -s "${IMG_MB}M" "${OUT_IMG}"
parted -s "${OUT_IMG}" mklabel msdos
parted -s "${OUT_IMG}" mkpart primary fat32 1MiB 100%

if command -v mcopy >/dev/null 2>&1 && command -v mkfs.vfat >/dev/null 2>&1; then
  PART_LEN_SECTORS=$(( (IMG_MB * 1024 * 1024 - PART_OFFSET) / 512 ))
  # Format partition in place using mformat/mkfs.vfat on a temporary partition file
  PART_IMG="${ROOT_DIR}/dist/part_fat32.img"
  rm -f "${PART_IMG}"
  truncate -s "$((PART_LEN_SECTORS * 512))" "${PART_IMG}"
  mkfs.vfat -F 32 -s 64 -n PORTALOS "${PART_IMG}" >/dev/null
  shopt -s dotglob nullglob
  MTOOLS_SKIP_CHECK=1 mcopy -s -i "${PART_IMG}" "${SD_STAGE}/"* ::/
  shopt -u dotglob nullglob
  dd if="${PART_IMG}" of="${OUT_IMG}" bs=1M seek=1 conv=notrunc status=none
  rm -f "${PART_IMG}"
else
  echo "[PortalOS] Note: 'mtools' (mcopy) not installed; skipping raw .img population."
  echo "[PortalOS] Staged SD folder is ready at: ${SD_STAGE}"
  echo "[PortalOS] Copy its contents to a FAT32 SD card, or install mtools and re-run."
  exit 0
fi

chmod a+rw "${OUT_IMG}"
if [[ -n "${SUDO_UID:-}" && -n "${SUDO_GID:-}" ]]; then
  chown "${SUDO_UID}:${SUDO_GID}" "${OUT_IMG}"
fi

echo "[PortalOS] Image ready: ${OUT_IMG}"
ls -lh "${OUT_IMG}"
