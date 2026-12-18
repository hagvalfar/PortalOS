#!/bin/sh
# Renders the PortalRetro background music into assets/retro_bgm/<style>/:
#   zen   20 tracks  "16Bit Zen"
#   snes  30 tracks  "Retro Games 16Bit"
#   gb    30 tracks  "GB/GBC Retro"
#   psx   20 tracks  "PSX Retro"
# Every track is composed by scripts/retro-bgm/synth.c from a fixed seed, so
# the output is reproducible. Needs cc and ffmpeg with libvorbis.
#   ./scripts/gen-retro-bgm.sh            all styles
#   ./scripts/gen-retro-bgm.sh snes gb    only these
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "${TMP}"' EXIT
cc -O2 -o "${TMP}/synth" "${ROOT}/scripts/retro-bgm/synth.c" -lm
STYLES="${*:-zen snes gb psx}"
for style in ${STYLES}; do
  case "${style}" in
    zen) count=20 ;;
    snes|gb) count=30 ;;
    psx) count=20 ;;
    *) echo "unknown style: ${style}" >&2; exit 1 ;;
  esac
  OUT="${ROOT}/assets/retro_bgm/${style}"
  mkdir -p "${OUT}"
  rm -f "${OUT}"/*.ogg
  for i in $(seq 1 "${count}"); do
    n=$(printf '%02d' "$i")
    "${TMP}/synth" "${style}" "$i" "${TMP}/t.wav"
    ffmpeg -loglevel error -y -i "${TMP}/t.wav" -c:a libvorbis -q:a 1 "${OUT}/${style}_${n}.ogg"
  done
  du -sh "${OUT}"
done
