#!/bin/sh
# Fullscreen apps run here in the foreground; PortalOS comes back when this
# script exits. A real app would start its program, e.g.:
#   exec ./bin/my-app
echo "Hello from ${PORTAL_APP_ID} (PortalOS ${PORTAL_VERSION}, language ${PORTAL_LANG})"
echo "app dir:  ${PORTAL_APP_DIR}"
echo "data dir: ${PORTAL_DATA_DIR}"

# Data that must survive updates belongs in PORTAL_DATA_DIR.
count_file="${PORTAL_DATA_DIR}/launch_count"
count=$(( $(cat "${count_file}" 2>/dev/null || echo 0) + 1 ))
echo "${count}" > "${count_file}"
echo "started ${count} time(s)"
