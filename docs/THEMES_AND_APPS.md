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

## 2. Apps for the App Store

Apps have their own package format with an `app.json` manifest, either as fullscreen apps or as background services. The full specification, the runtime environment and the publishing steps are in **[APP_FORMAT.md](APP_FORMAT.md)**; two complete examples are in [`docs/examples/`](examples/).

In short:

1. Put `app.json`, `icon.png` and `launch.sh` (or the service scripts) into a folder and zip it.
2. Test it by copying the folder to `/mnt/SDCARD/PortalOS/apps/<id>/` and opening **Store → My Apps**.
3. Publish the zip as a release in your repository and add it to the catalog repository with a pull request.
