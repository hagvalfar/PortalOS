#!/usr/bin/env bash
# Assembles the GitHub Pages site (site/index.html plus fonts, logo and
# screenshots) into an output directory.
#
#   scripts/build-site.sh [out-dir]           default: build/site
#   scripts/build-site.sh --publish           build and push to the gh-pages branch
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PUBLISH=0
OUT="${ROOT_DIR}/build/site"
for arg in "$@"; do
  case "${arg}" in
    --publish) PUBLISH=1 ;;
    *) OUT="${arg}" ;;
  esac
done

rm -rf "${OUT}"
mkdir -p "${OUT}/fonts" "${OUT}/img/screenshots" "${OUT}/img/bootscreens"
cp "${ROOT_DIR}/site/index.html" "${OUT}/"
cp "${ROOT_DIR}/assets/fonts/PortalSans.ttf" "${ROOT_DIR}/assets/fonts/PortalSans-Bold.ttf" \
   "${ROOT_DIR}/assets/fonts/OFL.txt" "${OUT}/fonts/"
cp "${ROOT_DIR}/docs/img/emblem.svg" "${ROOT_DIR}/docs/img/logo-dark.png" "${OUT}/img/"
cp "${ROOT_DIR}/docs/screenshots/"*.png "${OUT}/img/screenshots/"
cp "${ROOT_DIR}/assets/boot/bootscreens/"*_thumb.png "${OUT}/img/bootscreens/"
touch "${OUT}/.nojekyll"
echo "[PortalOS] Site assembled in ${OUT}"

if [[ "${PUBLISH}" == "1" ]]; then
  WORK="$(mktemp -d)"
  trap 'rm -rf "${WORK}"' EXIT
  REMOTE="$(git -C "${ROOT_DIR}" remote get-url origin)"
  if git -C "${ROOT_DIR}" ls-remote --exit-code --heads origin gh-pages >/dev/null 2>&1; then
    git clone -q --depth 1 --branch gh-pages "${REMOTE}" "${WORK}"
  else
    git init -q "${WORK}"
    git -C "${WORK}" checkout -q --orphan gh-pages
    git -C "${WORK}" remote add origin "${REMOTE}"
  fi
  find "${WORK}" -mindepth 1 -maxdepth 1 ! -name .git -exec rm -rf {} +
  cp -r "${OUT}/." "${WORK}/"
  git -C "${WORK}" add -A
  if git -C "${WORK}" diff --cached --quiet; then
    echo "[PortalOS] gh-pages is already up to date"
  else
    git -C "${WORK}" commit -q -m "Update site from $(git -C "${ROOT_DIR}" rev-parse --short HEAD)"
    git -C "${WORK}" push -q origin gh-pages
    echo "[PortalOS] Published to gh-pages"
  fi
fi
