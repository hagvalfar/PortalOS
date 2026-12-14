# PortalOS Roadmap

This roadmap outlines the planned direction and upcoming milestones for **PortalOS**. Community feedback, issue reports, translations, and pull requests are always welcome!

---

## Short-Term Goals (`v0.2.x` – `v0.3.0`)

### 1. Bug Fixes & Hardware Stability
- Continue real-hardware testing and polish on the **Trimui Smart Pro S (`TG5050`)**.
- Refine power management, standby/resume, and shutdown edge cases across firmware revisions.
- Fine-tune **PPSSPP 2.0 (SDL3 / Mali-G57 KMSDRM)** performance, controller mapping, and audio latency.
- Improve Wi-Fi / Bluetooth connection reliability and UI edge cases.

### 2. More Languages (i18n)
- Expand PortalOS beyond **English** and **German**.
- Planned additions: **Spanish, French, Italian, Portuguese, Polish, Japanese, Chinese** (and community-submitted languages).
- Keep PPSSPP's language automatically synced with the selected PortalOS UI language.

---

## Mid-Term Goals (`v0.4.0+`)

### 3. Trimui Smart Pro (`TG5040`) Port
- Bring PortalOS to the original **Trimui Smart Pro (`TG5040` / Allwinner A133P)** alongside the Smart Pro S (`TG5050`).
- Separate `TG5040` cross-compile target, input/LED/power hooks, and dedicated flashable SD images while keeping `TG5050` and `TG5040` clearly separated so users never flash the wrong image.

### 4. Additional Quality-of-Life Features
- One-click **in-place OTA updater** from **Settings → System Update**.
- Per-game PPSSPP settings (override backend / resolution / CPU profile per title).
- Expanded **Theme Store** catalog with community-created `.ptheme` packs.
- Improved `.cso` / `.chd` metadata extraction (reading `PARAM.SFO` and `ICON0.PNG` without requiring uncompressed `.iso`).

---

## Want to Contribute?
- Report bugs or suggest features in **[GitHub Issues](https://github.com/hagvalfar/PortalOS/issues)**.
- Submit translations, custom themes, or App Store entries via Pull Request!
