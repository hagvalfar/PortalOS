# PortalOS AI Handout — Stand `v0.53.2` (in Test) & Zielplan

**Erstellt:** 2026-12-17, fortgeschrieben 2026-12-18 spätabends  
**Aktueller Release-Stand:** `v0.51.3` (auf GitHub; *Latest* ist `v0.51.2`). `v0.52.0` wurde **nie veröffentlicht**, der Nutzer hat die Version auf **`0.53.2`** gesetzt.  
**App-Store-Katalog (`PortalOS-Apps`):** 25 Apps  
**Version im Code:** `0.53.2` (`CMakeLists.txt`, `src/core/network.hpp`), noch kein Tag/Release  
**Lokaler Projektordner:** `/home/jack/Documents/PortalOS`

---

## 0000a. Nachtrag 2026-12-19 nachts — ROMs in Unterordnern (nicht veröffentlicht)

Nutzerwunsch: Spiele auch in Unterordnern finden (`Roms/GBA/Pokemon/…`). Alles nur lokal committet, nichts gepusht.

- **PortalOS `a303c6f`:** `scan_retro_libraries()` sucht bis 3 Ebenen unter dem System-Ordner (ein Durchgang pro Ordner), überspringt versteckte Ordner und `Imgs`/`media`/`images`/`boxart`/`covers`, blendet von `.m3u` genannte Discs aus. Neue Funktion `retro_system_folder()` (Ordner direkt unter `Roms/`), benutzt vom Cover-Scraper (`Imgs/GBA/`, nicht `Imgs/Pokemon/`); `launch_retro.sh` wählt den Rahmen ebenso nach dem Ordner unter `Roms/`. Cover auch in `Imgs/` neben der ROM im Unterordner. Test `test_retro_subfolders` in `tests/test_core.cpp`.
- **PortalOS-Apps `ef663ac`:** DraStic **1.0.1** und Flycast **2.7.0.1**: `list_roms()` (busybox `find -maxdepth 4`, Fallback auf die oberste Ebene ohne `find`). Zips in `build/aarch64/`, **noch kein Release, Katalog unverändert**. EasyRPG (`Roms/RPG2000/<Spiel>/`) sucht weiter nur eine Ebene.
- **Per MTP kopiert (Rückkopie + `cmp` ok), Gerätetest offen:** Brick: `bin/portal-xmb` (tg3040-Build), `launch_retro.sh`. Smart Pro S: `bin/portal-xmb` (tg5050-Build), `launch_retro.sh`, `apps/drastic/launch.sh` + `app.json` (1.0.1). Flycast ist auf keinem der beiden installiert.

## 000. Nachtrag 2026-12-18 nachts — neuester Stand: `v0.53.3`

**Achtung, die Angaben weiter unten sind teilweise veraltet:** `v0.53.2` wurde am 2026-12-18 um 16:03 auf GitHub veröffentlicht (Tag auf `d50de9d`, *Latest*). Die folgenden Änderungen kamen danach und wurden auf Wunsch des Nutzers als **`v0.53.3`** veröffentlicht: Push, Tag `v0.53.3` (CI baut die OTAs, das Release wird *Latest*), lokal gebaute SD-Images `PortalOS-v0.53.3-*.img.xz` plus `SHA256SUMS-v0.53.3-images.txt` ins Release hochgeladen, Website (`build-site.sh --publish`) und GitHub-Wiki aktualisiert. Version im Code: `0.53.3`.

- **WLAN TG5050:** Der Auto-Reconnect in `portal-powerd` (`stop_foreign_wpa_supplicant`, `ensure_wifi_up`, Commit `f4d7349`) war hinter `PORTAL_TARGET_A133P` versteckt und lief nur auf TG5040/TG3040. Jetzt unter `PORTAL_TARGET_TRIMUI` (auch `append_log`/`kLogDir`). Die Kopfzeile von PortalRetro wertet `operstate=unknown` plus `carrier=1` als verbunden. **Gerätetest auf dem Smart Pro S offen.**
- **System-Tab PortalRetro:** neu sortiert (2 Spalten, 12 Kacheln): WLAN · Bluetooth, Themes · Oberfläche & Musik, Steuerung · Beleuchtung, **Spiele & RetroArch** (neu, `SettingsEntry::Games`) · Leistung, Update · Speicher, System (jetzt mit Uhr/Zeitzone/Zeitabgleich) · **Ein/Aus** (neu, `SettingsEntry::Power`, Seite mit Neustart/Ausschalten über `power_pending_`). Das XMB ist unverändert. Ein Bug ist behoben: In der letzten Reihe sprang das Raster eine Reihe hoch. Der Nutzer wollte ausdrücklich das 2-Spalten-Raster behalten (eine Variante mit Bereichs-Überschriften hat er abgelehnt).
- **Hintergrundmusik in Stilen:** `assets/retro_bgm/<stil>/<stil>_NN.ogg`: `zen` (die alten 20, unverändert verschoben), `snes` (30, „Retro Games 16Bit“), `gb` (30, „GB/GBC Retro“), `psx` (20, „PSX Retro“). Config `retro_bgm_style` = zen|snes|gb|psx|mix|custom, die Zeile „Musik-Stil“ steht in *Oberfläche & Musik*. `custom` spielt `<SD>/BGM/` (rekursiv, wird vor jedem Track neu gelesen; ist der Ordner leer, kommt zen). `synth.c` ist stark erweitert: Archetypen je Stil, 3/4 und 6/8, Swing, GB-Kanäle mit echten Frequenzregistern, Echo (SNES) und Hall (PSX). Zen ist byte-identisch geblieben, geprüft. Alle Pegel liegen bei etwa −16,5 dB. Stil-Vorbilder laut Nutzer: Chrono Trigger, Secret of Mana, Terranigma, FF6, Zelda SNES, F-Zero / Pokémon, Kirby, Mario, Tetris, Wario, Mystic Quest / Grandia, FF7–9, Tales of Phantasia, Banjo-Kazooie, Tomb Raider. **Nur Stil, keine Melodien übernommen.** `runportal.sh` (alle 3 Geräte) löscht beim Boot die alten `assets/retro_bgm/retro_NN.ogg`. **Gerätetest offen:** OGG-Wiedergabe mit dem SDL2_mixer der Firmware (siehe unten), Lautstärke, Wechsel des Stils.
- **Wiki:** neue Seite `wiki/PortalRetro-Background-Music.md` (Stile, eigener Ordner `BGM`, Format-/Längen-Vorgaben, ffmpeg-Befehle) plus Eintrag in der Sidebar; `PortalRetro.md`, README, Home, Roadmap und Patchnotes auf die neuen Seitennamen angepasst.
- OTA wird mit der Musik größer (~36 MB statt 7 MB für `retro_bgm`).
- **Knacken behoben (Commit `3b7d48e`), auf Brick und Smart Pro S per OTA getestet: „Knacken ist weg“.** TG5050: `runportal.sh` hält den Verstärker jetzt aus, bis 0,3 s nach dem ersten Bild (wie die Brick). Alle Geräte: `portal-powerd` schaltet den Verstärker vor dem Standby aus und 250 ms nach dem Aufwachen wieder ein. Das OTA 0.53.2 mit allen Änderungen ist auf Brick und Smart Pro S installiert. Noch zu bestätigen sind dort die Hintergrundmusik/Musik-Stile, das WLAN-Reconnect und das WLAN-Symbol auf dem TG5050. TG5040 ist nicht getestet.

## 0000. Übergabe 2026-12-18 spätabends — hier weitermachen

**Regeln (unverändert):** nur lokal committen; Push, Website-Veröffentlichung, Wiki-Sync, Tag und Release nur mit Freigabe des Nutzers; Release-Zips nie ersetzen (Version erhöhen); *Latest* erst nach Gerätetest; `dist/` und `build/` nie committen; keine persönlichen Daten an externe Dienste; **nie `gio mount -u`** auf dem Handheld (bei MTP-Problemen den Nutzer bitten, MTP am Gerät aus- und wieder einzuschalten). Antworten an den Nutzer auf Deutsch.

**Letzte Anweisung des Nutzers:** „Nein, passe wieder alles lokal an (Repo, Webseite, Wiki), schreibe eine Übergabe, erstelle aber ein OTA-Paket; wir sind jetzt bei 0.53.2.“ → **Nichts auf Geräte kopiert**, nichts gepusht.

### Stand der Geräte
- **Brick:** hat das OTA 0.52.0 vom Nachmittag. Per MTP zusätzlich kopiert: der Launcher von Commit `1fdf663` (Rahmen auf Root-Ebene `PortalOS/assets/retro_frames/*.png`) und `portal-xmb` mit dem mehrsprachigen Scraper. Die Rahmen sind vom Nutzer bestätigt („Ja die Rahmen passen“), die Hotkeys auch. Der Scraper ist auf dem Gerät noch nicht getestet. Auf der Karte liegen alte Root-Rahmen; das neue OTA bringt `retro_frames/1024x768/` und den passenden Launcher mit (die alten Dateien schaden nicht).
- **Smart Pro / Smart Pro S:** nichts Neues installiert.

### OTA-Pakete 0.53.2 (lokal, `dist/`, nicht committet, nicht hochgeladen)
| Datei | Größe | SHA-256 |
|---|---|---|
| `dist/PortalOS-TG3040-OTA.tar.gz` | 16 MB | `9f595fcb7175e0ca8c8b3c0eff980bc40aed74feae2734af267ab91b1e43776d` |
| `dist/PortalOS-TG5040-OTA.tar.gz` | 16 MB | `709758303432d375f895e0fc5fd902f629c5ae62607c78d578c527b60e224ad8` |
| `dist/PortalOS-TG5050-OTA.tar.gz` | 15 MB | `56cfa81b9ba248c168f0b903111b0afc3d1e2f176952ed25c5887485bc9ba538` |

Alle drei bestehen `scripts/test-ota-package.sh`; `portal-xmb` meldet `0.53.2`. Sie enthalten die Musik (`assets/retro_bgm/`), die Rahmen pro Auflösung und den gemeinsamen `launch_retro.sh`. Gebaut mit `PORTAL_DEVICE=<tg3040|tg5040|tg5050> ./scripts/build-ota-package.sh`.

**Installation ohne Release** (so lief es auf dem Brick): `<SD>/PortalOS/updates/pending_ota.tar.gz` und `pending_version.txt` (Inhalt `0.53.2`) per MTP sicher kopieren (`gio copy` nach `.new`, dann `gio remove` und `gio rename`, danach zurückkopieren und mit `cmp` prüfen); `runportal.sh` (`apply_pending_ota`) installiert beim nächsten Start. Für Releases die Dateien versioniert hochladen und nie vorhandene Assets ersetzen.

**Die SD-Images in `dist/` sind veraltet** (0.52.0, ohne Rahmen, Hotkeys, Scraper und Musik) → vor einem Release neu bauen (`scripts/build-sd-image*.sh`) und als `v0.53.2` benennen.

### Was seit Abschnitt 000 dazukam (alles committet)
| Thema | Ergebnis | Commit |
|---|---|---|
| Rahmen + Hotkeys (Brick) | `scripts/gen-retro-frames.sh`; `launch_retro.sh` hängt pro Start ein Overlay an, schaltet TrimUI-Core-Overrides und Shader ab, nutzt Integer-Skalierung mit quadratischen Pixeln (eigener Viewport `aspect_ratio_index=23` wird auf dem Brick gedreht und abgeschnitten). Hotkeys: SELECT (btn 4) + START/R1/L1/Rechts/Links, R2/L2 über Achsen +5/+4. MENU öffnet das RetroArch-Menü (F1 von `trimui_inputd`). | `0f2b185`, `8a1e527`, `1fdf663` |
| Mehrsprachiger Scraper | siehe Abschnitt „Cover-Scraper mehrsprachig“ unten | `329ea5a` |
| Smart Pro / Smart Pro S | Rahmen in 1280×720 (auch Master System), Retro-Start über RetroArch in PortalRetro, RetroArch-Optionen auf der *Leistung*-Seite | `0ae40bd` |
| Hintergrundmusik | 20 eigene Tracks, Zufall, an/aus, Lautstärke, nächster Titel | `cdc5f35` |
| Version, Doku | 0.53.2 überall; Website-Karten (Musik, Hotkeys, Smart-Pro-Rahmen, mehrsprachige Cover), README, Wiki (Home, PortalRetro mit Rahmen-Tabelle für beide Auflösungen, Roadmap), Patchnotes, diese Übergabe | Commit „Version 0.53.2 …“ |

### Recherche PS2- und Decomp-Ports (Frage des Nutzers, beantwortet)
- Offizieller PortMaster-Katalog: `https://github.com/PortsMaster/PortMaster-New/releases/latest/download/ports.json` (1545 Ports). Einziger PS2-Port: **Need for Speed Hot Pursuit 2** (`nfshp2.zip`), **armhf** (32-Bit). Ob die TrimUI-Firmware 32-Bit-Bibliotheken hat, ist fraglich.
- Decomps im Katalog als aarch64: Perfect Dark, Starship (Star Fox 64), Rez, Sonic 1/2/CD/Mania. Sie kommen über PortMaster (schon im App Store). Requirement-Tags enthalten teils `!trimui`. Ship of Harkinian ist nicht im Katalog.
- Die Liste auf heldgames.com nennt keine Repos und hat keinen Feed. Inoffizielle H700-Ports (Sunshine, Galaxy …) haben keinen Katalog und sind rechtlich grau.
- **Empfehlung an den Nutzer:** kein eigener Store. Möglich wäre, selbst beschaffte Port-Zips automatisch zu installieren (PortMasters `autoinstall`-Ordner). Der Nutzer hat dazu noch nicht entschieden.

### Offen (Reihenfolge)
1. **Gerätetest 0.53.2 auf dem Brick** (OTA aus `dist/`):
   - Hintergrundmusik: Kann das Firmware-SDL2_mixer OGG? Wenn nicht, steht in `portal.log` die Zeile `[PortalOS] bgm: …`; dann die Tracks in `scripts/gen-retro-bgm.sh` als MP3 kodieren (`Mix_LoadMUS`) oder als WAV mit niedriger Rate.
   - Lautstärke und *Nächster Titel*; Pause bei Musikplayer und Spielstart.
   - Scraper mit deutschen Namen (WLAN, GitHub-Limit 60 Anfragen pro Stunde ohne Login).
   - Rahmen aus `retro_frames/1024x768/` (Log-Zeile `[launch_retro] frame: …`).
2. **Gerätetest Smart Pro / Smart Pro S:**
   - PortalRetro als Boot-Interface.
   - Retro-Spiel starten: läuft es über `launch_retro.sh` mit `PORTAL_SCREEN=1280x720`, sitzen die Rahmen?
   - Hotkey-Button-IDs prüfen (auf dem Brick: SDL „Xbox 360 Controller“, BACK=4, START=6, LB=9, RB=10).
   - Musik.
3. RTP 2000/2003/VX/VX Ace aus dem Katalog; Ao Oni mit RTP XP.
4. Neue SD-Images 0.53.2 bauen, flashen und auf allen drei Geräten booten.
5. Erst danach und nur mit Freigabe:
   - Push und Website (`scripts/build-site.sh --publish`).
   - Wiki-Sync (das Wiki liegt unter `wiki/`).
   - Tag `v0.53.2`, Release mit Images und OTAs; *Latest* erst nach dem Gerätetest.
   - GitHub-About-Text eintragen.

### Wichtige Dateien (neu in diesem Abschnitt)
- `scripts/gen-retro-frames.sh` → `assets/retro_frames/{1024x768,1280x720}/<sys>.png|.cfg`
- `target/tg3040/launch_retro.sh` (tg5040 und tg5050 sind Symlinks darauf)
- `scripts/retro-bgm/synth.c` + `scripts/gen-retro-bgm.sh` → `assets/retro_bgm/retro_01..20.ogg`
- `src/ui/xmb.cpp`: `update_bgm()`, `stop_bgm()`, Rahmen- und Hotkey-Zeilen, Musik-Zeilen in *Display & Clock*
- `src/media/psp_scanner.cpp`: `best_thumbnail_name()`, `thumbnail_index()`
- Config: `ra_frames`, `ra_hotkeys`, `retro_bgm`, `retro_bgm_volume`

---

## 000. Stand 2026-12-18 abends (überholt durch 0000)

Alles **lokal committet, nicht gepusht, nichts veröffentlicht** (Website nicht nach `gh-pages`, kein Release). Regeln unverändert: nur lokal committen; Push/Release nur mit Freigabe; Release-Zips nie ersetzen (Version erhöhen); *Latest* erst nach Gerätetest; `dist/`/`build/` nie committen; keine persönlichen Daten an externe Dienste; **nie `gio mount -u`** auf dem Handheld (bei MTP-Problemen Nutzer bitten, MTP am Gerät aus/an zu schalten).

### Erledigt heute

| Thema | Ergebnis | Commits |
|---|---|---|
| mkxp-z 2.4.2.12–2.4.2.22 | Uranium läuft auf dem Smart Pro: Grafik ok (Sandweg, keine Streifen), Sprechblasen ok, **45–49 FPS** auf der Karte, Peak **107 MB RSS**, ~690 MB frei, kein Swap, Menü (`portal-xmb`) läuft während des Spiels nicht. Vom Nutzer auf dem Gerät bestätigt („FPS war sehr gut“). | Apps `9395d8e`…`5f22d1f` |
| mkxp-z experimentell | `app.json` 2.4.2.22: Name „mkxp-z (RPG Maker XP/VX) · experimental/experimentell“, Beschreibung beginnt mit „EXPERIMENTAL/EXPERIMENTELL: Nicht jedes Spiel läuft …“ | Apps `c007758` |
| PortalRetro Cover-Scraper | 12 Systeme (GB, GBC, GBA, NES, SNES, PSX, MD, MS, GG, SEGACD, AMIGA, PCE) nach `/Imgs/<system>/`, Regionen USA/Europe/World/Japan probiert; Thumbnails jetzt aus dem libretro-thumbnails-Archiv auf GitHub (alter Server antwortet nicht). Arcade ohne Cover. | `22d0f4b` |
| PortalRetro Gameboot + Jingle | Eigener Ladebildschirm (Cover, Titel, Konsole, Block-Fortschrittsbalken, Theme-Farben) + `assets/sounds/retro_launch.wav` (Lautstärke an `launch.wav` angeglichen). XMB behält PSP-Gameboot. PC-Preview `brick-gameboot`. | `bf94207` |
| Patchnotes | v0.52.0-Entwurf: mkxp-z 2.4.2.22, Cover für alle Konsolen, eigener Ladebildschirm | `de15578` u. a. |
| Neue Screenshots | 14 Stück in `docs/screenshots/retro-*.png` (12× Brick 1024×768, 2× 1280×720 `retro-wide-*`), alle Themes abwechselnd. **Spieletitel erfunden, Cover mit ImageMagick erzeugt** (keine Marken). | `8265feb` |
| Website | `site/index.html` komplett neu: Hero „Two home screens“, Smart-Pro-Karussell, Brick-SVG-Mockup mit 4:3-Karussell, 12 PortalRetro-Karten, 15 Theme-Swatches (Farben aus `brick_theme.cpp`), RPG-Maker-Sektion mit **Experimentell-Warnung**, 16 App-Kacheln (Sync, OldBits Hub, PortMaster …), Shortcut-Tabellen, 21 Bootscreens. `scripts/build-site.sh` kopiert jetzt alle `docs/img/*.png`. Lokal mit Chrome headless gerendert und geprüft. **Nicht veröffentlicht** (`--publish` nur mit Freigabe). | `8265feb` |
| README | Neu: zwei Oberflächen, PortalRetro-Screenshots, RPG Maker XP (experimentell), Sync, OldBits Hub, 25 Apps, Shortcuts, Installation v0.52.0, Roadmap | `1fac08c` |
| Wiki | Neu: `PortalRetro.md` (Tabs, Systeme/Ordner/Cores, Cover, Themes, Steuerung), `OldBits-Hub.md`. Überarbeitet: `Controls-and-Usage.md` (jetzt „Controls, Shortcuts & Daily Usage“ mit kompletter Shortcut-Übersicht), `MKXP-Z.md` (Experimentell-Hinweis, vsync false, Preload-Tabelle, getestete Spiele, Steuerung, FPS/Speicher-Diagnose), `Roadmap.md` (v0.52.0 in Test, offene Gerätetests, Next-up PortalRetro/RPG Maker/Media), `Home.md`, `_Sidebar.md`, `User-wanted-apps.md` (OldBits ✅, PPSSPP Brick ✅), `App-Store-and-Packaging.md`, `RPG-Maker-Catalog.md` (RTP-Tab), `PortalOS-Sync.md` (1.1.1) | `1fac08c` |
| Version | `0.51.3` → **`0.52.0`** in `CMakeLists.txt` und `src/core/network.hpp` (für die SD-Images) | siehe Commit „Version 0.52.0“ |
| SD-Images | lokal nach `dist/` gebaut (nicht committet, nicht hochgeladen), siehe unten | — |

### Cover-Scraper mehrsprachig (2026-12-18 nachmittags)
Problem (Gerätetest): deutsche ROM-Namen bekamen kein Cover. Jetzt (`src/media/psp_scanner.cpp`): `thumbnail_index()` lädt per GitHub-API (2 Requests/System: Root-Tree → `Named_Boxarts`-Tree) alle Namen, Cache `cache/thumb-index/<repo>.txt` 14 Tage; `best_thumbnail_name()` vergleicht Wortlisten (Akzente/Umlaute weg, ()/[] weg, edition/edicion/versione/… = version; 2. Durchgang übersetzt Farbwörter DE/FR/ES/IT/PL → EN), Bonus für Region aus dem ROM-Namen (auch GoodTools `(G)` …), Abzug für Beta/Proto/Hack. GB↔GBC werden beide durchsucht. Danach alte Rate-Kandidaten als Fallback. Not-found-Marker umbenannt (`.notfound2`, `.notfound-gh2`) → alte Fehlschläge werden einmal neu versucht. Tests in `tests/test_core.cpp`; PC-Abgleich mit den echten ROM-Namen der Brick (33 Stück) alle korrekt. `portal-xmb` (tg3040) per MTP kopiert + `cmp`; Gerätetest steht aus. GitHub-API-Limit ohne Login: 60 Requests/Stunde (13 Systeme × 2 = 26).

### Smart-Pro-Rahmen + Retro-Start (Commit `0ae40bd`)
`target/tg5040/launch_retro.sh` und `target/tg5050/launch_retro.sh` sind Symlinks auf `../tg3040/launch_retro.sh`. Rahmen liegen jetzt pro Auflösung in `assets/retro_frames/<WxH>/` (1024x768 Brick ohne MS, 1280x720 Smart Pro inkl. MS); der Launcher nimmt `PORTAL_SCREEN` (Default 1024x768). `runportal.sh` (tg5040/tg5050) startet bei rc 42 mit `/tmp/portal_launch_retro` den Launcher mit `PORTAL_SCREEN=1280x720`. `reload_libraries()` nutzt auf TrimUI die Retro-Bibliothek, wenn `boot_ui == "brick"`. **Achtung Brick:** dort liegt per MTP noch der alte Launcher (Rahmen auf Root-Ebene `retro_frames/*.png`) — neuer Launcher und Unterordner `retro_frames/1024x768/` nur zusammen deployen. Hotkey-Button-IDs auf dem Smart Pro ungeprüft.

### PortalRetro-Hintergrundmusik (2026-12-18 abends)
20 eigene Tracks, komponiert von `scripts/retro-bgm/synth.c` (Seeds 1–20: Tonart/Modus, 68–92 BPM, Akkordfolgen, Puls-Lead, Dreieck-Bass, Pads, Arpeggio, leise Drums, Echo; Intro/A/B/A/Outro, ~1:40). `scripts/gen-retro-bgm.sh` → `assets/retro_bgm/retro_NN.ogg` (Vorbis q1, 22 kHz mono, zusammen 7 MB). Code: `XmbApp::update_bgm()`/`stop_bgm()` in `src/ui/xmb.cpp` — eigener `bgm_handle_` auf dem SDL_mixer-Musikkanal, **nicht** `music_playing_` (Auto-Sleep bleibt aktiv); läuft nur in `brick_mode()`, aus bei Musikplayer/Gameboot/Setup/Coldboot/Input-Test, `play_music_index()` stoppt sie vorher; Zufall ohne direkte Wiederholung; Lautstärke `Mix_VolumeMusic`, beim Stoppen wieder 128. Config `retro_bgm` (true), `retro_bgm_volume` (1–10, Default 5). Zeilen in *Display & Clock* (nur PortalRetro). PC-Test: Ton kommt nach 1,5 s mit Fade-in. **Gerätetest offen:** ob das Firmware-SDL2_mixer OGG kann (sonst Log-Zeile `bgm: … ` in `portal.log` → dann auf MP3 umstellen).

### Vorschlag GitHub-„About“-Text (lokal nicht setzbar, Nutzer muss ihn auf GitHub eintragen)
> PSP-style XMB and PortalRetro retro launcher for Trimui Smart Pro S, Smart Pro and Brick. Native RPG Maker (experimental mkxp-z, EasyRPG), PortalOS Sync, OldBits Hub, PortMaster and 25 apps.

Topics: `trimui`, `handheld`, `xmb`, `psp`, `retroarch`, `rpg-maker`, `mkxp-z`, `portmaster`, `retro-gaming`.

### mkxp-z: was in 2.4.2.12–2.4.2.22 dazukam (Details: `PortalOS-Apps/packaging/mkxp-z/preload/rgss_compat.rb`)

| Version | Änderung |
|---|---|
| .12 | Ruby-1.8-Byteindex: `String#[]` mit einem Index → `getbyte` |
| .13 | Essentials-Namenseingabe über Bildschirmtastatur (Tasten statt PC-Tastatur) |
| .14 | Gamepad folgt der Tastenbelegung des Spiels; **START = Menü, SELECT = F5** |
| .15 | `performance`-Governor für CPU/GPU während des Spiels; FPS-Log nur mit Markerdatei `PortalOS/appdata/mkxp-z/printfps` |
| .16 | `return` in `proc { }` → `next` |
| .17–.20 | Experimente: vsync aus (bleibt), frameSkip/VAO/Vertex-Buffer wieder entfernt, `enableBlitting` aus |
| .21 | Groß-/Kleinschreibung egal bei Dateinamen (`ci_path`) → Sprechblasen/Pausenmenü in Uranium |
| .22 | Essentials **Map-View 0** (mkxp-z-GPU-Tilemap) statt View 1 (Ruby): `MAPVIEWMODE` 1→0, aber nur wenn der Autotile-Sync-Patch griff (`SynchronizedTilemapAutotilesInternal#sync`: Bedingung `frames>1 &&` entfernt, Guard `&& @atframes[i][frame]`, sonst schwarze Wege). **ci-Cache:** Ordner pro `[mtime, hash]`, kein Neueinlesen bei Fehlversuchen (vorher ~0,7 Ordner-Scans/Frame → 6 FPS auf SD). **Speicher-Log:** `launch.sh` `mem_watch` alle 15 s (`/tmp/mkxp-z-mem.log`), am Ende `mkxp-z memory peak: rss=…MB …` in `ports.log`. |

Tests (alle grün): `PortalOS-Apps/tools/rgss-compat-tests/` (case, mapview, cache, entry, bytes, controls, procreturn, linker, screen); `mapview_test.rb` neu. PC-Benchmark ungedrosselt: neu ~213 FPS vs. alte View 1 ~140 FPS. Laufen in Docker-Container `mkxppc` (debian:bookworm) mit `-e TEMP=/tmp`.

Gerätestand Smart Pro: mkxp-z 2.4.2.22 (`PortalOS/apps/mkxp-z/`), per `cmp` geprüft; `printfps`-Marker entfernt.

### Stolperfalle MTP-Kopie
`gio copy` über eine bestehende Datei kann mit „Could not send object info“ scheitern — **die alte Datei ist dann auf dem Gerät schon gelöscht**. Vorgehen: App nicht starten, Nutzer MTP aus/an schalten lassen, dann `gio remove` + `gio copy`, zur Kontrolle zurückkopieren und `cmp`.

### Screenshot-Werkzeug (PC-Preview)
Scratchpad-Skripte (nicht im Repo; bei Bedarf neu schreiben): `mkshotroot.sh` baut eine Daten-Wurzel mit erfundenen Spielen (GB/GBA/GBC/SFC/FC/MD/PS/GG/PCE), Ports mit Kopfzeilen `# portalos-mkxp-z` / `# portalos-easyrpg` / `# portalos-flycast` (→ RPG-Maker-/DC-Kachel), Musik, Bildern, `game_stats.tsv` (`key\tfav\tplaytime_sec\tlastplayed_epoch`, Key = `sanitize_id(disc_id+"_"+stem)`). Aufruf von `portal-xmb` mit:
`SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy PORTAL_PREVIEW_RETRO=1 PORTAL_WINDOW=1024x768 PORTAL_PREVIEW_SCREEN=brick|brick-games|brick-list|brick-music|brick-player|brick-photos|brick-apps|brick-system|brick-themes|brick-perf|brick-vsh|brick-gameboot|brick-store PORTAL_PREVIEW_VIS=3 PORTAL_PREVIEW_T=0.9 PORTAL_SCREENSHOT=out.ppm PORTAL_SCREENSHOT_FRAME=N`, Theme über `brick_theme` in der Config. `xvfb-run` gibt es auf dem Host nicht; PIL fehlt → ImageMagick `convert`, PNGs mit `-strip`.

### PortalOS-Tasten (Fakten für Doku, aus `portal-powerd` / UI)
- Power kurz = Standby, 2,5 s halten = Ausschalten; Lautstärke 20 Stufen; START+Vol = Helligkeit 10 Stufen.
- MENU in PPSSPP: kurz = Pausemenü (SIGUSR2), 1,5 s halten = Savestate + zurück (SIGUSR1). MENU beendet Ports (Prozessgruppe TERM, dann KILL), auch RPG Maker/OldBits.
- Input-Tester: SELECT+START halten. PortalRetro: L1/R1 Tabs, X Optionen/Löschen, Y Sortieren, MENU Quick-Menü; Player L1/R1 Titel, ←/→ ±10 s, X Repeat, Y EQ, ↑/↓ Visualizer, SELECT Sperre; Bilder L1/R1 Zoom.
- **RetroArch-Hotkeys (Stand 2026-12-18 nachmittags):** Die Brick-`retroarch.cfg` bindet Hotkeys nur an Tastatur-Tasten (F1 Menü, F2/F4 State, Escape Beenden, L Fast-Forward). Die Firmware (`trimui_inputd`, nicht auf der SD) schickt bei **MENU F1** → RetroArch-Menü (vom Nutzer bestätigt). Das Pad erscheint als **„Xbox 360 Controller“** (SDL2-Gamecontroller, eingebautes Autoconfig, keine Datei). PortalOS hängt jetzt per `--appendconfig` an (Schalter `ra_hotkeys`, Standard an): Hotkey-Enable SELECT=Btn 4, START=6 Beenden, R1=10 Save, L1=9 Load, Rechts=14/Links=13 Slot, R2=Achse +5 Fast-Forward, L2=Achse +4 Rewind. **Auf dem Gerät noch prüfen**, ob die Nummern stimmen (SDL-Gamecontroller-Enum).
- **Rahmen (`ra_frames`, Standard an):** `scripts/gen-retro-frames.sh` zeichnet eigene Overlays (ImageMagick) nach `assets/retro_frames/<sys>.png/.cfg` mit transparentem Fenster; `launch_retro.sh` wählt nach ROM-Ordner (GB, GBC, GG, GBA, FC/NES, SFC/SNES, MD/GENESIS, MS/SMS, PCE) und setzt Custom-Viewport (`aspect_ratio_index = 23`, ganzzahlige Größen: GB 800×720+112+24, GBA 960×640+32+64, NES/PCE 768×720+128+24, SNES 768×672+128+48, MD 960×672+32+48, MS 768×576+128+96). Fenstergrößen in Skript und Launcher müssen übereinstimmen. **Wichtig:** TrimUIs Core-Overrides (`RetroArch/.retroarch/config/Gambatte/Gambatte.cfg`, `GB.cfg`, auch mGBA, Snes9x 2005 Plus, FCEUmm, PicoDrive) werden *nach* `--appendconfig` geladen und setzen `input_overlay` auf eine fehlende Datei + `video_scale_integer = true` → Rahmen unsichtbar (erster Gerätetest). Deshalb setzt der Launcher bei aktivem Rahmen `auto_overrides_enable = false`, `auto_shaders_enable = false`, `video_shader_enable = false` (TrimUI-Dateien bleiben unverändert). `launch_retro.sh` mit diesem Fix per MTP auf die Brick kopiert und per `cmp` geprüft; Gerätetest 2 (Fotos): Bild **gedreht und abgeschnitten** mit Custom-Viewport (`aspect_ratio_index = 23`) — TrimUIs RetroArch dreht das Bild fürs Panel offenbar nur im normalen Pfad. **Jetzt:** `video_scale_integer = true` + `aspect_ratio_index = 21` (quadratische Pixel), RetroArch zentriert selbst (= Rahmenfenster), Overlay-cfg wie TrimUIs (ohne `normalized`); Master System entfernt (4× füllt den Schirm). Erneut per MTP kopiert + `cmp`; Gerätetest steht aus. Der „LOADING“-Bildschirm mit Sechseck-Logo (Foto) kommt von TrimUIs RetroArch (`ra64.trimui`) beim Laden, nicht von PortalOS. Auf der Brick liegen zusätzlich TrimUIs eigene Overlays in `RetroArch/.retroarch/overlay/` (gb/gbc/gba), die wir nicht verwenden.
- **OTA auf die Brick geschoben** (2026-12-18 nachmittags): `PortalOS/updates/pending_ota.tar.gz` (v0.52.0, mit Rahmen + Hotkeys) + `pending_version.txt`, per Rückkopie und `cmp` geprüft; wird beim nächsten Start von `runportal.sh` (`apply_pending_ota`) installiert.

### Offen (Reihenfolge)
1. **Gerätetest PortalRetro auf der Brick** (Nutzer hat den Test heute vertagt): Musik/Bilder/Player, Kopfzeile, Cover-Scraper für alle Konsolen, Ladebildschirm + Jingle, WLAN-Reconnect, Boot-Zeit; RetroArch verlassen (Hotkeys, s. o.).
2. **Gerätetest PortalRetro auf Smart Pro/Smart Pro S:** Boot-Interface umschalten, 16:9-Layout, PSP-Kachel.
3. RTP 2000/2003/VX/VX Ace aus dem Katalog; Ao Oni mit RTP XP.
4. Die neuen SD-Images aus `dist/` auf Karten flashen und booten (alle 3 Geräte).
5. Erst danach, mit Freigabe: Push, Website `scripts/build-site.sh --publish`, Wiki-Repo pushen (Wiki liegt im Hauptrepo unter `wiki/` — Sync ins GitHub-Wiki prüfen), Tag `v0.52.0`, Release (Images + OTAs), *Latest* setzen, GitHub-About-Text eintragen.

---

## 00. Stand 2026-12-18 nachts (überholt durch 000)

Alles **lokal committet, nicht gepusht, nichts veröffentlicht**. Regeln unverändert: keine Release-Zips ersetzen (Version erhöhen), *Latest* erst nach Gerätetest, v0.51.3 nicht *Latest*, `dist/`/`build/` nicht committen, Push/Release nur mit Freigabe.

### Erledigt seit Abschnitt 0 (2026-12-17 abends/nachts)

| Thema | Ergebnis | Commits |
|---|---|---|
| PortalRetro Musik- & Bilder-Tab | Neue Tabs *Musik* und *Bilder* (`src/ui/xmb_brick_media.cpp`): Liste mit Suche/Sortierung/Löschen, Foto-Raster + Viewer mit Zoom/Pan, Retro-Player (Cover/Plattenteller, 32-Segment-Fortschritt, 5 Visualizer, EQ/Repeat, Tastensperre). `Renderer::set_clip_rect` neu. PC-Previews `brick-music`, `brick-photos`, `brick-player` … | `1d01c3d` |
| PortalRetro Kopfzeile | WLAN-Balken (4 Stufen, rotes Kreuz ohne Verbindung) und Bluetooth-Rune zwischen Akku und Uhr | `2b2f220` |
| WLAN Smart Pro | Ursache: SIGTERM an den Stock-`wpa_supplicant` nahm `wlan0` runter → Passwort-Abfrage. Jetzt SIGKILL + Link up, alle 30 s Prüfung `IFF_UP`. **Auf dem Gerät verifiziert** (Reconnect nach 9 s, kein Passwort) | `f4d7349` |
| RPG Maker Katalog 1.3.0–1.3.3 | Neuer Tab **RTP**: 2000/2003/XP/VX/VX Ace direkt von rpgmakerweb.com → `/Bios/RPGMaker/RTP/<version>`; 7-Zip (`7zzs`) + innoextract (mit Geräte-Toolchain gebaut, `build-innoextract.sh`) + `liblzma.so.5`; Cursor-Fix; Fehler nennen den Schritt. **RTP XP auf dem Smart Pro installiert** | Apps `aa38ab4`…`b98c463` |
| mkxp-z 2.4.2.2–2.4.2.11 | Siehe unten: Pokémon Uranium / Ruby-1.8-Kompatibilität | Apps `eedea1d`…`892d94a` |
| Patchnotes | Entwürfe für v0.52.0 in `docs/PATCHNOTES.md` (aktuell mkxp-z `2.4.2.11`, Katalog `1.3.3`) | `dce1e27`…`e09d3c9` |

**Auf den Geräten (per MTP kopiert, mit `cmp` geprüft):**
- **Smart Pro:** `portal-xmb` (Media-Tabs, Kopfzeile), `portal-powerd` (WLAN-Fix), Katalog 1.3.3, mkxp-z **2.4.2.11** (`PortalOS/apps/mkxp-z/`: `app.json`, `launch.sh`, `preload/*.rb`), RTP XP.
- **Brick:** `portal-xmb` + `portal-powerd` (tg3040-Build), Katalog 1.3.3.
- Auf dem Smart Pro gibt es **kein** `PortalOS/dist/apps/` → App-Zips dort nicht ablegen, nur die App-Dateien.
- MTP-Kopie: erst `gio copy` nach `<datei>.new`, dann `gio remove` + `gio rename` (einmal brach die Verbindung zwischen remove und copy ab → `app.json` fehlte kurz).

### Pokémon Uranium unter mkxp-z — was schon behoben ist

Alles in `PortalOS-Apps/packaging/mkxp-z/preload/rgss_compat.rb` (läuft als letzter Preload, nach `portal.rb`, `ruby_classic_wrap.rb`, `win32_wrap.rb`) bzw. `launch.sh`. Uranium = Pokémon Essentials (alt) für RPG Maker XP, geschrieben für Ruby 1.8; mkxp-z hat Ruby 3.1.

| Version | Problem | Lösung |
|---|---|---|
| 2.4.2.2–.4 | Start, eigener Spielname (`Uranium.ini`/`.rgssad`), RTP pro Engine, Win32API | `execName`, MiniFFI + `win32_wrap`, RTP-Hinweis |
| 2.4.2.5/.6 | Regex mit UTF-8-Bytes (`/\xef\xbc[\x90-\x99]/n`) = Syntaxfehler | Byte-Regexe → Unicode-Klassen (`PortalCompat.apply`) |
| 2.4.2.7 | `Dir.chdir(ENV["TEMP"])` nil | `launch.sh`: `TEMP=/tmp TMP=/tmp` |
| 2.4.2.8 | Kein Bild lädt, Fenster ohne Skin | `Thread.critical` fehlt (WeakRef im BitmapCache) → Shim; `Array#nitems`; `ENV["TEMP"]+"\\x"` → `/` |
| 2.4.2.9 | Sprachauswahl, aber keine Taste | Spiel liest Tasten per `GetAsyncKeyState` nur bei `GetForegroundWindow`-Thread == eigener Thread → Fake-Fenster 42/Thread 1; Gamepad → VK (eine Taste je RGSS-Button: C=0x43, B=0x58, A=0x5A, Pfeile …) über mkxp-z's eigenes `Input.press?`; Spiel ersetzt `Input.update` → `Graphics.update` ruft mkxp-z's Update, wenn das Spiel es ausließ |
| 2.4.2.10 | Absturz `wrong constant name RGSS Linker` | DLL-Namen ohne Leerzeichen nachschlagen, `RGSSLinker_Initialize` → 1; FmodEx-Audio-Skript (248) → `@library = nil` = RGSS-Audio mit Lautstärke-Einstellungen |
| 2.4.2.11 | Titelbildschirm: `comparison of String with 6` (PBExperience:136); Sprachdateien `IOError uninitialized stream`; Bild klein/verschoben | `StringInput#getc` liefert wieder Bytes (wird hinter Skript 54 angehängt); Marshal-Adapter auch für `StringInput < IO`; Essentials-Bildfläche: nach dem Settings-Skript `Graphics.resize_screen(512, 384)` |

**Nachweis 2.4.2.11 (nur PC, Ruby 3.1 mit Uraniums echten Skripten und Daten):** alle 257 Skripte kompilieren; BitmapCache lädt; Gamepad-Trigger/Halten/Loslassen korrekt; `messages.dat` lädt (23 Abschnitte); `dexdata.dat` liefert Zahlen; Settings setzt 512×384. Test-Skripte + Anleitung: `PortalOS-Apps/tools/rgss-compat-tests/README.md` (Spieldateien sind nicht im Repo, `Uranium.rgssad` liegt auf der SD unter `Roms/RPGMaker/pokemon-uranium/`).

### Aktueller Stand / offenes Problem

- **Letzter Gerätetest (2.4.2.10, 00:34):** keine Sprachauswahl (normal, Wahl ist gespeichert), kurz ein kleines verschobenes Bild (Titelbildschirm), dann schwarz → Absturz `ArgumentError comparison of String with 6` (+ Sprachdateien nicht geladen). Beides ist in **2.4.2.11** behoben, **2.4.2.11 ist auf dem Smart Pro, aber noch nicht getestet.**
- **Morgen zuerst:** Uranium starten → MTP an → `PortalOS/logs/ports.log` lesen (letzter Block `=== <datum> .../Pokémon Uranium.sh`; Zeilen `[rgss_compat] …`, `[game message] …`, Ruby-Fehler mit `NNN:Skriptname:Zeile`). Erwartet: Zeile `[rgss_compat] Essentials screen 512x384`, Titelbildschirm bildschirmfüllend.
- **Wahrscheinliche nächste Baustellen** (Ruby-1.8-Reste, im Code gefunden, noch nicht behandelt):
  - `String#[]` liefert keine Zahl mehr: `line[0]==0xEF` (BOM-Prüfung, Skripte 46/170), `filestring[0]==0x47` (GIF-Erkennung in `GifBitmap`, harmlos), weitere Stellen mit `x[i]` als Byte möglich.
  - Win32-Aufrufe, die 0 liefern: `GetPrivateProfileString` (RTP/Library aus `Uranium.ini`), Registry (`RegOpenKeyExA`), `SHGetKnownFolderPath` (Speicherordner!) → prüfen, wo Spielstände landen (`RTP.getSaveFileName`, `LOCALAPPDATA`/`APPDATA` sind nil).
  - `KleinBitmap.dll`, `gif.dll`, `rgssdisp.dll`: Windows-DLLs ohne Ersatz (bisher nur Log-Zeilen).
  - Schriften: Arial fehlt → eingebaute Ersatzschrift (Uranium bringt eigene in `Fonts/` mit; ggf. `FontInstaller` / Schriftpfad prüfen).
  - Ton: kein Soundfont (MIDI stumm).
- **Ao Oni:** startet mit mkxp-z; der letzte geloggte Start meldete noch fehlende RTP (`Audio/SE/001-System01`) — war vermutlich vor der RTP-XP-Installation. Offen: erneut testen; Nutzer hat nicht bestätigt, ob er es selbst beendet hatte.

### Weitere offene Gerätetests für v0.52.0
- Brick: neue PortalRetro-Tabs (Musik/Bilder/Player), Kopfzeilen-Symbole, WLAN-Reconnect.
- Smart Pro: Musik-Player, Bilder-Viewer; RTP 2000/2003/VX/VX Ace aus dem Katalog.
- Dazu die Liste aus Abschnitt 0. Danach Aufgabe 8 (Release) nur mit Freigabe.

---

## 0. Stand 2026-12-17 nachmittags (Aufgaben 0–7 ohne Hardware abgearbeitet)

**Korrektur:** `v0.51.3` ist auf GitHub nur **Pre-release**, *Latest* ist `v0.51.2`. Geräte fragen `releases/latest` ab und bekommen den ZIP-Fix aus v0.51.3 deshalb nicht per OTA. Bewusst noch nicht geändert (Entscheidung des Nutzers).

Alles unten ist **lokal committet, nicht gepusht, nichts veröffentlicht**.

| Aufgabe | Erledigt | Commits |
|---|---|---|
| 0 Apps-Altlast | itchio/grout/audiobookshelf/pocket-controller: Brick als `PLATFORM=tg5040 DEVICE=brick`; Zips neu gebaut | PortalOS-Apps `56a0c5c` |
| 1 Bootlogo | Partition per `/dev/by-name` (`bootloader` auf dem Brick), BMP-Header ohne `od`/`awk`, Logos in voller Panelgröße (1024×768 / 1280×720). **Auf dem Brick installiert und angezeigt** (nur zu klein, danach vergrößert) | `38201fc`, `0b3f515`, `e2873af` |
| 2 Apps prüfen (offline) | 32 RPG-Maker-Direktlinks OK; Entpacker: ZIP64, CP932/CP850-Namen, `..`-Fehler, CRC, Fortschritt → rpgmaker-store `1.2.3` (getestet mit Mogeko, .flow, Infinite Fusion) | PortalOS-Apps `7d4f50b` |
| 3 JukaHub-Brücke | `packaging/jukahub/portalos-bridge.sh` → `Apps/PortalOS-<id>/`; `Apps/PortalOS/launch.sh` beendet JukaHub, wenn PortalOS schon läuft → jukahub `1.0.0.1` | `7d4f50b`, `9336b6f` |
| 4 Brick → JukaHub | Default `boot_ui=jukahub` (nur TG3040), erst nach `setup_completed`; Wizard springt direkt in JukaHub; SD-Image installiert JukaHub vor (mit sha256-Prüfung) | `9336b6f` |
| 5 Audit (offline) | Workflows: Tag ohne `-` → *Latest*; TG3040-OTA in CI/Release; alle 4 Builds warnungsfrei; App Store zeigt MB/% beim Download | `2ddd050`, `e967af5`, `bc4519e` |
| 6 Bootscreens | 15 eigene Designs (`scripts/gen-bootscreens.py`), 8 Sprachen. Keine fremden Marken (eigene LCD-/Farbpaletten statt Game-Boy/SNES) | `c73d52c` |
| 7 Oldbits Hub | App `oldbits-hub` 1.0.0 = **nur Installer**: Hub ist proprietär (NOTICE.txt: keine Weitergabe/Änderung), wird auf dem Gerät aus dem offiziellen Katalog geladen (sha256) nach `/Data/ports`; `run_port` braucht PortMaster nur noch für Skripte mit `control.txt` | PortalOS-Apps `b5459db`, `994baa9` |

Neue App-Zips liegen in `dist/apps/` (+ `SHA256SUMS`, Katalog-Einträge `<id>.json`): itchio 1.1.1.1, grout 5.4.1.1, audiobookshelf 0.4.1.1, pocket-controller 0.3.0.1, rpgmaker-store 1.2.3, jukahub 1.0.0.1, oldbits-hub 1.0.0. **Noch nicht veröffentlicht, Katalog nicht aktualisiert.**

Erkenntnis: `lbhub` (OldBits) braucht `GLIBC_2.30` und OldBits unterstützt Smart Pro und Brick offiziell → Stock-glibc dort ≥ 2.30; die grout-Frage (`GLIBC_2.29`) ist damit sehr wahrscheinlich erledigt.

**Gerätetests vor dem Release:**
1. Bootlogo auf TG5040 und TG5050 (Einstellungen → Bootlogo umschalten, Neustart; Log `PortalOS/bootlogo.log`), Brick erneut mit 1024×768.
2. JukaHub 1.0.0.1: PortalOS-Apps in *Apps*; Eintrag *PortalOS* → zurück zur XMB (`logs/jukahub-bridge.log`).
3. Frischer Brick (SD-Image): Wizard → JukaHub.
4. rpgmaker-store 1.2.3: Infinite Fusion (ZIP64, 83k Dateien) und Mogeko Castle auf dem Gerät installieren und starten.
5. OldBits Hub: Installation über die App, Start aus Game-Tab und JukaHub, MENU-Exit.
6. App Store: Fortschritt beim JukaHub-Download.
7. Die vier Apps aus Aufgabe 0 auf TG5040 und Brick.

**Danach (Aufgabe 8):** Apps als `<id>-v<version>` in PortalOS-Apps veröffentlichen (Reihenfolge und Regeln wie im alten `AI_HANDOFF.md`), Katalog bauen und nach `assets/app_store/catalog.json` kopieren, Version `0.52.0` setzen, Patchnotes-Entwurf in `docs/PATCHNOTES.md` finalisieren, README/Wiki/Site, Tag `v0.52.0` pushen (der Workflow macht es zu *Latest*), Brick-SD-Image mit `scripts/build-sd-image-tg3040.sh` (braucht die veröffentlichte jukahub-Version im Katalog).

---

## 1. Was wir seit gestern Mittag (`2026-12-16` → `2026-12-17`) umgesetzt haben

### Neue Hardware-Plattform: Trimui Brick (`TG3040`)
- **Eigene `TG3040` Brick Retro Edition** (`1024×768` / 4:3, Allwinner A133P / PowerVR GE8300) komplett neu aufgebaut (`target/tg3040/`, `scripts/build-tg3040.sh`, `scripts/build-ota-package-tg3040.sh`, `scripts/build-sd-image-tg3040.sh`).
- Klassischer Retro-Bibliotheks-Scanner (`src/media/retro_scanner.{hpp,cpp}`) & `launch_retro.sh` für GB, GBC, GBA, NES, SNES, PSX, Mega Drive, Master System, Game Gear, Sega CD, Amiga, PCE, Arcade.
- **PortMaster** und **RetroArch** im überarbeiteten `v0.51.1`-Brick-Image vorinstalliert; PPSSPP auf dem Brick optional.
- **TG3040-exklusiver Boot-UI-Schalter** (*Einstellungen → Anzeige → Start-Oberfläche*): umschaltbar zwischen `PortalOS XMB` und `JukaHub` (mit sicherem Fallback auf XMB und Rückkehr per `Select + Start`).

### PortalOS Releases (`v0.51.0` → `v0.51.3`)
- **`v0.51.0`:**
  - `TG3040` Brick Edition, DAP Music Player Upgrade (5-Preset-Software-EQ, Seek ±10s, Repeat/Shuffle, Screen-Off Pocket Hold), Retro-Bootlogo-Entwürfe (`assets/boot/bootlogo-tg{3040,5040,5050}.bmp`), PPSSPP GPU-`devfreq`-Boost & Presets (*Quality / Balanced / Max Speed*), automatischer WLAN-Reconnect nach Standby (`TG5040` & `TG5050`), Ko-fi-Support-Widget (`A3T32CK6UE`) auf Website & Repo.
- **`v0.51.1`:**
  - DAP Music Player Karten-Layout-Fix + `X`/`Y`-Tastenlegende im Player; neu gebautes `TG3040`-Brick-Image mit vorinstalliertem PortMaster & RetroArch.
- **`v0.51.2`:**
  - TG3040-Boot-UI-Schalter (`PortalOS XMB` / `JukaHub`) + Synchronisation des 23-Apps-Katalogs.
- **`v0.51.3` (aktuelles Latest):**
  - **Nativer C++/zlib ZIP-Reader & Streaming-Entpacker** in `src/apps/apps.cpp` → ersetzt das externe `unzip`-Binary, das auf dem TG3040 fehlte (`install failed: not a valid zip package`). App-Store-Installationen auf dem Brick funktionieren damit zuverlässig (verifiziert mit `JukaHub 1.0.0`).

### Neue & aktualisierte App-Store-Apps (`hagvalfar/PortalOS-Apps` — 23 Apps)
- **`mkxp-z v2.4.2`:** Nativer `aarch64` GLES2-Player für RPG Maker XP / VX / VX Ace (`RGSS 1/2/3`) mit statischem Ruby 3.1, OpenAL-Soft, RTP-Support & Game-Tab-Anbindung (`/Roms/RPGMaker/`).
- **`EasyRPG Player v0.8.1.1`:** Nativer `aarch64` (`GLIBC_2.17`) Player für RPG Maker 2000 / 2003 (`/Roms/RPG2000/`).
- **`RPG Maker Game Catalog v1.2.2`:** 65 kuratierte Spiele (25 XP/VX/Ace + 20 DE + 20 EN RM2k/2k3), 32 verifizierte 1-Klick-Direkt-Downloads, Live-Fortschrittsbalken, `SELECT`-Direkt-DL-Filter, Trimui-A/B/X-Mapping-Fix (`v1.2.1`), nativer C++/zlib-ZIP-Entpacker & sofortiger SD-Rename-Move (`v1.2.2`).
- **`PortalOS Sync v1.1.0`:** Erweitert um RPG-Maker-Saves-Synchronisation.
- **`DraStic v1.0.0` (NDS Optimiert):** Performance-Launcher für Stock-Trimui-DraStic (Threaded 3D, Auto-Frameskip, Performance-CPU-Governor, 16:9/4:3-Layouts, `/Roms/NDS/` → Game-Tab).
- **`Flycast Standalone v2.7.0`:** Cross-kompilierter Dreamcast / NAOMI / Atomiswave Emulator (`aarch64`, GLES3, `GLIBC_2.28`, gebundelte `libssl.so.1.1`/`libcrypto.so.1.1`/`libpng12.so.0` für TG5050), getuned für A133P/A523 (`480p`, Threaded Rendering, Per-Strip Sorting, Auto-Frameskip, DSP aus, CPU/GPU/DRAM-Boost, `/Roms/DC/` → Game-Tab).
- **`JukaHub v1.0.0`:** Controller-First UI & Media Hub (`jukaLang/JukaHubV2`, Go+SDL2, `GLIBC_2.17`, nativ `1024×768` auf TG3040 / `1280×720` auf TG5040/TG5050), gepatcht ohne Stock-`MainUI`-Respawn und ohne USB-Storage-Handoff.
- **Geprüft & verworfen:** *Keelson Store (`cocaoi.top`)* → reiner Android-APK-Store, nicht auf nativem Linux-PortalOS lauffähig.

### Dokumentation, Website & Wiki
- Neue Wiki-Seiten mit Screenshots: `RPG-Maker-Catalog.md`, `DAP-Music-Player.md`, `EasyRPG.md`, `User-wanted-apps.md`, plus Updates in `Home.md`, `Roadmap.md`, `MKXP-Z.md`, `PATCHNOTES.md`, `README.md` und Website (`gh-pages`).

---

## 2. Offene Aufgaben & Roadmap für **PortalOS `v0.52.0`**

> **Ziel:** Sobald alle untenstehenden Punkte sauber umgesetzt, auf Hardware getestet und verifiziert sind, erfolgt der Versionssprung auf **`PortalOS v0.52.0`** (inkl. neuer SD-Images für alle 3 Geräte, OTAs, Wiki, Website und GitHub Release).

---

### Aufgabe 1: Bootlogo-Fix auf `TG3040` und `TG5040` (Stock-Trimui-Logo erscheint noch beim Start!)
- **Problem:** Sowohl auf dem **Trimui Brick (`TG3040`)** als auch auf dem **Trimui Smart Pro (`TG5040`)** erscheint beim Einschalten weiterhin das originale **Trimui-Logo** statt unseres PortalOS-Bootlogos.
- **Was wahrscheinlich notwendig ist:**
  1. Auf realer Hardware (`TG3040` & `TG5040`) via `install_bootlogo.sh`-Log / `blkid` / `/proc/partitions` prüfen, auf welcher eMMC/SPI-Partition (`boot-resource`, `mmcblk0p1`, `mmcblk0p2`, `by-name/boot-resource` oder FAT16-Image) U-Boot das Bootlogo tatsächlich liest und ob `install_bootlogo.sh` aktuell stillschweigend abbricht (z. B. fehlendes `mount`-Device, Read-Only-Partition, falscher Dateiname `bootlogo.bmp` vs. `bootlogo.fex` oder falsches BMP-Format/Farbtiefe/Orientierung für Allwinner A133P U-Boot).
  2. In CrossMixOS / StockMix / NextUI für `TG5040`/`TG3040` nachsehen, welches exakte `bootlogo.bmp`-Format (24-bit vs. 32-bit, Bottom-Up vs. Top-Down, exakte Auflösung `1280×720` bzw. `1024×768` oder gedreht `720×1280` / `768×1024` für Portrait-Panels!) und welcher Mountpoint/Partitionspfad auf dem A133P-U-Boot zwingend erforderlich ist.
  3. `target/tg3040/install_bootlogo.sh` und `target/tg5040/install_bootlogo.sh` entsprechend reparieren, Logging nach `/PortalOS/logs/bootlogo.log` ergänzen und auf beiden Geräten live verifizieren.

---

### Aufgabe 2: Tiefenprüfung & Optimierung aller seit gestern hinzugefügten Apps
Alle neuen Apps müssen auf realer Hardware (`TG5050`, `TG5040`, `TG3040`) getestet, auf Fehler geprüft und optimiert werden:
- **`MKXP-Z` (`v2.4.2`):** Prüfen, ob Spiele wie *Pokémon Uranium* / *Pokémon Infinite Fusion* / *Reborn* sauber starten, Controller-Mapping (`A/B/X/Y`, `MENU`-Exit), Performance (FPS, Audio-Buffer, `mkxp.json` Tweaks, `smoothScaling`, `frameSkip`, CPU-Governor), RTP-Erkennung und Fehlermeldungen bei fehlenden Fonts/RTP.
- **`RPG Maker Game Catalog` (`v1.2.2`):** Prüfen, ob der native `zlib`-Entpacker große Spiele (>250 MB wie *Pokémon Uranium*) zuverlässig & zügig entpackt, ob ggf. `.7z`/`.rar`-Archive oder ZIP64-Archive vorkommen (und ob alle 32 Direkt-Download-URLs noch 200 OK liefern!), Fortschrittsanzeige auch während des Entpackens (Datei-Zähler / Prozent statt nur Sweep), sowie saubere Game-Tab- & JukaHub-Registrierung.
- **`EasyRPG Player` (`v0.8.1.1`):** Testen mit deutschen & englischen RM2k/2k3-Spielen (Umlaute/Encoding, MIDI/Soundfont-Performance, Vollbild-Skalierung auf 4:3 `TG3040` & 16:9 `TG5040`/`TG5050`, sauberer Exit).
- **`DraStic` (`v1.0.0`):** Testen auf allen 3 Geräten, ob `/Emus/NDS/drastic(.original)` überall gefunden wird, ob die Layouts (16:9 Side-by-Side / 4:3 Fullscreen-Toggle) sauber funktionieren und ob noch weitere Performance-/Touch-Cursor-Tweaks sinnvoll sind.
- **`Flycast Standalone` (`v2.7.0`):** Praxistest auf `TG5050`, `TG5040`, `TG3040` (Controller-Autoconfig out-of-the-box, Performance-Vergleich A523 vs. A133P, Audio-Stottern/ALSA-Buffer, Menü-Hotkey zum Beenden, BIOS-HLE-Fallback).
- **`PortalOS Sync` (`v1.1.0`):** Testen der RPG-Maker-Save-Sync-Logik und USB-C/WLAN-Erkennung zwischen `TG3040`, `TG5040` und `TG5050`.
- **`JukaHub` (`v1.0.0`):** Startzeit, WLAN/CA-Zertifikate, `yt-dlp`/`ffmpeg`-Erstdownload, Controller-Tasten, Exit per `Select + Start` und Emulatoren-Start testen.

---

### Aufgabe 3: JukaHub-Integration — Weiterleitung unserer PortalOS-Apps & Games nach JukaHub
- **Ziel:** Wenn der Nutzer **JukaHub** verwendet, sollen **alle unsere PortalOS-Apps** (`/PortalOS/apps/*`) und **alle unsere Spiele** (`/ISO`, `/PSP/GAME`, `/Data/ports/`, `/Roms/RPGMaker/`, `/Roms/RPG2000/`, `/Roms/DC/`, `/Roms/NDS/`, sowie die klassischen Retro-Systeme) automatisch in JukaHub sichtbar und direkt startbar sein.
- **Was wahrscheinlich notwendig ist:**
  1. Analysieren, aus welchen Verzeichnissen & Konfigurationsdateien JukaHub (`jukaconfig.json`, `/Apps/<App>/config.json`, `/Emus/<System>/config.json`, `/Roms/<System>/`) seine Apps und Spiele einliest.
  2. Einen kleinen **PortalOS→JukaHub Bridge/Sync-Hook** (z. B. beim Start von JukaHub in `launch.sh` oder in `runportal.sh`) bauen, der:
     - Für jede installierte PortalOS-App unter `/PortalOS/apps/<id>/` automatisch einen leichtgewichtigen JukaHub-kompatiblen Wrapper unter `/mnt/SDCARD/Apps/<Name>/` (`config.json` + `launch.sh` → ruft `app_runner.sh` auf + Icon-Link) erzeugt/aktuell hält (inkl. **PortalOS XMB**, **App Store**, **PortalOS Sync**, **RPG Maker Katalog**, **MKXP-Z**, **EasyRPG**, **Flycast**, **DraStic**, **PortMaster**, **RetroArch**).
     - Für unsere Spiel-Systeme (`/Data/ports/` Ports & RPG-Maker-Spiele, `/Roms/DC/`, `/Roms/NDS/`, `/ISO` PSP, Retro-ROMs) die passenden `/Emus/<System>/config.json` & `launch.sh`-Brücken anlegt, die direkt unsere optimierten PortalOS-Launcher (`launch_retro.sh`, `flycast/launch.sh`, `drastic/launch.sh`, `mkxp-z/launch.sh`, `easyrpg/launch.sh`, `ppsspp`) aufrufen.
     - Einen direkten Menü-Eintrag **„PortalOS Settings / XMB“** in JukaHub anbietet, damit man nicht nur über `Select + Start`, sondern auch per Icon sofort zu PortalOS (OTA, MTP, WLAN, Einstellungen) wechseln kann.

---

### Aufgabe 4: `TG3040` (Trimui Brick) Standard-Oberfläche = optimiertes JukaHub
- **Ziel:** Auf dem **Trimui Brick (`TG3040`)** soll **JukaHub** standardmäßig als primäre Oberfläche voreingestellt, vorinstalliert und speziell für den Brick optimiert sein (mit PortalOS als schlankem, stabilem Unterbau-OS für Hardware, Audio, Sleep/Wake, WLAN, MTP, OTA-Updates & Einstellungen).
- **Was wahrscheinlich notwendig ist:**
  1. `JukaHub` direkt in das `TG3040`-SD-Image (`scripts/build-sd-image-tg3040.sh`) vorinstallieren (inkl. vorkonfigurierter `jukaconfig.json` + `jukauser.json` für den Brick: 4:3-Theme, keine Stock-OS-Autostart-Hinweise, deutsche/englische Sprache aus `portal.conf` synchronisiert).
  2. In `src/core/config.hpp` unter `#ifdef PORTAL_TARGET_TG3040` den Default auf `boot_ui = "jukahub"` setzen (mit weiterhin vorhandenem Umschalter in den Einstellungen zurück auf `PortalOS XMB`).
  3. Erststart-Erlebnis optimieren: Beim allerersten Boot erst den **PortalOS Setup-Wizard** (Sprache, WLAN, Zeitzone, SD-Resize) durchlaufen lassen (`setup_completed=true`) und erst danach automatisch in JukaHub booten!
  4. JukaHub auf dem TG3040 auf Schnelligkeit & Speicher (1 GB RAM + 512 MB zRAM) optimieren (kein unnötiger Hintergrund-Ballast, sauberer RAM-Freigabe-Handoff beim Spielstart).

---

### Aufgabe 5: Systemweite Optimierung & Fehlerprüfung für alle 3 Targets (`TG5050`, `TG5040`, `TG3040`)
- **Was wahrscheinlich notwendig ist:**
  - Vollständiger Audit & Testlauf auf allen 3 Geräten:
    - **Bootzeit & Services:** `boot.log`-Zeiten vergleichen, unnötige Wartezeiten eliminieren.
    - **WLAN & Standby:** Zuverlässiger Reconnect nach Sleep/Wake, NTP-Zeitsync, kein Einfrieren beim Aufwachen.
    - **Audio & Lautstärke:** Saubere Lautstärkekurve, Kopfhörer-Umschaltung, kein Knacken/Verzerren im DAP-Player und in Emulatoren.
    - **MTP & Dateisystem:** MTP-Start/Stopp zuverlässig auf allen 3 Targets, keine korrupten FAT32-Dateien, SD-Auto-Resize sauber.
    - **App Store & OTA:** Fortschrittsanzeige im App Store auch bei großen Apps (z. B. 42 MB JukaHub → Live-MB/Prozent-Anzeige beim Download & Entpacken!), zuverlässige SHA-256-Prüfung & OTA-Rollback, sowie Behebung der `release.yml`-Pre-release-Falle (damit neue Releases automatisch als `Latest` erscheinen).
    - **Compiler-Warnings & Unit-Tests:** Alle 3 Targets + `portal-core-tests` warnungsfrei bauen.

---

### Aufgabe 6: ~15 neue Bootscreen-Logos (Brick, Smart Pro & Retro-inspiriert)
- **Ziel:** Deutliche Erweiterung der auswählbaren Bootscreens (*Store → Bootscreens*) und `bootlogo.bmp`-Vorlagen um ca. **15 neue, hochwertige Designs**:
  - **Stilisierter Trimui Brick (`TG3040`):** z. B. *Brick Minimal Dark*, *Brick Neon Grid*, *Brick Classic Game Boy DMG*, *Brick Famicom/SNES*, *Brick Glass Emblem*
  - **Stilisierter Trimui Smart Pro / Smart Pro S (`TG5040`/`TG5050`):** z. B. *Smart Pro PSP Wave*, *Smart Pro Cyber Glow*, *Smart Pro Matte Carbon*, *Smart Pro Horizon*
  - **Retro-inspirierte Designs (für alle Geräte):** z. B. *CRT Scanline Rainbow*, *80s Outrun Synthwave*, *PS1 Classic Boot Homage*, *Dreamcast Swirl Homage*, *SNES 4-Color Stripe*, *Game Boy Pocket Olive*, *Arcade Cabinet Neon*
- **Was wahrscheinlich notwendig ist:**
  1. Einheitlicher Generator-Workflow (Python/Pillow/SVG-Renderer oder `image-generator` + Nachbearbeitung) für alle benötigten Auflösungen: Bootscreen-PNGs (`1280×720` & `1024×768`) + Thumbnails (`*_thumb.png`) + passende 24-Bit-`bootlogo.bmp`-Varianten.
  2. Registrierung der neuen Bootscreens in `src/ui/xmb.cpp` (Bootscreen-Auswahl im Store-Tab) und ggf. direkte Vorschau-Optimierung für 15+ Einträge (scrollbare Liste/Grid).
  3. Speichergröße im Blick behalten (PNGs mit `optipng`/`oxipng` optimieren, damit die OTAs schlank bleiben).

---

### Aufgabe 7: **Oldbits Hub** Release für alle 3 Geräte (`TG5050`, `TG5040`, `TG3040`)
- **Was ist Oldbits Hub?** Community-Port-/Game-Hub (`oldbits.net`), das auf ARM-Linux-Handhelds (ArkOS, muOS, ROCKNIX, Trimui Smart Pro / Brick) im Ports-Bereich läuft und direkte Downloads + Offline-Installationen von nativen Ports und optimierten Titeln (u. a. Recompilations) ermöglicht.
- **Was dazu wahrscheinlich notwendig ist:**
  1. **Quell- & Paketanalyse (`oldbits.net` / GitHub):** Aktuelles Oldbits-Hub-Release herunterladen und prüfen:
     - Welche Runtime wird verwendet? (z. B. Python + Pygame/SDL2, Go, Love2D, Bash + `gptokeyb` / `harbourmaster`-ähnlich, oder native `aarch64`-Binary?)
     - Welche `GLIBC`-Version und Shared Libraries (`readelf -d` / `readelf -V`) werden benötigt? (Wichtig: `TG5040` & `TG3040` haben max. `GLIBC_2.28`, `TG5050` neuer – fehlende `.so`-Dateien oder Python-Module müssen ggf. gebundelt werden!)
     - Welche Hilfsprogramme ruft Oldbits Hub intern auf? (`curl`, `unzip`/`7z`/`tar`, `gptokeyb`, `pm_platform_helper`, `SDL_GAMECONTROLLERCONFIG`?) → Besonderes Augenmerk auf `TG3040` (kein externes `unzip`! Ggf. statisches `unzip`/`7zz` mitbundlen!).
  2. **Pfad- & Controller-Integration für PortalOS:**
     - `OldBits Hub.sh` / `launch.sh` Wrapper bauen, der Pfade sauber auf `/mnt/SDCARD/Data/ports/` und `/mnt/SDCARD/Data/oldbits/` (oder `/PortalOS/appdata/oldbits-hub/`) mappt.
     - Trimui-Controller-Mapping (A/B/X/Y + `MENU` zum Beenden) sowie Auflösung (`1024×768` auf `TG3040`, `1280×720` auf `TG5040`/`TG5050`) testen & anpassen.
     - Heruntergeladene Spiele/Ports automatisch in `/Data/ports/` (PortalOS Game-Tab) **und** in JukaHub sichtbar machen.
  3. **Packaging & Veröffentlichung:**
     - Rezept unter `PortalOS-Apps/packaging/oldbits-hub/` (`app.json`, `build.sh`, `launch.sh`, Icon, Lizenzhinweis) erstellen, validieren, als Release `oldbits-hub-v1.0.0` auf `hagvalfar/PortalOS-Apps` veröffentlichen, auf allen 3 Geräten testen und in `catalog.json` + Wiki (`User-wanted-apps.md`) aktualisieren.

---

### Aufgabe 8: Versionswechsel & Groß-Release **`PortalOS v0.52.0`**
Sobald Aufgaben 1–7 vollständig umgesetzt und auf Hardware verifiziert sind:
- Version in `CMakeLists.txt` und `src/core/network.hpp` auf **`0.52.0`** anheben.
- **3 frische SD-Images** bauen & verifizieren:
  - `PortalOS-v0.52.0-TG3040-Brick-SD.img.xz` (mit JukaHub als optimierter Standard-Oberfläche, vorinstalliertem PortMaster & RetroArch, repariertem Bootlogo)
  - `PortalOS-v0.52.0-TG5040-PPSSPP-2.0.img.xz` (mit repariertem Bootlogo)
  - `PortalOS-v0.52.0-TG5050-SD.img.xz`
- **3 BusyBox-verifizierte OTA-Pakete** (`TG3040`, `TG5040`, `TG5050`) bauen & als `Latest` veröffentlichen.
- `README.md`, `docs/PATCHNOTES.md`, GitHub Wiki (`Home`, `Roadmap`, `User-wanted-apps`, App-Guides) und Website (`gh-pages`) komplett auf **`v0.52.0`** aktualisieren.
