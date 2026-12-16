#!/bin/sh
# PortalOS udhcpc script (TG5040). busybox udhcpc calls it with
# deconfig|bound|renew|leasefail|nak and the lease in the environment
# ($interface $ip $subnet $mask $router $dns $domain).
#
# The stock firmware's script is unknown or missing, and the device ended up
# with an address but no default route / DNS ("connected but offline"), so
# PortalOS sets address, route and resolv.conf itself. runportal.sh copies it
# to /tmp/portal_udhcpc.sh (FAT has no exec bit).

LOG="${PORTAL_WIFI_LOG:-/mnt/SDCARD/PortalOS/logs/wifi.log}"
RESOLV="/etc/resolv.conf"
FALLBACK_DNS="1.1.1.1 8.8.8.8"

log() { echo "$(date '+%Y-%m-%d %H:%M:%S') [udhcpc] $*" >> "${LOG}" 2>/dev/null; }

iface="${interface:-wlan0}"

set_addr() {
  # Renew with the same address: keep it (flushing would drop the route).
  ip -4 addr show dev "${iface}" 2>/dev/null | grep -q "inet ${ip}/" && return 0
  ip addr flush dev "${iface}" 2>/dev/null
  if [ -n "${subnet}" ] && [ -z "${mask}" ]; then
    ifconfig "${iface}" "${ip}" netmask "${subnet}" up 2>/dev/null && return 0
  fi
  ip addr add "${ip}/${mask:-24}" dev "${iface}" 2>/dev/null || \
    ifconfig "${iface}" "${ip}" ${subnet:+netmask "${subnet}"} up 2>/dev/null
  ip link set "${iface}" up 2>/dev/null
}

set_route() {
  while ip route del default dev "${iface}" 2>/dev/null; do :; done
  for r in ${router}; do
    ip route add default via "${r}" dev "${iface}" 2>/dev/null || \
      route add default gw "${r}" dev "${iface}" 2>/dev/null
    break
  done
}

# Write resolv.conf; if /etc is read-only, put it in /tmp and bind it over
# /etc/resolv.conf (or follow a symlink that already points to /tmp).
set_dns() {
  tmp="/tmp/portal_resolv.conf"
  : > "${tmp}"
  [ -n "${domain}" ] && echo "search ${domain}" >> "${tmp}"
  for d in ${dns} ${FALLBACK_DNS}; do
    grep -q "^nameserver ${d}\$" "${tmp}" || echo "nameserver ${d}" >> "${tmp}"
  done
  if cat "${tmp}" > "${RESOLV}" 2>/dev/null && grep -q '^nameserver' "${RESOLV}" 2>/dev/null; then
    return 0
  fi
  if ! grep -q " ${RESOLV} " /proc/mounts 2>/dev/null; then
    [ -e "${RESOLV}" ] || touch "${RESOLV}" 2>/dev/null
    mount --bind "${tmp}" "${RESOLV}" 2>/dev/null || mount -o bind "${tmp}" "${RESOLV}" 2>/dev/null
  else
    # Already bound to our file: it was rewritten above.
    :
  fi
}

case "$1" in
  deconfig)
    ip addr flush dev "${iface}" 2>/dev/null || ifconfig "${iface}" 0.0.0.0 2>/dev/null
    ip link set "${iface}" up 2>/dev/null
    log "deconfig ${iface}"
    ;;
  bound|renew)
    set_addr
    set_route
    set_dns
    log "$1 ${iface} ip=${ip}/${mask:-${subnet}} router=${router} dns=${dns} | route: $(ip route 2>/dev/null | grep '^default' | head -n 1) | resolv: $(grep '^nameserver' "${RESOLV}" 2>/dev/null | tr '\n' ' ')"
    ;;
  leasefail|nak)
    log "$1 ${iface} (no DHCP answer${message:+: ${message}})"
    ;;
esac
exit 0
