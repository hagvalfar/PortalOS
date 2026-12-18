# RPG Maker Game Catalog (`rpgmaker-store`)

The **RPG Maker Game Catalog** is a native PortalOS App Store utility for **Trimui Smart Pro S (`TG5050`)**, **Trimui Smart Pro (`TG5040`)**, and **Trimui Brick (`TG3040`)** that lets you browse and download **65 curated, deduplicated RPG Maker games** directly onto your SD card — ready to play with **[mkxp-z](MKXP-Z)** *(experimental)* and **[EasyRPG](EasyRPG)**. Version `1.3.3` adds an **RTP tab** that installs the official runtime packages, and uses the PortalRetro look when PortalOS runs PortalRetro.

![PortalOS RPG Maker Game Catalog](https://raw.githubusercontent.com/hagvalfar/PortalOS/main/docs/img/rpgmaker-catalog.png)

---

## 1. Installation

1. Connect your handheld to Wi-Fi under **Settings → Wi-Fi Settings**.
2. Open **Store → App Store** and install:
   - **RPG Maker Game Catalog** (`rpgmaker-store`)
   - **[mkxp-z (RPG Maker XP/VX)](MKXP-Z)** — for RPG Maker XP / VX / VX Ace games
   - **[EasyRPG Player (RM 2000/2003)](EasyRPG)** — for RPG Maker 2000 / 2003 games

---

## 2. What's in the Catalog (65 Unique Games, 0 Duplicates)

Switch between the tabs using **`L1` / `R1`** (or **`←` / `→`**):

### Tab 1: RM XP / VX / VX Ace (25 Games)
- **18 Popular Pokémon Essentials Fangames** (curated & deduplicated from PokeHarbor, Eevee Expo & PokemonCoders):
  *Pokémon Uranium*, *Pokémon Insurgence*, *Pokémon Infinite Fusion*, *Pokémon Opalo*, *Pokémon Reborn*, *Pokémon Rejuvenation*, *Pokémon Tectonic*, *Pokémon Infinity*, *Pokémon Xenoverse*, *Pokémon Empyrean*, *Pokémon Solar Light & Lunar Dark*, *Pokémon Fire Ash*, *Pokémon Desolation*, *Pokémon Flux*, *Pokémon Vanguard*, *Pokémon Realidea System*, *Pokémon Bushido*, *Pokémon Orre*.
- **7 Classic RMXP / RMVX Freeware Games:**
  *Exit Fate*, *Last Scenario*, *Ao Oni*, *The Witch's House*, *Mad Father*, *Master of the Wind*, *Corpse Party: Rebuilt*.

### Tab 2: RM 2000 / 2003 — German Classics (20 Games)
*Vampires Dawn: Reign of Blood*, *Vampires Dawn II: Ancient Blood*, *Unterwegs in Düsterburg*, *Mondschein*, *Die Reise ins All*, *Wolfenhain*, *Velsarbor*, *Sternenkind-Saga*, *Eterna*, *Licht und Finsternis*, *Calm Falls*, *Calm Falls 2*, *Zwielicht*, *Desert Nightmare*, *Dreamland R*, *Tara's Adventure*, *Feuer um Mitternacht*, *Helden*, *Aliminator*, *El Dorado*.

### Tab 3: RM 2000 / 2003 — English Classics (20 Games)
*Yume Nikki*, *OFF*, *Ib*, *.flow*, *Wadanohara and the Great Blue Sea*, *The Gray Garden*, *Mogeko Castle*, *Gingiva*, *A Blurred Line*, *Space Funeral*, *Yume 2kki*, *The Way (Episodes 1–6)*, *Sunset Over Imdahl*, *Seraphic Blue*, *Middens*, *End Roll*, *LISA: The First*, *Legion Saga*, *Dhux's Scar*, *Alter A.I.L.A. Genesis*.

---

### Tab 4: RTP (Run Time Packages)
The official RTPs for **RPG Maker 2000, 2003, XP, VX and VX Ace** download from rpgmakerweb.com and install in one step into `/Bios/RPGMaker/RTP/<version>`, where EasyRPG and mkxp-z find them (7-Zip and innoextract are included). Many games, Ao Oni for example, need the XP RTP; mkxp-z tells you when a game needs one that is missing.

## 3. Direct Download vs. External Web Links

- **`[Direct DL]` (Cyan badge):** Games with verified direct Archive.org ZIP mirrors download and extract automatically on the handheld when you press **`A`**:
  - RM XP/VX/Ace games extract to `/Roms/RPGMaker/<id>/` and create a `/Data/ports/<Title>.sh` launcher for **mkxp-z**.
  - RM 2000/2003 games extract to `/Roms/RPG2000/<id>/` and create a `/Data/ports/<Title>.sh` launcher for **EasyRPG**.
  - Every installed game appears **immediately in the PortalOS *Game* tab**.
- **`[Web]` (Gray badge):** Games hosted by their authors behind external sites (MEGA, MediaFire, Eevee Expo, RMArchiv, itch.io) open an info dialog showing the official URL and the exact SD card target folder so you can copy them over via **USB File Transfer (MTP)**.

---

## 4. Controls

| Button | Action |
|---|---|
| **D-Pad Up / Down** | Browse games |
| **L1 / R1** or **Left / Right** | Switch tab (*RM XP/VX/Ace*, *RM 2000/2003 DE*, *RM 2000/2003 EN*, *RTP*) |
| **A (Confirm)** | Download & install (`[Direct DL]`), show official link (`[Web]`), or install an RTP |
| **X (Square)** | Remove an installed game |
| **B / START** | Exit back to PortalOS |

---

## 5. Contributing More Games

The live catalog JSON files live in [`hagvalfar/PortalOS-Apps/catalogs/`](https://github.com/hagvalfar/PortalOS-Apps/tree/main/catalogs) (`rpgmaker-xp-catalog.json` & `rpgmaker-2k-catalog.json`). Pull requests adding freeware/open-source games with verified direct download links are always welcome!
