#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/vendor/tsps-stock"
mkdir -p "${OUT_DIR}"

echo "[PortalOS] Downloading Trimui Smart Pro S (TG5050) stock OS & SD base packages..."

declare -A FILES=(
  ["sd_recovery_tg5050_smart_pro_S_v1.0.1_20251218.7z"]="https://github.com/trimui/firmware_smartpro_s/releases/download/v1.0.1/sd_recovery_tg5050_smart_pro_S_v1.0.1_20251218.7z"
  ["trimui_tg5050_20251218_v1.0.1.7z"]="https://github.com/trimui/firmware_smartpro_s/releases/download/v1.0.1/trimui_tg5050_20251218_v1.0.1.7z"
  ["trimui_smartpro_S_tg5050_sd_base_20251222.7z"]="https://github.com/trimui/assets_smartpro_s/releases/download/20251222/trimui_smartpro_S_tg5050_sd_base_20251222.7z"
)

for fname in "${!FILES[@]}"; do
  url="${FILES[$fname]}"
  dest="${OUT_DIR}/${fname}"
  if [[ -f "${dest}" ]]; then
    echo "  -> Already present: ${fname}"
  else
    echo "  -> Fetching ${fname}..."
    curl -fL --progress-bar -o "${dest}.part" "${url}"
    mv "${dest}.part" "${dest}"
  fi
done

echo "[PortalOS] Done. Files stored in: ${OUT_DIR}"
ls -lh "${OUT_DIR}"
