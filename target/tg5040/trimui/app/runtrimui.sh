#!/bin/sh
# Installed to /usr/trimui/bin/runtrimui.sh (original backed up to runtrimui-original.sh)

mounted="$(grep -i SDCARD /proc/mounts 2>/dev/null || true)"
cnt=0
while [ -z "${mounted}" ] && [ "${cnt}" -lt 8 ]; do
  sleep 0.5
  cnt=$((cnt + 1))
  mounted="$(grep -i SDCARD /proc/mounts 2>/dev/null || true)"
done

UPDATER_PATH="/mnt/SDCARD/.tmp_update/updater"
if [ -f "${UPDATER_PATH}" ]; then
  exec sh "${UPDATER_PATH}"
else
  exec /usr/trimui/bin/runtrimui-original.sh
fi
