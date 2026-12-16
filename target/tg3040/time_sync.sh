#!/bin/sh
# PortalOS clock sync for the Trimui Smart Pro (TG5040).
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
LOG="/mnt/SDCARD/PortalOS/logs/time_sync.log"
LAST_TIME="/mnt/UDISK/portal_last_time"  # epoch, restored at boot (no working RTC battery needed)
NTPD="/usr/sbin/ntpd"

cd /tmp || exit 1
mkdir -p "$(dirname "${LOG}")" 2>/dev/null

log() { echo "$(date '+%Y-%m-%d %H:%M:%S') $*" >> "${LOG}"; }

online() {
  # A default route is enough: busybox nslookup is not on every firmware,
  # and each sync method fails quickly on its own when DNS is down.
  ip route 2>/dev/null | grep -q '^default'
}

# Runs a command with a watchdog (there is no timeout(1) on the stock firmware).
run_limited() {
  secs="$1"; shift
  "$@" >> "${LOG}" 2>&1 &
  pid=$!
  ( sleep "${secs}"; kill "${pid}" 2>/dev/null ) &
  watchdog=$!
  wait "${pid}"
  rc=$?
  kill "${watchdog}" 2>/dev/null
  return "${rc}"
}

# Fallback: the Date header of a plain-HTTP answer (no TLS, so a clock in
# 1970 does not matter). "Date: Wed, 16 Dec 2026 13:05:00 GMT"
http_date_sync() {
  command -v curl >/dev/null 2>&1 || return 1
  for url in http://www.google.com http://www.msftconnecttest.com/connecttest.txt http://detectportal.firefox.com; do
    d="$(curl -sI --connect-timeout 6 --max-time 10 "${url}" 2>/dev/null | tr -d '\r' | \
         sed -n 's/^[Dd]ate: [A-Za-z]*, *//p' | head -n 1)"
    [ -n "${d}" ] || continue
    # "16 Dec 2026 13:05:00 GMT" -> "2026-12-16 13:05:00"
    set -- ${d}
    case "$2" in
      Jan) m=01 ;; Feb) m=02 ;; Mar) m=03 ;; Apr) m=04 ;; May) m=05 ;; Jun) m=06 ;;
      Jul) m=07 ;; Aug) m=08 ;; Sep) m=09 ;; Oct) m=10 ;; Nov) m=11 ;; Dec) m=12 ;;
      *) continue ;;
    esac
    if date -u -s "$3-${m}-$1 $4" >/dev/null 2>&1; then
      log "clock set from HTTP Date of ${url}"
      return 0
    fi
  done
  return 1
}

sync_once() {
  ok=1
  printf 'server 0.pool.ntp.org iburst\nserver 1.pool.ntp.org iburst\nserver 2.pool.ntp.org iburst\nserver 3.pool.ntp.org iburst\n' > "${CONF}"
  # Full ntpd (-g: any offset), as on the TG5050.
  if [ "${ok}" -ne 0 ] && [ -x "${NTPD}" ] && run_limited 45 "${NTPD}" -n -q -g -c "${CONF}"; then
    ok=0
    log "ntpd ${NTPD} ok"
  fi
  # busybox ntpd (TG5040 stock): no -c/-g, servers via -p.
  if [ "${ok}" -ne 0 ] && busybox ntpd --help 2>&1 | grep -q -- '-p'; then
    if run_limited 30 busybox ntpd -n -q -p 0.pool.ntp.org -p 1.pool.ntp.org -p time.google.com; then
      ok=0
      log "busybox ntpd ok"
    else
      log "busybox ntpd failed"
    fi
  fi
  if [ "${ok}" -ne 0 ] && command -v ntpdate >/dev/null 2>&1 && run_limited 30 ntpdate -u pool.ntp.org; then
    ok=0
    log "ntpdate ok"
  fi
  if [ "${ok}" -ne 0 ] && http_date_sync; then
    ok=0
  fi
  if [ "${ok}" -ne 0 ]; then
    log "clock sync failed (ntpd/busybox ntpd/ntpdate/HTTP)"
    return 1
  fi
  hwclock -w -u 2>/dev/null || log "hwclock -w failed"
  date +%s > "${LAST_TIME}" 2>/dev/null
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
        # Store the time hourly so the next boot starts close to it.
        i=0
        while [ "${i}" -lt 6 ]; do
          sleep 3600
          [ -f "${SYNCED}" ] && date +%s > "${LAST_TIME}" 2>/dev/null
          i=$((i + 1))
        done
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
