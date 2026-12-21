#!/bin/sh
set -u

if [ "$#" -lt 1 ]; then
  echo "Usage: $0 <path-to-iso-cso-eboot>"
  exit 1
fi

GAME_PATH="$1"
SDCARD="${PORTAL_SDCARD:-/mnt/SDCARD}"
PPSSPP_DIR="${SDCARD}/Emus/PPSSPP"
CFG_FILE="${SDCARD}/PortalOS/portal.conf"
PPSSPP_INI="${SDCARD}/.config/ppsspp/PSP/SYSTEM/ppsspp.ini"

read_conf() {
  key="$1"
  default="$2"
  if [ -f "${CFG_FILE}" ]; then
    val="$(grep -E "^${key}=" "${CFG_FILE}" | tail -n 1 | cut -d= -f2-)"
    if [ -n "${val}" ]; then
      printf '%s' "${val}"
      return
    fi
  fi
  printf '%s' "${default}"
}

CPU_PROFILE="$(read_conf cpu_profile Balanced)"
FAN_MODE="$(read_conf fan_mode Auto)"
BACKEND="$(read_conf ppsspp_backend Vulkan)"
RES="$(read_conf ppsspp_resolution 2)"
PRESET="$(read_conf ppsspp_preset Balanced)"
PORTAL_LANG="$(read_conf language English)"

apply_cpu_cluster() {
  gov="$1"
  min0="$2"
  max0="$3"
  min4="$4"
  max4="$5"
  for c in 0 1 2 3; do
    p="/sys/devices/system/cpu/cpu${c}"
    [ -w "${p}/online" ] && echo 1 > "${p}/online" 2>/dev/null || true
    [ -w "${p}/cpufreq/scaling_governor" ] && echo "${gov}" > "${p}/cpufreq/scaling_governor" 2>/dev/null || true
    [ -w "${p}/cpufreq/scaling_min_freq" ] && echo "${min0}" > "${p}/cpufreq/scaling_min_freq" 2>/dev/null || true
    [ -w "${p}/cpufreq/scaling_max_freq" ] && echo "${max0}" > "${p}/cpufreq/scaling_max_freq" 2>/dev/null || true
  done
  for c in 4 5 6 7; do
    p="/sys/devices/system/cpu/cpu${c}"
    [ -w "${p}/online" ] && echo 1 > "${p}/online" 2>/dev/null || true
    [ -w "${p}/cpufreq/scaling_governor" ] && echo "${gov}" > "${p}/cpufreq/scaling_governor" 2>/dev/null || true
    [ -w "${p}/cpufreq/scaling_min_freq" ] && echo "${min4}" > "${p}/cpufreq/scaling_min_freq" 2>/dev/null || true
    [ -w "${p}/cpufreq/scaling_max_freq" ] && echo "${max4}" > "${p}/cpufreq/scaling_max_freq" 2>/dev/null || true
  done
}

case "${CPU_PROFILE}" in
  Powersave)   apply_cpu_cluster ondemand    408000 1128000  672000 1488000 ;;
  Performance) apply_cpu_cluster performance 1416000 1416000 1992000 2160000 ;;
  Max)         apply_cpu_cluster performance 1416000 1416000 2160000 2160000 ;;
  *)           apply_cpu_cluster ondemand    672000 1416000 1200000 1992000 ;;
esac

# GPU / DRAM devfreq boost: prevents simple_ondemand from idling Mali-G57 at min clock.
DEVFREQ_SAVED="/tmp/portal_devfreq_saved"
rm -f "${DEVFREQ_SAVED}"
if [ "${CPU_PROFILE}" != "Powersave" ]; then
  for df in /sys/class/devfreq/*; do
    [ -w "${df}/governor" ] || continue
    case "${df}" in
      *gpu*|*mali*|*pvr*|*rgx*|*dram*|*dmc*|*ddrfreq*)
        old_gov="$(cat "${df}/governor" 2>/dev/null || true)"
        [ -n "${old_gov}" ] && printf '%s|%s\n' "${df}/governor" "${old_gov}" >> "${DEVFREQ_SAVED}"
        echo performance > "${df}/governor" 2>/dev/null || true
        ;;
    esac
  done
fi

restore_devfreq() {
  if [ -f "${DEVFREQ_SAVED}" ]; then
    while IFS='|' read -r path gov; do
      [ -w "${path}" ] && [ -n "${gov}" ] && echo "${gov}" > "${path}" 2>/dev/null || true
    done < "${DEVFREQ_SAVED}"
    rm -f "${DEVFREQ_SAVED}"
  fi
}

# Optional fan control sysfs hook (varies by TG5050 kernel driver)
for fan_pwm in /sys/class/hwmon/hwmon*/pwm1 /sys/devices/platform/*fan*/pwm1; do
  if [ -w "${fan_pwm}" ]; then
    case "${FAN_MODE}" in
      Quiet)       echo 80 > "${fan_pwm}" 2>/dev/null || true ;;
      Performance) echo 255 > "${fan_pwm}" 2>/dev/null || true ;;
      *)           echo 150 > "${fan_pwm}" 2>/dev/null || true ;;
    esac
  fi
done

if [ -f "${PPSSPP_INI}" ]; then
  if [ "${BACKEND}" = "OpenGL ES" ]; then
    sed -i 's/^GraphicsBackend = .*/GraphicsBackend = 2 (OPENGL_ES)/' "${PPSSPP_INI}"
  else
    sed -i 's/^GraphicsBackend = .*/GraphicsBackend = 3 (VULKAN)/' "${PPSSPP_INI}"
  fi
  sed -i "s/^InternalResolution = .*/InternalResolution = ${RES}/" "${PPSSPP_INI}"
  case "${PORTAL_LANG}" in
    German)     PPSSPP_LOCALE="de_DE"; PPSSPP_SYSLANG="4" ;;
    Spanish)    PPSSPP_LOCALE="es_ES"; PPSSPP_SYSLANG="3" ;;
    French)     PPSSPP_LOCALE="fr_FR"; PPSSPP_SYSLANG="2" ;;
    Italian)    PPSSPP_LOCALE="it_IT"; PPSSPP_SYSLANG="5" ;;
    Portuguese) PPSSPP_LOCALE="pt_BR"; PPSSPP_SYSLANG="7" ;;
    Polish)     PPSSPP_LOCALE="pl_PL"; PPSSPP_SYSLANG="1" ;;
    Japanese)   PPSSPP_LOCALE="ja_JP"; PPSSPP_SYSLANG="0" ;;
    *)          PPSSPP_LOCALE="en_US"; PPSSPP_SYSLANG="1" ;;
  esac
  sed -i "s/^Language = [a-z][a-z]_[A-Z][A-Z].*/Language = ${PPSSPP_LOCALE}/" "${PPSSPP_INI}"
  sed -i "s/^Language = [0-9][0-9]*/Language = ${PPSSPP_SYSLANG}/" "${PPSSPP_INI}"

  # Apply PPSSPP performance preset (Quality / Balanced / Max Speed)
  case "${PRESET}" in
    Quality)
      sed -i 's/^FrameSkip = .*/FrameSkip = 0/' "${PPSSPP_INI}"
      sed -i 's/^AutoFrameSkip = .*/AutoFrameSkip = False/' "${PPSSPP_INI}"
      sed -i 's/^AnisotropyLevel = .*/AnisotropyLevel = 4/' "${PPSSPP_INI}"
      sed -i 's/^SplineBezierQuality = .*/SplineBezierQuality = 2/' "${PPSSPP_INI}"
      sed -i 's/^SkipGPUReadbackMode = .*/SkipGPUReadbackMode = 0/' "${PPSSPP_INI}"
      sed -i 's/^SkipBufferEffects = .*/SkipBufferEffects = False/' "${PPSSPP_INI}"
      sed -i 's/^DisableRangeCulling = .*/DisableRangeCulling = False/' "${PPSSPP_INI}"
      ;;
    "Max Speed"|MaxSpeed)
      sed -i 's/^FrameSkip = .*/FrameSkip = 1/' "${PPSSPP_INI}"
      sed -i 's/^AutoFrameSkip = .*/AutoFrameSkip = True/' "${PPSSPP_INI}"
      sed -i 's/^AnisotropyLevel = .*/AnisotropyLevel = 0/' "${PPSSPP_INI}"
      sed -i 's/^SplineBezierQuality = .*/SplineBezierQuality = 0/' "${PPSSPP_INI}"
      sed -i 's/^HardwareTransform = .*/HardwareTransform = True/' "${PPSSPP_INI}"
      sed -i 's/^SoftwareSkinning = .*/SoftwareSkinning = True/' "${PPSSPP_INI}"
      sed -i 's/^TextureBackoffCache = .*/TextureBackoffCache = True/' "${PPSSPP_INI}"
      sed -i 's/^FastMemoryAccess = .*/FastMemoryAccess = True/' "${PPSSPP_INI}"
      sed -i 's/^InflightFrames = .*/InflightFrames = 2/' "${PPSSPP_INI}"
      sed -i 's/^SkipGPUReadbackMode = .*/SkipGPUReadbackMode = 1/' "${PPSSPP_INI}"
      sed -i 's/^DisableRangeCulling = .*/DisableRangeCulling = True/' "${PPSSPP_INI}"
      ;;
    *)
      sed -i 's/^FrameSkip = .*/FrameSkip = 0/' "${PPSSPP_INI}"
      sed -i 's/^AutoFrameSkip = .*/AutoFrameSkip = False/' "${PPSSPP_INI}"
      sed -i 's/^AnisotropyLevel = .*/AnisotropyLevel = 0/' "${PPSSPP_INI}"
      sed -i 's/^SplineBezierQuality = .*/SplineBezierQuality = 0/' "${PPSSPP_INI}"
      sed -i 's/^HardwareTransform = .*/HardwareTransform = True/' "${PPSSPP_INI}"
      sed -i 's/^SoftwareSkinning = .*/SoftwareSkinning = True/' "${PPSSPP_INI}"
      sed -i 's/^TextureBackoffCache = .*/TextureBackoffCache = True/' "${PPSSPP_INI}"
      sed -i 's/^FastMemoryAccess = .*/FastMemoryAccess = True/' "${PPSSPP_INI}"
      sed -i 's/^InflightFrames = .*/InflightFrames = 2/' "${PPSSPP_INI}"
      sed -i 's/^SkipGPUReadbackMode = .*/SkipGPUReadbackMode = 0/' "${PPSSPP_INI}"
      sed -i 's/^SkipBufferEffects = .*/SkipBufferEffects = False/' "${PPSSPP_INI}"
      sed -i 's/^DisableRangeCulling = .*/DisableRangeCulling = False/' "${PPSSPP_INI}"
      ;;
  esac
fi

CONTROLS_INI="${SDCARD}/.config/ppsspp/PSP/SYSTEM/controls.ini"
if [ -f "${CONTROLS_INI}" ]; then
  if grep -q '^Pause = ' "${CONTROLS_INI}"; then
    sed -i 's/^Pause = .*/Pause = 1-111,10-109,10-110,10-104,1-122,1-82/' "${CONTROLS_INI}"
  else
    printf '\nPause = 1-111,10-109,10-110,10-104,1-122,1-82\n' >> "${CONTROLS_INI}"
  fi
fi

cd "${PPSSPP_DIR}" || exit 1
chmod +x "${PPSSPP_DIR}/PPSSPPSDL" 2>/dev/null || true
export HOME="${SDCARD}"
export SDL_GAMECONTROLLERCONFIG_FILE="${PPSSPP_DIR}/assets/gamecontrollerdb.txt"
export LD_LIBRARY_PATH="./:${PPSSPP_DIR}:${SDCARD}:${SDCARD}/lib:/mnt/UDISK:/usr/trimui/lib:/usr/miyoo/lib:/customer/lib:/config/lib:/lib:/usr/lib"

QUICK_RESUME=0
if [ -f /tmp/portal_quick_resume ]; then
  QUICK_RESUME=1
  rm -f /tmp/portal_quick_resume
fi
if [ -f "${PPSSPP_INI}" ]; then
  if grep -q '^AutoLoadSaveState = ' "${PPSSPP_INI}"; then
    sed -i "s/^AutoLoadSaveState = .*/AutoLoadSaveState = ${QUICK_RESUME}/" "${PPSSPP_INI}"
  elif [ "${QUICK_RESUME}" = "1" ]; then
    printf '\nAutoLoadSaveState = 1\n' >> "${PPSSPP_INI}"
  fi
fi

echo "[PortalOS] Launching PPSSPPSDL (${BACKEND}, ${RES}x, qr=${QUICK_RESUME}): ${GAME_PATH}"
t_start="$(date +%s 2>/dev/null || echo 0)"
./PPSSPPSDL --pause-menu-exit "${GAME_PATH}"
rc=$?
t_end="$(date +%s 2>/dev/null || echo 0)"
echo "[PortalOS] PPSSPPSDL exited with code ${rc}"

# Fallback to OpenGL ES if Vulkan failed immediately on start
if [ "${rc}" -ne 0 ] && [ "${BACKEND}" != "OpenGL ES" ] && [ $((t_end - t_start)) -le 3 ]; then
  echo "[PortalOS] Vulkan start failed, retrying with OpenGL ES..."
  if [ -f "${PPSSPP_INI}" ]; then
    sed -i 's/^GraphicsBackend = .*/GraphicsBackend = 2 (OPENGL_ES)/' "${PPSSPP_INI}"
  fi
  ./PPSSPPSDL --pause-menu-exit "${GAME_PATH}"
  rc=$?
  echo "[PortalOS] PPSSPPSDL (OpenGL ES) exited with code ${rc}"
fi

if [ "${rc}" -ne 0 ]; then
  echo "PPSSPP launch failed (exit ${rc})" > /tmp/portal_ppsspp_error
fi

# Restore balanced clocks and GPU devfreq in background so XMB appears immediately
( apply_cpu_cluster ondemand 672000 1416000 840000 1800000; restore_devfreq ) &
