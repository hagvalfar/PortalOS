# DAP Music Player

PortalOS includes a built-in, 64-bit-safe **Digital Audio Player (DAP)** designed for everyday portable listening on the **Trimui Brick (`TG3040`)**, **Trimui Smart Pro (`TG5040`)**, and **Trimui Smart Pro S (`TG5050`)**.

![PortalOS DAP Music Player](https://raw.githubusercontent.com/hagvalfar/PortalOS/main/docs/img/dap-music-player.png)

---

## 1. Supported Audio Formats

Copy your music files into **`/Music/`** on the SD card (subfolders by artist/album are supported).

| Format | Decoder | Features |
|---|---|---|
| **`.mp3`** | Native streaming (`dr_mp3`) | 64-bit-safe, seek ±10s, duration, live spectrum & EQ |
| **`.flac`** | Native streaming (`dr_flac`) | Lossless 16/24-bit, seek ±10s, duration, live spectrum & EQ |
| **`.m4a`** | Native streaming (`minimp4` + `maac`) | AAC-LC, seek ±10s, duration, live spectrum & EQ |
| **`.ogg` / `.wav`** | `SDL2_mixer` | Full playback, live spectrum & EQ |

> **Album Art:** Place `cover.jpg` or `folder.jpg` inside an album folder (or embed artwork) to display album art directly in the Now Playing card.

---

## 2. DAP Features

- **5 Real-Time Audio-Reactive Visualizers:** Powered by a `Mix_SetPostMix` 24-band logarithmic Goertzel spectrum analyzer + 64-point oscilloscope (*Spectrum Bars*, *Mirror Wave*, *Oscilloscope*, *Radial Pulse*, *Aurora*).
- **Real-Time Software EQ (5 Presets):** Lightweight 2-band stereo shelf filter applied directly to the audio stream across all formats:
  - `Flat` — untouched original signal
  - `Bass Boost` — punchy low-end boost for earbuds/IEMs
  - `Vocal` — clear mids for podcasts, vocals, and acoustics
  - `Warm` — relaxed treble with fuller bass
  - `Treble` — crisp highs and detail
- **Playback Modes & Auto-Advance:** Cycle between `Repeat: Off`, `Repeat: All`, `Repeat: One`, and `Mode: Shuffle`.
- **Progress Bar & Seeking:** Displays elapsed / total time (`MM:SS / MM:SS`) and lets you scrub backward/forward in **±10 second** steps.
- **DAP Screen-Off / Pocket Hold Mode:** Press **`SELECT`** (or **`START`**) to turn off the display backlight (`/sys/class/backlight/*/brightness` → `0`) and lock all face buttons while music keeps playing in your pocket. Hardware volume keys (`Vol+` / `Vol−`) stay active. Press **`SELECT`** or **`START`** again to wake the screen and unlock controls.

---

## 3. Controls in the Music Player

| Button | Action |
|---|---|
| **A (Confirm)** | Play / Pause |
| **B (Cancel)** | Return to XMB (music keeps playing in the background) |
| **L1 / R1** | Previous / Next track |
| **Left / Right** | Seek −10s / +10s (MP3/FLAC/M4A) or Previous / Next track |
| **Up / Down** | Switch Visualizer mode (1–5) |
| **X (Square)** | Cycle Software EQ preset (*Flat / Bass / Vocal / Warm / Treble*) |
| **Y (Options)** | Cycle Repeat / Shuffle mode (*Off / Repeat All / Repeat One / Shuffle*) |
| **SELECT / START** | Toggle **DAP Screen-Off / Pocket Hold Mode** |
| **Vol+ / Vol−** | Adjust volume (works even while Screen-Off Hold is active) |

---

## 4. Library Management

From the **Music** tab in XMB:
- **Search & Sort:** Filter tracks by title/artist or switch sort order.
- **Delete Track:** Remove unwanted audio files directly on the device with a confirmation prompt.
- **Sync Music:** Use **[PortalOS Sync](PortalOS-Sync)** to transfer your `/Music` library between two Trimui handhelds over Wi-Fi or USB-C, or from a USB flash drive.
