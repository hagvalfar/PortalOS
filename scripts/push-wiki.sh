#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WIKI_REMOTE="${PORTAL_WIKI_REMOTE:-https://github.com/hagvalfar/PortalOS.wiki.git}"
TMP_WIKI="/tmp/PortalOS.wiki"

rm -rf "${TMP_WIKI}"
GIT_TERMINAL_PROMPT=0 git clone "${WIKI_REMOTE}" "${TMP_WIKI}"
cp "${ROOT_DIR}"/wiki/*.md "${TMP_WIKI}/"

cd "${TMP_WIKI}"
git add *.md
if git diff --cached --quiet; then
  echo "[PortalOS] GitHub Wiki is already up to date."
  exit 0
fi

git -c user.name="PortalOS" -c user.email="portalos@localhost" commit -m "Update PortalOS Wiki documentation ($(git -C "${ROOT_DIR}" describe --tags --always 2>/dev/null || echo dev))"
GIT_TERMINAL_PROMPT=0 git push origin HEAD
echo "[PortalOS] GitHub Wiki updated successfully: https://github.com/hagvalfar/PortalOS/wiki"
