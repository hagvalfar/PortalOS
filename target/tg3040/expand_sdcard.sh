#!/bin/sh
# Automatically expands the SD card FAT32 partition to fill the full card on first boot.
# Runs safely from /tmp so /mnt/SDCARD can be unmounted during offline FAT32 resize.
set -u

SDCARD="${PORTAL_SDCARD:-/mnt/SDCARD}"
MARKER="${SDCARD}/PortalOS/.sd_expanded"
LOG="/tmp/portal_sd_expand.log"
# Keep the log on internal storage while the card is unmounted, so it
# survives a forced power-off; runportal.sh copies it to the card at boot.
if [ -d /mnt/UDISK ] && touch /mnt/UDISK/portal_sd_expand.log 2>/dev/null; then
  LOG="/mnt/UDISK/portal_sd_expand.log"
fi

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
echo "[PortalOS] SD resize started $(date '+%Y-%m-%d %H:%M:%S')"
echo "[PortalOS] Checking SD card partition size..."

set_progress() {
  printf '%s|%s\n' "$1" "$2" > /tmp/portal_sd_progress
}

set_progress 10 "Checking SD card partition..."

# On the stock firmware /mnt/SDCARD is only a symlink: mdev mounts the card at
# /mnt/sdcard/<mmcblk1p1> and links /mnt/SDCARD to it (/etc/mdev/sdcard_insert).
# /proc/mounts lists the real directory, so resolve the link first.
SD_MNT="$(readlink -f "${SDCARD}" 2>/dev/null || echo "${SDCARD}")"
echo "SD mount point: ${SDCARD} -> ${SD_MNT}"
PART_DEV="$(awk -v mp="${SD_MNT}" '$2 == mp {print $1; exit}' /proc/mounts)"
if [ -z "${PART_DEV}" ] || [ ! -b "${PART_DEV}" ]; then
  echo "Could not resolve block device for ${SD_MNT}"
  grep -i -E "mmcblk|sdcard" /proc/mounts
  set_progress 100 "SD resize skipped (no device)"
  cp "${LOG}" "${SDCARD}/PortalOS/sd_expand.log" 2>/dev/null || true
  touch /tmp/portal_sd_done
  exit 0
fi
echo "SD partition: ${PART_DEV}"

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
# The end must also stay below the card's last sector: libparted's FAT
# resize constraint only allows ends up to sector (length - 2), so on cards
# whose size is a multiple of 1 MiB (practically all) an end on the very last
# sector makes fatresize give up silently with exit code 1.
TARGET_SECTORS=$(( ((DISK_SECTORS - 1 - PART_START) / 2048) * 2048 - 1 ))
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
  echo "Processes still using ${SD_MNT}:"
  for d in /proc/[0-9]*; do
    pid="${d#/proc/}"
    [ "${pid}" = "$$" ] && continue
    hit=""
    case "$(readlink "${d}/cwd" 2>/dev/null)" in "${SD_MNT}"*) hit="cwd" ;; esac
    case "$(readlink "${d}/exe" 2>/dev/null)" in "${SD_MNT}"*) hit="${hit} exe" ;; esac
    for f in "${d}"/fd/*; do
      case "$(readlink "${f}" 2>/dev/null)" in "${SD_MNT}"*) hit="${hit} fd"; break ;; esac
    done
    if grep -q " ${SD_MNT}" "${d}/maps" 2>/dev/null; then hit="${hit} map"; fi
    [ -n "${hit}" ] && echo "  pid ${pid} ($(cat "${d}/comm" 2>/dev/null)):${hit}"
  done
}

for name in portal-powerd trimui_inputd trimui_osdd udhcpc wpa_supplicant ntpd; do
  killall "${name}" 2>/dev/null || true
done
# The clock sync loop is a shell script (comm "sh"); stop it by its pid file.
if [ -f /tmp/portal_time_sync.pid ]; then
  kill "$(cat /tmp/portal_time_sync.pid)" 2>/dev/null || true
  rm -f /tmp/portal_time_sync.pid
fi
sleep 1
for name in portal-powerd trimui_inputd trimui_osdd udhcpc wpa_supplicant ntpd; do
  killall -9 "${name}" 2>/dev/null || true
done

# Last resort when the card stays busy: end whatever still holds it, except
# this script and the shells that started it (they wait for us and run from
# /tmp). Everything that matters is restarted after the resize or reboot.
kill_sd_holders() {
  keep=" $$ "
  p=$$
  while [ -n "${p}" ] && [ "${p}" -gt 1 ]; do
    p="$(sed -n 's/^PPid:[[:space:]]*//p' "/proc/${p}/status" 2>/dev/null)"
    [ -n "${p}" ] || break
    # TG5040: the stock /usr/trimui/bin/runtrimui.sh starts our updater as a
    # child and waits with its working directory on the card. It only waits
    # (our chain runs from /tmp and is reparented to init), so it may go.
    if [ "$(cat "/proc/${p}/comm" 2>/dev/null)" = "runtrimui.sh" ]; then
      case "$(readlink "/proc/${p}/cwd" 2>/dev/null)" in "${SD_MNT}"*) continue ;; esac
    fi
    keep="${keep}${p} "
  done
  for d in /proc/[0-9]*; do
    pid="${d#/proc/}"
    case "${keep}" in *" ${pid} "*) continue ;; esac
    busy=""
    case "$(readlink "${d}/cwd" 2>/dev/null)" in "${SD_MNT}"*) busy=1 ;; esac
    for f in "${d}"/fd/*; do
      case "$(readlink "${f}" 2>/dev/null)" in "${SD_MNT}"*) busy=1; break ;; esac
    done
    if [ -n "${busy}" ]; then
      echo "  stopping pid ${pid} ($(cat "${d}/comm" 2>/dev/null))"
      kill -9 "${pid}" 2>/dev/null || true
    fi
  done
}
grep "^${SD_MNT}/" /proc/swaps 2>/dev/null | while read -r sw _; do
  swapoff "${sw}" 2>/dev/null || true
done

UNMOUNTED=0
for attempt in 1 2 3 4 5; do
  sync
  if umount "${SD_MNT}" 2>/dev/null; then
    UNMOUNTED=1
    break
  fi
  echo "umount attempt ${attempt} failed"
  if [ "${attempt}" = "1" ] || [ "${attempt}" = "3" ]; then
    log_sd_holders
    kill_sd_holders
  fi
  sleep 1
done

if [ "${UNMOUNTED}" != "1" ]; then
  log_sd_holders
  echo "Could not unmount ${SD_MNT} cleanly; skipping resize."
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

echo "$(date +%H:%M:%S) running: ${FATRESIZE_BIN} -f -p -v -n ${PART_NUM} -s ${TARGET_BYTES} ${PART_DEV}"
sync
# Heartbeat: shows in the log how long fatresize ran if the device is cut off.
( while [ ! -f "${RC_FILE}" ]; do sleep 30; echo "$(date +%H:%M:%S) fatresize still running"; sync; done ) &
HEARTBEAT_PID=$!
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
touch "${RC_FILE}"
kill "${HEARTBEAT_PID}" 2>/dev/null || true
echo "$(date +%H:%M:%S) fatresize exit code: ${FATRESIZE_RC}"
sync

set_progress 92 "Remounting SD card..."
sync
# fatresize normally updates the kernel's partition size through libparted.
# Only if it did not, re-read the table: that makes mdev run its card
# remove/insert scripts (umount + rm -rf of the mount directory, then mount),
# which is harmless only while the card is still unmounted, i.e. now.
sleep 2
NEW_PART_SECTORS="$(cat "${SYS_PART}/size" 2>/dev/null || echo 0)"
echo "Partition size after resize: ${NEW_PART_SECTORS} sectors (was ${PART_SECTORS})"
if [ "${FATRESIZE_RC}" = "0" ] && [ "${NEW_PART_SECTORS}" -le "${PART_SECTORS}" ]; then
  echo "Kernel still has the old partition size; re-reading the partition table."
  blockdev --rereadpt "${DISK_DEV}" 2>&1 || partprobe "${DISK_DEV}" 2>&1 || true
  sleep 3
  echo "Partition size now: $(cat "${SYS_PART}/size" 2>/dev/null) sectors"
fi

# Where the card's partition is mounted now, if anywhere: mdev may have
# mounted it again by itself after the partition table changed.
current_mount() { awk -v dev="${PART_DEV}" '$1 == dev {print $2; exit}' /proc/mounts; }

for attempt in 1 2 3 4 5 6 7 8 9 10; do
  [ -n "$(current_mount)" ] && break
  if [ ! -b "${PART_DEV}" ]; then
    # libparted re-creates the partition; mdev may have dropped the node.
    echo "$(date +%H:%M:%S) ${PART_DEV} missing, running mdev -s"
    mdev -s 2>&1 || true
    sleep 1
    continue
  fi
  mkdir -p "${SD_MNT}"
  echo "$(date +%H:%M:%S) mount attempt ${attempt}"
  mount -t vfat -o iocharset=utf8,noatime,async,errors=continue "${PART_DEV}" "${SD_MNT}" 2>&1 \
    || /etc/mdev/do_mount "${PART_DEV}" "${SD_MNT}" -o iocharset=utf8,defaults,noatime,async,errors=continue 2>&1 \
    || mount "${PART_DEV}" "${SD_MNT}" 2>&1 || true
  [ -n "$(current_mount)" ] && break
  sleep 1
done

NOW_MNT="$(current_mount)"
if [ -z "${NOW_MNT}" ]; then
  echo "[PortalOS] Could not remount ${PART_DEV} after resize."
  echo "--- /proc/partitions"; cat /proc/partitions
  echo "--- /dev"; ls -l /dev/mmcblk* 2>&1
  echo "--- mounts"; grep -i -E "mmc|sdcard" /proc/mounts
  echo "--- dmesg"; dmesg 2>/dev/null | tail -n 40
  sync
  # The card is mounted again at boot by the firmware; a reboot is the safe
  # way back instead of leaving PortalOS without its files (black screen).
  set_progress 100 "SD card could not be remounted - restarting..."
  echo "SD resize failed (remount)" > /tmp/portal_sd_expand_result
  sleep 4
  sync
  reboot -f
  exit 0
fi
echo "$(date +%H:%M:%S) card mounted at ${NOW_MNT}"
SD_MNT="${NOW_MNT}"
# Point /mnt/SDCARD at it again if mdev removed or moved the link.
if [ "${SD_MNT}" != "${SDCARD}" ] && [ ! -e "${SDCARD}/PortalOS" ]; then
  [ -L "${SDCARD}" ] && rm -f "${SDCARD}"
  [ -e "${SDCARD}" ] || ln -s "${SD_MNT}" "${SDCARD}"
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
