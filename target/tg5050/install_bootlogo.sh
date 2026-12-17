#!/bin/sh
# Replaces the logo the bootloader shows right after power-on.
#
#   install_bootlogo.sh install [file.bmp]   default: PortalOS/assets/boot/bootlogo.bmp
#   install_bootlogo.sh restore              put the stock Trimui logo back
#   install_bootlogo.sh status               prints "portalos", "stock" or "unknown"
#
# The logo is bootlogo.bmp on the first internal partition (/dev/mmcblk0p1,
# FAT). Its name depends on the firmware: "boot-resource" on the TG5050,
# "bootloader" on the TG3040 Brick (probe of 2026-12-17: bootlogo.bmp 396x66,
# magic.bin, bat/). Checked on a TG5050: the partition also holds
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
PART_DEV=""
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

# Little-endian unsigned integer from a file: uint_at FILE OFFSET BYTES.
# The Brick firmware has no od (and maybe no awk), so the bytes come from
# "cmp -l" against /dev/zero: it prints "<position> <octal value>" for every
# non-zero byte, and zero bytes add nothing.
uint_at() {
  dd if="$1" bs=1 skip="$2" count="$3" 2>/dev/null | cmp -l - /dev/zero 2>/dev/null | {
    v=0
    while read -r pos val _; do
      case "${pos}" in *[!0-9]*|'') continue ;; esac
      v=$(( v + (0${val}) * (1 << (8 * (pos - 1))) ))
    done
    echo "${v}"
  }
}

# Same content? cmp where it exists, a checksum otherwise.
same_file() {
  if command -v cmp >/dev/null 2>&1; then cmp -s "$1" "$2"; return; fi
  for sum in sha256sum md5sum; do
    command -v "${sum}" >/dev/null 2>&1 || continue
    a="$("${sum}" < "$1" 2>/dev/null)" && b="$("${sum}" < "$2" 2>/dev/null)" && [ -n "${a}" ] && [ "${a}" = "${b}" ]
    return
  done
  return 1
}

# Accepts what the stock logos use: Windows BMP, 40-byte header, 24 bpp
# (TG5050, TG3040) or 32 bpp (TG5040 stock logo), uncompressed, bottom-up,
# at most 1280x768 (TG3040 panel: 1024x768).
check_bmp() {
  f="$1"
  [ -f "${f}" ] || fail "file not found: ${f}"
  [ "$(dd if="${f}" bs=2 count=1 2>/dev/null)" = "BM" ] || fail "not a BMP file: ${f}"
  size="$(wc -c < "${f}")"
  hdr="$(uint_at "${f}" 14 4)"; w="$(uint_at "${f}" 18 4)"; h="$(uint_at "${f}" 22 4)"
  bpp="$(uint_at "${f}" 28 2)"; comp="$(uint_at "${f}" 30 4)"; off="$(uint_at "${f}" 10 4)"
  [ "${hdr}" = "40" ] || fail "unsupported BMP header (${hdr} bytes, need 40)"
  { [ "${bpp}" = "24" ] || [ "${bpp}" = "32" ]; } || fail "need a 24- or 32-bit BMP (file has ${bpp} bpp)"
  [ "${comp}" = "0" ] || fail "BMP must be uncompressed"
  { [ "${w}" -ge 1 ] && [ "${w}" -le 1280 ]; } || fail "width ${w} out of range (1..1280)"
  { [ "${h}" -ge 1 ] && [ "${h}" -le 768 ]; } || fail "height ${h} out of range (1..768, bottom-up)"
  row=$(( (w * bpp / 8 + 3) / 4 * 4 ))
  [ "${size}" -ge $(( off + row * h )) ] || fail "BMP is truncated (${size} bytes)"
}

# The partition the bootloader reads its logo from: by name first, then
# mmcblk0p1 if its name is one of the known ones.
find_partition() {
  for n in boot-resource bootloader; do
    if [ -e "/dev/by-name/${n}" ]; then
      PART_DEV="$(readlink -f "/dev/by-name/${n}" 2>/dev/null || echo "/dev/by-name/${n}")"
      return 0
    fi
  done
  name="$(grep '^PARTNAME=' /sys/class/block/mmcblk0p1/uevent 2>/dev/null | cut -d= -f2)"
  case "${name}" in
    boot-resource|bootloader) PART_DEV="/dev/mmcblk0p1" ;;
    *) fail "no boot-resource/bootloader partition (mmcblk0p1 is '${name}'); nothing changed" ;;
  esac
}

mount_partition() {
  find_partition
  [ -b "${PART_DEV}" ] || fail "${PART_DEV} missing"
  grep -q "^${PART_DEV} " /proc/mounts && fail "${PART_DEV} is already mounted; nothing changed"
  mkdir -p "${MNT}"
  mount -t vfat -o "$1" "${PART_DEV}" "${MNT}" || fail "could not mount ${PART_DEV} (vfat, $1)"
  MOUNTED=1
  [ -f "${MNT}/bootlogo.bmp" ] || fail "no bootlogo.bmp on ${PART_DEV}; unexpected layout, nothing changed"
  [ "$1" = "ro" ] || log "using ${PART_DEV} ($(ls "${MNT}" 2>/dev/null | tr '\n' ' '))"
}

backup_stock() {
  [ -f "${BACKUP}" ] && return 0
  mkdir -p "${PORTAL_DIR}/backup"
  { cp "${MNT}/bootlogo.bmp" "${BACKUP}" && same_file "${MNT}/bootlogo.bmp" "${BACKUP}"; } ||
    fail "could not back up the stock logo; nothing changed"
  sync
  log "stock logo backed up to ${BACKUP}"
}

# Free space the bootloader can actually use, in KiB. On the TG5040 the FAT
# file system claims 8 MB but mmcblk0p1 has only 4 MB (8192 sectors): data
# written to clusters past the partition end is lost and reads back as I/O
# errors (2026-12-17: a 3.6 MB logo came out 70% garbage). Linux allocates
# FAT12/16 clusters first-fit from the start, so the safe amount is the free
# space minus the part of the file system that lies past the partition end.
usable_free() {
  set -- $(df -k "${MNT}" 2>/dev/null | { read -r _; read -r _ total _ avail _; echo "${total} ${avail}"; })
  total="${1:-}"; avail="${2:-}"
  case "${total}${avail}" in ''|*[!0-9]*) echo ""; return ;; esac
  sectors="$(cat "/sys/class/block/$(basename "$(readlink -f "${PART_DEV}" 2>/dev/null || echo "${PART_DEV}")")/size" 2>/dev/null)"
  case "${sectors}" in ''|*[!0-9]*) echo ""; return ;; esac
  part=$(( sectors / 2 ))
  if [ "${total}" -gt "${part}" ]; then
    log "file system (${total} KiB) is larger than ${PART_DEV} (${part} KiB); only the first ${part} KiB are usable" >&2
    avail=$(( avail - (total - part) ))
  fi
  echo "${avail}"
}

# Reads the logo back from the partition itself, not from the page cache.
verify_on_disk() {
  sync
  umount "${MNT}" 2>/dev/null || fail "could not unmount ${PART_DEV} to verify"
  MOUNTED=0
  mount -t vfat -o ro "${PART_DEV}" "${MNT}" || fail "could not remount ${PART_DEV} to verify"
  MOUNTED=1
  same_file "$1" "${MNT}/bootlogo.bmp"
}

write_logo() {
  src="$1"
  if same_file "${src}" "${MNT}/bootlogo.bmp"; then
    log "${src} is already the boot logo; nothing to do"
    return 0
  fi
  rm -f "${MNT}/bootlogo.new"
  sync
  need=$(( $(wc -c < "${src}") / 1024 + 64 ))
  # ls, not wc: a damaged logo makes wc fail half-way.
  old="$(ls -ln "${MNT}/bootlogo.bmp" 2>/dev/null | { read -r _ _ _ _ n _; echo "${n}"; })"
  case "${old}" in ''|*[!0-9]*) old=0 ;; esac
  old=$(( old / 1024 ))
  free="$(usable_free)"
  case "${free}" in ''|*[!0-9-]*) free="${need}"; log "free space unknown, trying anyway" ;; esac
  if [ "${free}" -ge "${need}" ]; then
    # Room for both: write next to the old logo, verify, rename over it.
    cp "${src}" "${MNT}/bootlogo.new" || { rm -f "${MNT}/bootlogo.new"; fail "copy failed; nothing changed"; }
    sync
    if ! same_file "${src}" "${MNT}/bootlogo.new"; then
      rm -f "${MNT}/bootlogo.new"
      fail "verification failed; nothing changed"
    fi
    mv -f "${MNT}/bootlogo.new" "${MNT}/bootlogo.bmp" || fail "rename failed; old logo kept"
  elif [ $(( free + old )) -ge "${need}" ]; then
    # Small partition: no room for two logos. Keep a copy of the current logo
    # on the SD card, replace it in place and put the copy back on failure.
    keep="${PORTAL_DIR}/backup/bootlogo.previous.bmp"
    mkdir -p "${PORTAL_DIR}/backup"
    rm -f "${keep}"
    if cat "${MNT}/bootlogo.bmp" > /dev/null 2>&1; then
      { cp "${MNT}/bootlogo.bmp" "${keep}" && same_file "${MNT}/bootlogo.bmp" "${keep}"; } ||
        fail "could not save the current logo to ${keep}; nothing changed"
      log "no room for two logos (${free} KiB usable); replacing in place, previous logo saved to ${keep}"
    else
      keep=""
      log "the current logo cannot be read (damaged); replacing it"
    fi
    rm -f "${MNT}/bootlogo.bmp"
    sync
    if ! { cp "${src}" "${MNT}/bootlogo.bmp" && sync && same_file "${src}" "${MNT}/bootlogo.bmp"; }; then
      rm -f "${MNT}/bootlogo.bmp"
      sync
      if [ -n "${keep}" ] && cp "${keep}" "${MNT}/bootlogo.bmp" && sync && same_file "${keep}" "${MNT}/bootlogo.bmp"; then
        fail "writing the new logo failed; previous logo put back"
      fi
      fail "writing the new logo failed; run restore to put the stock logo back"
    fi
  else
    fail "not enough space on ${PART_DEV} (${free} KiB usable + ${old} KiB old logo, ${need} KiB needed)"
  fi
  verify_on_disk "${src}" || fail "logo reads back wrong from ${PART_DEV}; run restore to put the stock logo back"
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
    if same_file "${MNT}/bootlogo.bmp" "${PORTAL_DIR}/assets/boot/bootlogo-tg5050.bmp" || same_file "${MNT}/bootlogo.bmp" "${PORTAL_DIR}/assets/boot/bootlogo.bmp"; then echo portalos
    elif [ -f "${BACKUP}" ] && same_file "${MNT}/bootlogo.bmp" "${BACKUP}"; then echo stock
    else
      echo unknown
      echo "$(date '+%Y-%m-%d %H:%M:%S') status unknown: bootlogo.bmp $(ls -ln "${MNT}/bootlogo.bmp" 2>/dev/null | { read -r _ _ _ _ n _; echo "${n}"; }) bytes, readable: $(cat "${MNT}/bootlogo.bmp" >/dev/null 2>&1 && echo yes || echo no), cmp $(command -v cmp || echo missing)" >> "${LOG}"
    fi
    ;;
  *)
    echo "usage: $0 install [file.bmp] | restore | status"
    exit 2
    ;;
esac
exit 0
