#!/bin/sh
# PortalOS USB file transfer (MTP) for the Trimui Smart Pro S (TG5050).
#
#   usb_mtp.sh start    expose /mnt/SDCARD to a PC/laptop over MTP
#   usb_mtp.sh stop     disconnect and release the USB port
#   usb_mtp.sh status   prints "active" or "inactive"
#
# MTP (unlike USB mass storage) shares files, not the block device, so the
# SD card stays mounted and PortalOS keeps running from it while connected.
# The responder is uMTP-Responder (umtprd, GPLv3), shipped as a separate
# binary in PortalOS/bin. It runs from /tmp so it never keeps the card busy.
set -u

SDCARD="/mnt/SDCARD"
# The stock firmware mounts the card elsewhere and links /mnt/SDCARD to it.
SD_MNT="$(readlink -f "${SDCARD}" 2>/dev/null || echo "${SDCARD}")"
PORTAL_DIR="${SDCARD}/PortalOS"
UMTPRD_SRC="${PORTAL_DIR}/bin/umtprd"
UMTPRD="/tmp/portal-umtprd"
CONF="/tmp/portal_umtprd.conf"
FLAG="/tmp/portal_mtp_active"
# Step log on the card, so it can be read over MTP or after a hang.
LOG="${PORTAL_DIR}/usb_mtp.log"
CFG="/sys/kernel/config"
G="${CFG}/usb_gadget/g1"
FFS="/dev/ffs-mtp"

log() { echo "$(date +%H:%M:%S) $*" >> "${LOG}"; }

udc_name() { ls /sys/class/udc 2>/dev/null | head -n 1; }

unbind_udc() {
  [ -f "${G}/UDC" ] || return 0
  if [ -n "$(cat "${G}/UDC" 2>/dev/null)" ]; then
    echo "" > "${G}/UDC" 2>/dev/null || true
  fi
}

clear_config_links() {
  for f in "${G}/configs/c.1/"*; do
    [ -L "${f}" ] && rm -f "${f}"
  done
}

battery_path() {
  for p in /sys/class/power_supply/axp2202-battery/capacity \
           /sys/class/power_supply/battery/capacity; do
    [ -r "${p}" ] && { echo "${p}"; return; }
  done
}

write_conf() {
  bat="$(battery_path)"
  {
    echo 'loop_on_disconnect 1'
    echo "storage \"${SD_MNT}\" \"SD Card\" \"rw\""
    echo 'manufacturer "PortalOS"'
    echo 'product "Smart Pro S"'
    echo 'serial "PORTALOS0001"'
    echo 'firmware_version "PortalOS"'
    echo 'mtp_extensions "microsoft.com: 1.0; android.com: 1.0;"'
    echo 'interface "MTP"'
    echo 'usb_vendor_id 0x1D6B'
    echo 'usb_product_id 0x0100'
    echo 'usb_class 0x6'
    echo 'usb_subclass 0x1'
    echo 'usb_protocol 0x1'
    echo 'usb_dev_version 0x3008'
    echo 'usb_functionfs_mode 0x1'
    echo "usb_dev_path \"${FFS}/ep0\""
    echo "usb_epin_path \"${FFS}/ep1\""
    echo "usb_epout_path \"${FFS}/ep2\""
    echo "usb_epint_path \"${FFS}/ep3\""
    echo 'usb_max_packet_size 0x200'
    echo 'sync_when_close 0x1'
    echo 'perceived_device_type 0x2'
    [ -n "${bat}" ] && echo "battery_capacity \"${bat}\""
  } > "${CONF}"
}

do_stop() {
  log "stopping"
  unbind_udc
  killall umtprd portal-umtprd 2>/dev/null || true
  sleep 1
  killall -9 umtprd portal-umtprd 2>/dev/null || true
  clear_config_links
  umount "${FFS}" 2>/dev/null || true
  rm -f "${FLAG}"
  sync
  log "stopped"
}

do_start() {
  : > "${LOG}"
  if [ ! -f "${UMTPRD_SRC}" ]; then
    log "missing ${UMTPRD_SRC}"
    echo "missing-binary"
    exit 2
  fi
  if [ -z "$(udc_name)" ]; then
    log "no USB device controller in /sys/class/udc"
    echo "no-udc"
    exit 3
  fi

  log "start requested"
  do_stop
  cd /tmp || exit 1
  cp "${UMTPRD_SRC}" "${UMTPRD}" && chmod +x "${UMTPRD}"
  write_conf

  log "configuring gadget"
  mount -t configfs none "${CFG}" 2>/dev/null || true
  mkdir -p "${G}/strings/0x409" "${G}/configs/c.1/strings/0x409" "${G}/functions/ffs.mtp"
  echo 0x1D6B > "${G}/idVendor"
  echo 0x0100 > "${G}/idProduct"
  echo 0x0200 > "${G}/bcdUSB" 2>/dev/null || true
  echo PortalOS > "${G}/strings/0x409/manufacturer"
  echo "Smart Pro S" > "${G}/strings/0x409/product"
  echo PORTALOS0001 > "${G}/strings/0x409/serialnumber"
  echo MTP > "${G}/configs/c.1/strings/0x409/configuration" 2>/dev/null || true
  echo 0xc0 > "${G}/configs/c.1/bmAttributes" 2>/dev/null || true
  echo 500 > "${G}/configs/c.1/MaxPower" 2>/dev/null || true

  # Microsoft OS descriptors, so Windows binds its MTP driver without an .inf.
  if [ -d "${G}/os_desc" ]; then
    echo 1 > "${G}/os_desc/use" 2>/dev/null || true
    echo 0x1 > "${G}/os_desc/b_vendor_code" 2>/dev/null || true
    echo MSFT100 > "${G}/os_desc/qw_sign" 2>/dev/null || true
    if [ -d "${G}/functions/ffs.mtp/os_desc/interface.MTP" ]; then
      echo MTP > "${G}/functions/ffs.mtp/os_desc/interface.MTP/compatible_id" 2>/dev/null || true
    fi
    [ -e "${G}/os_desc/c.1" ] || ln -s "${G}/configs/c.1" "${G}/os_desc/c.1" 2>/dev/null || true
  fi

  ln -s "${G}/functions/ffs.mtp" "${G}/configs/c.1/ffs.mtp" 2>/dev/null || true

  log "mounting functionfs"
  mkdir -p "${FFS}"
  mountpoint -q "${FFS}" || mount -t functionfs mtp "${FFS}" || {
    log "mounting functionfs failed"
    do_stop
    echo "ffs-failed"
    exit 4
  }

  log "starting umtprd"
  # In a subshell: close the files inherited from portal-xmb (SD card files,
  # display, audio) so umtprd does not keep them open, then start it.
  (
    cd /tmp || exit 1
    for fd in /proc/self/fd/*; do
      n="${fd##*/}"
      case "${n}" in ''|*[!0-9]*) continue ;; esac
      [ "${n}" -gt 2 ] && eval "exec ${n}>&-" 2>/dev/null
    done
    LD_LIBRARY_PATH="/lib:/usr/lib" exec "${UMTPRD}" -conf "${CONF}" </dev/null >/tmp/portal_umtprd.log 2>&1
  ) &

  # umtprd writes the USB descriptors to ep0; the UDC can only be bound after.
  i=0
  while [ ! -e "${FFS}/ep1" ] && [ "${i}" -lt 30 ]; do
    sleep 0.1
    i=$((i + 1))
  done
  if [ ! -e "${FFS}/ep1" ]; then
    log "umtprd did not open the endpoints"
    do_stop
    echo "daemon-failed"
    exit 5
  fi

  log "binding UDC $(udc_name)"
  if ! echo "$(udc_name)" > "${G}/UDC" 2>> "${LOG}"; then
    log "binding UDC failed"
    do_stop
    echo "udc-failed"
    exit 6
  fi
  touch "${FLAG}"
  log "started on $(udc_name)"
  echo "active"
}

case "${1:-status}" in
  start) do_start ;;
  stop) do_stop; echo "inactive" ;;
  status) if [ -f "${FLAG}" ]; then echo "active"; else echo "inactive"; fi ;;
  *) echo "usage: $0 start|stop|status"; exit 1 ;;
esac
