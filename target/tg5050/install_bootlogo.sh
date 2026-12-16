#!/bin/sh
# Replaces the logo the bootloader shows right after power-on.
#
#   install_bootlogo.sh install [file.bmp]   default: PortalOS/assets/boot/bootlogo.bmp
#   install_bootlogo.sh restore              put the stock Trimui logo back
#   install_bootlogo.sh status               prints "portalos", "stock" or "unknown"
#
# The logo is bootlogo.bmp on the internal boot-resource partition
# (/dev/mmcblk0p1, FAT). Checked on a TG5050: the partition also holds
# bootlogo-go.bmp, fastbootlogo.bmp, fonts, magic.bin and bat/, about 119 MB
# free; the stock logo is a 396x66 24-bit BMP. Only bootlogo.bmp is touched.
# Before the first change the stock logo is copied to
# PortalOS/backup/bootlogo.stock.bmp on the SD card. The new file is written
# next to the old one, verified and then renamed over it. If anything is off,
# nothing is changed. A logo the bootloader cannot show leaves the screen black
# for a moment; the device still boots.
set -u

SDCARD="${PORTAL_SDCARD:-/mnt/SDCARD}"
PORTAL_DIR="${SDCARD}/PortalOS"
BACKUP="${PORTAL_DIR}/backup/bootlogo.stock.bmp"
LOG="${PORTAL_DIR}/bootlogo.log"
PART_DEV="/dev/mmcblk0p1"
MNT="/tmp/portal_bootres"
MOUNTED=0

log() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "${LOG}"; echo "$*"; }

cleanup() {
  if [ "${MOUNTED}" = "1" ]; then
    sync
    umount "${MNT}" 2>/dev/null || umount -l "${MNT}" 2>/dev/null
  fi
  rmdir "${MNT}" 2>/dev/null
}
trap cleanup EXIT

fail() { log "error: $*"; exit 1; }

# Little-endian unsigned integer from a file: uint_at FILE OFFSET BYTES
uint_at() {
  od -A n -t u1 -j "$2" -N "$3" "$1" 2>/dev/null |
    awk '{ for (i = 1; i <= NF; i++) b[n++] = $i } END { v = 0; m = 1; for (i = 0; i < n; i++) { v += b[i] * m; m *= 256 } print v }'
}

# Accepts what the stock logo uses: Windows BMP, 40-byte header,
# 24 bpp, uncompressed, bottom-up, at most 1280x720.
check_bmp() {
  f="$1"
  [ -f "${f}" ] || fail "file not found: ${f}"
  [ "$(dd if="${f}" bs=2 count=1 2>/dev/null)" = "BM" ] || fail "not a BMP file: ${f}"
  size="$(wc -c < "${f}")"
  hdr="$(uint_at "${f}" 14 4)"; w="$(uint_at "${f}" 18 4)"; h="$(uint_at "${f}" 22 4)"
  bpp="$(uint_at "${f}" 28 2)"; comp="$(uint_at "${f}" 30 4)"; off="$(uint_at "${f}" 10 4)"
  [ "${hdr}" = "40" ] || fail "unsupported BMP header (${hdr} bytes, need 40)"
  [ "${bpp}" = "24" ] || fail "need a 24-bit BMP (file has ${bpp} bpp)"
  [ "${comp}" = "0" ] || fail "BMP must be uncompressed"
  { [ "${w}" -ge 1 ] && [ "${w}" -le 1280 ]; } || fail "width ${w} out of range (1..1280)"
  { [ "${h}" -ge 1 ] && [ "${h}" -le 720 ]; } || fail "height ${h} out of range (1..720, bottom-up)"
  row=$(( (w * 3 + 3) / 4 * 4 ))
  [ "${size}" -ge $(( off + row * h )) ] || fail "BMP is truncated (${size} bytes)"
}

mount_partition() {
  # Make sure this really is the boot-resource partition.
  name="$(grep '^PARTNAME=' /sys/class/block/mmcblk0p1/uevent 2>/dev/null | cut -d= -f2)"
  [ "${name}" = "boot-resource" ] || fail "${PART_DEV} is '${name}', not boot-resource; nothing changed"
  [ -b "${PART_DEV}" ] || fail "${PART_DEV} missing"
  grep -q "^${PART_DEV} " /proc/mounts && fail "${PART_DEV} is already mounted; nothing changed"
  mkdir -p "${MNT}"
  mount -t vfat -o "$1" "${PART_DEV}" "${MNT}" || fail "could not mount ${PART_DEV} (vfat, $1)"
  MOUNTED=1
  [ -f "${MNT}/bootlogo.bmp" ] || fail "no bootlogo.bmp on ${PART_DEV}; unexpected layout, nothing changed"
}

backup_stock() {
  [ -f "${BACKUP}" ] && return 0
  mkdir -p "${PORTAL_DIR}/backup"
  { cp "${MNT}/bootlogo.bmp" "${BACKUP}" && cmp -s "${MNT}/bootlogo.bmp" "${BACKUP}"; } ||
    fail "could not back up the stock logo; nothing changed"
  sync
  log "stock logo backed up to ${BACKUP}"
}

write_logo() {
  src="$1"
  need=$(( $(wc -c < "${src}") / 1024 + 64 ))
  free="$(df -k "${MNT}" | awk 'NR == 2 { print $4 }')"
  [ "${free:-0}" -ge "${need}" ] || fail "not enough space on ${PART_DEV} (${free} KiB free, ${need} KiB needed)"
  rm -f "${MNT}/bootlogo.new"
  cp "${src}" "${MNT}/bootlogo.new" || { rm -f "${MNT}/bootlogo.new"; fail "copy failed; nothing changed"; }
  sync
  if ! cmp -s "${src}" "${MNT}/bootlogo.new"; then
    rm -f "${MNT}/bootlogo.new"
    fail "verification failed; nothing changed"
  fi
  mv -f "${MNT}/bootlogo.new" "${MNT}/bootlogo.bmp" || fail "rename failed; old logo kept"
  sync
  cmp -s "${src}" "${MNT}/bootlogo.bmp" || fail "logo differs after rename"
}

case "${1:-}" in
  install)
DEFAULT_LOGO="${PORTAL_DIR}/assets/boot/bootlogo-tg5050.bmp"
[ -f "${DEFAULT_LOGO}" ] || DEFAULT_LOGO="${PORTAL_DIR}/assets/boot/bootlogo.bmp"
    SRC="${2:-${DEFAULT_LOGO}}"
    check_bmp "${SRC}"
    mount_partition rw
    backup_stock
    write_logo "${SRC}"
    log "installed ${SRC} (${w}x${h}) as the boot logo"
    ;;
  restore)
    [ -f "${BACKUP}" ] || fail "no backup of the stock logo at ${BACKUP}"
    check_bmp "${BACKUP}"
    mount_partition rw
    write_logo "${BACKUP}"
    log "stock boot logo restored"
    ;;
  status)
    mount_partition ro
    if cmp -s "${MNT}/bootlogo.bmp" "${PORTAL_DIR}/assets/boot/bootlogo-tg5050.bmp" 2>/dev/null || cmp -s "${MNT}/bootlogo.bmp" "${PORTAL_DIR}/assets/boot/bootlogo.bmp"; then echo portalos
    elif [ -f "${BACKUP}" ] && cmp -s "${MNT}/bootlogo.bmp" "${BACKUP}"; then echo stock
    else echo unknown
    fi
    ;;
  *)
    echo "usage: $0 install [file.bmp] | restore | status"
    exit 2
    ;;
esac
exit 0
