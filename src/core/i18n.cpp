#include "core/i18n.hpp"

#include <array>
#include <cstring>
#include <fstream>
#include <string>
#include <string_view>
#include <unordered_map>

namespace portal {
namespace {

struct Entry {
  const char* key;
  const char* en;
  const char* de;
};

constexpr Entry kStrings[] = {
    // Categories
    {"cat.settings", "Settings", "Einstellungen"},
    {"cat.photo", "Photo", "Foto"},
    {"cat.music", "Music", "Musik"},
    {"cat.video", "Video", "Video"},
    {"cat.game", "Game", "Spiel"},
    {"cat.store", "Store", "Store"},

    // Settings items
    {"set.display", "Theme & Display", "Theme & Anzeige"},
    {"set.display_sub", "Colors, boot animations, clock & status bar",
     "Farben, Boot-Animationen, Uhr & Statusleiste"},
    {"set.controls", "Controls", "Steuerung"},
    {"set.controls_sub", "Confirm button, button icons & FN switch",
     "Bestätigen-Taste, Tasten-Symbole & FN-Schalter"},
    {"set.perf", "Performance & PPSSPP", "Leistung & PPSSPP"},
    {"set.perf_sub", "CPU profile, fan, graphics backend & cover scraper",
     "CPU-Profil, Lüfter, Grafik-Backend & Cover-Scraper"},
    {"set.system", "System", "System"},
    {"set.system_sub", "Language, system information, rescan & first-time setup",
     "Sprache, Systeminfos, Neu scannen & Ersteinrichtung"},
    {"set.rgb", "RGB Lighting", "RGB-Beleuchtung"},
    {"set.rgb_sub", "Joystick ring mode, color & brightness",
     "Modus, Farbe & Helligkeit der Joystick-Ringe"},
    {"set.lang", "Language", "Sprache"},
    {"set.setup", "Run First-Time Setup", "Ersteinrichtung wiederholen"},
    {"set.wifi", "Wi-Fi Settings", "WLAN-Einstellungen"},
    {"set.wifi_sub", "Scan & connect to wireless networks",
     "WLAN-Netzwerke suchen & verbinden"},
    {"set.bt", "Bluetooth Audio", "Bluetooth-Audio"},
    {"set.bt_sub", "Pair & connect wireless headphones/speakers",
     "Kopfhörer & Lautsprecher verbinden"},
    {"set.update", "System Update", "System-Update"},
    {"set.update_sub", "Check GitHub repository for PortalOS updates",
     "GitHub-Repository nach PortalOS-Updates durchsuchen"},
    {"set.storage", "Storage Management", "Speicherverwaltung"},
    {"set.storage_sub", "View SD card usage by category & clear caches",
     "SD-Karten-Belegung nach Kategorien anzeigen & Cache leeren"},
    {"stor.title", "SD CARD STORAGE MANAGEMENT", "SD-KARTEN-SPEICHERVERWALTUNG"},
    {"stor.scanning", "Analyzing SD card storage...", "Analysiere SD-Karten-Speicher..."},
    {"stor.used_of", "used of", "belegt von"},
    {"stor.free", "Free Space", "Freier Speicher"},
    {"stor.games", "PSP Games", "PSP-Spiele"},
    {"stor.music", "Music", "Musik"},
    {"stor.videos", "Videos", "Videos"},
    {"stor.photos", "Photos", "Bilder"},
    {"stor.apps", "Apps & Emulators", "Apps & Emulatoren"},
    {"stor.system", "System & Themes", "System & Themes"},
    {"stor.cache", "Cover Cache", "Cover-Cache"},
    {"stor.other", "Other", "Sonstiges"},
    {"stor.rescan", "Rescan Storage", "Neu analysieren"},
    {"stor.clear_cache", "Clear Cover Cache", "Cover-Cache leeren"},
    {"stor.clear_ota", "Clear OTA Cache", "Update-Cache leeren"},
    {"stor.freed", "Freed: ", "Freigegeben: "},
    {"stor.files", "files", "Dateien"},
    {"set.rescan", "Rescan Media & Games", "Medien & Spiele neu scannen"},
    {"set.sysinfo", "System Information", "Systeminformationen"},
    {"set.mtp", "USB File Transfer (MTP)", "USB-Dateiübertragung (MTP)"},
    {"vol.label", "Volume", "Lautstärke"},
    {"mtp.busy", "Please wait...", "Bitte warten..."},
    {"set.timezone", "Time Zone", "Zeitzone"},
    {"set.time_sync", "Sync Time Now", "Uhrzeit jetzt synchronisieren"},
    {"toast.time_sync", "Syncing time over the internet...", "Uhrzeit wird über das Internet synchronisiert..."},
    {"set.reboot", "Restart System", "System neu starten"},
    {"set.reboot_sub", "Reboot the Trimui Smart Pro S",
     "Trimui Smart Pro S neu starten"},
    {"set.shutdown", "Shut Down", "Gerät ausschalten"},
    {"set.shutdown_sub", "Power off the device safely",
     "Gerät sicher herunterfahren"},

    // Store items
    {"store.themes", "Theme Store", "Theme Store"},
    {"store.themes_sub", "Download PSP wave colors, wallpapers & packs",
     "PSP-Wellenfarben, Hintergründe & Pakete laden"},
    {"store.apps", "App Store", "App Store"},
    {"store.myapps", "My Apps", "Meine Apps"},
    {"store.myapps_sub", "Open, manage & update installed apps", "Installierte Apps öffnen, verwalten & aktualisieren"},
    {"store.boot", "Bootscreens", "Bootscreens"},
    {"store.boot_sub", "Choose the PortalOS startup screen", "Startbildschirm von PortalOS auswählen"},
    {"bstore.title", "PORTALOS BOOTSCREENS", "PORTALOS BOOTSCREENS"},
    {"bstore.hint", "Shown when PortalOS starts (Coldboot)  •  Confirm: Activate",
     "Wird beim Start von PortalOS gezeigt (Coldboot)  •  Bestätigen: Aktivieren"},
    {"boot.emblem", "PortalOS Emblem", "PortalOS Emblem"},
    {"boot.emblem_d", "Handheld emblem above the wordmark (default)", "Handheld-Emblem über dem Schriftzug (Standard)"},
    {"boot.silhouette", "Silhouette", "Silhouette"},
    {"boot.silhouette_d", "Large line-art handheld, glowing logo on its screen",
     "Großes Linien-Handheld, leuchtendes Logo im Display"},
    {"boot.glass", "Glass", "Glas"},
    {"boot.glass_d", "Dark glass handheld with blue rim light and XMB wave",
     "Dunkles Glas-Handheld mit blauem Randlicht und XMB-Welle"},
    {"boot.wave", "Wave", "Welle"},
    {"boot.wave_d", "Glowing blue handheld over a PSP ribbon wave",
     "Blau leuchtendes Handheld über einer PSP-Welle"},
    {"boot.classic", "Classic", "Klassisch"},
    {"boot.classic_d", "The original PortalOS text logo", "Das ursprüngliche PortalOS-Textlogo"},
    {"toast.boot_ok", "Bootscreen activated: ", "Bootscreen aktiviert: "},
    {"set.bootlogo", "Power-On Logo", "Einschalt-Logo"},
    {"bootlogo.stock", "Original (Trimui)", "Original (Trimui)"},
    {"bootlogo.custom", "Custom", "Eigenes"},
    {"toast.bootlogo_confirm_portal", "Press A again to show the PortalOS logo at power-on",
     "Nochmal A: PortalOS-Logo beim Einschalten zeigen"},
    {"toast.bootlogo_confirm_stock", "Press A again to restore the original Trimui logo",
     "Nochmal A: Original-Trimui-Logo wiederherstellen"},
    {"toast.bootlogo_ok", "Power-on logo changed (visible at next power-on)",
     "Einschalt-Logo geändert (sichtbar beim nächsten Einschalten)"},
    {"toast.bootlogo_err", "Power-on logo not changed, see PortalOS/bootlogo.log",
     "Einschalt-Logo nicht geändert, siehe PortalOS/bootlogo.log"},
    {"store.apps_sub", "Discover & install apps for PortalOS", "Apps für PortalOS entdecken & installieren"},

    // Empty states
    {"empty.photo", "No photos in /Pictures", "Keine Bilder in /Pictures"},
    {"empty.photo_sub", "Place PNG/JPG/BMP files in Pictures",
     "Lege PNG/JPG/BMP Dateien in Pictures ab"},
    {"empty.music", "No music in /Music", "Keine Musik in /Music"},
    {"empty.music_sub", "Supports MP3, FLAC, OGG, WAV, M4A",
     "Unterstützt MP3, FLAC, OGG, WAV, M4A"},
    {"empty.video", "No videos in /Videos", "Keine Videos in /Videos"},
    {"empty.video_sub", "Supports MP4, MKV, AVI via mpv", "Unterstützt MP4, MKV, AVI via mpv"},
    {"empty.game", "No PSP games in /ISO", "Keine PSP-Spiele in /ISO"},
    {"empty.game_sub", "Place .iso / .cso / .chd files in /ISO",
     "Lege .iso / .cso / .chd in /ISO ab"},

    // Help bar
    {"help.open", "Open", "Öffnen"},
    {"help.back", "Back", "Zurück"},
    {"help.options", "Cover / Options", "Cover / Optionen"},
    {"help.confirm", "Confirm", "Bestätigen"},
    {"help.select", "Select / Toggle", "Auswählen / Ändern"},
    {"help.next", "Next", "Weiter"},
    {"help.play_pause", "Play / Pause", "Play / Pause"},
    {"help.wallpaper", "Wallpaper", "Hintergrund"},
    {"help.right", "MENU / SELECT: VSH  •  HOME: Home",
     "MENU / SELECT: VSH  •  HOME: Start"},
    {"help.sub_right", "↑↓: Navigate  •  MENU / SELECT: VSH  •  HOME: Home",
     "↑↓: Navigieren  •  MENU / SELECT: VSH  •  HOME: Start"},
    {"help.photo_right", "←→: Next/Prev  •  L1/R1: Zoom  •  HOME: Home",
     "←→: Bild  •  L1/R1: Zoom  •  HOME: Start"},
    {"help.music_right", "←→ / L1/R1: Track  •  HOME: Home",
     "←→ / L1/R1: Titel  •  HOME: Start"},
    {"help.osk_right", "D-Pad: Key  •  L1: Case  •  R1: Show/Hide",
     "Steuerkreuz: Taste  •  L1: Groß/Klein  •  R1: Anzeigen"},
    {"sd.expanding_title", "Expanding SD Card...", "SD-Karte wird erweitert..."},
    {"sd.expanding_desc",
     "Resizing FAT32 partition to full capacity. Please do not power off.",
     "FAT32-Partition wird auf volle Größe vergrößert. Bitte nicht ausschalten."},
    {"sd.preparing", "Preparing SD card resize...", "SD-Karten-Erweiterung wird vorbereitet..."},
    {"sd.wait", "Please do not turn off the device.", "Gerät bitte nicht ausschalten."},
    {"sd.long", "Large cards can take several minutes. The device is still working.",
     "Große Karten können einige Minuten dauern. Das Gerät arbeitet noch."},
    {"sd.elapsed", "Elapsed: ", "Dauer: "},
    {"sd.complete", "SD card resize complete!", "SD-Karte erfolgreich erweitert!"},
    {"inputtest.title", "TRIMUI SMART PRO S — INPUT TESTER", "TRIMUI SMART PRO S — TASTEN-TESTER"},
    {"inputtest.exit", "Hold SELECT + START to exit", "SELECT + START halten zum Beenden"},
    {"remap.title", "BUTTON REMAPPER", "TASTENBELEGUNG"},
    {"remap.prompt", "Press any controller button to bind...",
     "Beliebige Controller-Taste drücken..."},
    {"remap.reset", "Reset All to Default", "Alle auf Standard zurücksetzen"},
    {"remap.default", "Default", "Standard"},
    {"home.title", "Return to Home Screen?", "Zum Startbildschirm zurückkehren?"},
    {"home.desc", "Any open menu will be closed and you will return to the main XMB.",
     "Das Menü wird geschlossen und du kehrst zum Hauptbildschirm zurück."},
    {"home.ok", "OK", "OK"},
    {"home.cancel", "Cancel", "Abbrechen"},

    // Common
    {"common.on", "On", "An"},
    {"common.off", "Off", "Aus"},
    {"common.yes", "Yes", "Ja"},
    {"common.no", "No", "Nein"},
    {"common.active", "ACTIVE", "AKTIV"},
    {"common.installed", "Installed", "Installiert"},
    {"common.available", "Available", "Verfügbar"},
    {"common.next", "Next", "Weiter"},
    {"common.finish", "Finish & Launch PortalOS", "Fertig & PortalOS starten"},

    // Sub-screens
    {"cfw.cpu", "CPU Performance Profile", "CPU-Leistungsprofil"},
    {"cfw.fan", "Fan Mode (TSPS)", "Lüfter-Modus (TSPS)"},
    {"cfw.backend", "PPSSPP Graphics Backend", "PPSSPP Grafik-Backend"},
    {"cfw.res", "PPSSPP Render Resolution", "PPSSPP Render-Auflösung"},
    {"cfw.skip_cold", "Skip Coldboot", "Coldboot überspringen"},
    {"cfw.skip_game", "Skip Gameboot", "Gameboot überspringen"},
    {"cfw.pic1", "Game Background (PIC1.PNG)", "Spiel-Hintergrund (PIC1.PNG)"},
    {"cfw.monthly", "Monthly XMB Colors", "Monatliche XMB-Farben"},
    {"cfw.swap_xo", "Swap Confirm / Back", "Bestätigen / Zurück tauschen"},
    {"cfw.scraper", "Auto Boxart Scraper", "Auto-Titelbild-Scraper"},
    {"cfw.swap_ab_b", "B = Confirm (Swapped)", "B = Bestätigen (Getauscht)"},
    {"cfw.swap_ab_a", "A = Confirm (Default)", "A = Bestätigen (Standard)"},
    {"cfw.swap_xo_o", "O = Confirm (JP)", "O = Bestätigen (JP)"},
    {"cfw.swap_xo_x", "X = Confirm (EU/US)", "X = Bestätigen (EU/US)"},

    {"status.battery", "Show Battery Percentage", "Akku-Prozent in Zahlen anzeigen"},
    {"status.clock", "Clock Format", "Uhrzeit-Format"},
    {"status.clock_12", "12-Hour (AM/PM)", "12 Stunden (AM/PM)"},
    {"status.clock_24", "24-Hour", "24 Stunden"},
    {"status.cpu", "Show CPU Profile in Bar", "CPU-Profil in Leiste anzeigen"},
    {"status.btn_style", "Button Prompt Icons", "Tasten-Symbole (unten)"},
    {"status.btn_abxy", "Trimui (A / B / X / Y)", "Trimui (A / B / X / Y)"},
    {"status.btn_ps", "PlayStation (X / O / △ / □)", "PlayStation (X / O / △ / □)"},

    {"rgb.mode", "RGB Ring Mode", "RGB-Ring-Modus"},
    {"rgb.color", "RGB Color Preset", "RGB-Farbvorgabe"},
    {"rgb.brightness", "RGB Brightness", "RGB-Helligkeit"},
    {"fn.perf", "Toggle Performance Mode", "Leistungsmodus umschalten"},
    {"fn.rgb", "Toggle RGB Rings", "RGB-Ringe umschalten"},
    {"fn.fan", "Toggle Max Fan", "Max. Lüfter umschalten"},
    {"fn.mute", "Mute Audio", "Ton stumm"},
    {"fn.off", "Disabled", "Deaktiviert"},
    {"rgb.fn", "FN Switch Action", "FN-Schalter-Aktion"},

    {"wifi.title", "WI-FI SETTINGS", "WLAN-EINSTELLUNGEN"},
    {"wifi.rescan", "Rescan Wi-Fi Networks", "WLAN-Netzwerke neu suchen"},
    {"wifi.connected", "[CONNECTED]", "[VERBUNDEN]"},
    {"wifi.password", "Password: ", "Passwort: "},
    {"wifi.osk_hint", "Y: Show/Hide  •  Confirm: Key  •  OK: Connect",
     "Y: Anzeigen/Verbergen  •  Bestätigen: Taste  •  OK: Verbinden"},
    {"bt.title", "BLUETOOTH AUDIO", "BLUETOOTH-AUDIO"},
    {"bt.power", "Bluetooth Power", "Bluetooth-Strom"},
    {"bt.scan", "Scan Bluetooth Devices", "Bluetooth-Geräte suchen"},

    {"upd.title", "SYSTEM UPDATE (OTA)", "SYSTEM-UPDATE (OTA)"},
    {"upd.check", "Check for Updates", "Nach Updates suchen"},
    {"upd.download", "Download & Stage Update", "Update laden & vorbereiten"},
    {"upd.uptodate", "System is up to date!", "System ist auf dem neuesten Stand!"},
    {"upd.ready", "Ready to check GitHub Releases", "Bereit für GitHub-Releases-Prüfung"},
    {"upd.available", "Update Available: v", "Update verfügbar: v"},
    {"upd.press_confirm", "Press Confirm to check GitHub", "Bestätigen drücken für GitHub-Prüfung"},

    {"sys.software", "System Software", "Systemsoftware"},
    {"sys.hardware", "Hardware", "Hardware"},
    {"sys.mac", "MAC Address", "MAC-Adresse"},
    {"sys.ip", "IP Address", "IP-Adresse"},
    {"sys.wifi", "Wi-Fi", "WLAN"},
    {"sys.storage", "Storage", "Speicher"},

    {"music.title", "MUSIC PLAYER", "MUSIK-PLAYER"},
    {"music.paused", "PAUSED", "PAUSIERT"},
    {"music.playing", "NOW PLAYING", "WIEDERGABE LÄUFT"},

    {"tstore.title", "PORTALOS THEME STORE", "PORTALOS THEME STORE"},
    {"tstore.hint", "X / △: Refresh online catalog  •  Confirm: Install & Activate",
     "X / △: Online-Katalog aktualisieren  •  Bestätigen: Installieren & Aktivieren"},
    {"astore.title", "PORTALOS APP STORE", "PORTALOS APP STORE"},

    // Setup Wizard
    {"setup.welcome", "Welcome to PortalOS", "Willkommen bei PortalOS"},
    {"setup.step1", "Step 1/7 — Select Language", "Schritt 1/7 — Sprache wählen"},
    {"setup.step2", "Step 2/7 — Connect to Wi-Fi (Optional)",
     "Schritt 2/7 — Mit WLAN verbinden (Optional)"},
    {"setup.step3", "Step 3/7 — Check for System Updates",
     "Schritt 3/7 — Nach System-Updates suchen"},
    {"setup.step4", "Step 4/7 — Date, Time & Format", "Schritt 4/7 — Datum, Uhrzeit & Format"},
    {"setup.step5", "Step 5/7 — Choose Your Theme", "Schritt 5/7 — Theme auswählen"},
    {"setup.step6", "Step 6/7 — Optional Apps", "Schritt 6/7 — Optionale Apps"},
    {"setup.step4_note", "You can install or update any of these later in Store -> App Store.",
     "Du kannst diese Apps später jederzeit unter Store -> App Store nachinstallieren."},
    {"setup.step7", "Step 7/7 — Controls Overview", "Schritt 7/7 — Tastenbelegung"},
    {"setup.year", "Year", "Jahr"},
    {"setup.month", "Month", "Monat"},
    {"setup.day", "Day", "Tag"},
    {"setup.hour", "Hour", "Stunde"},
    {"setup.minute", "Minute", "Minute"},
    {"setup.clockfmt", "Clock Format", "Uhrzeit-Format"},

    // Controls overview (Trimui Smart Pro S only — no PC keys)
    {"ctrl.dpad", "D-Pad / Analog Stick", "Steuerkreuz / Analog-Stick"},
    {"ctrl.dpad_desc", "Navigate XMB & Lists", "XMB & Listen navigieren"},
    {"ctrl.confirm", "A (Confirm)", "A (Bestätigen)"},
    {"ctrl.confirm_desc", "Confirm / Launch Game / Play", "Bestätigen / Spiel starten / Play"},
    {"ctrl.cancel", "B (Back)", "B (Zurück)"},
    {"ctrl.cancel_desc", "Back / Close Overlay", "Zurück / Menü schließen"},
    {"ctrl.options", "X (Options)", "X (Optionen)"},
    {"ctrl.options_desc", "Scrape Cover / Refresh Store / Wallpaper",
     "Cover laden / Store aktualisieren / Hintergrund"},
    {"ctrl.lr", "L1 / R1", "L1 / R1"},
    {"ctrl.lr_desc", "Switch XMB Category", "XMB-Kategorie wechseln"},
    {"ctrl.vsh", "MENU / SELECT", "MENU / SELECT"},
    {"ctrl.vsh_desc", "Open VSH Quick Menu", "VSH-Schnellmenü öffnen"},
    {"ctrl.home", "HOME", "HOME"},
    {"ctrl.home_desc", "Return to Home / Pause In-Game", "Zum Startbildschirm / Spiel pausieren"},

    // VSH Menu
    {"vsh.title", "PORTALOS VSH MENU", "PORTALOS VSH-MENÜ"},
    {"vsh.cpu", "CPU PROFILE", "CPU-PROFIL"},
    {"vsh.fan", "FAN MODE", "LÜFTER-MODUS"},
    {"vsh.backend", "PPSSPP BACKEND", "PPSSPP-BACKEND"},
    {"vsh.res", "PPSSPP RESOLUTION", "PPSSPP-AUFLÖSUNG"},
    {"vsh.swap", "SWAP A / B", "A / B TAUSCHEN"},
    {"vsh.coldboot", "SKIP COLDBOOT", "COLDBOOT ÜBERSPRINGEN"},
    {"vsh.usb", "USB FILE TRANSFER", "USB-DATEIÜBERTRAGUNG"},
    {"vsh.usb_val", "Connect ->", "Verbinden ->"},
    {"vsh.usb_on", "Connected (MTP)", "Verbunden (MTP)"},
    {"vsh.reboot", "REBOOT DEVICE", "GERÄT NEU STARTEN"},
    {"vsh.reboot_val", "Restart ->", "Neustart ->"},
    {"vsh.shutdown", "SHUTDOWN DEVICE", "GERÄT AUSSCHALTEN"},
    {"vsh.shutdown_val", "Power Off ->", "Ausschalten ->"},
    {"vsh.exit", "EXIT VSH MENU", "VSH-MENÜ SCHLIESSEN"},
    {"vsh.enabled", "Enabled", "Aktiviert"},
    {"vsh.disabled", "Disabled", "Deaktiviert"},

    // App Store & My Apps
    {"help.install", "Install",
     "Installieren"},
    {"help.refresh", "Refresh",
     "Aktualisieren"},
    {"help.app_options", "Options",
     "Optionen"},
    {"help.close", "Close",
     "Schließen"},
    {"astore.loading", "Loading the catalog...",
     "Katalog wird geladen..."},
    {"astore.offline", "Online catalog not reachable: showing the saved list",
     "Online-Katalog nicht erreichbar: gespeicherte Liste"},
    {"astore.count", "apps",
     "Apps"},
    {"astore.empty", "The catalog is empty.",
     "Der Katalog ist leer."},
    {"astore.update", "Update v",
     "Update v"},
    {"astore.soon", "Coming soon",
     "Bald verfügbar"},
    {"astore.needs", "Needs PortalOS ",
     "Benötigt PortalOS "},
    {"astore.working", "Please wait...",
     "Bitte warten..."},
    {"appcat.games", "Games", "Spiele"},
    {"appcat.emulation", "Emulation", "Emulation"},
    {"appcat.media", "Media", "Medien"},
    {"appcat.rom-management", "ROM Management", "ROM-Verwaltung"},
    {"appcat.streaming", "Streaming", "Streaming"},
    {"appcat.tools", "Tools", "Werkzeuge"},
    {"appcat.file-transfer", "File Transfer", "Dateiübertragung"},
    {"appcat.sync", "Sync", "Synchronisation"},
    {"appcat.developer-tools", "Developer Tools", "Entwickler-Tools"},
    {"apps.title", "MY APPS",
     "MEINE APPS"},
    {"apps.hint", "Confirm: open an app, or switch a service on/off",
     "Bestätigen: App öffnen bzw. Dienst ein-/ausschalten"},
    {"apps.running", "Running",
     "Läuft"},
    {"apps.stopped", "Off",
     "Aus"},
    {"apps.builtin", "Built-in",
     "Eingebaut"},
    {"apps.legacy", "Old version",
     "Alte Version"},
    {"apps.legacy_hint", "From the old store: install the new version from the App Store (see Options)",
     "Aus dem alten Store: neue Version im App Store installieren (siehe Optionen)"},
    {"apps.external", "TrimUI app",
     "TrimUI-App"},
    {"apps.no_network", "No network: connect to Wi-Fi",
     "Kein Netzwerk: mit WLAN verbinden"},
    {"apps.input_tester", "Input Tester",
     "Eingabetest"},
    {"apps.input_tester_sub", "Test all buttons, sticks & triggers (hold SELECT + START to exit)",
     "Alle Tasten, Sticks & Trigger testen (SELECT + START halten zum Beenden)"},
    {"apps.keymapper", "Button Remapper",
     "Tastenbelegung"},
    {"apps.keymapper_sub", "Change which button does what",
     "Tasten neu belegen"},
    {"apps.menu_update", "Update to v",
     "Aktualisieren auf v"},
    {"apps.menu_start", "Start service",
     "Dienst starten"},
    {"apps.menu_stop", "Stop service",
     "Dienst stoppen"},
    {"apps.menu_autostart", "Start at boot",
     "Beim Systemstart starten"},
    {"apps.menu_uninstall", "Uninstall",
     "Deinstallieren"},
    {"apps.menu_show_store", "Show the new version in the App Store",
     "Neue Version im App Store zeigen"},
    {"apps.menu_remove_old", "Remove old version",
     "Alte Version entfernen"},
    {"apps.menu_confirm", "Press again to confirm",
     "Zum Bestätigen erneut drücken"},
    {"apps.no_options", "No options for this app",
     "Keine Optionen für diese App"},
    {"toast.app_installed", "Installed: ",
     "Installiert: "},
    {"toast.app_updated", "Updated: ",
     "Aktualisiert: "},
    {"toast.app_removed", "Removed: ",
     "Entfernt: "},
    {"toast.app_failed", "Failed: ",
     "Fehlgeschlagen: "},
    {"toast.app_queued", "Installing: ",
     "Wird installiert: "},
    {"toast.app_wait", "Please wait until the current installation is done",
     "Bitte warten, bis die laufende Installation fertig ist"},
    {"toast.app_soon", "This app is not available yet",
     "Diese App ist noch nicht verfügbar"},
    {"toast.svc_started", "Started: ",
     "Gestartet: "},
    {"toast.svc_stopped", "Stopped: ",
     "Gestoppt: "},
    {"setup.no_apps", "No apps to offer right now. You can install apps later in Store -> App Store.",
     "Gerade keine Apps verfügbar. Apps kannst du später unter Store -> App Store installieren."},

    // Toasts
    {"toast.audio_preview", "Audio Preview: ", "Audio-Vorschau: "},
    {"toast.mpv_err", "mpv not found or playback failed",
     "mpv nicht gefunden oder Wiedergabe fehlgeschlagen"},
    {"toast.wifi_done", "Wi-Fi scan complete", "WLAN-Scan abgeschlossen"},
    {"toast.bt_done", "Bluetooth scan complete", "Bluetooth-Scan abgeschlossen"},
    {"toast.remap_saved", "Mapping saved (BTN ", "Belegung gespeichert (BTN "},
    {"toast.remap_reset", "Key mapping reset to default",
     "Tastenbelegung auf Standard zurückgesetzt"},
    {"toast.mtp_on", "USB file transfer on: connect a USB-C cable to your PC",
     "USB-Dateiübertragung an: USB-C-Kabel mit dem PC verbinden"},
    {"toast.mtp_off", "USB file transfer off", "USB-Dateiübertragung aus"},
    {"toast.mtp_missing", "USB file transfer is not installed (bin/umtprd missing)",
     "USB-Dateiübertragung nicht installiert (bin/umtprd fehlt)"},
    {"toast.mtp_err", "USB file transfer could not be started", "USB-Dateiübertragung konnte nicht gestartet werden"},
    {"toast.wallpaper", "Set as XMB background wallpaper", "Als XMB-Hintergrundbild festgelegt"},
    {"toast.theme_ok", "Theme activated: ", "Theme aktiviert: "},
    {"toast.theme_err", "Theme installation failed", "Theme-Installation fehlgeschlagen"},
    {"toast.tstore_ref", "Theme Store catalog refreshed", "Theme-Store-Katalog aktualisiert"},
    {"toast.astore_ref", "App Store catalog refreshed", "App-Store-Katalog aktualisiert"},
    {"toast.cover_ok", "Cover downloaded: ", "Titelbild geladen: "},
    {"toast.cover_none", "No cover found for: ", "Kein Titelbild gefunden für: "},
    {"toast.refreshed", "Libraries refreshed", "Bibliotheken aktualisiert"},
    {"toast.no_ppsspp", "PPSSPP not found on PC", "Kein PPSSPP auf PC gefunden"},
};

constexpr int kLangCount = static_cast<int>(Language::Count);
std::array<std::unordered_map<std::string, std::string>, kLangCount> g_tables;

void load_lang_file(int idx, const std::string& path) {
  std::ifstream in(path);
  if (!in.is_open()) return;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    const auto eq = line.find('=');
    if (eq == std::string::npos || eq == 0) continue;
    std::string k = line.substr(0, eq);
    std::string v = line.substr(eq + 1);
    g_tables[idx][std::move(k)] = std::move(v);
  }
}

}  // namespace

void init_i18n(const std::string& assets_root) {
  for (int i = 0; i < kLangCount; ++i) {
    g_tables[i].clear();
    const std::string code = language_code(static_cast<Language>(i));
    load_lang_file(i, assets_root + "/lang/" + code + ".lang");
  }
}

const char* tr(Language lang, const char* key) {
  if (!key) return "";
  const int idx = static_cast<int>(lang);
  if (idx >= 0 && idx < kLangCount) {
    const auto& tbl = g_tables[idx];
    const auto it = tbl.find(key);
    if (it != tbl.end() && !it->second.empty()) {
      return it->second.c_str();
    }
  }
  for (const auto& e : kStrings) {
    if (std::strcmp(e.key, key) == 0) {
      return (lang == Language::German) ? e.de : e.en;
    }
  }
  return key;
}

}  // namespace portal
