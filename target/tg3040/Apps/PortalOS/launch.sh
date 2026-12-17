#!/bin/sh
# Entry in the stock Apps menu (and in JukaHub's Apps screen, which reads the
# same folders). From the stock menu it starts PortalOS. Inside PortalOS
# (portal-powerd runs only there), e.g. picked in JukaHub, it must not start a
# second PortalOS: it closes JukaHub instead, and runportal.sh shows the XMB.
if pidof portal-powerd >/dev/null 2>&1; then
  echo "$(date '+%Y-%m-%d %H:%M:%S') Apps/PortalOS: PortalOS runs, closing JukaHub" \
    >>/mnt/SDCARD/PortalOS/logs/jukahub-bridge.log 2>/dev/null
  pids="$(pidof JukaHub 2>/dev/null)"
  [ -n "${pids}" ] && kill -TERM ${pids} 2>/dev/null
  exit 0
fi
exec sh /mnt/SDCARD/PortalOS/runportal.sh
