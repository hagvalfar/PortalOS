#!/usr/bin/env bash
# Draws PortalOS's own RetroArch frames (overlays) for the old consoles into
# assets/retro_frames/<WxH>/: <sys>.png with a transparent window where the
# game is drawn, and <sys>.cfg for RetroArch.
# launch_retro.sh lets RetroArch centre the game at a whole-number scale with
# square pixels; the windows below are those sizes on 1024x768. Needs ImageMagick (convert).
#
#   scripts/gen-retro-frames.sh
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${ROOT_DIR}/assets/retro_frames"
FONT="${ROOT_DIR}/assets/fonts/PortalSans-Bold.ttf"
# sys  base-w base-h  body-top body-bottom bezel accent label
SYSTEMS=(
  "gb   160 144 #cfcdc3 #a7a59a #3f424c #2c2f6b GB"
  "gbc  160 144 #2f8191 #1b5562 #161a21 #e8f4f6 GBC"
  "gg   160 144 #2a2c33 #141519 #08090b #4aa3df GG"
  "gba  240 160 #4d41a3 #2c2470 #15122b #d8d2ff GBA"
  "nes  256 240 #c2bfb8 #8d8a84 #262626 #b22222 NES"
  "snes 256 224 #cdcadb #9f9bb6 #35304b #5b4a9c SNES"
  "md   320 224 #202020 #090909 #000000 #e4002b MD"
  "ms   256 192 #232328 #0d0d0f #000000 #3c78d8 MS"
  "pce  256 240 #eeede8 #cbc9c1 #2a2a2a #f57c20 PCE"
)

# Screens: Brick 1024x768, Smart Pro / Smart Pro S 1280x720. The window is the
# whole-number scale RetroArch picks; a system whose picture would fill the
# screen gets no frame.
for RES in 1024x768 1280x720; do
W=${RES%x*}
H=${RES#*x}
mkdir -p "${OUT}/${RES}"
FRAMES=()
for sysspec in "${SYSTEMS[@]}"; do
  read -r sys bw bh top bottom bezel accent label <<<"${sysspec}"
  sx=$((W / bw)); sy=$((H / bh)); sc=$((sx < sy ? sx : sy))
  w=$((bw * sc)); h=$((bh * sc))
  x=$(((W - w) / 2)); y=$(((H - h) / 2))
  (( x < 24 && y < 24 )) && continue
  FRAMES+=("${sys} ${x} ${y} ${w} ${h} ${top} ${bottom} ${bezel} ${accent} ${label}")
done
for spec in "${FRAMES[@]}"; do
  read -r sys x y w h top bottom bezel accent label <<<"${spec}"
  x2=$((x + w - 1))
  y2=$((y + h - 1))
  pad=10
  bx1=$((x - pad)); by1=$((y - pad)); bx2=$((x2 + pad)); by2=$((y2 + pad))
  args=(-size "${W}x${H}" "gradient:${top}-${bottom}"
        # fine diagonal texture
        \( -size "${W}x${H}" pattern:leftshingle -negate -alpha set -channel A -evaluate set 4% +channel \)
        -compose over -composite
        # bezel around the game window, with a light edge
        -fill "${bezel}" -draw "roundrectangle ${bx1},${by1} ${bx2},${by2} 14,14"
        -fill none -stroke "rgba(255,255,255,0.18)" -strokewidth 2
        -draw "roundrectangle $((bx1 - 2)),$((by1 - 2)) $((bx2 + 2)),$((by2 + 2)) 16,16"
        -stroke none)
  side=$x
  if (( side >= 100 )); then
    # wide side panels: label on the left, colour stripe and grille on the right
    cx=$((x / 2))
    # vertical labels, rendered on their own and centred on the left panel
    lab=$(mktemp --suffix=.png); small=$(mktemp --suffix=.png)
    convert -background none -font "${FONT}" -fill "${accent}" -pointsize 34 "label:${label}" -rotate -90 "${lab}"
    convert -background none -font "${FONT}" -fill "rgba(0,0,0,0.35)" -pointsize 14 "label:PortalOS" -rotate -90 "${small}"
    lw=$(identify -format %w "${lab}"); lh=$(identify -format %h "${lab}")
    sw=$(identify -format %w "${small}"); sh=$(identify -format %h "${small}")
    args+=("${lab}" -geometry "+$((cx - lw / 2))+$((H / 2 - lh / 2))" -composite
           "${small}" -geometry "+$((cx - sw / 2))+$((H - 40 - sh))" -composite)
    rx=$((x2 + pad + (W - x2 - pad) / 2))
    sy=$((H / 2 - 90))
    for c in "#e63946" "#f4a261" "#2a9d8f" "#4895ef"; do
      args+=(-fill "${c}" -draw "roundrectangle $((rx - 4)),${sy} $((rx + 4)),$((sy + 38)) 4,4")
      sy=$((sy + 46))
    done
    gy=$((H - 120))
    for r in 0 1 2 3; do
      for k in 0 1 2; do
        dx=$((rx - 18 + k * 18)); dy=$((gy + r * 18))
        args+=(-fill "rgba(0,0,0,0.30)" -draw "circle ${dx},${dy} $((dx + 4)),${dy}")
      done
    done
  else
    # narrow sides: label in the top margin, stripe in the bottom margin
    args+=(-font "${FONT}" -fill "${accent}" -pointsize 22 -gravity northwest
           -draw "text $((x + 4)),$(((y - pad - 26) / 2 > 2 ? (y - pad - 26) / 2 : 2)) '${label}'"
           -pointsize 13 -fill "rgba(255,255,255,0.35)" -gravity northeast
           -draw "text $((W - x2 + 4)),$(((y - pad - 14) / 2 > 2 ? (y - pad - 14) / 2 : 2)) 'PortalOS'"
           -gravity northwest)
    sx=$((W / 2 - 92))
    sy=$((y2 + pad + (H - y2 - pad) / 2 - 3))
    for c in "#e63946" "#f4a261" "#2a9d8f" "#4895ef"; do
      args+=(-fill "${c}" -draw "roundrectangle ${sx},${sy} $((sx + 40)),$((sy + 6)) 3,3")
      sx=$((sx + 48))
    done
  fi
  # the game window: fully transparent
  args+=(-alpha set -region "${w}x${h}+${x}+${y}" -alpha transparent +region
         -strip "PNG32:${OUT}/${RES}/${sys}.png")
  convert "${args[@]}"
  rm -f "${lab:-}" "${small:-}"; lab=""; small=""
  cat >"${OUT}/${RES}/${sys}.cfg" <<EOF
overlays = 1
overlay0_overlay = "${sys}.png"
overlay0_full_screen = true
overlay0_descs = 0
EOF
  echo "[frames] ${RES} ${sys}: window ${w}x${h}+${x}+${y}"
done
done
