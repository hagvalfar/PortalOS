#!/usr/bin/env bash
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
exec env PORTAL_DEVICE=tg5040 "${ROOT_DIR}/scripts/build-ota-package.sh" "$@"
