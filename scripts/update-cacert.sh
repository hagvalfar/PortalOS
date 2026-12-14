#!/usr/bin/env bash
# Refreshes the CA bundle shipped as PortalOS/certs/cacert.pem. The stock
# TG5050 firmware has an empty /etc/ssl/certs, so without it every HTTPS
# request (OTA updates, stores, cover art) fails certificate verification.
# Source: Mozilla's CA store as extracted by the curl project (MPL-2.0).
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${ROOT_DIR}/target/tg5050/certs/cacert.pem"
TMP="$(mktemp)"
trap 'rm -f "${TMP}"' EXIT
curl -fsSL -o "${TMP}" https://curl.se/ca/cacert.pem
EXPECTED="$(curl -fsSL https://curl.se/ca/cacert.pem.sha256 | awk '{print $1}')"
ACTUAL="$(sha256sum "${TMP}" | awk '{print $1}')"
[[ "${EXPECTED}" == "${ACTUAL}" ]] || { echo "checksum mismatch"; exit 1; }
mkdir -p "$(dirname "${OUT}")"
mv "${TMP}" "${OUT}"
trap - EXIT
echo "[PortalOS] CA bundle updated: $(grep -m1 'as of' "${OUT}")"
