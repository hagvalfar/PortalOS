#!/bin/sh
# Official TG5040 (Trimui Smart Pro) SD card boot hook.
set -u

# Run from RAM so this shell does not keep the SD card busy (see runportal.sh).
if [ "$0" != "/tmp/portal_tg5040.sh" ] && cp "$0" /tmp/portal_tg5040.sh 2>/dev/null; then
  cd /tmp || exit 1
  exec sh /tmp/portal_tg5040.sh "$@"
fi
cd /tmp || exit 1

SDCARD="/mnt/SDCARD"
export LD_LIBRARY_PATH="/usr/trimui/lib:${LD_LIBRARY_PATH:-}"
export PATH="/usr/trimui/bin:${PATH}"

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
