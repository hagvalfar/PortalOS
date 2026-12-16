#!/usr/bin/env bash
set -euo pipefail
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PORTAL_DEVICE=tg3040 exec "${ROOT_DIR}/scripts/build-ota-package.sh" "$@"
