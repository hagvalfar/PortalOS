#!/bin/sh
# Official TG5050 (Trimui Smart Pro S) SD card boot hook.
# Stock firmware executes /mnt/SDCARD/.tmp_update/tg5050.sh before launching MainUI.
set -u

# Run from RAM so this shell does not keep the SD card busy (see runportal.sh).
if [ "$0" != "/tmp/portal_tg5050.sh" ] && cp "$0" /tmp/portal_tg5050.sh 2>/dev/null; then
  cd /tmp || exit 1
  exec sh /tmp/portal_tg5050.sh "$@"
fi
cd /tmp || exit 1

SDCARD="/mnt/SDCARD"
export LD_LIBRARY_PATH="/usr/trimui/lib:${LD_LIBRARY_PATH:-}"
export PATH="/usr/trimui/bin:${PATH}"

# Ensure 1280x720 landscape orientation on the TG5050 DSI panel
[ -w /sys/class/drm/card0-DSI-1/rotate ] && echo 1 > /sys/class/drm/card0-DSI-1/rotate 2>/dev/null || true
[ -w /sys/class/drm/card0-DSI-1/force_rotate ] && echo 1 > /sys/class/drm/card0-DSI-1/force_rotate 2>/dev/null || true

if [ -x "${SDCARD}/PortalOS/runportal.sh" ] || [ -f "${SDCARD}/PortalOS/runportal.sh" ]; then
  sh "${SDCARD}/PortalOS/runportal.sh"
fi

# If PortalOS exits cleanly without reboot/poweroff, do not fall back into Stock MainUI unless requested
if [ ! -f /tmp/portal_boot_stock ]; then
  sync
  poweroff
  while true; do
    sleep 1
  done
fi
