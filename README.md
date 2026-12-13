# PortalOS

Lightweight PSP-inspired XMB Linux frontend for the **Trimui Smart Pro S (`TG5050`)**, focused on standalone **PPSSPP** (Vulkan), music, video, photos, Theme Store, App Store (PortMaster), RGB ring & FN-switch control, and GitHub OTA updates.

## Quick Start (Ubuntu PC Preview)
```bash
./scripts/setup-dev-ubuntu.sh
./scripts/build-pc.sh
```

## Flashing & Installing on Trimui Smart Pro S (`TG5050`)
See [docs/TSPS_SETUP.md](docs/TSPS_SETUP.md).

## Creating Themes & App Store Packages
See [docs/THEMES_AND_APPS.md](docs/THEMES_AND_APPS.md).

## Publishing OTA Updates via GitHub
1. Create a GitHub repository (e.g. `https://github.com/<your-user>/PortalOS`).
2. Set `update_repo=<your-user>/PortalOS` in `portal.conf` (or `src/core/config.hpp`).
3. Push this local repository and tag:
   ```bash
   git remote add origin https://github.com/<your-user>/PortalOS.git
   git push -u origin main
   git push origin v0.1.0
   ```
GitHub Actions (`.github/workflows/release.yml`) will automatically build and publish `portalos-tg5050.tar.gz` for the built-in System Updater.
