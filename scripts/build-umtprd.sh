#!/usr/bin/env bash
# Cross-compiles uMTP-Responder (umtprd, GPLv3) for the TG5050, used by
# target/tg5050/usb_mtp.sh for USB file transfer. The result goes to
# target/tg5050/umtprd/ together with its license and the exact source
# revision (needed to meet the GPL when the binary is shipped on the image).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLCHAIN_IMAGE="${TG5050_TOOLCHAIN_IMAGE:-ghcr.io/loveretro/tg5050-toolchain:latest}"
UMTPRD_REPO="https://github.com/viveris/uMTP-Responder.git"
UMTPRD_REV="${UMTPRD_REV:-2727e78}"
OUT_DIR="${ROOT_DIR}/target/tg5050/umtprd"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

git clone -q "${UMTPRD_REPO}" "${WORK}/src"
git -C "${WORK}/src" checkout -q "${UMTPRD_REV}"
REV="$(git -C "${WORK}/src" rev-parse HEAD)"

docker run --rm --user "$(id -u):$(id -g)" \
  -v "${WORK}/src:/src" -w /src \
  "${TOOLCHAIN_IMAGE}" \
  make CC=/opt/aarch64-nextui-linux-gnu/bin/aarch64-nextui-linux-gnu-gcc -j"$(nproc)"

mkdir -p "${OUT_DIR}"
cp "${WORK}/src/umtprd" "${OUT_DIR}/umtprd"
cp "${WORK}/src/LICENSE" "${OUT_DIR}/LICENSE"
printf 'uMTP-Responder (umtprd), GPL-3.0\nSource: %s\nRevision: %s\nBuilt unmodified with scripts/build-umtprd.sh\n' \
  "${UMTPRD_REPO}" "${REV}" > "${OUT_DIR}/SOURCE"
echo "[PortalOS] umtprd ready at ${OUT_DIR}/umtprd (rev ${REV})"
