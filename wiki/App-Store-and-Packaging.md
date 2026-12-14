# App Store & App Packaging

PortalOS includes a built-in **App Store** under **Store → App Store** that downloads and installs GitHub-hosted apps (and NextUI-compatible `.pak.zip` bundles) directly into `/mnt/SDCARD/Apps/`. Installed apps appear automatically under **Game → Apps** in the XMB.

---

## 1. Installing Apps on Your Trimui Smart Pro S

1. Connect to Wi-Fi under **Settings → Network / Wi-Fi**.
2. Open **Store → App Store** in the XMB.
3. Press **`X` / `△`** to refresh the latest online catalog from GitHub.
4. Select an app and press **`A`** (Confirm) to download and install it into `/Apps/<id>/`.
5. Launch installed apps anytime from **Game → Apps**.

### Included App Store Catalog Highlights
- **PortMaster** — Hundreds of native Linux ports (Stardew Valley, Celeste, Balatro, Half-Life, etc.)
- **RetroArch** — Multi-system emulation (PS1, GBA, SNES, Arcade, etc.)
- **Moonlight** — Low-latency PC game streaming
- **Grout (RomM)** & **itch.io** — Remote game library & indie store clients
- **PICO-8** — Fantasy console launcher
- **Audiobookshelf** — Audiobook player
- **Cheat Downloader** — PSP CWCheat database updater
- **Pocket Controller** — Use your TSPS as a controller
- **FTP / HTTP / SSH Servers**, **HTTP File Browser**, and **Syncthing** — Wireless file & save transfers

---

## 2. Packaging Your Own App (`.zip` / `.pak.zip`)

Your `.zip` archive must extract a top-level folder matching your app's `id` containing an executable `launch.sh` (or `PortMaster.sh`):

```text
MyApp.zip
└── MyApp/
    ├── launch.sh
    └── (aarch64 binaries, assets, configs...)
```

Example `launch.sh`:

```sh
#!/bin/sh
PROGDIR="$(cd "$(dirname "$0")" && pwd)"
cd "$PROGDIR" || exit 1
export LD_LIBRARY_PATH="$PROGDIR:/mnt/SDCARD/lib:/usr/trimui/lib:/lib:/usr/lib"
exec ./my_app_binary
```

> **Important:** Ensure `launch.sh` and any `aarch64` binaries have executable permissions (`chmod +x`) before creating the archive (`zip -r MyApp.zip MyApp/`).

---

## 3. Adding an App to `catalog.json`

Edit `assets/app_store/catalog.json` (or your custom remote catalog):

```json
{
  "catalog_version": 1,
  "apps": [
    {
      "id": "MyApp",
      "name": "My App",
      "author": "YourName",
      "version": "1.0.0",
      "category": "Utility",
      "description": "Short 1-line description of your app.",
      "url": "https://github.com/<user>/<repo>/releases/download/v1.0.0/MyApp.zip",
      "exec": "MyApp/launch.sh"
    }
  ]
}
```

| Field | Description |
|---|---|
| `id` | Folder name created under `/Apps/<id>/` (`a-z`, `0-9`, `-`, `_` only) |
| `name` | Display name in the App Store & Setup Wizard |
| `author` | Developer / maintainer |
| `version` | Version string shown in the App Store |
| `category` | Short category label (e.g. `Ports & Games`, `Emulation`, `Networking`, `Utility`) |
| `description` | Concise 1-line summary |
| `url` | Direct HTTPS URL to the `.zip` / `.pak.zip` archive |
| `exec` | Entry script relative to `/Apps/` (e.g. `MyApp/launch.sh`) |

To use a custom catalog URL, set `app_store_url` in `/mnt/SDCARD/PortalOS/portal.conf`.
