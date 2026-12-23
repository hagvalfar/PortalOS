#!/usr/bin/env bash
set -u

# PortalOS RetroArch launcher for Anbernic RG40XXV (Allwinner H700 / muOS)
# Usage: launch_retro.sh <core_name_or_path> <rom_path> [high_perf:0|1]

if [ "$#" -lt 2 ]; then
  echo "Usage: $0 <core> <rom_path> [high_perf]" >&2
  exit 1
fi

CORE_ARG="$1"
ROM_PATH="$2"
HIGH_PERF="${3:-0}"

SDCARD="${PORTAL_SDCARD:-/mnt/mmc}"
PORTAL_DIR="${SDCARD}/PortalOS"
LOG_FILE="${PORTAL_DIR}/logs/retro.log"
mkdir -p "${PORTAL_DIR}/logs"

# Locate RetroArch binary on muOS
if [ -x /usr/bin/retroarch ]; then
  RA_BIN="/usr/bin/retroarch"
elif [ -x /mnt/mmc/MUOS/retroarch/retroarch ]; then
  RA_BIN="/mnt/mmc/MUOS/retroarch/retroarch"
else
  echo "[launch_retro rg40xxv] Error: RetroArch binary not found" >> "${LOG_FILE}"
  exit 1
fi

# Locate core (.so) on muOS
CORE_BASE="$(basename "${CORE_ARG}")"
case "${CORE_BASE}" in
  *.so) ;;
  *) CORE_BASE="${CORE_BASE}_libretro.so" ;;
esac

CORE_PATH=""
for d in \
  "${CORE_ARG}" \
  "/opt/muos/share/core/${CORE_BASE}" \
  "/mnt/mmc/MUOS/core/${CORE_BASE}" \
  "/mnt/sdcard/MUOS/core/${CORE_BASE}" \
  "/usr/lib/libretro/${CORE_BASE}" \
  "/usr/share/libretro/cores/${CORE_BASE}"; do
  if [ -f "${d}" ]; then
    CORE_PATH="${d}"
    break
  fi
done

if [ -z "${CORE_PATH}" ]; then
  echo "[launch_retro rg40xxv] Error: Core not found for '${CORE_ARG}' (${CORE_BASE})" >> "${LOG_FILE}"
  exit 1
fi

# Base RetroArch config on muOS
if [ -f /opt/muos/share/info/config/retroarch.cfg ]; then
  RA_CFG="/opt/muos/share/info/config/retroarch.cfg"
elif [ -f /mnt/mmc/MUOS/retroarch/retroarch.cfg ]; then
  RA_CFG="/mnt/mmc/MUOS/retroarch/retroarch.cfg"
else
  RA_CFG=""
fi

# Append config (system dir + Quick Resume)
APPEND_CFG="/tmp/portal_rg40xxv_retro.cfg"
{
  if [ -d /mnt/mmc/MUOS/bios ]; then
    echo 'system_directory = "/mnt/mmc/MUOS/bios"'
  fi
  if [ -f /tmp/portal_quick_resume ]; then
    rm -f /tmp/portal_quick_resume
    echo 'savestate_auto_load = "true"'
    echo 'savestate_auto_save = "true"'
    echo "[launch_retro rg40xxv] Quick Resume enabled" >> "${LOG_FILE}"
  fi
} > "${APPEND_CFG}"

# CPU governor boost for heavier systems (PSX / N64 / Dreamcast / PSP)
set_gov() {
  gov="$1"
  for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ -w "${g}" ] && echo "${gov}" > "${g}" 2>/dev/null || true
  done
}

if [ "${HIGH_PERF}" = "1" ]; then
  set_gov performance
fi

echo "[launch_retro rg40xxv] $(date) | RA=${RA_BIN} | CORE=${CORE_PATH} | ROM=${ROM_PATH} | high_perf=${HIGH_PERF}" >> "${LOG_FILE}"

if [ -n "${RA_CFG}" ]; then
  "${RA_BIN}" -v -c "${RA_CFG}" --appendconfig "${APPEND_CFG}" -L "${CORE_PATH}" "${ROM_PATH}" >> "${LOG_FILE}" 2>&1
else
  "${RA_BIN}" -v --appendconfig "${APPEND_CFG}" -L "${CORE_PATH}" "${ROM_PATH}" >> "${LOG_FILE}" 2>&1
fi
RC=$?

set_gov ondemand
echo "[launch_retro rg40xxv] Exited rc=${RC}" >> "${LOG_FILE}"
exit "${RC}"
