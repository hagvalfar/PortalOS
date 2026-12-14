#!/usr/bin/env bash
# Renders the in-game volume bar images (assets/osd/vol_<lang>_<level>.png).
#
# They copy the XMB's own volume indicator (XmbApp::render_volume_indicator):
# a 420x54 panel in style::kSurface with style::kRadius corners, the label at
# (18, 16) in 17 px PortalSans, and 20 segments of 9x18 px with 3 px gaps from
# x = 150. portal-powerd hands them to the stock trimui_osdd as toast
# backgrounds while a game is running. Re-run after changing that look.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/assets/osd"
FONT="${ROOT_DIR}/assets/fonts/PortalSans.ttf"
MAGICK="$(command -v magick || command -v convert)"

mkdir -p "${OUT_DIR}"

render() {
  local lang="$1" label="$2" level i x fill
  for level in $(seq 0 20); do
    local args=()
    for i in $(seq 0 19); do
      x=$((150 + i * 12))
      if (( i < level )); then fill="rgba(255,255,255,0.95)"; else fill="rgba(255,255,255,0.18)"; fi
      args+=(-fill "${fill}" -draw "rectangle ${x},18 $((x + 8)),35")
    done
    "${MAGICK}" -size 420x54 xc:none \
      -fill "rgba(17,17,17,0.94)" -draw "roundrectangle 0,0 419,53 6,6" \
      -font "${FONT}" -pointsize 17 -fill white -gravity NorthWest -annotate +18+16 "${label}" \
      "${args[@]}" \
      -depth 8 -define png:color-type=6 "${OUT_DIR}/vol_${lang}_$(printf '%02d' "${level}").png"
  done
}

render en "Volume"
render de "Lautstärke"
echo "[PortalOS] Volume OSD images written to ${OUT_DIR}"
