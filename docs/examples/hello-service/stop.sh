#!/bin/sh
# setsid made the daemon the leader of its own process group: "-PID" stops
# it together with its children.
PIDFILE=/tmp/hello-service.pid
if [ -f "${PIDFILE}" ]; then
  pid="$(cat "${PIDFILE}")"
  kill -- "-${pid}" 2>/dev/null || kill "${pid}" 2>/dev/null
fi
rm -f "${PIDFILE}"
exit 0
