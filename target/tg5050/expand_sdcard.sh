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

if [ ! -r "${SYS_PART}/start" ]; then
  echo "Missing sysfs start node for ${PART_DEV}"
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
  touch /tmp/portal_sd_done
  exit 0
fi
PART_START="$(cat "${SYS_PART}/start")"

# Do NOT use "fatresize -s max": fatresize takes libparted's max_size (= the
# whole device length) and adds it to the partition start, so the requested
# end lies PART_START sectors past the end of the card. libparted then rejects
# it with "The location ... is outside of the device" and nothing is resized.
# Instead pass an explicit size so the partition ends on the last full MiB.
TARGET_SECTORS=$(( ((DISK_SECTORS - PART_START) / 2048) * 2048 - 1 ))
TARGET_BYTES=$(( TARGET_SECTORS * 512 ))
echo "Disk: ${DISK_SECTORS} sectors, partition ${PART_NUM}: start ${PART_START}, ${PART_SECTORS} sectors"
echo "Target partition end: sector $(( PART_START + TARGET_SECTORS )) (${TARGET_BYTES} bytes)"

DISK_DEV="/dev/${DISK_NAME}"
cd /tmp || exit 0
sync
set_progress 15 "Unmounting SD card..."

# Release the card: these daemons are started from the boot scripts and may
# hold files or a working directory on it. runportal.sh restarts them after
# the resize. The resize UI runs entirely from /tmp.
log_sd_holders() {
  echo "Processes still using ${SDCARD}:"
  for d in /proc/[0-9]*; do
    pid="${d#/proc/}"
    [ "${pid}" = "$$" ] && continue
    hit=""
    case "$(readlink "${d}/cwd" 2>/dev/null)" in "${SDCARD}"*) hit="cwd" ;; esac
    case "$(readlink "${d}/exe" 2>/dev/null)" in "${SDCARD}"*) hit="${hit} exe" ;; esac
    for f in "${d}"/fd/*; do
      case "$(readlink "${f}" 2>/dev/null)" in "${SDCARD}"*) hit="${hit} fd"; break ;; esac
    done
    if grep -q " ${SDCARD}" "${d}/maps" 2>/dev/null; then hit="${hit} map"; fi
    [ -n "${hit}" ] && echo "  pid ${pid} ($(cat "${d}/comm" 2>/dev/null)):${hit}"
  done
}

for name in portal-powerd trimui_inputd udhcpc wpa_supplicant; do
  killall "${name}" 2>/dev/null || true
done
sleep 1
for name in portal-powerd trimui_inputd udhcpc wpa_supplicant; do
  killall -9 "${name}" 2>/dev/null || true
done
grep "^${SDCARD}/" /proc/swaps 2>/dev/null | while read -r sw _; do
  swapoff "${sw}" 2>/dev/null || true
done

UNMOUNTED=0
for attempt in 1 2 3 4 5; do
  sync
  if umount "${SDCARD}" 2>/dev/null; then
    UNMOUNTED=1
    break
  fi
  echo "umount attempt ${attempt} failed"
  [ "${attempt}" = "1" ] && log_sd_holders
  sleep 1
done

if [ "${UNMOUNTED}" != "1" ]; then
  log_sd_holders
  echo "Could not unmount ${SDCARD} cleanly; skipping resize."
  echo "SD resize skipped (card busy)" > /tmp/portal_sd_expand_result
  set_progress 100 "SD resize skipped (card busy)"
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
  touch /tmp/portal_sd_done
  exit 0
fi

set_progress 20 "Resizing FAT32 partition..."

# fatresize grows the partition table entry and the FAT32 file system in one
# step (and commits the table itself). The partition must not be grown
# beforehand with parted/sfdisk: if fatresize then failed, the next run would
# see a full-size partition and wrongly report the card as already expanded.
# No timeout either: killing fatresize while it writes the new FAT (~2x31 MB on
# a 256 GB card) would corrupt the file system.
RC_FILE="/tmp/portal_fatresize_rc"
rm -f "${RC_FILE}"

{
  "${FATRESIZE_BIN}" -f -p -v -n "${PART_NUM}" -s "${TARGET_BYTES}" "${PART_DEV}" </dev/null 2>&1
  echo "PORTAL_FATRESIZE_RC=$?"
} | tr '\r' '\n' | while IFS= read -r line; do
  case "${line}" in
    PORTAL_FATRESIZE_RC=*)
      printf '%s\n' "${line#PORTAL_FATRESIZE_RC=}" > "${RC_FILE}"
      continue
      ;;
  esac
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

FATRESIZE_RC="$(cat "${RC_FILE}" 2>/dev/null || echo 1)"
echo "fatresize exit code: ${FATRESIZE_RC}"

set_progress 92 "Remounting SD card..."
sync
partprobe "${DISK_DEV}" 2>/dev/null || blockdev --rereadpt "${DISK_DEV}" 2>/dev/null || true
sleep 1
mount -t vfat -o rw,utf8 "${PART_DEV}" "${SDCARD}" || mount "${PART_DEV}" "${SDCARD}" || true

if ! { mountpoint -q "${SDCARD}" 2>/dev/null || grep -q " ${SDCARD} " /proc/mounts 2>/dev/null; }; then
  echo "[PortalOS] Could not remount ${SDCARD} after resize."
  echo "SD resize failed (remount)" > /tmp/portal_sd_expand_result
  set_progress 100 "SD resize failed (remount)"
  touch /tmp/portal_sd_done
  exit 0
fi

# Only trust the result if fatresize succeeded AND the mounted file system
# really covers (almost) the whole card.
FS_KB="$(df -k "${SDCARD}" 2>/dev/null | awk 'NR==2 {print $2}')"
case "${FS_KB}" in ''|*[!0-9]*) FS_KB=0 ;; esac
DISK_KB=$(( DISK_SECTORS / 2 ))
MIN_KB=$(( (DISK_KB * 90) / 100 ))
FREE_SIZE="$(df -h "${SDCARD}" 2>/dev/null | awk 'NR==2 {print $2}')"

if [ "${FATRESIZE_RC}" = "0" ] && [ "${FS_KB}" -ge "${MIN_KB}" ]; then
  touch "${MARKER}"
  echo "[PortalOS] SD card expansion complete (${FREE_SIZE:-unknown})."
  echo "SD card expanded (${FREE_SIZE:-100%})" > /tmp/portal_sd_expand_result
  set_progress 100 "SD card expanded (${FREE_SIZE:-100%})"
else
  echo "[PortalOS] SD card expansion FAILED (fatresize rc=${FATRESIZE_RC}, fs ${FS_KB} KiB of ${DISK_KB} KiB)."
  echo "SD resize failed - see PortalOS/sd_expand.log" > /tmp/portal_sd_expand_result
  set_progress 100 "SD resize failed (${FREE_SIZE:-unknown})"
fi
cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
touch /tmp/portal_sd_done
