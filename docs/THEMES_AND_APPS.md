# Creating Themes & Publishing Apps for PortalOS

This guide explains how to create custom **PortalOS Themes** and how to package and publish **Apps** for the built-in **Theme Store** and **App Store**.

---

## 1. Creating a Custom Theme

PortalOS themes can be installed locally (by placing a folder inside `/Themes/<id>/` on the SD card) or distributed online as a `.ptheme` ZIP archive via the Theme Store.

### Directory & `.ptheme` Archive Structure

A theme folder (or `.ptheme` ZIP file) must contain a `theme.json` manifest at its root:

```text
my-theme.ptheme  (standard .zip file)
└── theme.json
```

> **Note:** `id` may only contain letters, digits, `-`, and `_` (e.g. `cyber-blue`).

### `theme.json` Schema

```json
{
  "id": "cyber-blue",
  "name": "Cyber Blue",
  "author": "YourName",
  "version": "1.0.0",
  "description": "Short 1-line description that fits cleanly in the store.",
  "wave_primary": [0, 18, 189],
  "wave_secondary": [47, 224, 254],
  "accent_color": [120, 224, 255],
  "text_color": [248, 250, 255],
  "wave_speed": 1.0,
  "wave_amplitude": 1.0,
  "use_monthly_colors": false
}
```

| Field | Type | Description |
|---|---|---|
| `id` | string | Unique folder/theme identifier (`a-z`, `0-9`, `-`, `_`) |
| `name` | string | Display name shown in the Theme Store & Setup |
| `author` | string | Creator name |
| `version` | string | Semantic version string |
| `description` | string | Concise description (keep under ~70 chars) |
| `wave_primary` | `[R, G, B]` | Deep background gradient base (`0..255`) |
| `wave_secondary` | `[R, G, B]` | Flowing XMB wave & icon glow color (`0..255`) |
| `accent_color` | `[R, G, B]` | UI highlight color (`0..255`) |
| `text_color` | `[R, G, B]` | Foreground text color (`0..255`) |
| `wave_speed` | float | Wave animation speed multiplier (`1.0` = default) |
| `wave_amplitude` | float | Wave height multiplier (`1.0` = default) |
| `use_monthly_colors` | bool | Set `true` to override wave colors with the 12 PSP monthly colors |

### Testing a Theme Locally

1. Copy your folder to `portal_data/Themes/<id>/theme.json` (on PC) or `/mnt/SDCARD/Themes/<id>/theme.json` (on TSPS).
2. Or add an entry to `assets/theme_store/catalog.json` to preview it directly inside **Store → Theme Store**.

### Publishing to the Online Theme Store

1. Package your theme folder contents into a ZIP file named `<id>.ptheme`:
   ```bash
   zip -r my-theme.ptheme theme.json
   ```
2. Upload `<id>.ptheme` to a public GitHub repository (or GitHub Release).
3. Add the theme entry with its `"url"` pointing to the `.ptheme` download URL into your `catalog.json`:
   ```json
   {
     "catalog_version": 1,
     "themes": [
       {
         "id": "cyber-blue",
         "name": "Cyber Blue",
         "author": "YourName",
         "version": "1.0.0",
         "description": "Deep blue PSP wave theme.",
         "wave_primary": [0, 18, 189],
         "wave_secondary": [47, 224, 254],
         "accent_color": [120, 224, 255],
         "text_color": [248, 250, 255],
         "wave_speed": 1.0,
         "url": "https://github.com/<user>/<repo>/releases/download/v1.0.0/cyber-blue.ptheme"
       }
     ]
   }
   ```
4. Point `theme_store_url` in `portal.conf` (or `src/core/config.hpp`) to the raw URL of your `catalog.json`.

---

## 2. Packaging & Adding Apps to the App Store

Apps installed through **Store → App Store** are extracted into `/Apps/` on the SD card (or `portal_data/Apps/` on PC) and appear automatically under the **Game** (`Spiel`) category in the XMB.

### App `.zip` Package Structure

Your `.zip` archive must extract a top-level folder matching your app's `id`, containing either `launch.sh` or `PortMaster.sh`:

```text
MyApp.zip
└── MyApp/
    ├── launch.sh
    └── (binaries, assets, configs...)
```

Example `launch.sh`:

```sh
#!/bin/sh
PROGDIR="$(cd "$(dirname "$0")" && pwd)"
cd "$PROGDIR" || exit 1
export LD_LIBRARY_PATH="$PROGDIR:/mnt/SDCARD/lib:/usr/trimui/lib:/lib:/usr/lib"
exec ./my_app_binary
```

> **Important:** Make sure `launch.sh` and your `aarch64` binary have executable permissions (`chmod +x`) before zipping (`zip -r MyApp.zip MyApp/`).

### Adding an App to `catalog.json`

Edit `assets/app_store/catalog.json` (for built-in apps) or your remote `app_catalog.json`:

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
| `version` | Version shown in the App Store |
| `category` | Short category label (e.g. `Ports & Games`, `Emulation`, `System`) |
| `description` | Concise 1-line summary |
| `url` | Direct HTTPS URL to the `.zip` archive (if empty `""`, PortalOS creates a local stub `launch.sh`) |
| `exec` | Entry script relative to `/Apps/` |

### Hosting the Online App Store Catalog

1. Upload your `.zip` archives to GitHub Releases.
2. Host your `catalog.json` in a GitHub repository and set `app_store_url` in `portal.conf` (or `src/core/config.hpp`) to its `raw.githubusercontent.com` URL.
3. Users can press **Triangle / `T`** inside **Store → App Store** at any time to refresh the online catalog and install new apps.
