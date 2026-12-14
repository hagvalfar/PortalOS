#!/bin/sh
# PortalOS clock sync for the Trimui Smart Pro S (TG5050).
#
#   time_sync.sh loop   wait for internet, set the clock via NTP, store it in
#                       the RTC; retry until it works, then resync every 6 h
#   time_sync.sh once   one attempt now (Settings > System)
#
# The clock is kept in UTC once it was synced (marker below); PortalOS shows
# local time through the configured time zone. The stock firmware instead
# keeps local time in the clock, so until the first sync PortalOS displays
# the clock unchanged.
set -u

MARKER="/mnt/UDISK/portal_clock_utc"   # clock holds real UTC since first sync
SYNCED="/tmp/portal_time_synced"       # synced during this session
CONF="/tmp/portal_ntp.conf"
LOG="/tmp/portal_time_sync.log"
NTPD="/usr/sbin/ntpd"

cd /tmp || exit 1

log() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "${LOG}"; }

online() {
  ip route 2>/dev/null | grep -q '^default' || return 1
  # DNS must work for the pool names.
  nslookup pool.ntp.org >/dev/null 2>&1
}

sync_once() {
  [ -x "${NTPD}" ] || { log "ntpd missing"; return 1; }
  printf 'server 0.pool.ntp.org iburst\nserver 1.pool.ntp.org iburst\nserver 2.pool.ntp.org iburst\nserver 3.pool.ntp.org iburst\n' > "${CONF}"
  # -q: set the clock once and exit, -g: allow any offset (clock may be far
  # off), -n: stay in the foreground. There is no timeout(1) on the stock
  # firmware, so a watchdog kills ntpd if no server answers.
  "${NTPD}" -n -q -g -c "${CONF}" >> "${LOG}" 2>&1 &
  pid=$!
  ( sleep 45; kill "${pid}" 2>/dev/null ) &
  watchdog=$!
  wait "${pid}"
  rc=$?
  kill "${watchdog}" 2>/dev/null
  if [ "${rc}" -ne 0 ]; then
    log "ntpd failed (rc ${rc})"
    return 1
  fi
  hwclock -w -u 2>/dev/null || log "hwclock -w failed"
  touch "${MARKER}" "${SYNCED}"
  sync
  log "clock set: $(date -u '+%Y-%m-%d %H:%M:%S') UTC"
  return 0
}

case "${1:-loop}" in
  once)
    online && sync_once
    ;;
  loop)
    # One loop per session.
    if [ -f /tmp/portal_time_sync.pid ] && kill -0 "$(cat /tmp/portal_time_sync.pid)" 2>/dev/null; then
      exit 0
    fi
    echo $$ > /tmp/portal_time_sync.pid
    while true; do
      if online && sync_once; then
        sleep 21600
      else
        sleep 60
      fi
    done
    ;;
  *)
    echo "usage: $0 loop|once"
    exit 1
    ;;
esac
