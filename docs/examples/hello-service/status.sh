#!/bin/sh
# Exit 0 while the daemon runs.
kill -0 "$(cat /tmp/hello-service.pid 2>/dev/null)" 2>/dev/null
