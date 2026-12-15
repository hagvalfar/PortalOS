#!/bin/sh
# Stand-in for a real daemon (FTP server, sync client, ...).
while true; do
  echo "$(date '+%H:%M:%S') hello-service is alive"
  sleep 60
done
