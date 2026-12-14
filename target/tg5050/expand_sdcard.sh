#!/bin/sh
# Automatically expands the SD card FAT32 partition to fill the full card on first boot.
# Runs safely from /tmp so /mnt/SDCARD can be unmounted during offline FAT32 resize.
set -u

SDCARD="${PORTAL_SDCARD:-/mnt/SDCARD}"
MARKER="${SDCARD}/PortalOS/.sd_expanded"
LOG="/tmp/portal_sd_expand.log"

if [ -f "${MARKER}" ]; then
  exit 0
fi

# Re-exec from /tmp so we don't hold open files on /mnt/SDCARD while unmounting
if [ "${PORTAL_EXPAND_IN_TMP:-0}" != "1" ]; then
  cp "$0" /tmp/portal_expand_sdcard.sh
  chmod +x /tmp/portal_expand_sdcard.sh
  PORTAL_EXPAND_IN_TMP=1 exec sh /tmp/portal_expand_sdcard.sh
fi

exec > "${LOG}" 2>&1
echo "[PortalOS] Checking SD card partition size..."

set_progress() {
  printf '%s|%s\n' "$1" "$2" > /tmp/portal_sd_progress
}

set_progress 10 "Checking SD card partition..."

PART_DEV="$(awk -v mp="${SDCARD}" '$2 == mp {print $1; exit}' /proc/mounts)"
if [ -z "${PART_DEV}" ] || [ ! -b "${PART_DEV}" ]; then
  echo "Could not resolve block device for ${SDCARD}"
  touch /tmp/portal_sd_done
  exit 0
fi

PART_NAME="$(basename "${PART_DEV}")"
case "${PART_NAME}" in
  *p[0-9]*)
    DISK_NAME="${PART_NAME%p*}"
    PART_NUM="${PART_NAME##*p}"
    ;;
  *)
    DISK_NAME="$(printf '%s' "${PART_NAME}" | sed 's/[0-9]*$//')"
    PART_NUM="$(printf '%s' "${PART_NAME}" | sed 's/^[^0-9]*//')"
    ;;
esac

SYS_DISK="/sys/block/${DISK_NAME}"
SYS_PART="/sys/block/${DISK_NAME}/${PART_NAME}"
if [ ! -r "${SYS_DISK}/size" ] || [ ! -r "${SYS_PART}/size" ]; then
  echo "Missing sysfs size nodes for ${PART_DEV}"
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
  touch /tmp/portal_sd_done
  exit 0
fi

DISK_SECTORS="$(cat "${SYS_DISK}/size")"
PART_SECTORS="$(cat "${SYS_PART}/size")"
# Skip if partition already uses >= 95% of the SD card
THRESHOLD=$(( (DISK_SECTORS * 95) / 100 ))
if [ "${PART_SECTORS}" -ge "${THRESHOLD}" ]; then
  echo "SD card already expanded (${PART_SECTORS} / ${DISK_SECTORS} sectors)."
  set_progress 100 "SD card already at full size"
  touch "${MARKER}"
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
  touch /tmp/portal_sd_done
  exit 0
fi

FATRESIZE_BIN=""
if [ -x /tmp/fatresize ]; then
  FATRESIZE_BIN="/tmp/fatresize"
elif [ -f "${SDCARD}/PortalOS/bin/fatresize" ]; then
  cp "${SDCARD}/PortalOS/bin/fatresize" /tmp/fatresize
  chmod +x /tmp/fatresize
  FATRESIZE_BIN="/tmp/fatresize"
elif command -v fatresize >/dev/null 2>&1; then
  FATRESIZE_BIN="$(command -v fatresize)"
fi

if [ -z "${FATRESIZE_BIN}" ]; then
  echo "fatresize not available on this firmware; skipping automatic FAT32 resize."
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
  touch /tmp/portal_sd_done
  exit 0
fi

DISK_DEV="/dev/${DISK_NAME}"
cd /tmp || exit 0
sync
set_progress 15 "Unmounting SD card..."

if ! umount "${SDCARD}"; then
  echo "Could not unmount ${SDCARD} cleanly; skipping resize."
  echo "SD resize skipped (card busy)" > /tmp/portal_sd_expand_result
  set_progress 100 "SD resize skipped (card busy)"
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
  touch /tmp/portal_sd_done
  exit 0
fi

set_progress 20 "Resizing FAT32 partition..."

if command -v parted >/dev/null 2>&1; then
  parted -s "${DISK_DEV}" resizepart "${PART_NUM}" 100% || true
elif command -v sfdisk >/dev/null 2>&1; then
  echo ", +" | sfdisk --no-reread -N "${PART_NUM}" "${DISK_DEV}" || true
fi

partprobe "${DISK_DEV}" 2>/dev/null || blockdev --rereadpt "${DISK_DEV}" 2>/dev/null || true
sleep 1

run_fatresize() {
  if command -v timeout >/dev/null 2>&1; then
    timeout 240 "${FATRESIZE_BIN}" -f -p -v -s max "${PART_DEV}" </dev/null 2>&1
  else
    "${FATRESIZE_BIN}" -f -p -v -s max "${PART_DEV}" </dev/null 2>&1
  fi
}

run_fatresize | tr '\r' '\n' | while IFS= read -r line; do
  printf '%s\n' "${line}"
  case "${line}" in
    *%*)
      pct_raw="$(printf '%s' "${line}" | sed 's/.*[^0-9]\([0-9][0-9]*\)%.*/\1/' 2>/dev/null || true)"
      case "${pct_raw}" in
        ''|*[!0-9]*) ;;
        *)
          if [ "${pct_raw}" -ge 0 ] && [ "${pct_raw}" -le 100 ]; then
            mapped=$(( 20 + (pct_raw * 70) / 100 ))
            set_progress "${mapped}" "Resizing FAT32 (${pct_raw}%)..."
          fi
          ;;
      esac
      ;;
  esac
done

set_progress 92 "Remounting SD card..."
blockdev --rereadpt "${DISK_DEV}" 2>/dev/null || true
sleep 1
mount -t vfat -o rw,utf8 "${PART_DEV}" "${SDCARD}" || mount "${PART_DEV}" "${SDCARD}" || true

if mountpoint -q "${SDCARD}" 2>/dev/null || grep -q " ${SDCARD} " /proc/mounts 2>/dev/null; then
  touch "${MARKER}"
  FREE_SIZE="$(df -h "${SDCARD}" 2>/dev/null | awk 'NR==2 {print $2}')"
  echo "[PortalOS] SD card expansion complete (${FREE_SIZE:-unknown})."
  echo "SD card expanded (${FREE_SIZE:-100%})" > /tmp/portal_sd_expand_result
  set_progress 100 "SD card expanded (${FREE_SIZE:-100%})"
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
fi
touch /tmp/portal_sd_done
