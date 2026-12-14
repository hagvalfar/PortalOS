#include "core/i18n.hpp"

#include <cstring>
#include <string_view>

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
    {"set.cfw", "PortalOS CFW Settings", "PortalOS CFW-Einstellungen"},
    {"set.cfw_sub", "CPU, Fan, PPSSPP, Coldboot & X/O", "CPU, Lüfter, PPSSPP, Coldboot & X/O"},
    {"set.rgb", "RGB Rings & FN Button", "RGB-Ringe & FN-Taste"},
    {"set.rgb_sub", "Joystick LEDs, brightness & FN switch action",
     "Joystick-LEDs, Helligkeit & FN-Schalter"},
    {"set.lang", "Language", "Sprache"},
    {"set.lang_sub", "Switch system language (English / German)",
     "Systemsprache wechseln (Deutsch / Englisch)"},
    {"set.status", "Status Bar & Clock", "Statusleiste & Uhrzeit"},
    {"set.status_sub", "12h/24h clock & battery percentage display",
     "12h/24h-Uhrzeit & Akku-Prozentanzeige"},
    {"set.setup", "Run First-Time Setup", "Ersteinrichtung wiederholen"},
    {"set.setup_sub", "Language, Wi-Fi, updates, date/time, theme & apps",
     "Sprache, WLAN, Updates, Datum/Uhrzeit, Theme & Apps"},
    {"set.wifi", "Wi-Fi Settings", "WLAN-Einstellungen"},
    {"set.wifi_sub", "Scan & connect to wireless networks",
     "WLAN-Netzwerke suchen & verbinden"},
    {"set.bt", "Bluetooth Audio", "Bluetooth-Audio"},
    {"set.bt_sub", "Pair & connect wireless headphones/speakers",
     "Kopfhörer & Lautsprecher verbinden"},
    {"set.update", "System Update", "System-Update"},
    {"set.update_sub", "Check GitHub repository for PortalOS updates",
     "GitHub-Repository nach PortalOS-Updates durchsuchen"},
    {"set.rescan", "Rescan Media & Games", "Medien & Spiele neu scannen"},
    {"set.rescan_sub", "Refresh games, apps, photos, music & videos",
     "Aktualisiert Spiele, Apps, Bilder, Musik & Videos"},
    {"set.sysinfo", "System Information", "Systeminformationen"},
    {"set.sysinfo_sub", "PortalOS 0.1.0 • Trimui Smart Pro S (TG5050)",
     "PortalOS 0.1.0 • Trimui Smart Pro S (TG5050)"},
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
    {"store.apps", "App Store (PortMaster & Apps)", "App Store (PortMaster & Apps)"},
    {"store.apps_sub", "Install PortMaster, RetroArch & homebrew apps",
     "PortMaster, RetroArch & Homebrew-Apps installieren"},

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
    {"help.sub_right", "↑↓: Navigate  •  MENU: VSH  •  HOME: Home",
     "↑↓: Navigieren  •  MENU: VSH  •  HOME: Start"},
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
    {"inputtest.title", "INPUT TESTER", "TASTEN-TESTER"},
    {"inputtest.exit", "Hold SELECT + START (or F10) to exit",
     "SELECT + START halten (oder F10) zum Beenden"},
    {"remap.title", "BUTTON REMAPPER", "TASTENBELEGUNG"},
    {"remap.prompt", "Press any controller button to bind...",
     "Beliebige Controller-Taste drücken..."},
    {"remap.reset", "Reset All to Default", "Alle auf Standard zurücksetzen"},
    {"remap.default", "Default", "Standard"},
    {"home.title", "Return to Home Screen?", "Zum Startbildschirm zurückkehren?"},
    {"home.desc", "Any open menu will be closed and you will return to the main XMB.",
     "Das aktuelle Menü wird geschlossen und du kehrst zum Hauptbildschirm zurück."},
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
    {"cfw.title", "PORTALOS CFW SETTINGS (ARK-STYLE)", "PORTALOS CFW-EINSTELLUNGEN (ARK-STYLE)"},
    {"status.title", "STATUS BAR & CLOCK", "STATUSLEISTE & UHRZEIT"},
    {"rgb.title", "RGB RINGS & FN BUTTON", "RGB-RINGE & FN-TASTE"},
    {"lang.title", "SYSTEM LANGUAGE", "SYSTEMSPRACHE"},
    {"wifi.title", "WI-FI SETTINGS", "WLAN-EINSTELLUNGEN"},
    {"bt.title", "BLUETOOTH AUDIO", "BLUETOOTH-AUDIO"},
    {"upd.title", "SYSTEM UPDATE (OTA)", "SYSTEM-UPDATE (OTA)"},
    {"tstore.title", "PORTALOS THEME STORE", "PORTALOS THEME STORE"},
    {"tstore.hint", "Triangle/T: Refresh online catalog  •  Confirm: Install & Activate",
     "Dreieck/T: Online-Katalog aktualisieren  •  Bestätigen: Installieren & Aktivieren"},
    {"astore.title", "PORTALOS APP STORE", "PORTALOS APP STORE"},
    {"astore.hint", "Triangle/T: Refresh online catalog  •  Confirm: Install App / PortMaster",
     "Dreieck/T: Online-Katalog aktualisieren  •  Bestätigen: App / PortMaster installieren"},

    // Setup Wizard
    {"setup.welcome", "Welcome to PortalOS", "Willkommen bei PortalOS"},
    {"setup.step1", "Step 1/7 — Select Language", "Schritt 1/7 — Sprache wählen"},
    {"setup.step2", "Step 2/7 — Connect to Wi-Fi (Optional)",
     "Schritt 2/7 — Mit WLAN verbinden (Optional)"},
    {"setup.step3", "Step 3/7 — Check for System Updates",
     "Schritt 3/7 — Nach System-Updates suchen"},
    {"setup.step4", "Step 4/7 — Date, Time & Format", "Schritt 4/7 — Datum, Uhrzeit & Format"},
    {"setup.step5", "Step 5/7 — Choose Your Theme", "Schritt 5/7 — Theme auswählen"},
    {"setup.step6", "Step 6/7 — Optional Apps (PortMaster, RetroArch...)",
     "Schritt 6/7 — Optionale Apps (PortMaster, RetroArch...)"},
    {"setup.step4_note", "You can install or update any of these later in Store -> App Store.",
     "Du kannst diese Apps später jederzeit unter Store -> App Store nachinstallieren."},
    {"setup.step7", "Step 7/7 — Controls Overview", "Schritt 7/7 — Tastenbelegung"},
};

}  // namespace

const char* tr(Language lang, const char* key) {
  if (!key) return "";
  for (const auto& e : kStrings) {
    if (std::strcmp(e.key, key) == 0) {
      return (lang == Language::German) ? e.de : e.en;
    }
  }
  return key;
}

}  // namespace portal
