#!/usr/bin/env bash
set -euo pipefail

echo "[PortalOS] Installing Docker & mtools for TG5050 cross-compilation and FAT32 image creation..."
sudo apt-get update
sudo apt-get install -y --no-install-recommends docker.io mtools dosfstools parted
sudo usermod -aG docker "${USER}" || true
echo "[PortalOS] Done! Note: you may need to log out/in (or run 'newgrp docker') before running ./scripts/build-sd-image.sh."
