# Trimui Smart Pro S (`TG5050`) — Basis-OS & PortalOS Setup

Da dein Trimui Smart Pro S aktuell **kein OS** installiert hat, liegen alle offiziellen Hersteller-Dateien bereits heruntergeladen in `vendor/tsps-stock/`:

| Datei | Zweck |
|---|---|
| `sd_recovery_tg5050_smart_pro_S_v1.0.1_20251218.7z` | Vollständiges **SD-Recovery-Image** (`sd_recovery_tg5050_smart_pro_S_1.0.1_20251218.img`, 2,5 GiB) um den internen eMMC-Speicher wiederherzustellen |
| `trimui_tg5050_20251218_v1.0.1.7z` | Offizielles Firmware-Update (`trimui_tg5050.awimg`, v1.0.1) |
| `trimui_smartpro_S_tg5050_sd_base_20251222.7z` | Offizielles SD-Basispaket (inkl. `/mnt/SDCARD/Emus/PPSSPP/PPSSPPSDL` mit Vulkan-Support) |

> **Wichtig:** Auf dem Smart Pro S (`TG5050`) niemals Images für das alte Modell (`TG5040`) flashen!

---

## Schritt 1: Basis-Linux auf den internen eMMC flashen (einmalig)

Wenn das Gerät komplett leer ist bzw. nicht startet, nutze das **SD-Recovery-Image**:

1. Nimm eine **leere/zweite MicroSD-Karte** (alle Daten darauf werden überschrieben!).
2. Entpacke `vendor/tsps-stock/sd_recovery_tg5050_smart_pro_S_v1.0.1_20251218.7z`:
   ```bash
   7z x vendor/tsps-stock/sd_recovery_tg5050_smart_pro_S_v1.0.1_20251218.7z -o/tmp/tsps-recovery
   ```
3. Schreibe das `.img` unter Linux direkt auf die Recovery-SD-Karte (z. B. mit **balenaEtcher** oder `dd`, `sdX` sorgfältig prüfen):
   ```bash
   sudo dd if=/tmp/tsps-recovery/sd_recovery_tg5050_smart_pro_S_v1.0.1_20251218/sd_recovery_tg5050_smart_pro_S_1.0.1_20251218.img of=/dev/sdX bs=4M status=progress conv=fsync
   ```
4. Trimui Smart Pro S komplett ausschalten (zur Sicherheit **20 Sekunden** Power-Taste gedrückt halten).
5. Recovery-SD-Karte einlegen und **USB-C-Ladekabel anschließen** (keine Tasten drücken!).
6. Nach ca. 10 Sekunden erscheint ein **grüner Fortschrittsbalken**. Warte, bis sich das Gerät automatisch abschaltet.
7. Recovery-SD-Karte entfernen. Das Basis-Linux (`v1.0.1`, `TG5050`) ist nun auf dem internen eMMC installiert.

---

## Schritt 2: Haupt-MicroSD-Karte (FAT32) vorbereiten

1. Formatiere deine Haupt-MicroSD-Karte (z. B. 64–256 GB) als **FAT32** (MBR).
2. Entpacke `vendor/tsps-stock/trimui_smartpro_S_tg5050_sd_base_20251222.7z` direkt auf das Root-Verzeichnis der Haupt-SD-Karte (`/mnt/SDCARD/`).
   - Dadurch liegen bereits `/Emus/PPSSPP/PPSSPPSDL` und `.config/ppsspp/PSP/SYSTEM/ppsspp.ini` exakt an den richtigen Stellen.
3. Erstelle bzw. fülle die PortalOS-Medienordner auf der SD-Karte:
   - `/ISO/` (PSP-`.iso`, `.cso`, `.chd`)
   - `/PSP/GAME/` (`EBOOT.PBP` Homebrew/Games)
   - `/PSP/SAVEDATA/`
   - `/Music/`, `/Videos/`, `/Pictures/`, `/Themes/`

---

## Schritt 3: PortalOS auf der SD-Karte einrichten

1. Cross-compile `portal-xmb` für `aarch64`:
   ```bash
   ./scripts/build-tg5050.sh
   ```
2. Kopiere auf die Haupt-SD-Karte:
   - `build/tg5050/portal-xmb` → `/mnt/SDCARD/PortalOS/bin/portal-xmb`
   - `assets/` → `/mnt/SDCARD/PortalOS/assets/`
   - `target/tg5050/runportal.sh` & `target/tg5050/launch_ppsspp.sh` → `/mnt/SDCARD/PortalOS/`
3. Für den automatischen Start direkt beim Einschalten (statt Stock `MainUI`) muss auf der SD-Karte die Datei `/mnt/SDCARD/.tmp_update/updater` liegen (wird von `scripts/build-sd-image.sh` automatisch mit ins Image gepackt; SD-Karte raus = sofort wieder Stock-UI, null Brick-Risiko).
4. **Beide PPSSPP-Editionen bauen:**
   - **PPSSPP 1.19.3:** `./scripts/build-sd-image.sh` → `dist/PortalOS-TG5050-PPSSPP-1.19.3-SD.img`
   - **PPSSPP 2.0 (SDL3):** `./scripts/build-ppsspp2-tg5050.sh && PORTAL_PPSSPP_DIR=build/tg5050-ppsspp2 ./scripts/build-sd-image.sh` → `dist/PortalOS-TG5050-PPSSPP-2.0-SD.img`

---

## Schritt 4: PortalOS Bootlogo (`1280×720` BMP) installieren

Das Logo (Handheld-Emblem, erzeugt mit `scripts/gen-logo.py`) liegt unter `assets/boot/bootlogo.bmp` (`1280×720`, 24-bit unkomprimiertes Windows-BMP). Den Bildschirm beim Start von PortalOS wählt man ohne diesen Schritt unter *Store → Bootscreens*.

- Einfach über **Einstellungen → System → Einschalt-Logo** (zweimal A). Das Skript `install_bootlogo.sh` schreibt nur `bootlogo.bmp` auf die interne boot-resource-Partition, sichert vorher das Original nach `PortalOS/backup/bootlogo.stock.bmp` und prüft die neue Datei, bevor sie das alte Logo ersetzt. *Original (Trimui)* stellt das gesicherte Logo wieder her.
