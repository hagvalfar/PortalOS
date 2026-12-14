# Theme Creation Guide

PortalOS features a procedural GLSL XMB wave engine and theme colors for the XMB background and RGB joystick ring sync. You can install themes locally on your SD card or distribute them online as `.ptheme` packages via the **Theme Store**.

---

## 1. Local & `.ptheme` Structure

A theme folder (or `.ptheme` standard ZIP archive) contains a `theme.json` manifest at its root:

```text
my-theme.ptheme  (standard .zip archive)
└── theme.json
```

> **Naming rule:** `id` may only contain letters (`a-z`, `A-Z`), digits (`0-9`), hyphens (`-`), and underscores (`_`), e.g. `cyber-blue`.

---

## 2. `theme.json` Reference

```json
{
  "id": "cyber-blue",
  "name": "Cyber Blue",
  "author": "YourName",
  "version": "1.0.0",
  "description": "Deep electric blue PSP ribbon wave theme.",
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
| `name` | string | Display name shown in the Theme Store & Setup Wizard |
| `author` | string | Theme creator name |
| `version` | string | Semantic version string (e.g. `1.0.0`) |
| `description` | string | Short 1-line description (keep under ~70 characters) |
| `wave_primary` | `[R, G, B]` | Deep background gradient base (`0..255`) |
| `wave_secondary` | `[R, G, B]` | Flowing XMB wave & icon glow color (`0..255`) |
| `accent_color` | `[R, G, B]` | UI highlight & RGB ring sync color (`0..255`) |
| `text_color` | `[R, G, B]` | Foreground text color (`0..255`) |
| `wave_speed` | float | Wave animation speed multiplier (`1.0` = default) |
| `wave_amplitude` | float | Wave height multiplier (`1.0` = default) |
| `use_monthly_colors` | bool | Set `true` to cycle automatically through the 12 classic PSP monthly colors |

---

## 3. Installing & Testing Locally

1. Create a folder on your SD card at `/mnt/SDCARD/Themes/<id>/` (or `portal_data/Themes/<id>/` on the PC preview).
2. Place your `theme.json` inside that folder.
3. Open **Store → Theme Store** in PortalOS to preview and activate your theme.
4. *(Optional)* Enable **Settings → RGB Lighting → RGB Ring Mode → ThemeSync** so the Trimui Smart Pro S joystick LEDs automatically match your theme's accent color!

---

## 4. Packaging & Publishing to the Online Theme Store

1. Zip your `theme.json` into `<id>.ptheme`:
   ```bash
   zip -r cyber-blue.ptheme theme.json
   ```
2. Upload `cyber-blue.ptheme` to a public GitHub Release or repository.
3. Add an entry to `assets/theme_store/catalog.json` (or your custom online `catalog.json`):
   ```json
   {
     "catalog_version": 1,
     "themes": [
       {
         "id": "cyber-blue",
         "name": "Cyber Blue",
         "author": "YourName",
         "version": "1.0.0",
         "description": "Deep electric blue PSP ribbon wave theme.",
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
4. Users can press **`X` / `△`** inside **Store → Theme Store** to refresh the online catalog and install the theme in one click.
5. The default online catalog is `assets/theme_store/catalog.json` on the `main` branch of this repository, so a theme merged there appears in every device's store without an OTA update. Online entries add to the catalog bundled with PortalOS and replace bundled entries with the same `id`.
6. To point PortalOS to your own catalog repository, set `theme_store_url` in `/mnt/SDCARD/PortalOS/portal.conf`.

### Example: the PSP monthly color themes
The bundled catalog contains 12 themes (`psp-january` … `psp-december`) in the original PSP monthly system colors. They use the same derivation as the XMB's monthly mode: `wave_secondary` is the month color, `wave_primary` is 42 % of it, and `accent_color` is the month color mixed 55 % towards white.
