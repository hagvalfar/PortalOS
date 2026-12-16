#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SD_STAGE="${ROOT_DIR}/dist/PortalOS-TG5040-SD"
OUT_IMG="${PORTAL_OUT_IMG:-${ROOT_DIR}/dist/PortalOS-TG5040-PPSSPP-2.0-SD.img}"
STOCK_BASE="${ROOT_DIR}/vendor/tsp-stock/trimui_smartpro_sd_base_1.1.0_20250430.zip"
PPSSPP2_ZIP="${ROOT_DIR}/vendor/ppsspp2-tg5040/ppsspp-powervr-handhelds-v2.0-trimui.1.zip"
TG_BIN="${ROOT_DIR}/build/tg5040/portal-xmb"

if [[ ! -x "${TG_BIN}" ]]; then
  echo "[PortalOS TG5040] Binary not found — running build-tg5040.sh..."
  "${ROOT_DIR}/scripts/build-tg5040.sh"
fi

if [[ ! -f "${STOCK_BASE}" ]]; then
  echo "[PortalOS TG5040] Error: stock SD base not found at ${STOCK_BASE}"
  echo "Download trimui_smartpro_sd_base_1.1.0_20250430.zip from https://github.com/trimui/assets_smartpro/releases"
  exit 1
fi

if [[ ! -f "${PPSSPP2_ZIP}" ]]; then
  echo "[PortalOS TG5040] Error: PPSSPP 2.0 PowerVR release not found at ${PPSSPP2_ZIP}"
  echo "Download ppsspp-powervr-handhelds-v2.0-trimui.1.zip from https://github.com/JuggyMcNutty/ppsspp-powervr-handhelds/releases"
  exit 1
fi

echo "[PortalOS TG5040] Staging SD card filesystem in ${SD_STAGE}..."
rm -rf "${SD_STAGE}"
mkdir -p "${SD_STAGE}"

# 1. Extract official TG5040 SD base (flatten top-level trimui_smartpro_sd_base_1.1.0/ directory)
TMP_BASE="/tmp/portalos-tg5040-base"
rm -rf "${TMP_BASE}"
mkdir -p "${TMP_BASE}"
unzip -q "${STOCK_BASE}" -d "${TMP_BASE}"
if [[ -d "${TMP_BASE}/trimui_smartpro_sd_base_1.1.0" ]]; then
  shopt -s dotglob nullglob
  mv "${TMP_BASE}/trimui_smartpro_sd_base_1.1.0/"* "${SD_STAGE}/"
  shopt -u dotglob nullglob
else
  shopt -s dotglob nullglob
  mv "${TMP_BASE}/"* "${SD_STAGE}/"
  shopt -u dotglob nullglob
fi
rm -rf "${TMP_BASE}"

rm -rf "${SD_STAGE}/Apps/user_guide" "${SD_STAGE}/Apps/BootRetroArch"

# 2. Install PPSSPP 2.0 (PowerVR GE8300 / Vulkan stutter-fixed) from JuggyMcNutty/ppsspp-powervr-handhelds
echo "[PortalOS TG5040] Installing PPSSPP 2.0 (PowerVR GE8300)..."
TMP_PSP="/tmp/portalos-tg5040-ppsspp2"
rm -rf "${TMP_PSP}"
mkdir -p "${TMP_PSP}" "${SD_STAGE}/Emus/PPSSPP" "${SD_STAGE}/.config/ppsspp/PSP/SYSTEM"
unzip -q "${PPSSPP2_ZIP}" -d "${TMP_PSP}"

# Preserve stock gamecontrollerdb.txt if present
cp "${SD_STAGE}/Emus/PPSSPP/assets/gamecontrollerdb.txt" /tmp/portal_tg5040_gcdb.txt 2>/dev/null || true

cp "${TMP_PSP}/Emu/PSP/PPSSPPSDL_TrimUI" "${SD_STAGE}/Emus/PPSSPP/PPSSPPSDL_TrimUI"
chmod +x "${SD_STAGE}/Emus/PPSSPP/PPSSPPSDL_TrimUI"
rm -rf "${SD_STAGE}/Emus/PPSSPP/assets"
cp -r "${TMP_PSP}/Emu/PSP/assets" "${SD_STAGE}/Emus/PPSSPP/assets"
if [[ -f /tmp/portal_tg5040_gcdb.txt && ! -f "${SD_STAGE}/Emus/PPSSPP/assets/gamecontrollerdb.txt" ]]; then
  cp /tmp/portal_tg5040_gcdb.txt "${SD_STAGE}/Emus/PPSSPP/assets/gamecontrollerdb.txt"
fi
rm -f /tmp/portal_tg5040_gcdb.txt

# Apply measured-accurate Smart Pro defaults (Vulkan, 1x, FrameSkip=0, CPUSpeed=0, SkipGPUReadbackMode=0)
if [[ -f "${TMP_PSP}/Emu/PSP/default_configs/SYSTEM/ppsspp-SmartPro.ini" ]]; then
  cp "${TMP_PSP}/Emu/PSP/default_configs/SYSTEM/ppsspp-SmartPro.ini" \
     "${SD_STAGE}/.config/ppsspp/PSP/SYSTEM/ppsspp.ini"
fi
if [[ -f "${SD_STAGE}/.config/ppsspp/PSP/SYSTEM/ppsspp.ini" ]]; then
  sed -i 's/^Language = zh_CN/Language = en_US/' "${SD_STAGE}/.config/ppsspp/PSP/SYSTEM/ppsspp.ini"
fi
rm -rf "${TMP_PSP}"

# 3. Install PortalOS TG5040 binaries, assets, boot hooks, and user directories
mkdir -p "${SD_STAGE}/PortalOS/bin" \
         "${SD_STAGE}/PortalOS/certs" \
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
if [[ -x "${ROOT_DIR}/build/tg5040/portal-powerd" ]]; then
  cp "${ROOT_DIR}/build/tg5040/portal-powerd" "${SD_STAGE}/PortalOS/bin/portal-powerd"
  chmod +x "${SD_STAGE}/PortalOS/bin/portal-powerd"
fi

cp "${ROOT_DIR}/target/tg5040/certs/cacert.pem" "${SD_STAGE}/PortalOS/certs/cacert.pem"
if [[ -f "${ROOT_DIR}/target/tg5040/umtprd/umtprd" ]]; then
  cp "${ROOT_DIR}/target/tg5040/umtprd/umtprd" "${SD_STAGE}/PortalOS/bin/umtprd"
  chmod +x "${SD_STAGE}/PortalOS/bin/umtprd"
  mkdir -p "${SD_STAGE}/PortalOS/licenses"
  cp "${ROOT_DIR}/target/tg5040/umtprd/LICENSE" "${SD_STAGE}/PortalOS/licenses/umtprd-GPL-3.0.txt" 2>/dev/null || true
  cp "${ROOT_DIR}/target/tg5040/umtprd/SOURCE" "${SD_STAGE}/PortalOS/licenses/umtprd-SOURCE.txt" 2>/dev/null || true
fi
if [[ -x "${ROOT_DIR}/target/tg5040/fatresize" ]]; then
  cp "${ROOT_DIR}/target/tg5040/fatresize" "${SD_STAGE}/PortalOS/bin/fatresize"
  chmod +x "${SD_STAGE}/PortalOS/bin/fatresize"
fi

cp -r "${ROOT_DIR}/assets" "${SD_STAGE}/PortalOS/"
cp "${ROOT_DIR}/target/tg5040/"*.sh "${SD_STAGE}/PortalOS/"
date +%s > "${SD_STAGE}/PortalOS/build_epoch.txt"
printf 'tg5040\n' > "${SD_STAGE}/PortalOS/ota_device.txt"
chmod +x "${SD_STAGE}/PortalOS/"*.sh
cp "${ROOT_DIR}/target/tg5040/.tmp_update/updater" "${SD_STAGE}/.tmp_update/updater"
cp "${ROOT_DIR}/target/tg5040/.tmp_update/tg5040.sh" "${SD_STAGE}/.tmp_update/tg5040.sh"
chmod +x "${SD_STAGE}/.tmp_update/updater" "${SD_STAGE}/.tmp_update/tg5040.sh"
cp "${ROOT_DIR}/target/tg5040/trimui/app/MainUI" "${SD_STAGE}/trimui/app/MainUI"
cp "${ROOT_DIR}/target/tg5040/trimui/app/runtrimui.sh" "${SD_STAGE}/trimui/app/runtrimui.sh"
chmod +x "${SD_STAGE}/trimui/app/MainUI" "${SD_STAGE}/trimui/app/runtrimui.sh"
cp -r "${ROOT_DIR}/target/tg5040/Apps/." "${SD_STAGE}/Apps/"
chmod +x "${SD_STAGE}/Apps/"*"/launch.sh" 2>/dev/null || true
cp -rn "${ROOT_DIR}/assets/themes/." "${SD_STAGE}/Themes/" 2>/dev/null || true

# Ensure all staged files/directories are readable & writable by any user
chmod -R a+rwX "${SD_STAGE}"
if [[ -n "${SUDO_UID:-}" && -n "${SUDO_GID:-}" ]]; then
  chown -R "${SUDO_UID}:${SUDO_GID}" "${SD_STAGE}"
fi

# Compute required image size (+512 MiB headroom, or override with PORTAL_SD_SIZE_GB=64)
USED_MB="$(du -sm "${SD_STAGE}" | awk '{print $1}')"
if [[ -n "${PORTAL_SD_SIZE_GB:-}" ]]; then
  IMG_MB=$((PORTAL_SD_SIZE_GB * 1024 - 64))
else
  IMG_MB=$((USED_MB + 512))
  if (( IMG_MB < 2200 )); then IMG_MB=2200; fi
fi
PART_OFFSET=$((1024 * 1024))

echo "[PortalOS TG5040] Creating ${IMG_MB} MiB FAT32 SD image at ${OUT_IMG}..."
rm -f "${OUT_IMG}"
truncate -s "${IMG_MB}M" "${OUT_IMG}"
parted -s "${OUT_IMG}" mklabel msdos
parted -s "${OUT_IMG}" mkpart primary fat32 1MiB 100%

if command -v mcopy >/dev/null 2>&1 && command -v mkfs.vfat >/dev/null 2>&1; then
  PART_LEN_SECTORS=$(( (IMG_MB * 1024 * 1024 - PART_OFFSET) / 512 ))
  PART_IMG="${ROOT_DIR}/dist/part_fat32_tg5040.img"
  rm -f "${PART_IMG}"
  truncate -s "$((PART_LEN_SECTORS * 512))" "${PART_IMG}"
  mkfs.vfat -F 32 -s 64 -n PORTALOS "${PART_IMG}" >/dev/null
  shopt -s dotglob nullglob
  MTOOLS_SKIP_CHECK=1 mcopy -s -i "${PART_IMG}" "${SD_STAGE}/"* ::/
  shopt -u dotglob nullglob
  dd if="${PART_IMG}" of="${OUT_IMG}" bs=1M seek=1 conv=notrunc status=none
  rm -f "${PART_IMG}"
else
  echo "[PortalOS TG5040] Note: 'mtools' (mcopy) not installed; staged folder ready at: ${SD_STAGE}"
  exit 0
fi

chmod a+rw "${OUT_IMG}"
if [[ -n "${SUDO_UID:-}" && -n "${SUDO_GID:-}" ]]; then
  chown "${SUDO_UID}:${SUDO_GID}" "${OUT_IMG}"
fi

echo "[PortalOS TG5040] Image ready: ${OUT_IMG}"
ls -lh "${OUT_IMG}"
