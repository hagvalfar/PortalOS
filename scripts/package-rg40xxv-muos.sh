#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build/rg40xxv"
OUT_DIR="${ROOT_DIR}/dist"
STAGE_DIR="$(mktemp -d /tmp/portalos-rg40xxv-muos.XXXXXX)"
trap 'rm -rf "${STAGE_DIR}"' EXIT

VERSION="$(grep -oE 'kPortalOsVersion = "[^"]+"' "${ROOT_DIR}/src/core/network.hpp" | cut -d'"' -f2)"
OUT_TAR="${OUT_DIR}/PortalOS-v${VERSION}-RG40XXV-muOS.tar.gz"

if [[ ! -x "${BUILD_DIR}/portal-xmb" ]]; then
  echo "[PortalOS RG40XXV] Binaries missing — running build-rg40xxv.sh..."
  RG40XXV_USE_DOCKER=1 "${ROOT_DIR}/scripts/build-rg40xxv.sh"
fi

mkdir -p "${OUT_DIR}"
mkdir -p "${STAGE_DIR}/PortalOS/bin" \
         "${STAGE_DIR}/PortalOS/assets" \
         "${STAGE_DIR}/PortalOS/certs" \
         "${STAGE_DIR}/PortalOS/logs" \
         "${STAGE_DIR}/MUOS/application/PortalOS"

cp "${BUILD_DIR}/portal-xmb" "${STAGE_DIR}/PortalOS/bin/portal-xmb"
cp "${BUILD_DIR}/portal-powerd" "${STAGE_DIR}/PortalOS/bin/portal-powerd"
chmod +x "${STAGE_DIR}/PortalOS/bin/portal-xmb" "${STAGE_DIR}/PortalOS/bin/portal-powerd"

cp "${ROOT_DIR}/target/rg40xxv/runportal.sh" "${STAGE_DIR}/PortalOS/runportal.sh"
cp "${ROOT_DIR}/target/rg40xxv/launch_retro.sh" "${STAGE_DIR}/PortalOS/launch_retro.sh"
cp "${ROOT_DIR}/target/rg40xxv/app_runner.sh" "${STAGE_DIR}/PortalOS/app_runner.sh"
chmod +x "${STAGE_DIR}/PortalOS/"*.sh

cp "${ROOT_DIR}/target/rg40xxv/muos/PortalOS/mux_launch.sh" \
   "${STAGE_DIR}/MUOS/application/PortalOS/mux_launch.sh"
chmod +x "${STAGE_DIR}/MUOS/application/PortalOS/mux_launch.sh"

# Ship core assets (fonts, icons, lang, sounds, themes, stores, retro_bgm, retro_frames)
cp -r "${ROOT_DIR}/assets/"* "${STAGE_DIR}/PortalOS/assets/"
cp "${ROOT_DIR}/target/tg5050/certs/cacert.pem" "${STAGE_DIR}/PortalOS/certs/cacert.pem"

printf 'rg40xxv\n' > "${STAGE_DIR}/PortalOS/ota_device.txt"
printf '%s\n' "${VERSION}" > "${STAGE_DIR}/PortalOS/ota_version.txt"
printf '%s\n' "${VERSION}" > "${STAGE_DIR}/PortalOS/version.txt"
date +%s > "${STAGE_DIR}/PortalOS/build_epoch.txt"

# Clean tar without gzip-in-tar assumptions
tar -cf - -C "${STAGE_DIR}" PortalOS MUOS | gzip -n -9 > "${OUT_TAR}"
(cd "${OUT_DIR}" && sha256sum "$(basename "${OUT_TAR}")" > "$(basename "${OUT_TAR}").sha256")

echo "[PortalOS RG40XXV] muOS bundle ready: ${OUT_TAR}"
ls -lh "${OUT_TAR}" "${OUT_TAR}.sha256"
