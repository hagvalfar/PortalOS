# PortalOS App Format

This document specifies how apps for PortalOS are packaged, installed and run. It is written for developers who want to build an app for the Trimui Smart Pro S (`TG5050`) and publish it in the PortalOS App Store.

Two complete examples live in [`docs/examples/`](examples/): `hello-app` (a fullscreen app) and `hello-service` (a background service).

---

## 1. Overview

An app is a **zip file** with an `app.json` manifest at its root. There are two kinds:

| Type | What it is | How the user starts it |
|---|---|---|
| `app` | A program with its own screen (SDL2, a game, a client) | *Store → My Apps → Confirm*. PortalOS unloads the XMB, runs the app fullscreen and returns to *My Apps* when it exits. |
| `service` | A background program without a screen (FTP, SSH, sync) | *Store → My Apps → Confirm* switches it on and off. While it runs, the XMB shows its address (for example `ftp://192.168.1.20:21`). It can also start at boot. |

Users install apps from *Store → App Store*. PortalOS downloads the zip, checks its SHA-256, unpacks it and installs it to:

```text
/mnt/SDCARD/PortalOS/apps/<id>/      the app (replaced on every update)
/mnt/SDCARD/PortalOS/appdata/<id>/   the app's data (kept across updates and uninstall)
/mnt/SDCARD/PortalOS/logs/<id>.log   everything the app prints
```

---

## 2. Package layout

```text
my-app-1.0.0.zip
├── app.json        manifest (required)
├── icon.png        128×128 PNG with transparency (recommended)
├── launch.sh       entry script of an "app"
├── bin/            your programs (added to PATH)
├── lib/            your shared libraries (added to LD_LIBRARY_PATH)
└── ...             anything else
```

- The files may also sit inside **one** top-level folder (`my-app/app.json`); PortalOS uses that folder.
- Paths must be relative. Packages with absolute paths or `..` are rejected.
- Build the zip from inside the app folder: `cd my-app && zip -r ../my-app-1.0.0.zip .`

---

## 3. `app.json`

```json
{
  "schema": 1,
  "id": "ftp-server",
  "version": "1.0.0",
  "type": "service",
  "name": { "en": "FTP Server", "de": "FTP-Server" },
  "description": { "en": "Copy files over Wi-Fi.", "de": "Dateien per WLAN kopieren." },
  "author": "Your Name",
  "license": "MIT",
  "category": "File Transfer",
  "homepage": "https://github.com/you/ftp-server",
  "min_portalos": "0.45",
  "needs": ["network"],
  "service": {
    "start": "start.sh",
    "stop": "stop.sh",
    "status": "status.sh",
    "info": "ftp://{ip}:21"
  }
}
```

| Field | Required | Description |
|---|---|---|
| `schema` | yes | Manifest format version. Currently `1`. PortalOS refuses manifests with a higher schema than it knows. |
| `id` | yes | Unique id, 2–48 characters: lower-case letters, digits and `-`, starting with a letter or digit. Also the install folder name. Never change it after publishing. |
| `version` | yes | Starts with a digit, e.g. `1.2.0`. Updates are offered when the catalog version is higher (compared number by number). |
| `type` | no | `app` (default) or `service`. |
| `name` | yes | A string, or an object with one string per language code (`en`, `de`, `es`, `fr`, `it`, `pt`, `pl`, `ja`). PortalOS shows the user's language, else `en`. |
| `description` | no | One sentence, same form as `name`. |
| `author`, `license`, `homepage` | no | Shown in the store. Use an SPDX id for `license`. |
| `category` | no | One of `Games`, `Emulation`, `Media`, `Streaming`, `ROM Management`, `File Transfer`, `Sync`, `Tools`, `Developer Tools` (these are translated). Other values are shown as written. |
| `min_portalos` | no | Oldest PortalOS version the app works with, e.g. `0.45`. Older systems show *Needs PortalOS …* and do not install it. |
| `devices` | no | Devices the app is made for: a list of `tg5040` (Smart Pro), `tg5050` (Smart Pro S), `tg3040` (Brick). The store of other devices hides it. Honoured from PortalOS 0.52, so set `min_portalos` to `0.52` as well. Without it the app is offered on every device. |
| `needs` | no | Informational list, currently `network`. |
| `launch` | `app` | Entry script, default `launch.sh`. |
| `service.start` | `service` | Starts the service and **returns** (see 5). |
| `service.stop` | `service` | Stops the service. |
| `service.status` | no | Exits 0 while the service runs. Without it, PortalOS remembers whether it started the service (until the next reboot). |
| `service.info` | no | Shown in *My Apps* while the service runs. `{ip}` is replaced by the device's IP address. A service can show its own line instead (for example a password it generated): the start script writes it to `$PORTAL_DATA_DIR/service-info.txt` (first line, `{ip}` allowed). |

---

## 4. Runtime environment

PortalOS runs every script through `PortalOS/app_runner.sh`, which sets:

| Variable | Value |
|---|---|
| `PORTAL_APP_ID` | the app id |
| `PORTAL_APP_DIR` | `/mnt/SDCARD/PortalOS/apps/<id>` (also the working directory) |
| `PORTAL_DATA_DIR` | `/mnt/SDCARD/PortalOS/appdata/<id>`, created for you; also `HOME` |
| `PORTAL_LOG_FILE` | `/mnt/SDCARD/PortalOS/logs/<id>.log` |
| `PORTAL_LANG` | the user's language code (`en`, `de`, ...) |
| `PORTAL_SDCARD` | `/mnt/SDCARD` |
| `PORTAL_PLATFORM` | `tg5050` (Smart Pro S) or `tg5040` (Smart Pro) |
| `PORTAL_NEXTUI_DEVICE` | NextUI `DEVICE` name: `smartpros` (tg5050) or `smartpro` (tg5040) |
| `PORTAL_VERSION` | the running PortalOS version |
| `PATH` | `<app>/bin` first |
| `LD_LIBRARY_PATH` | `<app>/lib` first, then the system libraries |
| `CURL_CA_BUNDLE`, `SSL_CERT_FILE` | the CA bundle PortalOS ships (the stock firmware has none) |
| `PORTAL_MESSAGE_FILE` | a file the app can write up to 3 lines to (UTF-8, up to 120 characters each); PortalOS shows them for 8 s when the app returns, e.g. which files are missing. Since 0.45.4. |

Output (stdout and stderr) goes to `PORTAL_LOG_FILE`. The log starts over when it passes 512 KB. Users can read it over USB file transfer, so log what helps you debug.

Keep everything the user would miss after an update in `PORTAL_DATA_DIR`: settings, downloads, databases. The app folder is replaced on every update.

### The device

- **CPU:** 64-bit ARM (`aarch64`), glibc. Build with the TG5050 toolchain (`ghcr.io/loveretro/tg5050-toolchain`, see `scripts/build-tg5050.sh`).
- **Display:** 1280×720. There is no window manager; SDL2 opens the display directly (KMSDRM).
- **System libraries you can link against:** `libSDL2`, `libSDL2_ttf`, `libSDL2_image`, `libSDL2_gfx`, `libGLESv2` / `libmali` (OpenGL ES), `libz`. Ship anything else in `lib/`. NextUI libraries such as `libmsettings` do **not** exist.
- **Shell:** `/bin/sh` is bash; most tools come from busybox. There is no `timeout`, and busybox `tar` cannot unpack gzip (`gzip -dc file | tar -xf -` works). `setsid`, `nohup`, `curl`, `unzip` and `python3` are available.
- **SD card:** FAT32. No symlinks, no permission bits, case-insensitive names. Start programs as `sh ./script.sh` or `./bin/prog`; both work.
- **Input:** read the gamepad through SDL's game controller API.
- **Volume and power:** PortalOS handles the volume keys and the power button while your app runs. Do not start `keymon`.

---

## 5. Fullscreen apps (`"type": "app"`)

1. The user selects the app in *My Apps*.
2. PortalOS writes a launch request, unloads itself completely (the app gets all the RAM and the display) and `runportal.sh` runs `launch.sh` through the runner.
3. When `launch.sh` exits, PortalOS starts again and opens *My Apps*.

`launch.sh` should run the program in the foreground and return when it quits:

```sh
#!/bin/sh
exec ./bin/my-app --fullscreen
```

Provide a way to quit with the gamepad (for example *MENU* or *START + SELECT*).

---

## 6. Services (`"type": "service"`)

- `start` must start the daemon **in the background and return within a few seconds**. Detach it from the runner and redirect its output:

  ```sh
  #!/bin/sh
  setsid ./bin/my-daemon --port 21 --root /mnt/SDCARD </dev/null >>"$PORTAL_LOG_FILE" 2>&1 &
  echo $! > /tmp/my-daemon.pid
  ```

  Exit with a non-zero code if the service cannot start; the user sees an error.
- `stop` must stop it reliably (also when it already crashed):

  ```sh
  #!/bin/sh
  # setsid made the daemon a process group leader: "-PID" also stops its children.
  if [ -f /tmp/my-daemon.pid ]; then
    pid="$(cat /tmp/my-daemon.pid)"
    kill -- "-${pid}" 2>/dev/null || kill "${pid}" 2>/dev/null
  fi
  rm -f /tmp/my-daemon.pid
  exit 0
  ```

- `status` (optional) exits 0 while the daemon runs: `kill -0 "$(cat /tmp/my-daemon.pid 2>/dev/null)" 2>/dev/null`.
- Keep pid files in `/tmp`, not on the SD card.
- Services with *Start at boot* are started by `runportal.sh` after Wi-Fi setup, possibly before the network is up. Retry or wait for the network inside your daemon if it needs it.
- Updating or uninstalling a running service stops it first; an update starts it again afterwards.

---

## 7. Testing

**On the device, without the store:** copy your app folder to `/mnt/SDCARD/PortalOS/apps/<id>/` (the folder name must equal the `id`), for example over USB file transfer, then open *Store → My Apps*. Read `PortalOS/logs/<id>.log` afterwards.

**On a PC:** `scripts/build-pc.sh` runs the XMB with `portal_data/` as the SD card. Copy your app to `portal_data/PortalOS/apps/<id>/`. Apps started from *My Apps* run through the same runner (as a desktop program, so x86 builds only).

**Check the package:** `tools/portalapp.py` in the [catalog repository](https://github.com/hagvalfar/PortalOS-Apps) applies the same rules as the device (`validate <dir|zip>`), creates a new app from a template (`init`) and packs it (`pack`).

---

## 8. Publishing

1. Build the zip and the catalog entry: `python3 tools/portalapp.py pack my-app --url <release URL> --entry apps/my-app/app.json` (in the catalog repository), or zip it yourself and run `sha256sum my-app-1.0.0.zip`.
2. Attach the zip (and, optionally, `icon.png`) to a release in **your own** GitHub repository.
3. Add your app to the catalog repository [`hagvalfar/PortalOS-Apps`](https://github.com/hagvalfar/PortalOS-Apps) with a pull request: a folder `apps/<id>/` with your `app.json` extended by the download information below. CI checks the manifest, downloads the zip, verifies the checksum and that `id` and `version` match the package.
4. For an update, publish a new release and change `version` and `download` in the same file.

### Catalog entry

A catalog entry is the app's `app.json` plus:

```json
{
  "download": {
    "url": "https://github.com/you/ftp-server/releases/download/v1.0.0/ftp-server-1.0.0.zip",
    "sha256": "<64 hex characters>",
    "size": 3145728
  },
  "icon_url": "https://github.com/you/ftp-server/releases/download/v1.0.0/icon.png",
  "featured": false
}
```

| Field | Description |
|---|---|
| `download.url` | HTTPS URL of the zip. Entries without a download are shown as *Coming soon*. |
| `download.sha256` | SHA-256 of the zip. Required: a mismatch aborts the install. |
| `download.size` | Size in bytes, shown in the store. |
| `icon_url` | PNG shown in the store before the app is installed (max. 512 KB). |
| `featured` | Offered in the first-run setup wizard. Set by the catalog maintainers. |

The catalog file itself is `{"schema": 1, "apps": [ ... ]}`. PortalOS loads it from `app_store_url` in `portal.conf` (default: `https://raw.githubusercontent.com/hagvalfar/PortalOS-Apps/main/catalog.json`) and falls back to the copy bundled in `assets/app_store/catalog.json`.

---

## 9. Apps from the old store

PortalOS up to v0.44.1 installed NextUI `.pak` bundles into `/mnt/SDCARD/Apps/`. They still appear in *My Apps* as *Old version*. They are started with the variables NextUI paks expect (`SDCARD_PATH`, `PLATFORM=tg5050`, `USERDATA_PATH`, `LOGS_PATH`), but paks that need NextUI's own libraries or tools do not work. Their *Options* point to the new package and can remove the old folder. Stock TrimUI apps in `/Apps/` also appear in *My Apps* and are started the same way.
