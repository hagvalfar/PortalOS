# App Store & App Packaging

PortalOS has its own app catalog and package format. Apps come in two kinds:

- **Apps** run fullscreen. PortalOS steps aside while they run and comes back when they exit.
- **Services** run in the background (FTP, SSH, file sync, …). You switch them on and off in *My Apps*, which also shows their address and password.

| | |
|---|---|
| ![App Store](https://hagvalfar.github.io/PortalOS/img/screenshots/appstore.png) | ![My Apps](https://hagvalfar.github.io/PortalOS/img/screenshots/myapps.png) |
| App Store | My Apps with a running service |

---

## 1. Using the App Store

1. Connect to Wi-Fi under **Settings → Wi-Fi Settings**.
2. Open **Store → App Store** (PortalRetro: **Apps → App Store**). The online catalog loads in the background; **`X` / `△`** reloads it.
3. Select an app and press **Confirm**. It downloads in the background (MB and percent are shown), its checksum is verified, and it appears in **My Apps** when done.
4. An installed app with a newer version in the catalog shows **Update vX.Y**. Confirm installs the update; the app's data is kept.

Apps marked *Coming soon* are listed but have no package yet (Cheat Downloader needs NextUI libraries the stock firmware does not have).

If an app cannot start, for example because files are missing, it can leave a short message that PortalOS shows when you return to *My Apps*.

### Apps in the catalog

| App | Kind | Address while it runs |
|---|---|---|
| Wi-Fi File Server (dufs) | service | `http://<ip>:5000` |
| File Browser | service | `http://<ip>:8080` |
| FTP Server | service | `ftp://<ip>:2121` |
| Syncthing | service | `http://<ip>:8384` |
| SSH Server (also SFTP) | service | `ssh root@<ip>` |
| Web Terminal | service | `http://<ip>:7681` |
| Grout (RomM), itch.io, Audiobookshelf, RetroArch | app | — |
| Moonlight | app | starts the Moonlight client built into the TrimUI firmware |
| Pocket Controller | app | handheld as a USB gamepad for a PC; quit with SELECT + START (stops USB file transfer while it runs) |
| PortMaster | app | installs ports (Stardew Valley, Celeste, …); see *PortMaster* below |
| mkxp-z (RPG Maker XP/VX) · **experimental** | app | not every game runs, or runs well; native OpenGL ES 2.0 RPG Maker XP, VX & VX Ace player (`/Roms/RPGMaker/<Game>/`, optional RTP in `/Bios/RPGMaker/RTP`); see [mkxp-z](MKXP-Z) |
| PortalOS Sync | app | device-to-device (Wi-Fi / USB-C) & USB-drive sync for saves, media & ROMs; see [PortalOS Sync](PortalOS-Sync) |
| OldBits Hub | app | downloads the official OldBits Hub from oldbits.net (SHA-256 checked) into `/Data/ports`; see [OldBits Hub](OldBits-Hub) |
| RPG Maker Game Catalog | app | 65 RPG Maker games (32 direct downloads) and an RTP tab; see [RPG Maker Game Catalog](RPG-Maker-Catalog) |
| EasyRPG Player | app | RPG Maker 2000/2003 (`/Roms/RPG2000/<Game>/`); see [EasyRPG](EasyRPG) |
| Flycast Standalone · DraStic | app | Dreamcast / NAOMI / Atomiswave (`/Roms/DC/`) and Nintendo DS (`/Roms/NDS/`) |
| PPSSPP (PSP) | app | **Brick only:** PowerVR build of PPSSPP 2.0; PortalRetro then lists `/Roms/PSP` |
| PPSSPP Game Profiles | app | tuned per-game PPSSPP settings |
| JukaHub | app | controller-first alternative UI and media hub; can be the start screen on the Brick and lists PortalOS apps |
| Cheat Downloader | app | one-click PSP `cheat.db` updater |
| PICO-8 | app | needs your own PICO-8: `pico8_64` and `pico8.dat` (Raspberry Pi version from lexaloffle.com) in `/Bios/PICO`; carts in `/Roms/PICO8`; quit via START → *shutdown pico-8* |

The services log in with user **`portal`** (SSH: **`root`**) and a password that is generated on first start. *My Apps* shows it next to the address while the service runs; it is stored in `PortalOS/appdata/<id>/password`. Write your own password into that file and restart the service to change it. Audiobookshelf downloads the app from its author on the first start (Wi-Fi needed once).

### PortMaster

PortMaster comes in its official **TrimUI edition**, which needs fixed places on the SD card:

| Path | Content |
|---|---|
| `/Apps/PortMaster` | PortMaster itself, unpacked on the first start (it updates itself; *My Apps* shows it as the PortMaster app) |
| `/Data/ports` | installed ports: one folder and one `.sh` launch script each |
| `/Roms/PORTS`, `/Ports` | copies of the launch scripts PortMaster makes for the TrimUI launcher |
| `/System/etc/ex_config`, `/System/resources` | small files from the TrimUI firmware layout that PortMaster reads, created by PortalOS |

Installed ports appear in **Game** after the PSP games. Confirm starts a port; **MENU** ends it and returns to PortalOS (most ports also quit with **SELECT + START**). PortMaster uses a PortalOS theme (XMB waves and font); others can be chosen in PortMaster under *Options → Themes*. Their output goes to `PortalOS/logs/ports.log`, PortMaster's own log to `/Apps/PortMaster/PortMaster/log.txt`. The Smart Pro S is not on PortMaster's official device list; PortMaster treats it as a TrimUI Smart Pro (same screen, same glibc), so most ports for that device work, but not all are tested.

The stock firmware lacks a few things PortMaster and the ports expect; the PortMaster app fills them in:

- PortMaster's Python needs the `xml` package and `pyexpat`, which the stock Python 3.10 does not have. The app installs both to `/Data/home/.local/lib/python3.10/site-packages`.
- PortalOS starts ports through the app's `run_port.sh`, which provides `pkill`, the launch splash and RetroArch. RetroArch based ports (such as 2048) run the TrimUI RetroArch in `/RetroArch` (`ra64.trimui`, part of the PortalOS SD image).

Uninstalling the PortMaster app keeps `/Apps/PortMaster` and your ports; delete those folders over USB to remove them completely.

## 2. My Apps

**Store → My Apps** lists everything installed:

| Entry | Confirm | Options (`X` / `△`) |
|---|---|---|
| App | Start it fullscreen | Update, Uninstall, Uninstall and delete its data |
| Service | Switch on / off (*Running* / *Off*) | Update, Start / Stop, **Start at boot**, Uninstall, Uninstall and delete its data |
| Input Tester, Button Remapper | Open the built-in tool | — |
| *Old version* | Start the app of the old store | Show the new version in the App Store, Remove old version |
| *TrimUI app* | Start an app from `/Apps/` | Uninstall (deletes its folder) |

Uninstall asks for a second press and keeps the app's data in `PortalOS/appdata/<id>/`, so a reinstall picks up where you left off. *Uninstall and delete its data* removes that folder as well.

### Where things are on the SD card

| Path | Content |
|---|---|
| `PortalOS/apps/<id>/` | installed apps |
| `PortalOS/appdata/<id>/` | their data (kept across updates) |
| `PortalOS/logs/<id>.log` | what each app printed — read it over USB file transfer when an app misbehaves |
| `PortalOS/logs/appstore.log` | downloads, checksums and installs |
| `PortalOS/apps/autostart.list` | services started at boot |

### Apps from the old store (v0.44.1 and earlier)

The old store installed NextUI `.pak` bundles into `/Apps/`. Many of them needed NextUI libraries that the stock firmware does not have, so they started with a black screen or not at all. They appear in *My Apps* as **Old version**; their options lead to the new package in the App Store and remove the old folder.

---

## 3. Making your own app

The full specification is **[docs/APP_FORMAT.md](https://github.com/hagvalfar/PortalOS/blob/main/docs/APP_FORMAT.md)**, with two examples in [docs/examples](https://github.com/hagvalfar/PortalOS/tree/main/docs/examples). The short version:

```text
my-app/
├── app.json     {"schema": 1, "id": "my-app", "version": "1.0.0", "name": "My App"}
├── icon.png     128×128
└── launch.sh    starts your program; PortalOS returns when it exits
```

- Every script gets `PORTAL_APP_DIR`, `PORTAL_DATA_DIR`, `PORTAL_LOG_FILE`, `PORTAL_LANG` and more; output goes to the app's log.
- Test on the device by copying the folder to `PortalOS/apps/my-app/` and opening *My Apps*.
- Tools and templates: [hagvalfar/PortalOS-Apps](https://github.com/hagvalfar/PortalOS-Apps) (`tools/portalapp.py init / validate / pack`).
- Publish: attach the zip to a GitHub release of your repository and add `apps/<id>/app.json` to the catalog repository with a pull request; CI verifies the package.

A custom catalog can be set with `app_store_url` in `PortalOS/portal.conf`.
