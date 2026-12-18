#!/bin/sh
set -u

# Run from RAM. A shell that reads its script from the SD card, and daemons
# that inherit a working directory on it, keep /mnt/SDCARD busy; the
# first-boot FAT32 resize then cannot unmount the card ("card busy").
if [ "$0" != "/tmp/runportal.sh" ] && cp "$0" /tmp/runportal.sh 2>/dev/null; then
  chmod +x /tmp/runportal.sh
  cd /tmp || exit 1
  exec sh /tmp/runportal.sh "$@"
fi
cd /tmp || exit 1

SDCARD="${PORTAL_SDCARD:-/mnt/SDCARD}"
PORTAL_DIR="${SDCARD}/PortalOS"
BIN="${PORTAL_DIR}/bin/portal-xmb"
ASSETS="${PORTAL_DIR}/assets"
LAUNCH_FLAG="/tmp/portal_launch_game"
APP_LAUNCH_FLAG="/tmp/portal_launch_app"
APP_RUNNER="${PORTAL_DIR}/app_runner.sh"
POWER_FLAG="/tmp/portal_power_action"

export HOME="${SDCARD}"
export PATH="/usr/trimui/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin:${PATH:-}"
export LD_LIBRARY_PATH="${PORTAL_DIR}/lib:/mnt/SDCARD/lib:/usr/trimui/lib:/lib:/usr/lib:${LD_LIBRARY_PATH:-}"
# The stock firmware's /etc/ssl/certs is empty: point curl (and OpenSSL
# users) at the bundled CA certificates so HTTPS works.
if [ -f "${PORTAL_DIR}/certs/cacert.pem" ]; then
  export CURL_CA_BUNDLE="${PORTAL_DIR}/certs/cacert.pem"
  export SSL_CERT_FILE="${PORTAL_DIR}/certs/cacert.pem"
fi
# The Brick image has no PPSSPP: use its controller database only if present.
if [ -f "${SDCARD}/Emus/PPSSPP/assets/gamecontrollerdb.txt" ]; then
  export SDL_GAMECONTROLLERCONFIG_FILE="${SDCARD}/Emus/PPSSPP/assets/gamecontrollerdb.txt"
fi

setup_zram() {
  if grep -q zram0 /proc/swaps 2>/dev/null; then
    return 0
  fi
  modprobe zram 2>/dev/null || true
  if [ -w /sys/block/zram0/disksize ] && [ -b /dev/zram0 ]; then
    if [ -w /sys/block/zram0/comp_algorithm ] && [ -r /sys/block/zram0/comp_algorithm ]; then
      if grep -q lz4 /sys/block/zram0/comp_algorithm 2>/dev/null; then
        echo lz4 > /sys/block/zram0/comp_algorithm 2>/dev/null || true
      elif grep -q zstd /sys/block/zram0/comp_algorithm 2>/dev/null; then
        echo zstd > /sys/block/zram0/comp_algorithm 2>/dev/null || true
      fi
    fi
    echo 536870912 > /sys/block/zram0/disksize 2>/dev/null || true
    mkswap /dev/zram0 >/dev/null 2>&1 || true
    swapon -p 100 /dev/zram0 2>/dev/null || true
    sysctl -w vm.swappiness=80 >/dev/null 2>&1 || true
  fi
}

setup_zram
rm -f "${LAUNCH_FLAG}" "${POWER_FLAG}"
# The background music moved into one folder per style; the old
# tracks from before (directly in retro_bgm/) are no longer played.
rm -f "${PORTAL_DIR}"/assets/retro_bgm/retro_[0-9][0-9].ogg 2>/dev/null || true

# Logs go to RAM first. The stock firmware mounts the SD card with "sync":
# every write() waits until the data and the FAT are on the card (50-200 ms
# per log line), which made the boot 8-15 s slower. A background job
# (start_log_copy) appends the new lines to the files on the card every two
# seconds once PortalRetro is on screen; flush_logs writes the rest before
# a reboot or power-off.
RUN_LOG=/tmp/portal_run.log
TMP_BOOT_LOG=/tmp/portal_boot.log
BOOT_LOG="${PORTAL_DIR}/logs/boot.log"
export PORTAL_BOOT_LOG="${TMP_BOOT_LOG}"  # portal-xmb's own boot steps
mkdir -p "${PORTAL_DIR}/logs"
# Keep the logs small: start over when they pass 1 MB / 64 KB.
if [ -f "${PORTAL_DIR}/portal.log" ] && [ "$(wc -c < "${PORTAL_DIR}/portal.log")" -gt 1048576 ]; then
  mv -f "${PORTAL_DIR}/portal.log" "${PORTAL_DIR}/portal.log.old"
fi
if [ -f "${BOOT_LOG}" ] && [ "$(wc -c < "${BOOT_LOG}")" -gt 65536 ]; then
  mv -f "${BOOT_LOG}" "${BOOT_LOG}.old"
fi
exec >> "${RUN_LOG}" 2>&1
echo "[PortalOS] Starting portal-xmb at $(date 2>/dev/null || echo boot)"

# copy_new <file in /tmp> <file on the card>: appends what is new since the
# last call (offset in /tmp/.logoff_<name>).
copy_new() {
  off_file="/tmp/.logoff_${1##*/}"
  off="$(cat "${off_file}" 2>/dev/null || echo 0)"
  size="$(wc -c < "$1" 2>/dev/null || echo 0)"
  [ "${size}" -gt "${off}" ] || return 0
  tail -c +$((off + 1)) "$1" 2>/dev/null | head -c $((size - off)) >> "$2" && echo "${size}" > "${off_file}"
  # RAM is limited: start the RAM copy over once it is written out.
  if [ "${size}" -gt 524288 ]; then : > "$1"; echo 0 > "${off_file}"; fi
}
flush_logs() {
  copy_new "${RUN_LOG}" "${PORTAL_DIR}/portal.log"
  copy_new "${TMP_BOOT_LOG}" "${BOOT_LOG}"
}
LOG_COPY_PID=""
# Waits for PortalRetro's first frame (at most 20 s) on the first start.
start_log_copy() {
  ( close_inherited_fds
    i=0
    while [ ! -f /tmp/portal_first_frame ] && [ "${i}" -lt 40 ]; do
      sleep 0.5 2>/dev/null || sleep 1
      i=$((i + 1))
    done
    while true; do flush_logs; sleep 5; done ) </dev/null &
  LOG_COPY_PID=$!
}
stop_log_copy() {
  [ -n "${LOG_COPY_PID}" ] && kill "${LOG_COPY_PID}" 2>/dev/null
  LOG_COPY_PID=""
  flush_logs
}

# Boot timeline: seconds since power-on per step, in PortalOS/logs/boot.log
# (portal-xmb adds its own steps). A boot that hangs ends at the step that
# did not finish.
boot_mark() {
  echo "$(cut -d' ' -f1 /proc/uptime) runportal: $*" >> "${TMP_BOOT_LOG}"
}
echo "=== boot $(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null)" >> "${TMP_BOOT_LOG}"
boot_mark "start ($(grep ' /mnt/SDCARD ' /proc/mounts | cut -d' ' -f4 | cut -c1-40))"

# Full clock while booting; back to ondemand once PortalRetro runs (not
# while a game or app runs: portal-xmb is then unloaded and the launch
# scripts manage the clock).
for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
  [ -w "${g}" ] && echo performance > "${g}" 2>/dev/null
done
( sleep 25
  { [ -f /tmp/stay_awake ] || ! pidof portal-xmb >/dev/null 2>&1; } && exit 0
  for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ "$(cat "${g}" 2>/dev/null)" = performance ] && echo ondemand > "${g}" 2>/dev/null
  done ) </dev/null >/dev/null 2>&1 &

# Daemons are started from /tmp with a library path outside the SD card so
# they never hold files on it (see the SD resize).
SYS_LD_PATH="/usr/trimui/lib:/lib:/usr/lib"

# The stock launcher (replaced by PortalOS) initialises the audio path and
# leaves the speaker muted for its UI to enable. Do the same here; volume
# keys and the headphone jack are then handled by portal-powerd.
setup_audio() {
  # TG5040 (Allwinner A133P) audio initialisation:
  # 'Headphone' and 'digital volume' are inverted attenuation controls (0 = 100% max).
  if command -v amixer >/dev/null 2>&1; then
    amixer -q sset 'Headphone' 0 >/dev/null 2>&1 || true
    amixer -q sset 'Headphone' unmute >/dev/null 2>&1 || true
    amixer -q sset 'digital volume' 8 >/dev/null 2>&1 || true
    amixer -q sset 'DAC Swap' Off >/dev/null 2>&1 || true
    amixer -q sset 'LINEOUT' unmute >/dev/null 2>&1 || true
    amixer -q sset 'SPK' unmute >/dev/null 2>&1 || true
  fi
  # The speaker amplifier is switched by portal-powerd (headphone jack),
  # and kept off while portal-xmb starts (speaker_hold_until_first_frame).
  return 0
}

setup_audio
boot_mark "audio ready"

# Log of the last SD resize, kept on internal storage (see expand_sdcard.sh).
if [ -f /mnt/UDISK/portal_sd_expand.log ]; then
  cp /mnt/UDISK/portal_sd_expand.log "${PORTAL_DIR}/sd_expand.log" 2>/dev/null || true
fi

# Background daemons must not inherit open files on the SD card from the
# boot scripts (they would keep it busy and block the first-boot resize).
# Use inside the ( ... ) subshell that starts the daemon.
close_inherited_fds() {
  for fd in /proc/self/fd/*; do
    n="${fd##*/}"
    case "${n}" in ''|*[!0-9]*) continue ;; esac
    [ "${n}" -gt 2 ] && eval "exec ${n}>&-" 2>/dev/null
  done
  return 0
}

start_system_daemons() {
  # Stock on-screen display daemon: shows the volume level over games (fed
  # by portal-powerd). Its quick menu is only opened by the stock keymon,
  # which PortalOS does not run.
  if [ -x /usr/trimui/osd/trimui_osdd ] && ! pidof trimui_osdd >/dev/null 2>&1; then
    mkdir -p /tmp/trimui_osd
    (close_inherited_fds; cd /usr/trimui/osd && LD_LIBRARY_PATH="${SYS_LD_PATH}" ./trimui_osdd </dev/null >/dev/null 2>&1 &)
  elif [ -x /usr/trimui/bin/trimui_osdd ] && ! pidof trimui_osdd >/dev/null 2>&1; then
    mkdir -p /tmp/trimui_osd
    (close_inherited_fds; cd /usr/trimui/bin && LD_LIBRARY_PATH="${SYS_LD_PATH}" ./trimui_osdd </dev/null >/dev/null 2>&1 &)
  fi
  echo "[PortalOS] trimui_osdd pid: $(pidof trimui_osdd 2>/dev/null || echo none)"
  # When booting directly via .tmp_update/updater, Stock OS has not started trimui_inputd yet.
  if [ -x /usr/trimui/bin/trimui_inputd ] && ! pidof trimui_inputd >/dev/null 2>&1; then
    echo "[PortalOS] Starting /usr/trimui/bin/trimui_inputd..."
    (close_inherited_fds; cd /tmp && LD_LIBRARY_PATH="${SYS_LD_PATH}" /usr/trimui/bin/trimui_inputd </dev/null >/dev/null 2>&1 &)
    # Wait for its virtual pad (js0): SDL opening the input devices while
    # inputd still creates it made SDL's start take 5-10 s instead of 1.5.
    i=0
    while [ ! -e /dev/input/js0 ] && [ "${i}" -lt 20 ]; do
      sleep 0.1 2>/dev/null || usleep 100000 2>/dev/null || sleep 1
      i=$((i + 1))
    done
    boot_mark "inputd ready (${i} x 0.1 s)"
  fi
  if [ -f "${PORTAL_DIR}/bin/portal-powerd" ] && ! pidof portal-powerd >/dev/null 2>&1; then
    echo "[PortalOS] Starting portal-powerd..."
    # Copied and started in the background: the boot does not wait for it.
    (close_inherited_fds; cd /tmp && cp "${PORTAL_DIR}/bin/portal-powerd" /tmp/portal-powerd.tmp && \
      chmod +x /tmp/portal-powerd.tmp && mv -f /tmp/portal-powerd.tmp /tmp/portal-powerd && \
      LD_LIBRARY_PATH="${SYS_LD_PATH}" exec /tmp/portal-powerd </dev/null >/dev/null 2>&1 &)
  fi
}

# Speaker off until portal-xmb has opened the audio device (see
# speaker_hold_until_first_frame); portal-powerd reads this when it starts.
touch /tmp/portal_speaker_hold
start_system_daemons
boot_mark "daemons started"

setup_wifi() {
  cd /tmp || return 0
  local LD_LIBRARY_PATH="${SYS_LD_PATH}"
  rfkill unblock wifi 2>/dev/null || true
  for rf in /sys/class/rfkill/rfkill*; do
    [ -f "${rf}/type" ] && [ "$(cat "${rf}/type" 2>/dev/null)" = "wlan" ] && \
      echo 1 > "${rf}/state" 2>/dev/null || true
  done
  mkdir -p /var/run/wpa_supplicant
  if [ ! -d /sys/class/net/wlan0 ] && ! ip link show wlan0 >/dev/null 2>&1 && ! ifconfig wlan0 >/dev/null 2>&1; then
    for mod in xradio_wlan xr829 8723ds 8821cs aic8800_bsp aic8800_fdrv bcmdhd wlan; do
      modprobe "${mod}" 2>/dev/null || true
    done
    sleep 1
  fi
  ifconfig wlan0 up 2>/dev/null || ip link set wlan0 up 2>/dev/null || true

  # disable_scan_offload=1: every stock-based TG5040 system (NextUI, CrossMix,
  # MinUI) sets it; without it the xradio driver's scan offload can keep
  # wpa_supplicant in SCANNING forever.
  WPA_HEADER='ctrl_interface=/var/run/wpa_supplicant\ndisable_scan_offload=1\nupdate_config=1\nwowlan_triggers=any\n'
  WPA_HEADER_KEYS='^(ctrl_interface|update_config|disable_scan_offload|wowlan_triggers)='
  # A running supplicant without scan offload disabled (stock, or an older
  # PortalOS one) is restarted below.
  if wpa_cli -p /var/run/wpa_supplicant -i wlan0 ping >/dev/null 2>&1 && \
     ! grep -q '^disable_scan_offload=1' /mnt/UDISK/portal_wpa.conf 2>/dev/null; then
    killall wpa_supplicant 2>/dev/null || true
    sleep 1
  fi
  # SDIO runtime power management and Wi-Fi power save break association on
  # the XR829 (muOS / MinUI-Zero turn both off).
  for c in /sys/bus/sdio/devices/*/power/control; do
    [ -w "${c}" ] && echo on > "${c}" 2>/dev/null || true
  done

  # Ensure wpa_supplicant listens on /var/run/wpa_supplicant (TG5040 stock often
  # uses /etc/wifi/sockets, which wpa_cli without -p cannot reach).
  if ! wpa_cli -p /var/run/wpa_supplicant -i wlan0 ping >/dev/null 2>&1; then
    killall wpa_supplicant 2>/dev/null || true
    rm -f /var/run/wpa_supplicant/wlan0 2>/dev/null || true
    WPA_CONF="/mnt/UDISK/portal_wpa.conf"
    if [ ! -f "${WPA_CONF}" ]; then
      if [ -f /etc/wifi/wpa_supplicant.conf ]; then
        {
          printf "${WPA_HEADER}"
          grep -vE "${WPA_HEADER_KEYS}" /etc/wifi/wpa_supplicant.conf 2>/dev/null || true
        } > "${WPA_CONF}" 2>/dev/null || WPA_CONF="/tmp/wpa_supplicant.conf"
      else
        printf "${WPA_HEADER}" > "${WPA_CONF}" 2>/dev/null || \
          WPA_CONF="/tmp/wpa_supplicant.conf"
      fi
      if [ "${WPA_CONF}" = "/tmp/wpa_supplicant.conf" ]; then
        printf "${WPA_HEADER}" > "${WPA_CONF}"
      fi
    elif ! grep -q '^ctrl_interface=/var/run/wpa_supplicant' "${WPA_CONF}" || \
         ! grep -q '^disable_scan_offload=1' "${WPA_CONF}"; then
      printf "${WPA_HEADER}" > "${WPA_CONF}.tmp" && \
        grep -vE "${WPA_HEADER_KEYS}" "${WPA_CONF}" >> "${WPA_CONF}.tmp" && \
        mv "${WPA_CONF}.tmp" "${WPA_CONF}"
    fi
    wpa_supplicant -B -D nl80211 -i wlan0 -c "${WPA_CONF}" 2>&1 || \
      wpa_supplicant -B -D wext -i wlan0 -c "${WPA_CONF}" 2>&1 || \
      wpa_supplicant -B -i wlan0 -c "${WPA_CONF}" 2>&1 || true
    sleep 1
  fi
  iw dev wlan0 set power_save off 2>/dev/null || iwconfig wlan0 power off 2>/dev/null || true
  echo "[PortalOS] wpa_cli ping: $(wpa_cli -p /var/run/wpa_supplicant -i wlan0 ping 2>&1 || echo failed)"
  echo "[PortalOS] wpa_supplicant: $(ps 2>/dev/null | grep '[w]pa_supplicant' | tr -s ' ' | tr '\n' ';')"

  # Own udhcpc script: sets address, default route and DNS (the stock one left
  # wlan0 with an address but no route/DNS, i.e. "connected but offline").
  mkdir -p "${PORTAL_DIR}/logs" 2>/dev/null || true
  if [ -f "${PORTAL_DIR}/udhcpc_portal.sh" ]; then
    cp "${PORTAL_DIR}/udhcpc_portal.sh" /tmp/portal_udhcpc.sh 2>/dev/null && chmod +x /tmp/portal_udhcpc.sh
  fi
  # A udhcpc started by the stock firmware uses the stock script; replace it.
  if [ -x /tmp/portal_udhcpc.sh ] && pidof udhcpc >/dev/null 2>&1 && \
     ! grep -q portal_udhcpc /proc/$(pidof udhcpc | awk '{print $1}')/cmdline 2>/dev/null; then
    killall udhcpc 2>/dev/null || true
    sleep 1
  fi
  if ! pidof udhcpc >/dev/null 2>&1; then
    UDHCPC_SCRIPT=""
    for s in /tmp/portal_udhcpc.sh /usr/share/udhcpc/default.script /etc/udhcpc.script /etc/wifi/udhcpc_wlan0; do
      [ -x "${s}" ] && { UDHCPC_SCRIPT="${s}"; break; }
    done
    if [ -n "${UDHCPC_SCRIPT}" ]; then
      (close_inherited_fds; cd /tmp && udhcpc -i wlan0 -s "${UDHCPC_SCRIPT}" -b -t 5 -T 3 -A 10 -p /var/run/udhcpc.wlan0.pid </dev/null >/dev/null 2>&1 &)
    else
      (close_inherited_fds; cd /tmp && udhcpc -i wlan0 -b -t 5 -T 3 -A 10 -p /var/run/udhcpc.wlan0.pid </dev/null >/dev/null 2>&1 &)
    fi
  fi
  echo "[PortalOS] Wi-Fi interface: $(ip -o link show wlan0 2>/dev/null || ifconfig wlan0 2>/dev/null | head -n 1 || echo unavailable)"
  echo "[PortalOS] Wi-Fi modules: $(lsmod 2>/dev/null | grep -iE 'xradio|xr829|8723|8821|aic|wlan|wifi' | awk '{print $1}' | tr '\n' ' ')"
}

# Progress for the update screen (portal-xmb --ota-ui): "<percent>|<text>",
# where "@key" is a translation key. Written via rename so the UI never reads
# half a line.
ota_progress() {
  printf '%s|%s\n' "$1" "$2" > /tmp/portal_ota_progress.tmp && \
    mv -f /tmp/portal_ota_progress.tmp /tmp/portal_ota_progress
}

# Shows the update screen while the package is extracted. The UI runs from
# /tmp because the files on the card are replaced underneath it. The binary
# comes from the package itself when possible, so even an update from a
# version without the update screen shows one; the installed binary is only
# used if it knows --ota-ui (an older one would open the full XMB instead).
start_ota_ui() {
  OTA_UI_PID=""
  rm -rf /tmp/portal_ota_ui /tmp/portal_ota_progress /tmp/portal_ota_done
  mkdir -p /tmp/portal_ota_ui/assets/fonts /tmp/portal_ota_ui/assets/lang
  if gzip -dc "${OTA_PKG}" | tar -xf - -C /tmp/portal_ota_ui PortalOS/bin/portal-xmb 2>/dev/null && \
     [ -f /tmp/portal_ota_ui/PortalOS/bin/portal-xmb ]; then
    mv -f /tmp/portal_ota_ui/PortalOS/bin/portal-xmb /tmp/portal_ota_ui/portal-xmb
  elif grep -q -- "--ota-ui" "${BIN}" 2>/dev/null; then
    cp "${BIN}" /tmp/portal_ota_ui/portal-xmb
  else
    return 0
  fi
  chmod +x /tmp/portal_ota_ui/portal-xmb
  cp "${ASSETS}/fonts/"PortalSans* /tmp/portal_ota_ui/assets/fonts/ 2>/dev/null || true
  cp "${ASSETS}/lang/"*.lang /tmp/portal_ota_ui/assets/lang/ 2>/dev/null || true
  ota_progress 3 "@ota.preparing"
  (cd /tmp && HOME=/tmp/portal_ota_ui SDL_GAMECONTROLLERCONFIG_FILE="" \
     LD_LIBRARY_PATH="${SYS_LD_PATH}" /tmp/portal_ota_ui/portal-xmb \
     --data-root "${SDCARD}" --assets /tmp/portal_ota_ui/assets \
     --fullscreen --ota-ui </dev/null >/tmp/portal_ota_ui.log 2>&1) &
  OTA_UI_PID=$!
}

# Lets the update screen fill its bar and close (it needs about two
# seconds); stops it after ten so a stuck UI cannot block the boot.
stop_ota_ui() {
  if [ -z "${OTA_UI_PID:-}" ]; then
    rm -f /tmp/portal_ota_progress /tmp/portal_ota_done
    return 0
  fi
  touch /tmp/portal_ota_done
  i=0
  while kill -0 "${OTA_UI_PID}" 2>/dev/null && [ "${i}" -lt 10 ]; do
    sleep 1
    i=$((i + 1))
  done
  kill -9 "${OTA_UI_PID}" 2>/dev/null || true
  wait "${OTA_UI_PID}" 2>/dev/null || true
  rm -rf /tmp/portal_ota_ui /tmp/portal_ota_progress /tmp/portal_ota_done
  OTA_UI_PID=""
}

apply_pending_ota() {
  OTA_PKG="${PORTAL_DIR}/updates/pending_ota.tar.gz"
  if [ ! -f "${OTA_PKG}" ]; then
    return 1
  fi
  echo "[PortalOS] Applying staged OTA update: ${OTA_PKG}"
  echo "$(date '+%Y-%m-%d %H:%M:%S')  apply $(cat "${PORTAL_DIR}/updates/pending_version.txt" 2>/dev/null)" >> "${PORTAL_DIR}/ota.log"
  start_ota_ui
  # A backup that could not be written completely (card full) must never be
  # restored over the working file: copy to a temp name, rename on success.
  rm -f "${BIN}.bak" "${PORTAL_DIR}/runportal.sh.bak"
  cp "${BIN}" "${BIN}.bak.tmp" 2>/dev/null && mv -f "${BIN}.bak.tmp" "${BIN}.bak"
  cp "${PORTAL_DIR}/runportal.sh" "${PORTAL_DIR}/runportal.sh.bak.tmp" 2>/dev/null &&
    mv -f "${PORTAL_DIR}/runportal.sh.bak.tmp" "${PORTAL_DIR}/runportal.sh.bak"
  rm -f "${BIN}.bak.tmp" "${PORTAL_DIR}/runportal.sh.bak.tmp"
  killall -9 portal-powerd 2>/dev/null || true

  # The stock busybox tar has no -z option: decompress with gzip and pipe.
  # The file count drives the progress bar; listing also reads the whole
  # archive, so a damaged package fails here before anything is replaced.
  ota_ok=0
  ota_progress 8 "@ota.preparing"
  EXPECTED_DEV="tg3040"
  ROLLBACK_TAR="${PORTAL_DIR}/updates/ota_rollback.tar"
  rm -f "${ROLLBACK_TAR}" /tmp/portal_ota_list
  if gzip -t "${OTA_PKG}" 2>>"${PORTAL_DIR}/ota.log"; then
    PKG_DEV="$(gzip -dc "${OTA_PKG}" 2>/dev/null | tar -xOf - PortalOS/ota_device.txt 2>/dev/null | tr -d ' \r\n\t')"
    if [ -n "${PKG_DEV}" ] && [ "${PKG_DEV}" != "${EXPECTED_DEV}" ]; then
      echo "[PortalOS] OTA rejected: wrong device '${PKG_DEV}' (expected '${EXPECTED_DEV}')"
      echo "$(date '+%Y-%m-%d %H:%M:%S')    rejected: wrong device ${PKG_DEV} != ${EXPECTED_DEV}" >> "${PORTAL_DIR}/ota.log"
    else
      gzip -dc "${OTA_PKG}" | tar -tf - 2>>"${PORTAL_DIR}/ota.log" > /tmp/portal_ota_list
      total="$(wc -l < /tmp/portal_ota_list 2>/dev/null || echo 1)"
      [ "${total:-0}" -gt 0 ] 2>/dev/null || total=1
      # Full rollback backup: archive every existing file this OTA will overwrite.
      # Avoid tar -T because stock busybox tar does not support -T.
      set --
      while IFS= read -r rel; do
        [ -f "${SDCARD}/${rel}" ] && set -- "$@" "${rel}"
      done < /tmp/portal_ota_list
      if [ "$#" -gt 0 ]; then
        tar -cf "${ROLLBACK_TAR}.tmp" -C "${SDCARD}" "$@" 2>/dev/null && \
          mv -f "${ROLLBACK_TAR}.tmp" "${ROLLBACK_TAR}"
        rm -f "${ROLLBACK_TAR}.tmp"
      fi
      ota_progress 15 "@ota.extract"
      rm -f /tmp/portal_ota_rc
      { gzip -dc "${OTA_PKG}" | tar -xvf - -C "${SDCARD}" 2>>"${PORTAL_DIR}/ota.log"
        echo $? > /tmp/portal_ota_rc; } | {
        n=0
        while read -r _; do
          n=$((n + 1))
          [ $((n % 8)) -eq 0 ] && ota_progress $((15 + n * 80 / total)) "@ota.extract"
        done
      }
      [ "$(cat /tmp/portal_ota_rc 2>/dev/null)" = "0" ] && ota_ok=1
      rm -f /tmp/portal_ota_rc
    fi
  fi
  rm -f /tmp/portal_ota_list

  if [ "${ota_ok}" = 1 ]; then
    ota_progress 97 "@ota.finish"
    chmod +x "${PORTAL_DIR}/bin/portal-xmb" "${PORTAL_DIR}/bin/portal-powerd" \
             "${PORTAL_DIR}/runportal.sh" "${PORTAL_DIR}/launch_ppsspp.sh" \
             "${PORTAL_DIR}/launch_retro.sh" \
             "${PORTAL_DIR}/expand_sdcard.sh" "${PORTAL_DIR}/install_bootlogo.sh" \
             "${PORTAL_DIR}/app_runner.sh" "${SDCARD}/.tmp_update/updater" 2>/dev/null || true
    rm -f "${OTA_PKG}" "${PORTAL_DIR}/updates/pending_version.txt" \
          "${BIN}.bak" "${PORTAL_DIR}/runportal.sh.bak" "${ROLLBACK_TAR}"
    sync
    ota_progress 100 "@ota.complete"
    stop_ota_ui
    echo "[PortalOS] OTA update applied cleanly — restarting PortalOS!"
    echo "$(date '+%Y-%m-%d %H:%M:%S')    applied, restarting" >> "${PORTAL_DIR}/ota.log"
    PORTAL_OTA_RESTART=1 exec sh "${PORTAL_DIR}/runportal.sh"
  else
    echo "[PortalOS] OTA extraction failed — rolling back previous files"
    echo "$(date '+%Y-%m-%d %H:%M:%S')    extraction failed, rolled back" >> "${PORTAL_DIR}/ota.log"
    ota_progress 100 "@ota.failed"
    if [ -f "${ROLLBACK_TAR}" ]; then
      tar -xf "${ROLLBACK_TAR}" -C "${SDCARD}" 2>/dev/null || true
      rm -f "${ROLLBACK_TAR}"
    fi
    [ -f "${BIN}.bak" ] && mv -f "${BIN}.bak" "${BIN}"
    [ -f "${PORTAL_DIR}/runportal.sh.bak" ] && mv -f "${PORTAL_DIR}/runportal.sh.bak" "${PORTAL_DIR}/runportal.sh"
    rm -f "${OTA_PKG}"
    sync
    [ -n "${OTA_UI_PID:-}" ] && sleep 2
    stop_ota_ui
    # portal-powerd was stopped above; the XMB needs it for power and volume.
    start_system_daemons
    return 1
  fi
}

# One-shot, read-only look at the internal boot partition, where the
# bootloader reads its logo (bootlogo.bmp on /dev/mmcblk0p1, FAT). Nothing is
# written to internal storage: the partition is mounted read-only. The
# report and a copy of the stock logo go to the SD card. Delete
# PortalOS/bootpart.log to run it again.
probe_boot_partition() {
  REPORT="${PORTAL_DIR}/bootpart.log"
  [ -f "${REPORT}" ] && return 0
  PROBE=/tmp/portal_bootprobe
  {
    echo "== $(date '+%Y-%m-%d %H:%M:%S') boot partition probe (read-only)"
    echo "== /proc/partitions"; cat /proc/partitions
    echo "== partition names"
    for d in /sys/class/block/mmcblk0p*; do
      [ -e "${d}/uevent" ] || continue
      echo "$(basename "${d}") $(grep '^PARTNAME=' "${d}/uevent") sectors=$(cat "${d}/size" 2>/dev/null)"
    done
    echo "== /dev/by-name"; ls -l /dev/by-name/ 2>&1
    echo "== mounts of mmcblk0"; grep mmcblk0 /proc/mounts
    echo "== kernel cmdline"; tr ' ' '\n' < /proc/cmdline | grep -E '^(partitions|root|boot_type|disp|fb|lcd)' 2>/dev/null
    mkdir -p "${PROBE}"
    if mount -t vfat -o ro /dev/mmcblk0p1 "${PROBE}"; then
      echo "== mmcblk0p1 mounted read-only"
      ls -la "${PROBE}"
      df -k "${PROBE}"
      for f in "${PROBE}"/*.bmp "${PROBE}"/*.BMP; do
        [ -f "${f}" ] || continue
        echo "-- ${f}: $(wc -c < "${f}") bytes, header:"
        if command -v od >/dev/null 2>&1; then od -A d -t u1 -N 54 "${f}"; else dd if="${f}" bs=1 count=54 2>/dev/null | cmp -l - /dev/zero 2>/dev/null; fi
      done
      if [ -f "${PROBE}/bootlogo.bmp" ]; then
        mkdir -p "${PORTAL_DIR}/backup"
        [ -f "${PORTAL_DIR}/backup/bootlogo.stock.bmp" ] || cp "${PROBE}/bootlogo.bmp" "${PORTAL_DIR}/backup/bootlogo.stock.bmp"
        echo "stock logo copied to PortalOS/backup/bootlogo.stock.bmp"
      fi
      umount "${PROBE}"
    else
      echo "== could not mount /dev/mmcblk0p1 as vfat (read-only)"
      command -v od >/dev/null 2>&1 && od -A d -t x1 -N 96 /dev/mmcblk0p1 2>&1
    fi
    rmdir "${PROBE}" 2>/dev/null
  } > "${REPORT}" 2>&1
  sync
}

# Clock floor: without a synced clock the device boots in 1970 and every
# HTTPS request fails ("certificate is not yet valid"). Start from the last
# stored time (time_sync.sh) or the build time of this PortalOS version.
restore_clock() {
  now="$(date +%s 2>/dev/null || echo 0)"
  [ "${now}" -gt 1735689600 ] && return 0   # already after 2025-01-01
  best=0
  for f in /mnt/UDISK/portal_last_time "${PORTAL_DIR}/build_epoch.txt"; do
    t="$(head -n 1 "${f}" 2>/dev/null | tr -cd '0-9')"
    [ -n "${t}" ] && [ "${t}" -gt "${best}" ] && best="${t}"
  done
  [ "${best}" -gt 1735689600 ] || return 0
  if date -u -s "@${best}" >/dev/null 2>&1; then
    echo "[PortalOS] clock was ${now}, restored to $(date -u '+%Y-%m-%d %H:%M:%S') UTC"
  else
    echo "[PortalOS] clock restore to ${best} failed"
  fi
}
restore_clock

# Time zone and clock sync (see time_sync.sh). Until the clock was synced
# once it still holds the stock firmware's local time, so no zone is applied.
setup_time() {
  TZ_NAME="$(sed -n 's/^timezone=//p' "${PORTAL_DIR}/portal.conf" 2>/dev/null | head -n 1)"
  [ -n "${TZ_NAME}" ] || TZ_NAME="Europe/Berlin"
  if [ -f /mnt/UDISK/portal_clock_utc ] && [ -f "/usr/share/zoneinfo/${TZ_NAME}" ]; then
    ln -sf "/usr/share/zoneinfo/${TZ_NAME}" /tmp/localtime 2>/dev/null || true
    export TZ=":/usr/share/zoneinfo/${TZ_NAME}"
  fi
  if [ -f "${PORTAL_DIR}/time_sync.sh" ]; then
    cp "${PORTAL_DIR}/time_sync.sh" /tmp/portal_time_sync.sh
    (close_inherited_fds; cd /tmp && sh /tmp/portal_time_sync.sh loop </dev/null >/dev/null 2>&1 &)
  fi
}

# Services the user set to start at boot (My Apps -> Options -> Autostart).
# PortalOS/apps/autostart.list: one "<app id> <start script>" per line.
# Runs a PortMaster port (launch script in Data/ports, TrimUI layout of the
# PortMaster package). XDG_DATA_HOME makes the port scripts find PortMaster's
# control.txt in /Apps/PortMaster/PortMaster without TrimUI's /roms link.
# Language code for messages of scripts (only German has its own texts).
portal_lang() {
  case "$(sed -n 's/^language=//p' "${PORTAL_DIR}/portal.conf" 2>/dev/null)" in
    German) echo de ;;
    *) echo en ;;
  esac
}

run_port() {
  port_script="$1"
  PM_TOOLS="${SDCARD}/Apps/PortMaster"
  mkdir -p "${PORTAL_DIR}/logs" "${SDCARD}/Data/home"
  echo "=== $(date '+%Y-%m-%d %H:%M:%S') ${port_script}" >> "${PORTAL_DIR}/logs/ports.log"
  # Only PortMaster ports need PortMaster (they source its control.txt);
  # stand-alone ports such as OldBits Hub run without it.
  if grep -q "control.txt" "${port_script}" 2>/dev/null && [ ! -f "${PM_TOOLS}/PortMaster/control.txt" ]; then
    echo "PortMaster is not installed (${PM_TOOLS})" >> "${PORTAL_DIR}/logs/ports.log"
    printf '%s\n' "PortMaster is not installed." "Install it in the App Store and start it once." > /tmp/portal_app_message
    return 1
  fi
  echo 1 > /tmp/stay_awake
  # The PortMaster app ships run_port.sh, which fills in what ports expect
  # from TrimUI (pkill, RetroArch, ...); it updates with the app.
  runner="${PORTAL_DIR}/apps/portmaster/run_port.sh"
  [ -f "${runner}" ] || runner=""
  # The port runs in its own session; portal-powerd ends that process group
  # when MENU is pressed (/tmp/portal_port_pgid).
  ( cd "$(dirname "${port_script}")" || exit 1
    XDG_DATA_HOME="${PM_TOOLS}" HOME="${SDCARD}/Data/home" LD_LIBRARY_PATH="${SYS_LD_PATH}" \
      PORTAL_SDCARD="${SDCARD}" PORTAL_LANG="$(portal_lang)" \
      exec setsid bash ${runner:+"${runner}"} "${port_script}" ) </dev/null >> "${PORTAL_DIR}/logs/ports.log" 2>&1 &
  port_pid=$!
  echo "${port_pid}" > /tmp/portal_port_pgid
  wait "${port_pid}"
  port_rc=$?
  rm -f /tmp/portal_port_pgid
  echo "=== exit ${port_rc}" >> "${PORTAL_DIR}/logs/ports.log"
  rm -f /tmp/stay_awake
  # Ports may leave gptokeyb behind (it maps buttons to keys for the next app).
  killall gptokeyb gptokeyb2 2>/dev/null || true
}

# Stops every running app service (flags of app_runner.sh), so nothing on
# the card is open when it is unmounted for shutdown or reboot.
stop_running_services() {
  [ -d /tmp/portal_services ] && [ -f "${APP_RUNNER}" ] || return 0
  for flag in /tmp/portal_services/*.running; do
    [ -f "${flag}" ] || continue
    app_id="$(basename "${flag}" .running)"
    app_dir="${PORTAL_DIR}/apps/${app_id}"
    stop_script=""
    if command -v jq >/dev/null 2>&1 && [ -f "${app_dir}/app.json" ]; then
      stop_script="$(jq -r '.service.stop // empty' "${app_dir}/app.json" 2>/dev/null)"
    fi
    [ -n "${stop_script}" ] || stop_script="stop.sh"
    [ -f "${app_dir}/${stop_script}" ] || continue
    sh "${APP_RUNNER}" stop "${app_dir}" "${stop_script}" </dev/null >/dev/null 2>&1 || true
  done
}

start_autostart_services() {
  [ -f "${PORTAL_DIR}/apps/autostart.list" ] && [ -f "${APP_RUNNER}" ] || return 0
  while read -r app_id start_script; do
    [ -n "${app_id}" ] && [ -n "${start_script}" ] || continue
    [ -f "${PORTAL_DIR}/apps/${app_id}/app.json" ] || continue
    echo "[PortalOS] Autostart service ${app_id}"
    (close_inherited_fds; cd /tmp && sh "${APP_RUNNER}" start "${PORTAL_DIR}/apps/${app_id}" "${start_script}" </dev/null >/dev/null 2>&1 &)
  done < "${PORTAL_DIR}/apps/autostart.list"
}

# Bringing up Wi-Fi (driver modules, wpa_supplicant -B) takes several
# seconds and nothing needs it before PortalRetro is on screen; loading its
# driver modules while the GPU driver starts slowed SDL's start from 1.5 to
# 5-10 s. So it waits for the first frame (/tmp/portal_first_frame, at most
# 20 s), then also writes the boot log out. udhcpc and the clock sync wait
# for the network by themselves.
# portal-xmb powers up the audio codec when it opens the audio device; with
# the speaker amplifier on, that pops. portal-powerd keeps the amplifier off
# while ${SPEAKER_HOLD} exists: from before portal-xmb starts until 0.3 s
# after its first frame (at most 10 s), when the codec already plays silence.
SPEAKER_HOLD=/tmp/portal_speaker_hold
speaker_hold_until_first_frame() {
  rm -f /tmp/portal_first_frame
  touch "${SPEAKER_HOLD}"
  ( i=0
    while [ ! -f /tmp/portal_first_frame ] && [ "${i}" -lt 40 ]; do
      sleep 0.25 2>/dev/null || sleep 1
      i=$((i + 1))
    done
    sleep 0.3 2>/dev/null
    rm -f "${SPEAKER_HOLD}" ) </dev/null >/dev/null 2>&1 &
}
rm -f /tmp/portal_first_frame
start_log_copy
( i=0
  while [ ! -f /tmp/portal_first_frame ] && [ "${i}" -lt 40 ]; do
    sleep 0.5 2>/dev/null || usleep 500000 2>/dev/null || sleep 1
    i=$((i + 1))
  done
  setup_wifi; boot_mark "wifi started" ) &
cd /tmp  # setup_wifi used to leave the script here
setup_time
# Settings > System > SSH Server (Firmware) off: stop the stock sshd (procd
# would restart a killed one, so stop its service first).
if grep -q '^stock_ssh=false' "${PORTAL_DIR}/portal.conf" 2>/dev/null; then
  ( [ -x /etc/init.d/sshd ] && /etc/init.d/sshd stop; killall sshd ) >/dev/null 2>&1
  echo "[PortalOS] stock sshd stopped (stock_ssh=false)"
fi
boot_mark "time set"
probe_boot_partition || true
apply_pending_ota || true
# After an OTA restart the services from the first pass are still running.
[ -z "${PORTAL_OTA_RESTART:-}" ] && { start_autostart_services || true; }
boot_mark "starting portal-xmb"

EXTRA_ARGS=""
# TG3040 optional Boot-UI switch: if boot_ui=jukahub is set in portal.conf and
# JukaHub is installed via the App Store, launch JukaHub directly on boot.
# Pressing Select+Start in JukaHub exits cleanly into PortalRetro (the Brick has no XMB).
if [ -z "${PORTAL_OTA_RESTART:-}" ] && [ -f "${PORTAL_DIR}/portal.conf" ]; then
  BOOT_UI="$(sed -n 's/^boot_ui=//p' "${PORTAL_DIR}/portal.conf" | tr -d '\r' | tail -n 1)"
  SETUP_DONE="$(sed -n 's/^setup_completed=//p' "${PORTAL_DIR}/portal.conf" | tr -d '\r' | tail -n 1)"
  # The setup wizard (language, Wi-Fi, time zone, SD resize) runs in the XMB
  # first; JukaHub only takes over once it is done.
  if [ "${BOOT_UI}" = "jukahub" ] && [ "${SETUP_DONE}" = "true" ] && [ -f "${PORTAL_DIR}/apps/jukahub/launch.sh" ] && [ -f "${APP_RUNNER}" ]; then
    boot_mark "starting jukahub boot-ui"
    echo "[PortalOS] Launching JukaHub as TG3040 boot interface"
    sh "${APP_RUNNER}" run "${PORTAL_DIR}/apps/jukahub" "launch.sh" || true
    EXTRA_ARGS="--skip-coldboot"
  fi
fi

# Back from a game or an app: their launch scripts may have left the CPU at
# full clock (performance, raised min_freq), which kept the Brick hot in the
# menu. PortalRetro needs no more than ondemand.
menu_clock() {
  for c in /sys/devices/system/cpu/cpu[0-9]*/cpufreq; do
    [ -w "${c}/scaling_governor" ] && echo ondemand > "${c}/scaling_governor" 2>/dev/null
    [ -w "${c}/scaling_min_freq" ] && cat "${c}/cpuinfo_min_freq" > "${c}/scaling_min_freq" 2>/dev/null
    [ -w "${c}/scaling_max_freq" ] && cat "${c}/cpuinfo_max_freq" > "${c}/scaling_max_freq" 2>/dev/null
  done
  return 0
}
FIRST_RUN=1
while true; do
  [ "${FIRST_RUN}" = 1 ] || [ -f /tmp/stay_awake ] || menu_clock
  FIRST_RUN=0
  speaker_hold_until_first_frame
  "${BIN}" --data-root "${SDCARD}" --assets "${ASSETS}" --fullscreen ${EXTRA_ARGS}
  rc=$?  # first: every later command would overwrite $?
  rm -f "${SPEAKER_HOLD}"
  echo "[PortalOS] portal-xmb exited with code ${rc}"

  # Exit code 42 signals that portal-xmb unloaded itself to free RAM for a game/emulator.
  if [ "${rc}" -eq 42 ] && [ -f "${LAUNCH_FLAG}" ]; then
    GAME_PATH="$(cat "${LAUNCH_FLAG}")"
    rm -f "${LAUNCH_FLAG}"
    if [ -f /tmp/portal_launch_retro ]; then
      RETRO_CORE="$(sed -n 1p /tmp/portal_launch_retro)"
      RETRO_PERF="$(sed -n 2p /tmp/portal_launch_retro)"
      RETRO_ROM="$(sed -n 3p /tmp/portal_launch_retro)"
      rm -f /tmp/portal_launch_retro
      sh "${PORTAL_DIR}/launch_retro.sh" "${RETRO_CORE}" "${RETRO_ROM}" "${RETRO_PERF}"
    else
      case "${GAME_PATH}" in
        *.sh) run_port "${GAME_PATH}" ;;
        *)
          # PSP: only with the PPSSPP app from the Store (the Brick image
          # has no PPSSPP of its own).
          if [ -f "${PORTAL_DIR}/apps/ppsspp-powervr/launch.sh" ]; then
            # Logged to RAM first (the card is mounted "sync"), then appended.
            echo "=== $(date '+%Y-%m-%d %H:%M:%S') ${GAME_PATH}" > /tmp/portal_ppsspp.log
            PORTAL_SDCARD="${SDCARD}" sh "${PORTAL_DIR}/apps/ppsspp-powervr/launch.sh" "${GAME_PATH}" \
              </dev/null >> /tmp/portal_ppsspp.log 2>&1
            tail -c 65536 /tmp/portal_ppsspp.log >> "${PORTAL_DIR}/logs/ppsspp.log"
          else
            printf '%s\n' "PPSSPP is not installed." "Install it in the App Store." > /tmp/portal_app_message
          fi
          ;;
      esac
    fi
    EXTRA_ARGS="--skip-coldboot"
    continue
  fi

  # Exit code 43: portal-xmb unloaded itself to run an app in fullscreen.
  # The request holds the app dir, its launch script and the language code.
  if [ "${rc}" -eq 43 ] && [ -f "${APP_LAUNCH_FLAG}" ]; then
    APP_DIR="$(sed -n 1p "${APP_LAUNCH_FLAG}")"
    APP_SCRIPT="$(sed -n 2p "${APP_LAUNCH_FLAG}")"
    APP_LANG="$(sed -n 3p "${APP_LAUNCH_FLAG}")"
    rm -f "${APP_LAUNCH_FLAG}"
    if [ -d "${APP_DIR}" ] && [ -f "${APP_RUNNER}" ]; then
      echo "[PortalOS] Launching app ${APP_DIR} (${APP_SCRIPT})"
      PORTAL_LANG="${APP_LANG}" sh "${APP_RUNNER}" run "${APP_DIR}" "${APP_SCRIPT}" || true
    fi
    # Back from JukaHub (the boot UI) goes to the XMB itself, not My Apps.
    [ "$(basename "${APP_DIR}")" = "jukahub" ] || touch /tmp/portal_return_myapps
    EXTRA_ARGS="--skip-coldboot"
    continue
  fi

  if [ -f "${POWER_FLAG}" ]; then
    ACTION="$(cat "${POWER_FLAG}")"
    rm -f "${POWER_FLAG}"
    if [ "${ACTION}" = "apply_ota" ]; then
      apply_pending_ota || true
      EXTRA_ARGS="--skip-coldboot"
      continue
    fi
    if [ "${ACTION}" = "expand_sd" ]; then
      rm -rf /tmp/portal_resize_ui /tmp/portal_sd_progress /tmp/portal_sd_done
      mkdir -p /tmp/portal_resize_ui/assets/fonts /tmp/portal_resize_ui/PortalOS
      cp "${BIN}" /tmp/portal_resize_ui/portal-xmb
      chmod +x /tmp/portal_resize_ui/portal-xmb
      cp "${ASSETS}/fonts/"PortalSans* /tmp/portal_resize_ui/assets/fonts/ 2>/dev/null || true
      cp "${PORTAL_DIR}/portal.conf" /tmp/portal_resize_ui/PortalOS/portal.conf 2>/dev/null || true
      # The card is unmounted during the resize: the screen needs its language,
      # the active theme and the custom wallpaper in RAM.
      mkdir -p /tmp/portal_resize_ui/assets/lang /tmp/portal_resize_ui/Themes
      cp "${ASSETS}/lang/"*.lang /tmp/portal_resize_ui/assets/lang/ 2>/dev/null || true
      cp -r "${ASSETS}/themes" /tmp/portal_resize_ui/assets/themes 2>/dev/null || true
      THEME_ID="$(sed -n 's/^active_theme=//p' "${PORTAL_DIR}/portal.conf" 2>/dev/null | head -n 1)"
      if [ -n "${THEME_ID}" ] && [ "${THEME_ID}" != "default" ]; then
        for d in "${SDCARD}/Themes/"*/; do
          [ -f "${d}theme.json" ] || continue
          if grep -q "\"id\"[[:space:]]*:[[:space:]]*\"${THEME_ID}\"" "${d}theme.json" 2>/dev/null; then
            cp -r "${d%/}" /tmp/portal_resize_ui/Themes/ 2>/dev/null || true
            break
          fi
        done
      fi
      WALLPAPER="$(sed -n 's/^custom_wallpaper=//p' "${PORTAL_DIR}/portal.conf" 2>/dev/null | head -n 1)"
      if [ -n "${WALLPAPER}" ] && [ -f "${WALLPAPER}" ] && \
         [ "$(wc -c < "${WALLPAPER}" 2>/dev/null || echo 99999999)" -lt 16777216 ]; then
        WP_TMP="/tmp/portal_resize_ui/wallpaper.${WALLPAPER##*.}"
        if cp "${WALLPAPER}" "${WP_TMP}" 2>/dev/null; then
          sed -i "s|^custom_wallpaper=.*|custom_wallpaper=${WP_TMP}|" /tmp/portal_resize_ui/PortalOS/portal.conf
        fi
      fi
      cp "${PORTAL_DIR}/expand_sdcard.sh" /tmp/portal_expand_sdcard.sh 2>/dev/null || true
      chmod +x /tmp/portal_expand_sdcard.sh 2>/dev/null || true
      if [ -f "${PORTAL_DIR}/bin/fatresize" ]; then
        cp "${PORTAL_DIR}/bin/fatresize" /tmp/fatresize
        chmod +x /tmp/fatresize
      fi

      exec >/tmp/portal_boot.log 2>&1
      cd /tmp
      printf '5|Preparing SD card resize...\n' > /tmp/portal_sd_progress
      HOME="/tmp/portal_resize_ui" \
      SDL_GAMECONTROLLERCONFIG_FILE="" \
      LD_LIBRARY_PATH="/usr/trimui/lib:/lib:/usr/lib" \
        /tmp/portal_resize_ui/portal-xmb \
        --data-root /tmp/portal_resize_ui \
        --assets /tmp/portal_resize_ui/assets \
        --fullscreen --resize-ui >/tmp/portal_resize_ui.log 2>&1 &
      UI_PID=$!
      sleep 1

      stop_log_copy  # nothing may hold the card during the resize
      if [ -f /tmp/portal_expand_sdcard.sh ]; then
        PORTAL_EXPAND_IN_TMP=1 sh /tmp/portal_expand_sdcard.sh || true
      fi
      # The resize stops input, power, OSD, Wi-Fi and clock sync to free the card.
      start_system_daemons
      setup_wifi
      setup_time
      touch /tmp/portal_sd_done
      wait "${UI_PID}" 2>/dev/null || true
      cp /tmp/portal_resize_ui.log "${PORTAL_DIR}/resize_ui.log" 2>/dev/null || true
      rm -rf /tmp/portal_resize_ui /tmp/portal_sd_progress /tmp/portal_sd_done

      if [ ! -x "${BIN}" ] && [ ! -f "${BIN}" ]; then
        # The card did not come back after the resize: restart instead of
        # running on without the UI (black screen).
        sync
        reboot -f
      fi
      start_log_copy
      EXTRA_ARGS="--skip-coldboot"
      continue
    fi

    case "${ACTION}" in
      reboot|shutdown) ;;
      *)
        echo "[PortalOS] Unknown power action '${ACTION}', restarting the UI"
        EXTRA_ARGS="--skip-coldboot"
        continue
        ;;
    esac
    stop_running_services
    stop_log_copy
    exec >/dev/null 2>&1
    cd /tmp
    if [ -f /tmp/portal_mtp_active ] && [ -f "${PORTAL_DIR}/usb_mtp.sh" ]; then
      sh "${PORTAL_DIR}/usb_mtp.sh" stop >/dev/null 2>&1 || true
    fi
    killall -9 trimui_inputd wpa_supplicant udhcpc 2>/dev/null || true
    swapoff /dev/zram0 2>/dev/null || true
    sync
    umount -r "${SDCARD}" 2>/dev/null || true
    killall -9 portal-powerd 2>/dev/null || true
    case "${ACTION}" in
      reboot)
        /tmp/portal-powerd --reboot 2>/dev/null || reboot -f 2>/dev/null || reboot
        exit 0
        ;;
      shutdown)
        /tmp/portal-powerd --poweroff 2>/dev/null || poweroff -f 2>/dev/null || poweroff
        sleep 2
        echo o > /proc/sysrq-trigger 2>/dev/null || true
        exit 0
        ;;
    esac
  fi

  # A crash (signal, std::terminate) or an exit code without its request
  # file: start the UI again instead of leaving a black screen. Three crashes
  # within a minute end the loop (the updater then powers off), so a binary
  # that cannot start does not loop forever.
  if [ "${rc}" -ne 0 ]; then
    now="$(cut -d. -f1 /proc/uptime)"
    if [ -n "${CRASH_START:-}" ] && [ $((now - CRASH_START)) -lt 60 ]; then
      CRASH_COUNT=$((CRASH_COUNT + 1))
    else
      CRASH_START="${now}"
      CRASH_COUNT=1
    fi
    boot_mark "portal-xmb exited with ${rc} (crash ${CRASH_COUNT})"
    if [ "${CRASH_COUNT}" -lt 3 ]; then
      EXTRA_ARGS="--skip-coldboot"
      sleep 1
      continue
    fi
  fi

  # Clean exit (e.g. user exited back to stock shell)
  break
done
