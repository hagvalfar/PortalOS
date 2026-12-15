#!/bin/sh
# Start the daemon in the background, detached, and return at once.
PIDFILE=/tmp/hello-service.pid
if [ -f "${PIDFILE}" ] && kill -0 "$(cat "${PIDFILE}")" 2>/dev/null; then
  exit 0  # already running
fi
setsid sh ./bin/heartbeat.sh </dev/null >>"${PORTAL_LOG_FILE}" 2>&1 &
echo $! > "${PIDFILE}"
