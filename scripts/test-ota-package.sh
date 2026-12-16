#!/usr/bin/env bash
# Verifies a PortalOS OTA package the exact way the Trimui device does:
# with busybox gzip + busybox tar (no tar -z), checking SHA-256, device ID,
# version consistency, required binaries/scripts/assets, and excluded user data.
set -euo pipefail

if [[ "$#" -lt 2 ]]; then
  echo "Usage: $0 <path-to-ota.tar.gz> <expected-device: tg5050|tg5040|tg3040> [--tag vX.Y.Z]"
  exit 1
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OTA_TAR="$1"
EXPECTED_DEV="$2"
EXPECTED_TAG=""
if [[ "${3:-}" == "--tag" && -n "${4:-}" ]]; then
  EXPECTED_TAG="${4#v}"
fi

if [[ ! -f "${OTA_TAR}" ]]; then
  echo "[OTA-TEST] FAIL: Archive not found: ${OTA_TAR}"
  exit 1
fi

# 1. Verify .sha256 sidecar if present
if [[ -f "${OTA_TAR}.sha256" ]]; then
  (cd "$(dirname "${OTA_TAR}")" && sha256sum -c "$(basename "${OTA_TAR}.sha256")")
  echo "[OTA-TEST] SHA-256 checksum OK"
fi

# 2. Choose busybox when available (mirrors stock Trimui busybox tar without -z)
if command -v busybox >/dev/null 2>&1; then
  GZIP_CMD="busybox gzip"
  TAR_CMD="busybox tar"
  echo "[OTA-TEST] Using busybox gzip + busybox tar"
else
  GZIP_CMD="gzip"
  TAR_CMD="tar"
  echo "[OTA-TEST] Warning: busybox not installed, falling back to system gzip + tar"
fi

# 3. Gzip integrity & extraction without tar -z
${GZIP_CMD} -t "${OTA_TAR}"
TMP_DIR="$(mktemp -d /tmp/portalos-ota-test.XXXXXX)"
trap 'rm -rf "${TMP_DIR}"' EXIT
${GZIP_CMD} -dc "${OTA_TAR}" | ${TAR_CMD} -xf - -C "${TMP_DIR}"

# 4. Device ID check
DEV_FILE="${TMP_DIR}/PortalOS/ota_device.txt"
if [[ ! -f "${DEV_FILE}" ]]; then
  echo "[OTA-TEST] FAIL: Missing PortalOS/ota_device.txt"
  exit 1
fi
PKG_DEV="$(tr -d ' \r\n\t' < "${DEV_FILE}")"
if [[ "${PKG_DEV}" != "${EXPECTED_DEV}" ]]; then
  echo "[OTA-TEST] FAIL: Device ID mismatch: got '${PKG_DEV}', expected '${EXPECTED_DEV}'"
  exit 1
fi
echo "[OTA-TEST] Device ID OK: ${PKG_DEV}"

# 5. Version consistency check (CMakeLists.txt == kPortalOsVersion == ota_version.txt == git tag)
CMAKE_VER="$(grep -oE 'project\(PortalOS VERSION [0-9]+\.[0-9]+(\.[0-9]+)?' "${ROOT_DIR}/CMakeLists.txt" | awk '{print $3}')"
CODE_VER="$(grep -oE 'kPortalOsVersion = "[^"]+"' "${ROOT_DIR}/src/core/network.hpp" | cut -d'"' -f2)"
PKG_VER="$(tr -d ' \r\n\t' < "${TMP_DIR}/PortalOS/ota_version.txt")"
if [[ "${CMAKE_VER}" != "${CODE_VER}" || "${PKG_VER}" != "${CODE_VER}" ]]; then
  echo "[OTA-TEST] FAIL: Version mismatch (CMake=${CMAKE_VER}, code=${CODE_VER}, pkg=${PKG_VER})"
  exit 1
fi
if [[ -n "${EXPECTED_TAG}" && "${CODE_VER}" != "${EXPECTED_TAG}" ]]; then
  echo "[OTA-TEST] FAIL: Tag version (${EXPECTED_TAG}) != code version (${CODE_VER})"
  exit 1
fi
echo "[OTA-TEST] Version OK: ${PKG_VER}"

# 6. Required files & ELF architecture check
REQUIRED_FILES=(
  "PortalOS/bin/portal-xmb"
  "PortalOS/bin/portal-powerd"
  "PortalOS/certs/cacert.pem"
  "PortalOS/runportal.sh"
  "PortalOS/expand_sdcard.sh"
  "PortalOS/usb_mtp.sh"
  "PortalOS/time_sync.sh"
  "PortalOS/app_runner.sh"
  ".tmp_update/updater"
  ".tmp_update/${EXPECTED_DEV}.sh"
  "PortalOS/assets/fonts/PortalSans.ttf"
  "PortalOS/assets/lang/en.lang"
  "PortalOS/assets/lang/de.lang"
  "PortalOS/assets/lang/es.lang"
  "PortalOS/assets/lang/fr.lang"
  "PortalOS/assets/lang/it.lang"
  "PortalOS/assets/lang/pt.lang"
  "PortalOS/assets/lang/pl.lang"
  "PortalOS/assets/lang/ja.lang"
)
if [[ "${EXPECTED_DEV}" == "tg3040" ]]; then
  REQUIRED_FILES+=("PortalOS/launch_retro.sh")
else
  REQUIRED_FILES+=("PortalOS/launch_ppsspp.sh")
fi
for rel in "${REQUIRED_FILES[@]}"; do
  if [[ ! -s "${TMP_DIR}/${rel}" ]]; then
    echo "[OTA-TEST] FAIL: Missing or empty required file: ${rel}"
    exit 1
  fi
done

if command -v readelf >/dev/null 2>&1; then
  for bin in "PortalOS/bin/portal-xmb" "PortalOS/bin/portal-powerd"; do
    if ! readelf -h "${TMP_DIR}/${bin}" | grep -q "AArch64"; then
      echo "[OTA-TEST] FAIL: ${bin} is not an AArch64 ELF binary"
      exit 1
    fi
  done
fi

# 7. Ensure user data is NOT overwritten by OTA
FORBIDDEN_PATHS=(
  "PortalOS/portal.conf"
  "PortalOS/keyremap.conf"
  "PortalOS/game_stats.tsv"
  "Emus"
  "ISO"
  "PSP"
  "Music"
  "Videos"
  "Pictures"
  "Themes"
)
for rel in "${FORBIDDEN_PATHS[@]}"; do
  if [[ -e "${TMP_DIR}/${rel}" ]]; then
    echo "[OTA-TEST] FAIL: User data path must NOT be in OTA archive: ${rel}"
    exit 1
  fi
done

echo "[OTA-TEST] PASS: ${OTA_TAR} (${EXPECTED_DEV}, v${PKG_VER}) verified cleanly!"
