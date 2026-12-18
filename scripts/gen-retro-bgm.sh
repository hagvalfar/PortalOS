#!/bin/sh
# Renders the 20 PortalRetro background tracks into assets/retro_bgm/.
# The music is composed by scripts/retro-bgm/synth.c from fixed seeds, so the
# output is reproducible. Needs cc and ffmpeg with libvorbis.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${ROOT}/assets/retro_bgm"
TMP="$(mktemp -d)"
trap 'rm -rf "${TMP}"' EXIT
cc -O2 -o "${TMP}/synth" "${ROOT}/scripts/retro-bgm/synth.c" -lm
mkdir -p "${OUT}"
rm -f "${OUT}"/*.ogg
for i in $(seq 1 20); do
  n=$(printf '%02d' "$i")
  "${TMP}/synth" "$i" "${TMP}/t.wav"
  ffmpeg -loglevel error -y -i "${TMP}/t.wav" -c:a libvorbis -q:a 1 "${OUT}/retro_${n}.ogg"
done
du -sh "${OUT}"
