#!/bin/sh
# muOS Application Launcher for PortalOS (Anbernic RG40XXV / 640x480)
# Place at: /mnt/mmc/MUOS/application/PortalOS/mux_launch.sh

. /opt/muos/script/var/func.sh 2>/dev/null || true

SDCARD="/mnt/mmc"
if [ ! -x "${SDCARD}/PortalOS/runportal.sh" ] && [ -x "/mnt/sdcard/PortalOS/runportal.sh" ]; then
  SDCARD="/mnt/sdcard"
fi

export PORTAL_SDCARD="${SDCARD}"
cd "${SDCARD}/PortalOS" || exit 1
exec "${SDCARD}/PortalOS/runportal.sh"
