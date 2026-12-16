#!/bin/sh
# PortalOS Trimui Brick (TG3040) Libretro ROM launcher
# Usage: launch_retro.sh <core_filename> <rom_path> [high_perf:0|1]

CORE_NAME="${1:-}"
ROM_PATH="${2:-}"
HIGH_PERF="${3:-0}"

SD="${PORTAL_SDCARD:-/mnt/SDCARD}"
RA_DIR="${SD}/RetroArch"
LOG="${SD}/PortalOS/logs/retro.log"
mkdir -p "$(dirname "${LOG}")"

if [ -z "${CORE_NAME}" ] || [ -z "${ROM_PATH}" ] || [ ! -f "${ROM_PATH}" ]; then
  echo "[launch_retro] Missing core or ROM: core='${CORE_NAME}' rom='${ROM_PATH}'" >>"${LOG}"
  exit 1
fi

RA_BIN="${RA_DIR}/ra64.trimui"
[ -x "${RA_BIN}" ] || RA_BIN="${RA_DIR}/retroarch"
if [ ! -x "${RA_BIN}" ]; then
  echo "[launch_retro] RetroArch binary not found in ${RA_DIR}" >>"${LOG}"
  exit 1
fi

CORE_PATH=""
for d in \
  "${RA_DIR}/.retroarch/cores" \
  "${SD}/PortalOS/cores" \
  "/usr/trimui/lib/libretro"; do
  if [ -f "${d}/${CORE_NAME}" ]; then
    CORE_PATH="${d}/${CORE_NAME}"
    break
  fi
done

if [ -z "${CORE_PATH}" ]; then
  echo "[launch_retro] Core not found: ${CORE_NAME}" >>"${LOG}"
  exit 1
fi

# Power profile: performance for PSX/Amiga/Sega CD, ondemand for 8/16-bit
GOV="ondemand"
[ "${HIGH_PERF}" = "1" ] && GOV="performance"
for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
  [ -w "$g" ] && echo "${GOV}" >"$g" 2>/dev/null || true
done

export LD_LIBRARY_PATH="/usr/trimui/lib:/usr/lib:${RA_DIR}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export HOME="${RA_DIR}"

echo "[launch_retro] Launching ${ROM_PATH} with ${CORE_PATH} (gov=${GOV})" >>"${LOG}"
echo 1 >/tmp/stay_awake
cd "${RA_DIR}" || exit 1
"${RA_BIN}" -v -L "${CORE_PATH}" "${ROM_PATH}" >>"${LOG}" 2>&1
rc=$?
rm -f /tmp/stay_awake

# Restore ondemand governor after exit
for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
  [ -w "$g" ] && echo "ondemand" >"$g" 2>/dev/null || true
done

echo "[launch_retro] Exited with rc=${rc}" >>"${LOG}"
exit "${rc}"
