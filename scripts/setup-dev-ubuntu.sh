#!/usr/bin/env bash
set -euo pipefail

# Only installs what portal-xmb actually links against.
# NOTE: libmpv-dev / libcurl-dev / libzip-dev are intentionally NOT required:
#  - videos are played via the external `mpv` binary
#  - theme downloads use the external `curl` / `unzip` binaries
# (libmpv-dev also conflicts with PPA-provided libva packages on some systems.)

echo "[PortalOS] Installing minimal Ubuntu dev dependencies for the 1280x720 desktop preview..."
sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  build-essential \
  cmake \
  ninja-build \
  pkgconf \
  libsdl2-dev \
  libsdl2-ttf-dev \
  libsdl2-image-dev \
  libsdl2-mixer-dev \
  libgles-dev \
  libegl-dev \
  fonts-dejavu-core

# Optional runtime tools (failure here does not block the build).
echo "[PortalOS] Installing optional runtime tools (mpv for video playback, unzip for themes)..."
sudo apt-get install -y --no-install-recommends mpv unzip || \
  echo "[PortalOS] Warning: optional mpv/unzip could not be installed — video playback in the preview will be unavailable."

echo "[PortalOS] Done. Run ./scripts/build-pc.sh to build & launch PortalOS."
