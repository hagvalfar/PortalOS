#!/bin/sh
# PortalOS Trimui Brick (TG3040) Libretro ROM launcher
# Usage: launch_retro.sh <core_filename> <rom_path> [high_perf:0|1]

CORE_NAME="${1:-}"
ROM_PATH="${2:-}"
HIGH_PERF="${3:-0}"

SD="${PORTAL_SDCARD:-/mnt/SDCARD}"
RA_DIR="${SD}/RetroArch"
# RetroArch (-v) writes hundreds of lines at start; the firmware mounts the
# card with "sync" (each line waits for the card), so they go to RAM and
# the last 64 KB are appended to the card's log after the game.
SD_LOG="${SD}/PortalOS/logs/retro.log"
LOG="/tmp/portal_retro.log"
mkdir -p "$(dirname "${SD_LOG}")"
: >"${LOG}"
save_log() { tail -c 65536 "${LOG}" >>"${SD_LOG}" 2>/dev/null; rm -f "${LOG}"; }

if [ -z "${CORE_NAME}" ] || [ -z "${ROM_PATH}" ] || [ ! -f "${ROM_PATH}" ]; then
  echo "[launch_retro] Missing core or ROM: core='${CORE_NAME}' rom='${ROM_PATH}'" >>"${LOG}"
  save_log
  exit 1
fi

RA_BIN="${RA_DIR}/ra64.trimui"
[ -x "${RA_BIN}" ] || RA_BIN="${RA_DIR}/retroarch"
if [ ! -x "${RA_BIN}" ]; then
  echo "[launch_retro] RetroArch binary not found in ${RA_DIR}" >>"${LOG}"
  save_log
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
  save_log
  exit 1
fi

CFG_FILE="${SD}/PortalOS/portal.conf"
read_conf() {
  val=""
  [ -f "${CFG_FILE}" ] && val="$(sed -n "s/^$1=//p" "${CFG_FILE}" | tr -d '\r' | tail -n 1)"
  [ -n "${val}" ] && printf '%s' "${val}" || printf '%s' "$2"
}

# CPU (Settings > Performance & RetroArch): Balanced is "Auto": full clock
# only for the systems that need it (PS1, Amiga, Sega CD, ...).
set_cpu() {
  for c in /sys/devices/system/cpu/cpu[0-9]*; do
    [ -w "${c}/online" ] && echo 1 >"${c}/online" 2>/dev/null
    [ -w "${c}/cpufreq/scaling_governor" ] && echo "$1" >"${c}/cpufreq/scaling_governor" 2>/dev/null
    [ -n "${2:-}" ] && [ -w "${c}/cpufreq/scaling_max_freq" ] && \
      cat "${c}/cpufreq/$2" >"${c}/cpufreq/scaling_max_freq" 2>/dev/null
    [ -n "${3:-}" ] && [ -w "${c}/cpufreq/scaling_min_freq" ] && \
      cat "${c}/cpufreq/$3" >"${c}/cpufreq/scaling_min_freq" 2>/dev/null
  done
  return 0
}
CPU_PROFILE="$(read_conf cpu_profile Balanced)"
case "${CPU_PROFILE}" in
  Powersave)   GOV="ondemand" ;;
  Performance) GOV="performance" ;;
  Max)         GOV="performance" ;;
  *)           GOV="ondemand"; [ "${HIGH_PERF}" = "1" ] && GOV="performance" ;;
esac
if [ "${CPU_PROFILE}" = "Max" ]; then
  set_cpu "${GOV}" cpuinfo_max_freq cpuinfo_max_freq
else
  set_cpu "${GOV}" cpuinfo_max_freq cpuinfo_min_freq
fi

# Picture and game options: appended to RetroArch's own config for this
# start only (--appendconfig), so retroarch.cfg itself stays untouched.
on_off() { [ "$(read_conf "$1" false)" = "true" ] && echo true || echo false; }
APPEND_CFG="/tmp/portal_retro_append.cfg"
{
  echo "fps_show = \"$(on_off ra_show_fps)\""
  echo "video_smooth = \"$(on_off ra_smooth)\""
  echo "rewind_enable = \"$(on_off ra_rewind)\""
  echo "savestate_auto_save = \"$(on_off ra_autosave)\""
  echo "savestate_auto_load = \"$(on_off ra_autosave)\""
  case "$(read_conf ra_scaling core)" in
    integer)
      echo 'video_scale_integer = "true"'
      echo 'aspect_ratio_index = "22"' ;;   # core provided
    full)
      echo 'video_scale_integer = "false"'
      echo 'aspect_ratio_index = "24"' ;;   # full
    *)
      echo 'video_scale_integer = "false"'
      echo 'aspect_ratio_index = "22"' ;;   # core provided
  esac
} >"${APPEND_CFG}"

export LD_LIBRARY_PATH="/usr/trimui/lib:/usr/lib:${RA_DIR}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export HOME="${RA_DIR}"

echo "[launch_retro] Launching ${ROM_PATH} with ${CORE_PATH} (cpu=${CPU_PROFILE}, gov=${GOV})" >>"${LOG}"
echo 1 >/tmp/stay_awake
cd "${RA_DIR}" || exit 1
"${RA_BIN}" -v -L "${CORE_PATH}" --appendconfig "${APPEND_CFG}" "${ROM_PATH}" >>"${LOG}" 2>&1
rc=$?
rm -f /tmp/stay_awake

# Back to normal clocks for PortalRetro.
set_cpu ondemand cpuinfo_max_freq cpuinfo_min_freq

echo "[launch_retro] Exited with rc=${rc}" >>"${LOG}"
save_log
exit "${rc}"
