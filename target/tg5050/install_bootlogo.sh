#!/bin/sh
set -eu

if [ "$#" -lt 1 ]; then
  echo "Usage: $0 /path/to/bootlogo.bmp"
  exit 1
fi

LOGO_SRC="$1"
if [ ! -f "${LOGO_SRC}" ]; then
  echo "[PortalOS] Error: bootlogo file not found: ${LOGO_SRC}"
  exit 1
fi

# Verify Windows BMP header ("BM") and expected 1280x720 24-bit size (~2,764,854 bytes)
MAGIC="$(dd if="${LOGO_SRC}" bs=2 count=1 2>/dev/null || true)"
if [ "${MAGIC}" != "BM" ]; then
  echo "[PortalOS] Error: ${LOGO_SRC} is not a valid BMP file."
  exit 1
fi

SIZE="$(wc -c < "${LOGO_SRC}")"
if [ "${SIZE}" -lt 2764800 ] || [ "${SIZE}" -gt 2800000 ]; then
  echo "[PortalOS] Error: Unexpected BMP byte size (${SIZE}). Must be 1280x720 24-bit uncompressed BMP."
  exit 1
fi

SDCARD="${PORTAL_SDCARD:-/mnt/SDCARD}"
BACKUP_DIR="${SDCARD}/PortalOS/backup"
mkdir -p "${BACKUP_DIR}"

MOUNT_PT="/tmp/portal_boot_res"
mkdir -p "${MOUNT_PT}"

# TG5050 bootloader partition candidates for bootlogo.bmp
for dev in /dev/mmcblk0p1 /dev/mmcblk0p2 /dev/by-name/boot-resource; do
  if [ -b "${dev}" ]; then
    if mount -o rw "${dev}" "${MOUNT_PT}" 2>/dev/null; then
      if [ -f "${MOUNT_PT}/bootlogo.bmp" ]; then
        if [ ! -f "${BACKUP_DIR}/bootlogo.stock.bmp" ]; then
          cp "${MOUNT_PT}/bootlogo.bmp" "${BACKUP_DIR}/bootlogo.stock.bmp"
          echo "[PortalOS] Backed up stock bootlogo to ${BACKUP_DIR}/bootlogo.stock.bmp"
        fi
        cp "${LOGO_SRC}" "${MOUNT_PT}/bootlogo.bmp"
        sync
        umount "${MOUNT_PT}"
        echo "[PortalOS] Installed PortalOS bootlogo.bmp onto ${dev}."
        exit 0
      fi
      umount "${MOUNT_PT}"
    fi
  fi
done

echo "[PortalOS] Could not auto-locate boot-resource partition with bootlogo.bmp."
echo "[PortalOS] Check 'ls /dev/mmcblk0p*' on device and mount the FAT boot-resource partition manually."
exit 1
