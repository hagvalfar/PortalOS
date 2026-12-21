#!/bin/sh
# PortalOS Libretro ROM launcher (Trimui Brick; Smart Pro / Smart Pro S
# with PortalRetro: target/tg50x0/launch_retro.sh links here)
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
  # Frame (ra_frames): PortalOS's own overlay for the old consoles, drawn by
  # scripts/gen-retro-frames.sh. RetroArch centres the game at a whole-number
  # scale with square pixels, which is exactly the frame's window. (A custom
  # viewport came out turned and cut off: TrimUI's RetroArch rotates the
  # picture for the Brick's panel only on the normal path.)
  FRAME=""
  if [ "$(read_conf ra_frames true)" = "true" ]; then
    # System folder = the folder directly below Roms/, also for ROMs in sub
    # folders (Roms/GBA/Pokemon/x.gba -> GBA).
    case "${ROM_PATH}" in
      */Roms/*) ROM_SYS="${ROM_PATH#*/Roms/}"; ROM_SYS="${ROM_SYS%%/*}" ;;
      *)        ROM_SYS="$(basename "$(dirname "${ROM_PATH}")")" ;;
    esac
    case "$(echo "${ROM_SYS}" | tr '[:lower:]' '[:upper:]')" in
      GB)          FRAME="gb" ;;
      GBC)         FRAME="gbc" ;;
      GG)          FRAME="gg" ;;
      GBA)         FRAME="gba" ;;
      FC|NES)      FRAME="nes" ;;
      SFC|SNES)    FRAME="snes" ;;
      MD|GENESIS)  FRAME="md" ;;
      MS|SMS)      FRAME="ms" ;;
      PCE)         FRAME="pce" ;;
    esac
    set -- ${FRAME}
    # One set per screen: Brick 1024x768, Smart Pro (S) 1280x720 (runportal.sh
    # sets PORTAL_SCREEN). A system without a frame file there has none.
    FRAME_DIR="${SD}/PortalOS/assets/retro_frames/${PORTAL_SCREEN:-1024x768}"
    [ -n "${FRAME}" ] && [ -f "${FRAME_DIR}/$1.cfg" ] || FRAME=""
  fi
  if [ -n "${FRAME}" ]; then
    # TrimUI's per-core overrides (config/<core>/<core>.cfg, <dir>.cfg) are
    # loaded after --appendconfig and set their own (missing) overlay and
    # integer scaling: not loaded while a frame is used. Shaders off, so
    # the pixels stay sharp in the frame.
    echo 'auto_overrides_enable = "false"'
    echo 'video_shader_enable = "false"'
    echo 'auto_shaders_enable = "false"'
    echo 'input_overlay_enable = "true"'
    echo "input_overlay = \"${FRAME_DIR}/$1.cfg\""
    echo 'input_overlay_opacity = "1.000000"'
    echo 'input_overlay_show_inputs = "0"'
    echo 'input_overlay_hide_in_menu = "true"'
    echo 'input_overlay_auto_scale = "false"'
    echo 'video_scale_integer = "true"'
    echo 'video_scale_integer_overscale = "false"'
    echo 'aspect_ratio_index = "21"'          # square pixels
  else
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
  fi
  # Hotkeys (ra_hotkeys): MENU opens RetroArch's menu (the firmware sends
  # F1); with SELECT held: START quits, R1/L1 save/load the state,
  # Right/Left pick the slot, R2 fast forward, L2 rewind. Button numbers of
  # the SDL game controller the firmware's pad shows up as (Xbox 360).
  if [ "$(read_conf ra_hotkeys true)" = "true" ]; then
    echo 'input_enable_hotkey_btn = "4"'      # SELECT
    echo 'input_exit_emulator_btn = "6"'      # START
    echo 'input_save_state_btn = "10"'        # R1
    echo 'input_load_state_btn = "9"'         # L1
    echo 'input_state_slot_increase_btn = "14"'  # Right
    echo 'input_state_slot_decrease_btn = "13"'  # Left
    echo 'input_toggle_fast_forward_axis = "+5"' # R2
    echo 'input_rewind_axis = "+4"'           # L2
  fi
  if [ -f /tmp/portal_quick_resume ]; then
    rm -f /tmp/portal_quick_resume
    echo 'savestate_auto_load = "true"'
    echo 'savestate_auto_save = "true"'
    echo "[launch_retro] quick resume enabled" >>"${LOG}"
  fi
} >"${APPEND_CFG}"
echo "[launch_retro] frame: ${FRAME:-none}" >>"${LOG}"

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
