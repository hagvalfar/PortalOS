# PortalRetro Background Music

PortalRetro plays background music on its home screens. You can choose one of four built-in music styles, mix them all, or play **your own music** from the SD card.

Settings: **System → Interface & Music**

| Setting | What it does |
|---|---|
| **Background music** | On / off |
| **Music style** | *16Bit Zen*, *Retro Games 16Bit*, *GB/GBC Retro*, *PSX Retro*, *All mixed* or *Own music (/BGM)*. A new style starts with the next track (right away). |
| **Music volume** | 10–100 % |
| **Next track** | Skips to another track of the same style |

Tracks play in random order, never the same track twice in a row. After each track there is a two-second pause. The music stops while a game, an app or the music player runs, and comes back afterwards. Auto sleep still works while background music plays.

---

## 1. Built-in styles

All built-in tracks are PortalOS's own. A small synthesizer in the repository composes and renders them (see [section 4](#4-for-developers-how-the-built-in-tracks-are-made)). The styles are inspired by the sound of classic consoles: their instruments, tempos, harmonies and song forms. They do **not** copy or rearrange melodies from any game.

| Style | Tracks | Sound |
|---|---|---|
| **16Bit Zen** | 20 | Calm, slow 16-bit tracks: soft pads, pulse lead, light drums, echo. The original PortalRetro music. |
| **Retro Games 16Bit** | 30 | Super Nintendo era: overworld marches with brass and harp, village tunes with flute and guitar, mysterious dungeon pieces, fast battle themes, futuristic racing tracks and slow emotional themes with strings. Echo like the SNES sound chip. |
| **GB/GBC Retro** | 30 | Game Boy sound: two square-wave channels, a 4-bit wave bass and a noise channel for drums, tuned like the real hardware. Route and town themes, bouncy platformer tunes, cave tracks, fast battle themes and puzzle/quest pieces. |
| **PSX Retro** | 20 | The PlayStation era, still played with 16-bit voices: waltzes with piano and strings, Celtic jigs in 6/8 with whistle and fiddle, bouncy platformer tunes with clarinet, marimba and tuba, slow ambient exploration with choir and piano, and gothic pieces with harpsichord, organ and choir. Reverb instead of echo. |
| **All mixed** | 100 | All four styles together |

Each track is 1:15 to 2:00 minutes long. All of them are normalized to the same loudness, so the mix has no loud or quiet outliers.

---

## 2. Adding your own music

1. Connect the device to your computer (**System → System → USB File Transfer (MTP)**) or put the SD card into a card reader.
2. Create a folder named **`BGM`** in the **root of the SD card** (next to `Music`, `Roms` and `PortalOS`).
3. Copy your music files into it. Sub-folders are fine, for example `BGM/Chill/` and `BGM/Synthwave/`.
4. On the device: **System → Interface & Music → Music style → Own music (/BGM)**.

```
SD card
├── BGM/                  ← your background music
│   ├── morning-theme.ogg
│   ├── Chill/
│   │   └── rainy-day.mp3
│   └── Synthwave/
│       └── night-drive.ogg
├── Music/                ← music player library (not used for background music)
├── PortalOS/
└── Roms/
```

PortalOS reads the folder again before every track. New files play without a restart. If `BGM` is missing or empty, the built-in *16Bit Zen* tracks play instead.

`BGM` is separate from `Music`: songs in `BGM` do not appear in the Music tab, and songs in `Music` are not used as background music. To use a song in both places, copy it into both folders.

---

## 3. File requirements

| | Recommended | Also works | Not supported |
|---|---|---|---|
| **Format** | **OGG Vorbis** (`.ogg`) | MP3 (`.mp3`), WAV (`.wav`), FLAC (`.flac`) | AAC/M4A (`.m4a`, `.aac`), Opus (`.opus`), WMA, MIDI, video files |
| **Sample rate** | 44.1 kHz | 22.05 kHz, 48 kHz | — |
| **Channels** | Stereo or mono | — | — |
| **Bitrate** | OGG quality 3–5 (about 112–160 kbit/s), MP3 128–192 kbit/s | Higher works but wastes space | — |
| **Length** | **1–5 minutes** per track | Up to about 10 minutes | — |
| **Loudness** | About **−16 LUFS** (like the built-in tracks) | — | — |
| **File size** | Under 10 MB per track | — | — |
| **Number of tracks** | Any; a few hundred is no problem | — | — |

**Notes**

- **Length:** each track plays once from start to end. It does not loop, and the next track follows after two seconds. Very long files (mixes, full albums) work, but *Next track* is the only way to skip within them.
- **Loudness:** if your files are much louder than the built-in music, turn *Music volume* down, or level them as shown below.
- **WAV** files are large (about 10 MB per minute in CD quality). Use them only for short tracks.
- Files and folders whose names start with a dot (such as `._song.mp3`, which macOS creates on FAT cards) are ignored.
- File names can be anything. Upper- or lower-case extensions both work (`.OGG`, `.ogg`).
- Use only music you have the rights to.

### Converting and levelling files with ffmpeg

On a computer with [ffmpeg](https://ffmpeg.org/) installed, this turns any audio file into a well-levelled OGG:

```sh
ffmpeg -i "input.m4a" -vn -af loudnorm=I=-16:TP=-1.5:LRA=11 -ar 44100 -c:a libvorbis -q:a 4 "output.ogg"
```

A whole folder at once (Linux / macOS):

```sh
mkdir -p BGM
for f in *.mp3 *.m4a *.flac *.wav; do
  [ -e "$f" ] || continue
  ffmpeg -n -i "$f" -vn -af loudnorm=I=-16:TP=-1.5:LRA=11 -ar 44100 -c:a libvorbis -q:a 4 "BGM/${f%.*}.ogg"
done
```

---

## 4. For developers: how the built-in tracks are made

| File | Role |
|---|---|
| `scripts/retro-bgm/synth.c` | Synthesizer and composer, plain C without dependencies. It composes every track from a fixed seed: key, mode, tempo, meter, chord progressions, melody motifs and arrangement. Then it renders the track at 22.05 kHz mono. |
| `scripts/gen-retro-bgm.sh` | Builds the synthesizer and renders all styles (or the ones named: `./scripts/gen-retro-bgm.sh snes gb`) to `assets/retro_bgm/<style>/<style>_NN.ogg` (Vorbis q1). Needs `cc` and `ffmpeg` with libvorbis. |

The output is reproducible: the same seed always gives the same track. Each style has several archetypes, and a track's number picks its archetype and seed.

| Style folder | Archetypes |
|---|---|
| `zen` | One calm style: pulse lead, triangle bass, pads, arpeggio, echo |
| `snes` | overworld, village, mystery, battle, race, theme |
| `gb` | route, town, platform, cave, battle, quest (two pulse channels, wave channel with GB wave tables, LFSR noise, GB pitch registers) |
| `psx` | waltz (3/4), celtic (6/8), bouncy (swing), ambient, gothic |

Render a single track to listen to: `cc -O2 -o synth scripts/retro-bgm/synth.c -lm && ./synth snes 4 out.wav`.

In the app, `XmbApp::update_bgm()` and `XmbApp::scan_bgm_tracks()` (`src/ui/xmb.cpp`) handle playback. The settings are `retro_bgm`, `retro_bgm_volume` and `retro_bgm_style` (`zen`, `snes`, `gb`, `psx`, `mix`, `custom`) in `portal.conf`.
