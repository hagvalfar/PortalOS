# OldBits Hub

**OldBits Hub** is the catalog and launcher for the native ports and recompilations published on [oldbits.net](https://oldbits.net). PortalOS offers it in the App Store for the **Trimui Smart Pro S (`TG5050`)**, **Smart Pro (`TG5040`)** and **Brick (`TG3040`)**.

> OldBits Hub itself is **proprietary software by its author**. PortalOS does not include it: the App Store entry is a small installer (MIT) that downloads the current hub from oldbits.net and checks its SHA-256 checksum.

---

## 1. Installation

1. Connect to Wi-Fi.
2. Install **OldBits Hub** (`oldbits-hub`, current version `1.0.1`) from the App Store.
3. Start it once from *Apps*. On the first start it downloads the hub from oldbits.net into `/Data/ports`.
4. From then on, OldBits Hub is also listed:
   - in the **Games** tab of PortalRetro under the *Ports* tile, and in the XMB's *Game* category;
   - in **JukaHub**'s Apps screen.

Stand-alone ports such as OldBits Hub start without PortMaster.

---

## 2. Games

- Games installed by the hub go to `/Data/oldbits`.
- **Most games need data files from your own copy of the original game.** See the game's page on oldbits.net for which files are needed.
- **MENU** ends a running game and returns to PortalOS.

---

## 3. Known issues

- **The firmware's SSH server:** OldBits Hub refuses to run while the stock firmware's SSH server listens. Turn it off under **System → System → SSH Server (Firmware)** (PortalOS stops it at once and at every boot).
- The hub needs Wi-Fi to load its catalog and to download games.
- Questions about individual games or the hub itself belong to the OldBits author; problems with installing or starting it from PortalOS belong in the [PortalOS issue tracker](https://github.com/hagvalfar/PortalOS/issues).
