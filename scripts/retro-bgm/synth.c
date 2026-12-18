// PortalRetro background music: a tiny 16-bit style synthesizer and composer.
// Packs: zen (the original 20, below), snes, gb and psx (further down).
// Every track is composed from a seed (key, mode, tempo, chord progression,
// melody) and rendered with simple console-like voices (pulse lead, triangle
// bass, soft pads, arpeggio, light drums) and an echo, as 22050 Hz mono WAV.
// No samples, no external music: the output is PortalOS's own.
//
//   cc -O2 -o synth synth.c -lm && ./synth <seed> <out.wav>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SR 22050
#define PI 3.14159265358979f

static uint32_t rng_state;
static uint32_t rnd(void) {  // xorshift32
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 17;
  rng_state ^= rng_state << 5;
  return rng_state;
}
static int rndi(int n) { return (int)(rnd() % (uint32_t)n); }
static float rndf(void) { return (float)(rnd() & 0xffffff) / 16777216.0f; }

static float *buf;
static int buf_len;

static float mtof(float m) { return 440.0f * powf(2.0f, (m - 69.0f) / 12.0f); }

// ---- voices ---------------------------------------------------------------
enum { PULSE, TRI, PAD, BELL, KICK, HAT, SNARE };

static float env(float t, float dur, float a, float d, float s, float r) {
  float v;
  if (t < a) v = t / a;
  else if (t < a + d) v = 1.0f - (1.0f - s) * (t - a) / d;
  else v = s;
  if (t > dur) {
    float k = 1.0f - (t - dur) / r;
    v *= k > 0 ? k : 0;
  }
  return v;
}

static void note(int voice, float start, float dur, float midi, float vol, float duty) {
  const float rel = voice == PAD ? 0.9f : voice == BELL ? 0.8f : voice == PULSE ? 0.25f : 0.12f;
  const int s0 = (int)(start * SR);
  const int n = (int)((dur + rel) * SR);
  const float f = mtof(midi);
  float ph = rndf(), ph2 = rndf(), lp = 0, noise_lp = 0;
  for (int i = 0; i < n; ++i) {
    const int k = s0 + i;
    if (k < 0 || k >= buf_len) continue;
    const float t = (float)i / SR;
    float x = 0, e = 0;
    switch (voice) {
      case PULSE: {  // soft pulse lead with delayed vibrato
        const float vib = t > 0.22f ? 1.0f + 0.004f * sinf(2 * PI * 5.2f * t) : 1.0f;
        ph += f * vib / SR;
        ph -= floorf(ph);
        x = ph < duty ? 1.0f : -1.0f;
        lp += 0.28f * (x - lp);  // round the edges
        x = lp;
        e = env(t, dur, 0.012f, 0.18f, 0.62f, rel);
      } break;
      case TRI: {
        ph += f / SR;
        ph -= floorf(ph);
        x = 4.0f * fabsf(ph - 0.5f) - 1.0f;
        e = env(t, dur, 0.004f, 0.25f, 0.55f, rel);
      } break;
      case PAD: {  // two detuned soft saws, low-passed
        ph += f * 1.003f / SR;
        ph -= floorf(ph);
        ph2 += f * 0.997f / SR;
        ph2 -= floorf(ph2);
        x = (2 * ph - 1) + (2 * ph2 - 1);
        lp += 0.06f * (x - lp);
        x = lp;
        e = env(t, dur, 0.35f, 0.5f, 0.8f, rel);
      } break;
      case BELL: {  // simple two-operator FM bell
        const float mod = sinf(2 * PI * f * 3.5f * t) * 1.6f * expf(-t * 4.0f);
        x = sinf(2 * PI * f * t + mod);
        e = expf(-t * 3.2f) * (t > dur ? fmaxf(0, 1 - (t - dur) / rel) : 1);
      } break;
      case KICK: {
        const float fk = 50.0f + 90.0f * expf(-t * 30.0f);
        ph += fk / SR;
        x = sinf(2 * PI * ph);
        e = expf(-t * 14.0f);
      } break;
      case HAT: {
        const float w = rndf() * 2 - 1;
        noise_lp += 0.6f * (w - noise_lp);
        x = w - noise_lp;  // high-passed noise
        e = expf(-t * 60.0f);
      } break;
      case SNARE: {
        const float w = rndf() * 2 - 1;
        noise_lp += 0.35f * (w - noise_lp);
        x = noise_lp * 0.8f + 0.4f * sinf(2 * PI * 190.0f * t);
        e = expf(-t * 22.0f);
      } break;
    }
    buf[k] += x * e * vol;
  }
}

// ---- music theory ---------------------------------------------------------
static const int MODES[4][7] = {
    {0, 2, 4, 5, 7, 9, 11},  // ionian
    {0, 2, 4, 6, 7, 9, 11},  // lydian
    {0, 2, 3, 5, 7, 9, 10},  // dorian
    {0, 2, 3, 5, 7, 8, 10},  // aeolian
};
// Progressions as scale degrees (0-based), one chord per bar.
static const int PROG_MAJOR[][4] = {
    {0, 5, 3, 4}, {0, 3, 5, 4}, {1, 4, 0, 5}, {0, 2, 3, 3}, {3, 4, 2, 5}, {0, 3, 0, 4}, {5, 3, 0, 4}, {0, 5, 1, 4}};
static const int PROG_MINOR[][4] = {
    {0, 5, 2, 6}, {0, 3, 6, 2}, {0, 6, 5, 6}, {0, 3, 4, 0}, {5, 6, 0, 0}, {0, 2, 3, 6}, {3, 6, 0, 5}, {0, 5, 3, 4}};

static int mode;
static int root;  // MIDI note of the key's root (around C4)

static int scale_note(int degree) {  // any integer degree -> MIDI, relative to root
  int oct = degree >= 0 ? degree / 7 : -((6 - degree) / 7);
  int d = degree - oct * 7;
  return root + oct * 12 + MODES[mode][d];
}

static int chord_tone(int chord_deg, int k) { return scale_note(chord_deg + 2 * k); }  // 0 root,1 3rd,2 5th,3 7th

static int is_chord_degree(int deg, int chord_deg) {
  int d = ((deg - chord_deg) % 7 + 7) % 7;
  return d == 0 || d == 2 || d == 4 || d == 6;
}

// ---- composition ----------------------------------------------------------
// Rhythms of one bar in eighths (sum 8); 0 = rest marker handled by negative.
static const int RHY[][8] = {
    {2, 2, 2, 2, 0}, {3, 1, 2, 2, 0}, {4, 2, 2, 0}, {2, 1, 1, 4, 0}, {1, 1, 2, 4, 0}, {6, 2, 0}, {3, 3, 2, 0}, {2, 2, 4, 0}, {8, 0}};
#define NRHY (int)(sizeof(RHY) / sizeof(RHY[0]))

typedef struct {
  int rhythm[4];  // per bar
  int contour[16];
} Motif;

static int zen_main(int seed, const char *out_path) {
  rng_state = 2654435761u * (uint32_t)(seed + 7);
  for (int i = 0; i < 8; ++i) rnd();

  mode = rndi(4);
  root = 55 + rndi(9);  // G3..D#4
  const float bpm = 68 + rndi(25);
  const float beat = 60.0f / bpm, bar = 4 * beat, e8 = beat / 2;
  const int minor = mode >= 2;
  const int (*progs)[4] = minor ? PROG_MINOR : PROG_MAJOR;
  const int pa = rndi(8);
  int pb = rndi(8);
  if (pb == pa) pb = (pb + 3) % 8;
  const int drums = rndi(5);   // 0: none, else style
  const int arp_style = rndi(3);
  const float lead_duty = rndi(2) ? 0.25f : 0.125f;
  const int bell_counter = rndi(2);
  const int half_time = bpm > 84;  // fast ones: chords last two bars

  // Sections: intro 4, A 8, B 8, A 8, outro 4 = 32 bars.
  const int bars = 32;
  const float total = bars * bar + 3.0f;
  buf_len = (int)(total * SR);
  buf = calloc((size_t)buf_len, sizeof(float));

  // Melody motifs for A and B.
  Motif mot[2];
  for (int m = 0; m < 2; ++m) {
    for (int b = 0; b < 4; ++b) mot[m].rhythm[b] = rndi(NRHY - 1);
    mot[m].rhythm[3] = rndi(2) ? 5 : 8;  // phrase ends on a long note
    for (int k = 0; k < 16; ++k) mot[m].contour[k] = rndi(5) - 2;
  }

  int prev_deg = 7 + rndi(3);  // melody degree, around the octave above root
  for (int b = 0; b < bars; ++b) {
    const float t0 = b * bar;
    const int sec = b < 4 ? 0 : b < 12 ? 1 : b < 20 ? 2 : b < 28 ? 3 : 4;  // intro A B A outro
    const int (*prog) = progs[sec == 2 ? pb : pa];
    const int chord = prog[(half_time ? b / 2 : b) % 4];
    const float fade = sec == 4 ? 1.0f - (float)(b - 28) / 5.0f : sec == 0 ? 0.6f + 0.1f * b : 1.0f;

    // Pad: the chord (root, third, fifth, seventh), held for the bar.
    for (int k = 0; k < 4; ++k) note(PAD, t0, bar * 0.98f, chord_tone(chord, k) - (k == 0 ? 12 : 0), 0.045f * fade, 0);
    // Bass: root on 1, fifth or octave on 3, a passing note sometimes.
    const int broot = chord_tone(chord, 0) - 24;
    note(TRI, t0, beat * 1.6f, broot, 0.22f * fade, 0);
    note(TRI, t0 + 2 * beat, beat * 1.4f, rndi(2) ? broot + 12 : chord_tone(chord, 2) - 24, 0.18f * fade, 0);
    if (rndi(3) == 0) note(TRI, t0 + 3.5f * beat, beat * 0.45f, scale_note(chord + 1) - 24, 0.14f * fade, 0);
    // Arpeggio in sixteenths or eighths, quiet.
    if (arp_style > 0 && sec != 0) {
      const int steps = arp_style == 1 ? 16 : 8;
      const float st = bar / steps;
      for (int k = 0; k < steps; ++k) {
        static const int pat[8] = {0, 1, 2, 3, 2, 1, 0, 2};
        note(PULSE, t0 + k * st, st * 0.7f, chord_tone(chord, pat[k % 8]) + 12, 0.035f * fade, 0.125f);
      }
    }
    // Drums: soft kick, hats, a light snare on 3.
    if (drums && sec != 0 && sec != 4) {
      note(KICK, t0, 0.2f, 0, 0.32f, 0);
      if (drums >= 3) note(KICK, t0 + 2.5f * beat, 0.2f, 0, 0.22f, 0);
      for (int k = 0; k < 8; ++k) note(HAT, t0 + k * e8, 0.05f, 0, (k % 2 ? 0.035f : 0.05f), 0);
      if (drums >= 2) note(SNARE, t0 + 2 * beat, 0.1f, 0, 0.11f, 0);
    }
    // Lead melody in A and B; the intro and outro are pads only.
    if (sec >= 1 && sec <= 3) {
      const Motif *mo = &mot[sec == 2 ? 1 : 0];
      const int pb_in = (b - 4) % 8;  // bar within the 8-bar section
      const int *r = RHY[mo->rhythm[pb_in % 4]];
      float t = t0;
      int ci = (pb_in % 4) * 4;
      for (int k = 0; r[k] && k < 8; ++k) {
        int deg = prev_deg + mo->contour[ci++ % 16];
        if (deg < 5) deg += 2;
        if (deg > 13) deg -= 3;
        // Strong beats land on chord tones.
        if ((t - t0) < 0.01f || fabsf((t - t0) - 2 * beat) < 0.01f) {
          while (!is_chord_degree(deg, chord)) deg += (rndi(2) ? 1 : -1);
        }
        // The section's last note: the chord root.
        if (pb_in == 7 && r[k + 1] == 0) deg = chord + 7;
        const float d = r[k] * e8;
        if (!(pb_in % 4 == 1 && k == 0 && rndi(4) == 0)) {  // an occasional breath
          note(PULSE, t, d * 0.92f, scale_note(deg), 0.11f, lead_duty);
          if (bell_counter && sec == 3 && rndi(3) == 0) note(BELL, t, d, scale_note(deg) + 12, 0.04f, 0);
        }
        prev_deg = deg;
        t += d;
      }
    } else if (bell_counter && sec == 0) {
      note(BELL, t0 + beat, beat, chord_tone(chord, 1) + 12, 0.05f, 0);
    }
  }

  // Echo (SNES-like): a delay with low-passed feedback.
  const int dl = (int)(beat * 0.75f * SR);
  float fb_lp = 0;
  for (int i = dl; i < buf_len; ++i) {
    fb_lp += 0.35f * (buf[i - dl] - fb_lp);
    buf[i] += fb_lp * 0.33f;
  }
  // Normalize to -3 dBFS peak with a soft limiter.
  float peak = 0;
  for (int i = 0; i < buf_len; ++i) peak = fmaxf(peak, fabsf(buf[i]));
  const float g = peak > 0 ? 0.7f / peak : 1;

  FILE *f = fopen(out_path, "wb");
  if (!f) return 1;
  const uint32_t data = (uint32_t)buf_len * 2;
  const uint32_t hdr[] = {0x46464952, 36 + data, 0x45564157, 0x20746d66, 16, 0x00010001, SR, SR * 2, 0x00100002, 0x61746164, data};
  fwrite(hdr, 4, 11, f);
  for (int i = 0; i < buf_len; ++i) {
    float x = buf[i] * g;
    x = tanhf(x * 1.1f) / tanhf(1.1f);
    const int16_t s = (int16_t)lrintf(x * 32000.0f);
    fwrite(&s, 2, 1, f);
  }
  fclose(f);
  fprintf(stderr, "seed %d: mode %d root %d bpm %.0f drums %d arp %d\n", seed, mode, root, bpm, drums, arp_style);
  return 0;
}

// ===========================================================================
// Style packs: "Retro Games 16Bit" (snes), "GB/GBC Retro" (gb), "PSX Retro"
// (psx). Same idea as above (everything composed from a seed, no samples, no
// borrowed melodies), but with archetypes per pack: the instruments, form,
// meter, harmony and grooves those eras were known for, played by our own
// voices. Only the style is borrowed; every note is generated here.
// ===========================================================================

static float *send;  // effect send (echo / reverb), mixed back at the end
static float g_send = 0.0f;

static uint32_t nz_state = 0x9e3779b9u;
static float noisef(void) {
  nz_state ^= nz_state << 13;
  nz_state ^= nz_state >> 17;
  nz_state ^= nz_state << 5;
  return (float)(nz_state & 0xffffff) / 8388608.0f - 1.0f;
}

enum {
  V_SQ = 100, V_WAVE, V_NOISE,                     // Game Boy channels
  V_STR, V_BRASS, V_TUBA, V_FLUTE, V_REED, V_PLUCK, V_PIANO, V_MARIMBA,
  V_SAWBASS, V_SYNLEAD, V_ORGAN, V_CHOIR, V_BELL2, V_TIMP,
  V_KICK2, V_SNARE2, V_HAT2, V_OHAT, V_CRASH, V_SHAKER, V_TOM,
};

// Game Boy pitch: the 11-bit frequency register (pulse: 131072/(2048-x)).
static float gb_quant(float f, int wave) {
  const float base = wave ? 65536.0f : 131072.0f;
  int x = (int)lrintf(2048.0f - base / f);
  if (x < 0) x = 0;
  if (x > 2047) x = 2047;
  return base / (2048.0f - (float)x);
}

static int gb_wave[4][32];
static void init_gb_waves(void) {
  for (int i = 0; i < 32; ++i) {
    gb_wave[0][i] = i < 16 ? i : 31 - i;                                 // triangle
    gb_wave[1][i] = i / 2;                                               // saw
    gb_wave[2][i] = i < 2 ? 8 : i < 14 ? 14 : i < 18 ? 8 : i < 30 ? 1 : 8;  // round square
    gb_wave[3][i] = (int)lrintf(7.5f + 7.5f * sinf(2 * PI * i / 32.0f)); // sine
  }
}

static float sawf(float ph) { return 2.0f * ph - 1.0f; }
static float adsr(float t, float dur, float a, float d, float s, float r) { return env(t, dur, a, d, s, r); }

// One note. p1/p2 are voice specific (duty, brightness, decay, ...).
static void play(int v, float start, float dur, float midi, float vol, float p1, float p2) {
  if (vol <= 0.0f || dur <= 0.0f) return;
  float rel = 0.3f, len;
  switch (v) {
    case V_SQ: case V_WAVE: rel = 0.008f; break;
    case V_NOISE: rel = 0.01f; break;
    case V_STR: rel = 0.45f; break;
    case V_CHOIR: rel = 0.7f; break;
    case V_PIANO: rel = 0.3f; break;
    case V_PLUCK: rel = 0.6f; break;
    case V_FLUTE: case V_REED: rel = 0.12f; break;
    case V_BRASS: case V_TUBA: case V_SYNLEAD: rel = 0.12f; break;
    case V_SAWBASS: rel = 0.06f; break;
    case V_ORGAN: rel = 0.08f; break;
    case V_BELL2: rel = 1.4f; break;
    case V_MARIMBA: rel = 0.7f; break;
    default: break;
  }
  switch (v) {
    case V_KICK2: len = 0.45f; break;
    case V_SNARE2: len = 0.35f; break;
    case V_HAT2: len = 0.12f; break;
    case V_OHAT: len = 0.5f; break;
    case V_SHAKER: len = 0.15f; break;
    case V_CRASH: len = 2.6f; break;
    case V_TOM: len = 0.6f; break;
    case V_TIMP: len = dur + 1.6f; break;
    case V_MARIMBA: len = fminf(dur, 0.5f) + rel; break;
    default: len = dur + rel;
  }
  const int s0 = (int)(start * SR);
  const int n = (int)(len * SR);
  const float f0 = mtof(midi);
  float ph = 0, ph2 = 0.33f, ph3 = 0.66f, lp1 = 0, lp2 = 0, hp = 0;
  float r1y1 = 0, r1y2 = 0, r2y1 = 0, r2y2 = 0, x1 = 0, x2 = 0;
  uint32_t lfsr = 0x7fff;
  float clk = 0;
  float *ks = NULL;
  int ksn = 0, ksi = 0;
  if (v == V_PLUCK) {
    ksn = (int)(SR / f0);
    if (ksn < 2) ksn = 2;
    ks = malloc(sizeof(float) * (size_t)ksn);
    float l = 0;
    for (int i = 0; i < ksn; ++i) {
      l += p1 * (noisef() - l);  // p1: brightness of the pluck
      ks[i] = l * (1.5f - p1 * 0.5f);
    }
  }
  for (int i = 0; i < n; ++i) {
    const int k = s0 + i;
    if (k < 0) continue;
    if (k >= buf_len) break;
    const float t = (float)i / SR;
    float x = 0, e = 0;
    switch (v) {
      case V_SQ: {  // p1 duty, p2 volume-envelope steps per second (0: hold)
        float f = gb_quant(f0, 0);
        if (dur > 0.3f && t > 0.25f) f *= 1.0f + 0.005f * sinf(2 * PI * 5.5f * (t - 0.25f));
        ph += f / SR;
        ph -= floorf(ph);
        x = ph < p1 ? 1.0f : -1.0f;
        lp1 += 0.6f * (x - lp1);
        x = lp1;
        int lvl = 15 - (p2 > 0 ? (int)(t * p2) : 0);
        e = (lvl > 0 ? lvl : 0) / 15.0f;
        if (t > dur) e *= fmaxf(0, 1 - (t - dur) / rel);
        if (t < 0.002f) e *= t / 0.002f;
      } break;
      case V_WAVE: {  // p1 wave table
        const float f = gb_quant(f0, 1);
        ph += f / SR;
        ph -= floorf(ph);
        x = (gb_wave[(int)p1 & 3][(int)(ph * 32) & 31] - 7.5f) / 7.5f;
        lp1 += 0.7f * (x - lp1);
        x = lp1;
        e = t > dur ? fmaxf(0, 1 - (t - dur) / rel) : 1.0f;
        if (t < 0.002f) e *= t / 0.002f;
      } break;
      case V_NOISE: {  // p1 clock (Hz), p2 decay steps/s, midi > 0: short (metallic) LFSR
        clk += p1 / SR;
        while (clk >= 1.0f) {
          const uint32_t bit = (lfsr ^ (lfsr >> 1)) & 1u;
          lfsr = (lfsr >> 1) | (bit << 14);
          if (midi > 0) lfsr = (lfsr & ~(1u << 6)) | (bit << 6);
          clk -= 1.0f;
        }
        x = (lfsr & 1u) ? -1.0f : 1.0f;
        int lvl = 15 - (int)(t * p2);
        if (lvl <= 0) { i = n; break; }
        e = lvl / 15.0f;
        if (t > dur) e *= fmaxf(0, 1 - (t - dur) / rel);
      } break;
      case V_STR: {  // p1 brightness, p2 attack
        const float vib = t > 0.3f ? 1.0f + 0.0025f * sinf(2 * PI * 5.0f * t) : 1.0f;
        ph += f0 * vib * 1.005f / SR; ph -= floorf(ph);
        ph2 += f0 * vib * 0.995f / SR; ph2 -= floorf(ph2);
        ph3 += f0 * vib / SR; ph3 -= floorf(ph3);
        x = (sawf(ph) + sawf(ph2) + sawf(ph3)) / 3.0f;
        lp1 += p1 * (x - lp1);
        lp2 += p1 * (lp1 - lp2);
        x = lp2 * 1.6f;
        e = adsr(t, dur, p2, 0.3f, 0.9f, rel);
      } break;
      case V_BRASS: case V_TUBA: {
        const float m = midi - 0.35f * expf(-t * 40.0f);
        const float f = mtof(m);
        ph += f / SR; ph -= floorf(ph);
        x = sawf(ph) + 0.3f * (ph < 0.5f ? 1.0f : -1.0f);
        const float fe = t < 0.04f ? t / 0.04f : 0.45f + 0.55f * expf(-(t - 0.04f) * 6.0f);
        const float c = v == V_TUBA ? 0.03f + 0.10f * fe : 0.05f + 0.28f * fe * (0.6f + p1);
        lp1 += c * (x - lp1);
        lp2 += c * (lp1 - lp2);
        x = lp2 * 1.4f;
        e = adsr(t, dur, 0.025f, 0.25f, 0.8f, rel);
      } break;
      case V_FLUTE: {
        const float vib = t > 0.18f ? 1.0f + 0.005f * sinf(2 * PI * 5.3f * t) : 1.0f;
        ph += f0 * vib / SR; ph -= floorf(ph);
        x = sinf(2 * PI * ph) + 0.12f * sinf(4 * PI * ph);
        lp1 += 0.08f * (noisef() - lp1);
        x += lp1 * (0.25f + 0.6f * expf(-t * 18.0f));
        e = adsr(t, dur, 0.05f, 0.1f, 0.85f, rel);
      } break;
      case V_REED: {
        const float vib = t > 0.2f ? 1.0f + 0.004f * sinf(2 * PI * 5.0f * t) : 1.0f;
        ph += f0 * vib / SR; ph -= floorf(ph);
        x = ph < 0.5f ? 1.0f : -1.0f;
        lp1 += 0.16f * (x - lp1);
        lp2 += 0.16f * (lp1 - lp2);
        x = lp2 * 1.2f + 0.25f * sinf(2 * PI * ph);
        e = adsr(t, dur, 0.03f, 0.1f, 0.85f, rel);
      } break;
      case V_PLUCK: {  // Karplus-Strong; p2: sustain (0..1)
        const int j = (ksi + 1) % ksn;
        const float damp = t < dur ? 0.990f + 0.009f * p2 : 0.95f;
        x = ks[ksi];
        ks[ksi] = damp * 0.5f * (ks[ksi] + ks[j]);
        ksi = j;
        e = 1.0f;
        if (t > len - 0.02f) e = fmaxf(0, (len - t) / 0.02f);
      } break;
      case V_PIANO: {  // p1: hardness
        const float I = (1.0f + p1) * expf(-t * 2.5f) + 0.15f;
        x = sinf(2 * PI * f0 * t + I * sinf(2 * PI * f0 * t)) + 0.3f * sinf(2 * PI * 2.001f * f0 * t) * expf(-t * 4.0f);
        e = expf(-t * (0.8f + f0 / 900.0f)) * (t < 0.003f ? t / 0.003f : 1.0f);
        if (t > dur) e *= fmaxf(0, 1 - (t - dur) / rel);
      } break;
      case V_MARIMBA:
        x = sinf(2 * PI * f0 * t) * expf(-t * (4.0f + f0 / 600.0f)) + 0.35f * sinf(2 * PI * 3.93f * f0 * t) * expf(-t * 30.0f);
        e = t < 0.001f ? t / 0.001f : 1.0f;
        break;
      case V_SAWBASS: {  // p1: pluck amount
        ph += f0 / SR; ph -= floorf(ph);
        x = sawf(ph);
        const float c = 0.04f + 0.3f * p1 * expf(-t * 10.0f);
        lp1 += c * (x - lp1);
        lp2 += c * (lp1 - lp2);
        x = lp2 * 1.8f;
        e = adsr(t, dur, 0.004f, 0.15f, 0.65f, rel);
      } break;
      case V_SYNLEAD: {
        const float vib = t > 0.2f ? 1.0f + 0.006f * sinf(2 * PI * 6.0f * t) : 1.0f;
        ph += f0 * vib * 1.004f / SR; ph -= floorf(ph);
        ph2 += f0 * vib * 0.996f / SR; ph2 -= floorf(ph2);
        x = 0.5f * (sawf(ph) + sawf(ph2)) + 0.3f * (ph < 0.5f ? 1.0f : -1.0f);
        lp1 += 0.3f * (x - lp1);
        x = lp1;
        e = adsr(t, dur, 0.01f, 0.2f, 0.8f, rel);
      } break;
      case V_ORGAN: {
        static const float w[5] = {1.0f, 0.6f, 0.3f, 0.25f, 0.12f};
        static const float h[5] = {1, 2, 3, 4, 8};
        for (int q = 0; q < 5; ++q) x += w[q] * sinf(2 * PI * f0 * h[q] * t);
        x *= 0.45f * (1.0f + 0.08f * sinf(2 * PI * 6.5f * t));
        e = adsr(t, dur, 0.015f, 0.1f, 1.0f, rel);
      } break;
      case V_CHOIR: {  // three voices through two formants ("ah")
        const float vib = 1.0f + 0.003f * sinf(2 * PI * 5.0f * t);
        ph += f0 * vib * 1.007f / SR; ph -= floorf(ph);
        ph2 += f0 * vib * 0.993f / SR; ph2 -= floorf(ph2);
        ph3 += f0 * vib / SR; ph3 -= floorf(ph3);
        const float in = (sawf(ph) + sawf(ph2) + sawf(ph3)) / 3.0f;
        const float rr = 0.985f;
        const float a1 = 2 * rr * cosf(2 * PI * 730.0f / SR), a2 = 2 * rr * cosf(2 * PI * 1090.0f / SR);
        const float g = (1 - rr * rr) * 0.5f;
        const float y1 = g * (in - x2) + a1 * r1y1 - rr * rr * r1y2;
        const float y2 = g * (in - x2) + a2 * r2y1 - rr * rr * r2y2;
        r1y2 = r1y1; r1y1 = y1; r2y2 = r2y1; r2y1 = y2;
        x2 = x1; x1 = in;
        x = (y1 + 0.7f * y2) * 3.0f + 0.15f * in;
        e = adsr(t, dur, 0.35f, 0.3f, 0.9f, rel);
      } break;
      case V_BELL2: {
        const float mod = sinf(2 * PI * f0 * 3.5f * t) * 1.6f * expf(-t * 4.0f);
        x = sinf(2 * PI * f0 * t + mod);
        e = expf(-t * 2.5f) * (t > dur ? fmaxf(0, 1 - (t - dur) / rel) : 1.0f);
      } break;
      case V_TIMP: {
        const float f = f0 * (1.0f + 0.08f * expf(-t * 20.0f));
        ph += f / SR;
        x = sinf(2 * PI * ph) + 0.3f * sinf(2 * PI * 1.5f * ph) * expf(-t * 5.0f) + 0.3f * noisef() * expf(-t * 60.0f);
        e = expf(-t * 2.8f);
      } break;
      case V_KICK2: {
        const float fk = 48.0f + 100.0f * expf(-t * 32.0f);
        ph += fk / SR;
        x = sinf(2 * PI * ph);
        e = expf(-t * 12.0f);
      } break;
      case V_SNARE2: {  // p1: decay
        const float w = noisef();
        lp1 += 0.45f * (w - lp1);
        lp2 += 0.08f * (lp1 - lp2);
        x = (lp1 - lp2) * 1.4f + 0.35f * sinf(2 * PI * 185.0f * t) * expf(-t * 30.0f);
        e = expf(-t * (p1 > 0 ? p1 : 20.0f));
      } break;
      case V_HAT2: case V_OHAT: case V_SHAKER: case V_CRASH: {
        const float w = noisef();
        hp += 0.55f * (w - hp);
        x = w - hp;
        e = v == V_HAT2 ? expf(-t * 70.0f) : v == V_OHAT ? expf(-t * 12.0f) : v == V_CRASH ? expf(-t * 1.9f)
                                                                              : (t < 0.012f ? t / 0.012f : expf(-(t - 0.012f) * 35.0f));
      } break;
      case V_TOM: {
        const float f = f0 * (1.0f + 0.5f * expf(-t * 25.0f));
        ph += f / SR;
        x = sinf(2 * PI * ph) + 0.2f * noisef() * expf(-t * 40.0f);
        e = expf(-t * 7.0f);
      } break;
      default: break;
    }
    const float y = x * e * vol;
    buf[k] += y;
    send[k] += y * g_send;
  }
  free(ks);
}

// ---- harmony ---------------------------------------------------------------
enum { Q_MAJ, Q_MIN, Q_DIM, Q_MAJ7, Q_MIN7, Q_DOM7, Q_SUS4, Q_ADD9 };
static const int QUAL[][4] = {{0, 4, 7, 12}, {0, 3, 7, 12}, {0, 3, 6, 12}, {0, 4, 7, 11},
                              {0, 3, 7, 10}, {0, 4, 7, 10}, {0, 5, 7, 12}, {0, 4, 7, 14}};
typedef struct { int root, q; } Chord;

// One chord per bar, eight bars; roots in semitones above the key's tonic.
static const Chord PROGS[16][8] = {
    {{0, Q_MAJ}, {5, Q_MAJ}, {7, Q_MAJ}, {0, Q_MAJ}, {9, Q_MIN}, {5, Q_MAJ}, {7, Q_MAJ}, {7, Q_DOM7}},      // 0 journey
    {{5, Q_MAJ7}, {7, Q_MAJ}, {4, Q_MIN7}, {9, Q_MIN}, {5, Q_MAJ7}, {7, Q_MAJ}, {0, Q_MAJ}, {0, Q_ADD9}},  // 1 IV-V-iii-vi
    {{0, Q_MAJ}, {10, Q_MAJ}, {5, Q_MAJ}, {0, Q_MAJ}, {0, Q_MAJ}, {10, Q_MAJ}, {5, Q_MAJ}, {7, Q_MAJ}},    // 2 mixolydian
    {{0, Q_MAJ}, {4, Q_MIN}, {5, Q_MAJ}, {5, Q_MIN}, {0, Q_MAJ}, {8, Q_MAJ}, {10, Q_MAJ}, {0, Q_MAJ}},     // 3 bVI-bVII-I
    {{0, Q_MAJ7}, {9, Q_MIN7}, {2, Q_MIN7}, {7, Q_DOM7}, {0, Q_MAJ7}, {9, Q_MIN7}, {5, Q_MAJ7}, {7, Q_SUS4}},  // 4 town
    {{0, Q_MAJ7}, {2, Q_MAJ}, {0, Q_MAJ7}, {2, Q_MAJ}, {5, Q_MAJ7}, {4, Q_MIN7}, {2, Q_MIN7}, {7, Q_DOM7}},    // 5 lydian
    {{0, Q_MAJ}, {7, Q_MAJ}, {9, Q_MIN}, {5, Q_MAJ}, {0, Q_MAJ}, {7, Q_MAJ}, {5, Q_MAJ}, {7, Q_MAJ}},         // 6 pop
    {{2, Q_MIN7}, {7, Q_DOM7}, {0, Q_MAJ7}, {9, Q_MIN7}, {2, Q_MIN7}, {7, Q_DOM7}, {4, Q_MIN7}, {9, Q_DOM7}},  // 7 jazzy
    {{0, Q_MIN}, {8, Q_MAJ}, {3, Q_MAJ}, {10, Q_MAJ}, {0, Q_MIN}, {8, Q_MAJ}, {5, Q_MIN}, {7, Q_MAJ}},       // 8 epic
    {{0, Q_MIN}, {10, Q_MAJ}, {8, Q_MAJ}, {7, Q_MAJ}, {0, Q_MIN}, {10, Q_MAJ}, {8, Q_MAJ}, {7, Q_DOM7}},     // 9 andalusian
    {{0, Q_MIN}, {0, Q_MIN}, {5, Q_MIN}, {5, Q_MIN}, {8, Q_MAJ}, {8, Q_MAJ}, {7, Q_SUS4}, {7, Q_MAJ}},       // 10 dungeon
    {{0, Q_MIN7}, {5, Q_MAJ}, {0, Q_MIN7}, {5, Q_MAJ}, {0, Q_MIN7}, {5, Q_MAJ}, {10, Q_MAJ}, {0, Q_MIN}},    // 11 dorian
    {{0, Q_MIN}, {8, Q_MAJ}, {10, Q_MAJ}, {0, Q_MIN}, {0, Q_MIN}, {8, Q_MAJ}, {10, Q_MAJ}, {7, Q_MAJ}},      // 12 battle
    {{0, Q_MIN}, {5, Q_MIN}, {10, Q_MAJ}, {3, Q_MAJ}, {8, Q_MAJ}, {2, Q_DIM}, {7, Q_MAJ}, {0, Q_MIN}},       // 13 circle of fifths
    {{0, Q_MIN}, {1, Q_MAJ}, {0, Q_MIN}, {7, Q_DOM7}, {0, Q_MIN}, {1, Q_MAJ}, {8, Q_MAJ}, {7, Q_MAJ}},       // 14 phrygian
    {{0, Q_MIN}, {10, Q_MAJ}, {8, Q_MAJ}, {10, Q_MAJ}, {0, Q_MIN}, {10, Q_MAJ}, {8, Q_MAJ}, {7, Q_MAJ}},     // 15 race
};

enum { M_ION, M_LYD, M_MIX, M_AEO, M_DOR, M_HARM, M_PHR };
static const int SCALES[7][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 4, 6, 7, 9, 11}, {0, 2, 4, 5, 7, 9, 10},
                                 {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 11},
                                 {0, 1, 3, 5, 7, 8, 10}};

static int g_key;    // MIDI note of the tonic (lead octave around it)
static int g_scale;  // SCALES index

static int chord_ntones(const Chord *c) { return (c->q == Q_MAJ7 || c->q == Q_MIN7 || c->q == Q_DOM7) ? 4 : 3; }
static int chord_pc(const Chord *c, int k) { return (c->root + QUAL[c->q][k]) % 12; }
static int in_chord(const Chord *c, int pc) {
  for (int k = 0; k < chord_ntones(c); ++k) if (chord_pc(c, k) == ((pc % 12) + 12) % 12) return 1;
  return 0;
}
// The key's scale, bent to the chord: a chord tone outside the scale (the
// major V in minor, bVII in major, ...) replaces its scale neighbour.
static void chord_scale(const Chord *c, int pcs[7]) {
  for (int i = 0; i < 7; ++i) pcs[i] = SCALES[g_scale][i];
  for (int k = 0; k < chord_ntones(c); ++k) {
    const int ct = chord_pc(c, k);
    int found = 0, best = -1, bd = 99;
    for (int i = 0; i < 7; ++i) {
      if (pcs[i] == ct) found = 1;
      int d = abs(pcs[i] - ct);
      if (d > 6) d = 12 - d;
      if (d < bd) { bd = d; best = i; }
    }
    if (!found && bd <= 2) pcs[best] = ct;
  }
  for (int i = 1; i < 7; ++i)  // keep ascending
    for (int j = i; j > 0 && pcs[j] < pcs[j - 1]; --j) { int tmp = pcs[j]; pcs[j] = pcs[j - 1]; pcs[j - 1] = tmp; }
}
static int deg_midi(const Chord *c, int deg) {
  int pcs[7];
  chord_scale(c, pcs);
  const int oct = deg >= 0 ? deg / 7 : -((6 - deg) / 7);
  return g_key + 12 * oct + pcs[deg - oct * 7];
}
static int is_ct_deg(const Chord *c, int deg) { return in_chord(c, deg_midi(c, deg) - g_key); }
static int snap_ct(const Chord *c, int deg) {
  for (int d = 0; d < 4; ++d) {
    if (is_ct_deg(c, deg + d)) return deg + d;
    if (is_ct_deg(c, deg - d)) return deg - d;
  }
  return deg;
}
// Chord voicing around a centre, for pads, strums and stabs.
static int voicing(const Chord *c, int centre, int out[4]) {
  const int nt = chord_ntones(c);
  for (int k = 0; k < nt; ++k) {
    int m = g_key + chord_pc(c, k);
    while (m < centre - 6) m += 12;
    while (m >= centre + 6) m -= 12;
    out[k] = m;
  }
  for (int i = 1; i < nt; ++i)
    for (int j = i; j > 0 && out[j] < out[j - 1]; --j) { int tmp = out[j]; out[j] = out[j - 1]; out[j - 1] = tmp; }
  return nt;
}
static int bass_note(const Chord *c, int k) {  // chord tone k in the bass register (E2..D#3)
  int m = g_key + chord_pc(c, k) - 24;
  while (m < 40) m += 12;
  while (m >= 52) m -= 12;
  return m;
}

// ---- arrangement -----------------------------------------------------------
enum { B_HALF, B_OOMPAH, B_WALK, B_DRIVE, B_DRIVE16, B_SUSTAIN, B_JIG, B_ARP, B_SYNCO };
enum { A_NONE, A_PAD, A_ARP16, A_ARP8, A_STRUM, A_STABS, A_ALBERTI, A_WALTZ, A_TREMOLO, A_OFFBEAT, A_HARP };
enum { D_NONE, D_SOFT, D_MARCH, D_ROCK, D_RACE, D_SWING, D_HALF, D_WALTZ, D_JIG, D_AMBIENT,
       D_GBROCK, D_GBSOFT, D_GBSWING, D_GBBATTLE, D_GBWALTZ };
enum { FX_NONE, FX_ECHO, FX_REVERB };
enum { CT_NONE, CT_THIRDS, CT_GUIDE, CT_ECHO };

typedef struct {
  const char *name;
  int meter;  // 4: 4/4, 3: 3/4, 6: 6/8
  int meter_alt;  // a second meter some tracks use (0: none)
  int bpm_lo, bpm_hi;
  int scales[3];
  int progs[4];
  int lead, lead_alt, lead_oct;
  float lead_p1, legato;
  int counter, counter_voice;
  int bass, bass_voice;
  float bass_p1;
  int acc, acc_voice;
  int pad_voice;
  int drums;
  int density;  // 0 calm, 1 normal, 2 busy
  float swing;
  int fx;
  int modulate;  // the last A section a whole step up
  int timp;      // timpani in intros and on section starts
} Arch;

static const Arch ARCH_SNES[] = {
    {"overworld", 4, 0, 104, 124, {M_ION, M_MIX, M_ION}, {0, 2, 3, 6}, V_BRASS, V_STR, 0, 0.6f, 0.92f,
     CT_GUIDE, V_FLUTE, B_HALF, V_SAWBASS, 0.4f, A_ARP16, V_PLUCK, V_STR, D_MARCH, 1, 0, FX_ECHO, 1, 1},
    {"village", 4, 3, 84, 100, {M_ION, M_LYD, M_ION}, {4, 5, 1, 6}, V_FLUTE, V_REED, 0, 0, 0.9f,
     CT_GUIDE, V_PLUCK, B_HALF, V_PLUCK, 0.5f, A_STRUM, V_PLUCK, V_STR, D_SOFT, 1, 0, FX_ECHO, 0, 0},
    {"mystery", 4, 0, 72, 90, {M_AEO, M_DOR, M_PHR}, {10, 11, 14, 13}, V_BELL2, V_FLUTE, 0, 0, 0.95f,
     CT_GUIDE, V_STR, B_SUSTAIN, V_STR, 0, A_ARP8, V_MARIMBA, V_CHOIR, D_HALF, 0, 0, FX_ECHO, 0, 0},
    {"battle", 4, 0, 140, 160, {M_AEO, M_HARM, M_AEO}, {8, 12, 9, 15}, V_BRASS, V_SYNLEAD, 0, 0.9f, 0.9f,
     CT_THIRDS, V_STR, B_DRIVE, V_SAWBASS, 0.7f, A_STABS, V_STR, -1, D_ROCK, 2, 0, FX_ECHO, 1, 1},
    {"race", 4, 0, 150, 168, {M_DOR, M_AEO, M_MIX}, {15, 11, 2, 12}, V_SYNLEAD, V_BRASS, 0, 0.8f, 0.88f,
     CT_THIRDS, V_SYNLEAD, B_DRIVE16, V_SAWBASS, 0.9f, A_STABS, V_BRASS, -1, D_RACE, 2, 0, FX_ECHO, 1, 0},
    {"theme", 4, 3, 64, 80, {M_AEO, M_HARM, M_ION}, {13, 8, 1, 4}, V_STR, V_REED, 0, 0.2f, 0.97f,
     CT_GUIDE, V_FLUTE, B_HALF, V_STR, 0, A_HARP, V_PLUCK, V_STR, D_NONE, 0, 0, FX_ECHO, 0, 1},
};
static const Arch ARCH_GB[] = {
    {"route", 4, 0, 124, 144, {M_ION, M_MIX, M_ION}, {0, 6, 2, 3}, V_SQ, V_SQ, 0, 0.5f, 0.85f,
     CT_THIRDS, V_SQ, B_ARP, V_WAVE, 2, A_OFFBEAT, V_SQ, -1, D_GBROCK, 1, 0, FX_NONE, 0, 0},
    {"town", 4, 3, 100, 118, {M_ION, M_LYD, M_ION}, {4, 5, 1, 6}, V_SQ, V_SQ, 0, 0.25f, 0.85f,
     CT_ECHO, V_SQ, B_OOMPAH, V_WAVE, 0, A_NONE, V_SQ, -1, D_GBSOFT, 1, 0, FX_NONE, 0, 0},
    {"platform", 4, 0, 132, 150, {M_ION, M_MIX, M_ION}, {6, 7, 0, 3}, V_SQ, V_SQ, 0, 0.125f, 0.6f,
     CT_NONE, V_SQ, B_WALK, V_WAVE, 1, A_OFFBEAT, V_SQ, -1, D_GBSWING, 2, 0.33f, FX_NONE, 0, 0},
    {"cave", 4, 3, 84, 104, {M_PHR, M_HARM, M_AEO}, {14, 10, 13, 11}, V_SQ, V_SQ, 0, 0.25f, 0.9f,
     CT_NONE, V_SQ, B_SUSTAIN, V_WAVE, 3, A_ARP16, V_SQ, -1, D_NONE, 0, 0, FX_NONE, 0, 0},
    {"battle", 4, 0, 150, 172, {M_AEO, M_HARM, M_DOR}, {12, 15, 8, 9}, V_SQ, V_SQ, 0, 0.5f, 0.85f,
     CT_NONE, V_SQ, B_DRIVE, V_WAVE, 2, A_TREMOLO, V_SQ, -1, D_GBBATTLE, 2, 0, FX_NONE, 1, 0},
    {"quest", 4, 0, 120, 140, {M_HARM, M_AEO, M_DOR}, {9, 8, 13, 12}, V_SQ, V_SQ, 0, 0.25f, 0.75f,
     CT_GUIDE, V_SQ, B_OOMPAH, V_WAVE, 1, A_OFFBEAT, V_SQ, -1, D_GBROCK, 1, 0, FX_NONE, 0, 0},
};
static const Arch ARCH_PSX[] = {
    {"waltz", 3, 0, 132, 160, {M_ION, M_AEO, M_HARM}, {1, 13, 4, 8}, V_FLUTE, V_STR, 0, 0.2f, 0.95f,
     CT_GUIDE, V_STR, B_HALF, V_PIANO, 0.3f, A_WALTZ, V_PIANO, V_STR, D_NONE, 1, 0, FX_REVERB, 0, 0},
    {"celtic", 6, 0, 100, 118, {M_DOR, M_MIX, M_ION}, {11, 2, 0, 9}, V_FLUTE, V_FLUTE, 12, 0, 0.85f,
     CT_THIRDS, V_STR, B_JIG, V_PLUCK, 0.4f, A_STRUM, V_PLUCK, -1, D_JIG, 2, 0, FX_REVERB, 0, 0},
    {"bouncy", 4, 0, 112, 132, {M_ION, M_MIX, M_LYD}, {6, 7, 0, 3}, V_REED, V_MARIMBA, 0, 0, 0.7f,
     CT_THIRDS, V_MARIMBA, B_OOMPAH, V_TUBA, 0, A_STABS, V_PLUCK, -1, D_SWING, 2, 0.3f, FX_REVERB, 0, 0},
    {"ambient", 4, 0, 60, 74, {M_AEO, M_DOR, M_PHR}, {10, 14, 11, 13}, V_PIANO, V_BELL2, 0, 0.2f, 1.0f,
     CT_GUIDE, V_BELL2, B_SUSTAIN, V_STR, 0, A_ARP8, V_PIANO, V_CHOIR, D_AMBIENT, 0, 0, FX_REVERB, 0, 1},
    {"gothic", 4, 3, 108, 128, {M_HARM, M_AEO, M_HARM}, {9, 8, 13, 12}, V_STR, V_ORGAN, 0, 0.25f, 0.92f,
     CT_GUIDE, V_BRASS, B_DRIVE, V_SAWBASS, 0.3f, A_ARP16, V_PLUCK, V_CHOIR, D_MARCH, 1, 0, FX_REVERB, 1, 1},
};

// Melody rhythms: one bar in grid steps (16 per 4/4 bar, 12 per 3/4 or 6/8).
static const int RH4[3][8][9] = {
    {{16}, {8, 8}, {12, 4}, {8, 4, 4}, {4, 4, 8}, {6, 2, 8}, {12, 4}, {8, 8}},
    {{4, 4, 4, 4}, {6, 2, 4, 4}, {4, 2, 2, 8}, {2, 2, 4, 8}, {8, 4, 4}, {3, 3, 2, 8}, {4, 4, 8}, {6, 2, 6, 2}},
    {{2, 2, 2, 2, 4, 4}, {2, 2, 4, 2, 2, 4}, {3, 3, 2, 2, 2, 4}, {2, 2, 2, 2, 2, 2, 2, 2}, {4, 2, 2, 4, 2, 2},
     {1, 1, 2, 4, 4, 4}, {3, 3, 2, 4, 4}, {2, 2, 4, 4, 4}}};
static const int RH4_END[4][9] = {{16}, {4, 12}, {8, 8}, {2, 2, 12}};
static const int RH3[3][8][9] = {
    {{12}, {8, 4}, {4, 8}, {12}, {8, 4}, {6, 6}, {4, 8}, {8, 4}},
    {{4, 4, 4}, {6, 2, 4}, {8, 2, 2}, {4, 2, 2, 4}, {2, 2, 8}, {4, 4, 4}, {6, 2, 4}, {4, 8}},
    {{2, 2, 2, 2, 4}, {2, 2, 2, 2, 2, 2}, {3, 1, 4, 4}, {4, 2, 2, 2, 2}, {2, 2, 4, 4}, {4, 2, 2, 4}, {2, 2, 2, 2, 4}, {3, 1, 4, 4}}};
static const int RH3_END[4][9] = {{12}, {4, 8}, {8, 4}, {2, 2, 8}};
static const int RH6[3][8][9] = {
    {{12}, {6, 6}, {9, 3}, {6, 6}, {12}, {6, 6}, {9, 3}, {6, 6}},
    {{4, 2, 4, 2}, {4, 2, 6}, {6, 4, 2}, {2, 2, 2, 6}, {3, 1, 2, 6}, {4, 2, 4, 2}, {6, 4, 2}, {4, 2, 6}},
    {{2, 2, 2, 2, 2, 2}, {4, 2, 2, 2, 2}, {2, 2, 2, 4, 2}, {4, 2, 4, 2}, {2, 2, 2, 2, 2, 2}, {4, 2, 2, 2, 2}, {2, 2, 2, 6}, {3, 1, 2, 2, 2, 2}}};
static const int RH6_END[4][9] = {{12}, {6, 6}, {4, 2, 6}, {2, 2, 2, 6}};

typedef struct { int step, len, deg, bar; } MNote;  // step from the phrase start
typedef struct { MNote n[160]; int count; } Phrase;

typedef struct {
  const Arch *a;
  int meter, S;  // grid steps per bar
  float bpm, bar, step, swing;
  int lead;
} Song;
static Song g;

static float step_time(int s) {  // swing delays every second eighth
  float t = s * g.step;
  if (g.swing > 0 && g.S == 16 && (s % 4) == 2) t += g.swing * g.step;
  return t;
}
static int strong_step(int s) {
  if (g.meter == 4) return s == 0 || s == 8;
  if (g.meter == 6) return s == 0 || s == 6;
  return s == 0;
}

// An 8-bar phrase: bars 1-2 the motif, 3 the motif again (on the new chord),
// 4 a half cadence, 5-6 the motif, 7 a climb, 8 the close.
static void make_phrase(Phrase *p, const Chord *prog, int density) {
  const int(*pool)[9] = g.meter == 4 ? RH4[density] : g.meter == 3 ? RH3[density] : RH6[density];
  const int(*endp)[9] = g.meter == 4 ? RH4_END : g.meter == 3 ? RH3_END : RH6_END;
  const int r1 = rndi(8);
  int r2 = rndi(8);
  if (r2 == r1) r2 = (r2 + 3) % 8;
  int r3 = rndi(8);
  const int *rh[8] = {pool[r1], pool[r2], pool[r1], endp[rndi(4)], pool[r1], pool[r2], pool[r3], endp[rndi(2) * 2]};
  static const int H[8] = {0, 1, 2, 1, 0, 2, 4, 0};  // the phrase's arc, in scale steps
  int contour[3][9];
  for (int c = 0; c < 3; ++c) {
    int mom = rndi(2) ? 1 : -1;
    for (int k = 0; k < 9; ++k) {
      static const int iv[] = {1, 1, 2, -1, -1, -2, 0, 3, -3, 1};
      int d = iv[rndi(10)];
      if (rndi(3) == 0) d = mom;
      mom = d > 0 ? 1 : -1;
      contour[c][k] = d;
    }
  }
  const int base = 7 + rndi(2);
  p->count = 0;
  int deg = base;
  for (int b = 0; b < 8; ++b) {
    const Chord *ch = &prog[b];
    const int *r = rh[b];
    const int *ct = contour[rh[b] == pool[r1] ? 0 : rh[b] == pool[r2] ? 1 : 2];
    int s = 0;
    deg = snap_ct(ch, base + H[b] + (b == 6 ? rndi(2) : 0));
    for (int k = 0; r[k] && k < 9; ++k) {
      if (k > 0) deg += ct[k];
      if (deg > 16) deg -= 3;
      if (deg < 4) deg += 3;
      const int last = r[k + 1] == 0;
      if (strong_step(s) || r[k] >= g.S / 2) deg = snap_ct(ch, deg);
      if (last && b == 3) deg = snap_ct(ch, deg);
      if (last && b == 7) {  // close on the chord's root
        int rd = deg;
        for (int d = 0; d < 7; ++d) {
          if ((deg_midi(ch, deg + d) - g_key - ch->root) % 12 == 0) { rd = deg + d; break; }
          if ((deg_midi(ch, deg - d) - g_key - ch->root) % 12 == 0) { rd = deg - d; break; }
        }
        deg = rd;
      }
      if (p->count < 160) p->n[p->count++] = (MNote){b * g.S + s, r[k], deg, b};
      s += r[k];
    }
  }
}

static float lead_vol(int v) {
  switch (v) {
    case V_SQ: return 0.11f;
    case V_BRASS: return 0.17f;
    case V_STR: return 0.2f;
    case V_FLUTE: return 0.2f;
    case V_REED: return 0.16f;
    case V_SYNLEAD: return 0.12f;
    case V_BELL2: return 0.16f;
    case V_PIANO: return 0.2f;
    case V_MARIMBA: return 0.26f;
    case V_ORGAN: return 0.13f;
    case V_PLUCK: return 0.3f;
    default: return 0.15f;
  }
}

static void lead_note(int v, float t, float d, int midi, float vol, float p1, int gb_decay) {
  switch (v) {
    case V_SQ: play(V_SQ, t, d, midi, vol, p1 > 0 ? p1 : 0.5f, (float)gb_decay); break;
    case V_STR: play(V_STR, t, d, midi, vol, 0.12f + 0.1f * p1, 0.08f); break;
    case V_PLUCK: play(V_PLUCK, t, d, midi, vol, 0.5f, 0.6f); break;
    case V_PIANO: play(V_PIANO, t, d, midi, vol, p1, 0); break;
    default: play(v, t, d, midi, vol, p1, 0); break;
  }
}

static void render_melody(const Phrase *ph, const Chord *prog, float t0, int voice, float vol, int transpose,
                          int harmony, float p1, int gb_decay) {
  const int gb = g.a->lead == V_SQ;
  for (int i = 0; i < ph->count; ++i) {
    const MNote *m = &ph->n[i];
    const Chord *ch = &prog[m->bar];
    const float t = t0 + step_time(m->step);
    const float tend = t0 + step_time(m->step + m->len);
    const float d = (tend - t) * g.a->legato;
    int deg = m->deg + harmony;
    int midi = deg_midi(ch, deg) + transpose;
    // A grace note before some long notes (SNES/PSX), a quick slide on GB.
    if (!gb && harmony == 0 && m->len >= g.S / 4 && rndi(7) == 0 && t - t0 > 0.1f) {
      lead_note(voice, t - 0.07f, 0.06f, deg_midi(ch, deg + 1) + transpose, vol * 0.7f, p1, 0);
    }
    lead_note(voice, t, d, midi, vol, p1, gb_decay);
  }
}

// Counter line: long notes on the chord's 3rd or 7th, moving as little as possible.
static void render_guide(const Chord *prog, float t0, int voice, float vol, int bars) {
  int prev = g_key;
  for (int b = 0; b < bars; ++b) {
    const Chord *ch = &prog[b % 8];
    for (int h = 0; h < 2; ++h) {
      const int k = h == 0 ? 1 : chord_ntones(ch) - 1 >= 3 ? 3 : 2;
      int best = 0, bd = 99;
      for (int o = -2; o <= 2; ++o) {
        const int m = g_key - 12 + chord_pc(ch, k) + 12 * o;
        if (m < g_key - 10 || m > g_key + 4) continue;
        if (abs(m - prev) < bd) { bd = abs(m - prev); best = m; }
      }
      if (best == 0) best = g_key - 5;
      if (h == 0 || best != prev) {
        const float t = t0 + b * g.bar + h * g.bar * 0.5f;
        lead_note(voice, t, g.bar * (h == 0 && best == prev ? 0.98f : 0.48f), best, vol, 0.1f, 0);
      }
      prev = best;
    }
  }
}

static void render_bass(const Chord *ch, const Chord *next, float t0) {
  const Arch *a = g.a;
  const int v = a->bass_voice;
  const float vol = v == V_WAVE ? 0.16f : v == V_PLUCK ? 0.55f : v == V_STR ? 0.22f : v == V_PIANO ? 0.22f : v == V_TUBA ? 0.24f : 0.15f;
  const int r = bass_note(ch, 0), fi = bass_note(ch, 2), th = bass_note(ch, 1);
  const float bp1 = v == V_STR ? 0.08f : a->bass_p1, bp2 = v == V_STR ? 0.06f : 0.6f;
#define BN(step, len, m) play(v, t0 + step_time(step), step_time((step) + (len)) - step_time(step), (float)(m), vol, bp1, bp2)
  switch (a->bass) {
    case B_HALF:
      if (g.meter == 4) { BN(0, 7, r); BN(8, 7, rndi(2) ? fi : r); }
      else if (g.meter == 3) BN(0, 11, r);
      else { BN(0, 5, r); BN(6, 5, fi); }
      break;
    case B_OOMPAH:
      if (g.meter == 4) { BN(0, 3, r); BN(8, 3, fi < r ? fi : fi - 12); }
      else BN(0, 3, r);
      break;
    case B_WALK: {
      const int nr = bass_note(next, 0);
      const int app = nr + (rndi(2) ? 1 : -1);
      BN(0, 3, r); BN(4, 3, th); BN(8, 3, fi); BN(12, 3, app);
    } break;
    case B_DRIVE:
      for (int s = 0; s < g.S; s += 2) BN(s, 1, (s % 8 == 6) ? r + 12 : r);
      break;
    case B_DRIVE16:
      for (int s = 0; s < g.S; ++s) BN(s, 1, (s % 2) ? r + 12 : r);
      break;
    case B_SUSTAIN:
      BN(0, g.S - 1, r);
      break;
    case B_JIG:
      BN(0, 3, r); BN(4, 1, fi); BN(6, 3, r); BN(10, 1, th);
      break;
    case B_ARP: {
      const int pat[4] = {r, fi, r + 12, fi};
      for (int s = 0; s < g.S; s += 2) BN(s, 1, pat[(s / 2) % 4]);
    } break;
    case B_SYNCO:
      BN(0, 2, r); BN(3, 2, r); BN(6, 1, fi); BN(8, 3, r); BN(12, 1, r + 12); BN(14, 1, fi);
      break;
  }
#undef BN
}

static void render_acc(const Chord *ch, float t0, int sec_start) {
  const Arch *a = g.a;
  const int v = a->acc_voice;
  int vo[4];
  const int nt = voicing(ch, v == V_SQ ? 70 : 64, vo);
  const float base_vol = v == V_SQ ? 0.045f : v == V_PLUCK ? 0.16f : v == V_STR ? 0.07f : v == V_PIANO ? 0.09f
                         : v == V_MARIMBA ? 0.12f : v == V_BRASS ? 0.07f : 0.07f;
  switch (a->acc) {
    case A_ARP16: case A_ARP8: {
      const int step = a->acc == A_ARP16 ? 1 : 2;
      static const int pat[8] = {0, 1, 2, 3, 4, 3, 2, 1};
      for (int s = 0; s < g.S; s += step) {
        const int k = pat[(s / step) % 8];
        const int m = k < nt ? vo[k] + 12 : vo[0] + 24;
        play(v, t0 + step_time(s), g.step * step * 0.8f, m, base_vol * (s % 4 == 0 ? 1.0f : 0.75f), v == V_SQ ? 0.125f : 0.7f, v == V_SQ ? 8 : 0.3f);
      }
    } break;
    case A_HARP:
      for (int s = 0; s < g.S; ++s) {
        const int k = s % (nt + 1);
        const int m = k < nt ? vo[k] + 12 * (s / (nt + 1) % 2) : vo[0] + 24;
        play(V_PLUCK, t0 + step_time(s), g.step, m, base_vol * 0.8f, 0.6f, 0.5f);
      }
      break;
    case A_STRUM: {
      const char *pat = g.meter == 4 ? "x...x.x...x.x.x." : g.meter == 6 ? "x..x.xx..x.x" : "x...x...x...";
      for (int s = 0; s < g.S; ++s) {
        if (pat[s] != 'x') continue;
        int e = s + 1;
        while (e < g.S && pat[e] != 'x') ++e;
        const float d = step_time(e) - step_time(s);
        for (int k = 0; k < nt; ++k) play(V_PLUCK, t0 + step_time(s) + 0.012f * k, d, vo[k], base_vol * (s == 0 ? 0.9f : 0.65f), 0.55f, 0.4f);
      }
    } break;
    case A_STABS:
      for (int s = 2; s < g.S; s += 4)
        for (int k = 0; k < nt; ++k) play(v, t0 + step_time(s), g.step * 1.2f, vo[k], base_vol * 0.8f, 0.6f, 0.5f);
      break;
    case A_ALBERTI: {
      const int pat[4] = {0, 2, 1, 2};
      for (int s = 0; s < g.S; s += 2) play(v, t0 + step_time(s), g.step * 2, vo[pat[(s / 2) % 4] % nt], base_vol, 0.2f, 0);
    } break;
    case A_WALTZ:
      for (int s = 4; s < 12; s += 4)
        for (int k = 0; k < nt; ++k) play(v, t0 + step_time(s), g.step * 3, vo[k], base_vol * 0.7f, 0.1f, 0);
      break;
    case A_TREMOLO: {  // the chip-tune chord: one channel cycling through the triad
      const float cyc = 1.0f / 24.0f;
      int k = 0;
      for (float t = 0; t < g.bar - cyc * 0.5f; t += cyc, ++k) play(V_SQ, t0 + t, cyc, vo[k % 3], 0.05f, 0.25f, 0);
    } break;
    case A_OFFBEAT:
      for (int s = 2; s < g.S; s += 4) play(V_SQ, t0 + step_time(s), g.step * 1.5f, vo[(s / 4) % nt], 0.05f, 0.25f, 10);
      break;
    default: break;
  }
  if (a->pad_voice >= 0) {
    const float pv = a->pad_voice == V_CHOIR ? 0.06f : 0.045f;
    for (int k = 0; k < nt; ++k) play(a->pad_voice, t0, g.bar * 0.98f, vo[k], pv, 0.06f, 0.4f);
  }
  (void)sec_start;
}

static void drum_hits(const char *pat, int v, float t0, float vol, float p1, float midi) {
  for (int s = 0; pat[s] && s < g.S; ++s) {
    if (pat[s] == '.') continue;
    const float acc = pat[s] == 'X' ? 1.25f : pat[s] == 'o' ? 0.45f : 1.0f;
    if (v == V_NOISE) play(V_NOISE, t0 + step_time(s), 0.2f, midi, vol * acc, p1, midi > 0 ? 90 : 40);
    else play(v, t0 + step_time(s), 0.1f, midi, vol * acc, p1, 0);
  }
}

static void render_drums(float t0, int bar_in_sec, int sec_len, int first_bar_of_sec) {
  const int fill = bar_in_sec == sec_len - 1;
  const float gs = g_send;
  g_send *= 0.4f;
  switch (g.a->drums) {
    case D_SOFT:
      drum_hits("x.......x.......", V_KICK2, t0, 0.22f, 0, 0);
      drum_hits("..x...x...x...x.", V_SHAKER, t0, 0.05f, 0, 0);
      if (g.meter == 3) break;
      break;
    case D_MARCH:
      drum_hits(g.meter == 3 ? "x..........." : "x.......x.......", V_KICK2, t0, 0.3f, 0, 0);
      drum_hits(fill ? (g.meter == 3 ? "....x.xoxoxx" : "....x...xxxxXXXX") : (g.meter == 3 ? "....x...x.o." : "....x..o....x.o."), V_SNARE2, t0, 0.12f, 22, 0);
      break;
    case D_ROCK:
      drum_hits("x.....x.x.......", V_KICK2, t0, 0.34f, 0, 0);
      drum_hits(fill ? "....x.......xxXX" : "....x.......x...", V_SNARE2, t0, 0.15f, 18, 0);
      drum_hits("x.x.x.x.x.x.x.x.", V_HAT2, t0, 0.05f, 0, 0);
      break;
    case D_RACE:
      drum_hits("x...x...x...x...", V_KICK2, t0, 0.32f, 0, 0);
      drum_hits(fill ? "....x...xxxxXXXX" : "....x.......x..o", V_SNARE2, t0, 0.14f, 20, 0);
      drum_hits("XxxxXxxxXxxxXxxx", V_HAT2, t0, 0.035f, 0, 0);
      break;
    case D_SWING:
      drum_hits("x.......x.......", V_KICK2, t0, 0.26f, 0, 0);
      drum_hits(fill ? "....x.......x.xx" : "....x.......x...", V_SNARE2, t0, 0.09f, 26, 0);
      drum_hits("x...x.x.x...x.x.", V_OHAT, t0, 0.025f, 0, 0);
      break;
    case D_HALF:
      drum_hits("x...............", V_KICK2, t0, 0.22f, 0, 0);
      if (bar_in_sec % 2) drum_hits("........x.......", V_TOM, t0, 0.18f, 0, 45);
      drum_hits(".......x.......x", V_SHAKER, t0, 0.03f, 0, 0);
      break;
    case D_WALTZ:
      drum_hits("x...........", V_KICK2, t0, 0.2f, 0, 0);
      drum_hits("....x...x...", V_SHAKER, t0, 0.04f, 0, 0);
      break;
    case D_JIG:
      drum_hits("X..x..X..x..", V_TOM, t0, 0.2f, 0, 43);
      drum_hits(fill ? "..o..o.xxxXX" : "..o..o..o..o", V_SNARE2, t0, 0.07f, 30, 0);
      break;
    case D_AMBIENT:
      if (bar_in_sec % 4 == 0) play(V_TIMP, t0, 0.5f, 38, 0.2f, 0, 0);
      if (bar_in_sec % 4 == 2) drum_hits("........x.......", V_TOM, t0, 0.1f, 0, 40);
      break;
    case D_GBROCK:
      drum_hits("x.......x.x.....", V_NOISE, t0, 0.09f, 3000, 0);
      drum_hits(fill ? "....x.......xxxx" : "....x.......x...", V_NOISE, t0, 0.08f, 9000, 0);
      drum_hits("..x...x...x...x.", V_NOISE, t0, 0.04f, 30000, 1);
      break;
    case D_GBSOFT:
      drum_hits(g.meter == 3 ? "x..........." : "x.......x.......", V_NOISE, t0, 0.07f, 3000, 0);
      drum_hits(g.meter == 3 ? "....x...x..." : "..x...x...x...x.", V_NOISE, t0, 0.03f, 30000, 1);
      break;
    case D_GBSWING:
      drum_hits("x.......x.......", V_NOISE, t0, 0.08f, 3000, 0);
      drum_hits("....x.......x...", V_NOISE, t0, 0.07f, 9000, 0);
      drum_hits("x...x.x.x...x.x.", V_NOISE, t0, 0.035f, 30000, 1);
      break;
    case D_GBBATTLE:
      drum_hits("x...x...x...x...", V_NOISE, t0, 0.08f, 3000, 0);
      drum_hits(fill ? "....x..x..xxxxxx" : "....x..x....x...", V_NOISE, t0, 0.08f, 9000, 0);
      drum_hits("xxxxxxxxxxxxxxxx", V_NOISE, t0, 0.025f, 30000, 1);
      break;
    default: break;
  }
  if (first_bar_of_sec && (g.a->drums == D_ROCK || g.a->drums == D_RACE || g.a->drums == D_MARCH))
    play(V_CRASH, t0, 1.0f, 0, 0.06f, 0, 0);
  if (first_bar_of_sec && g.a->timp) {
    play(V_TIMP, t0, 0.5f, bass_note(&PROGS[0][0], 0) - 2, 0.0f, 0, 0);
  }
  g_send = gs;
}

static float fx_amount;
static void apply_fx(int fx, float beat) {
  if (fx == FX_ECHO) {  // SNES style echo: a feedback delay with a low-passed loop
    const int dl = (int)(fminf(beat * 0.75f, 0.24f) * SR);
    float lp = 0;
    for (int i = dl; i < buf_len; ++i) {
      lp += 0.4f * (send[i - dl] * 0.5f - lp);
      send[i] += lp * 0.9f;
    }
    for (int i = 0; i < buf_len; ++i) buf[i] += send[i] * fx_amount;
    float l = 0;  // the SNES' soft top end
    for (int i = 0; i < buf_len; ++i) { l += 0.62f * (buf[i] - l); buf[i] = l; }
  } else if (fx == FX_REVERB) {  // Schroeder: four combs, two allpasses
    static const float cd[4] = {0.0297f, 0.0371f, 0.0411f, 0.0437f};
    float *wet = calloc((size_t)buf_len, sizeof(float));
    for (int c = 0; c < 4; ++c) {
      const int d = (int)(cd[c] * SR);
      float *line = calloc((size_t)buf_len, sizeof(float));
      float lp = 0;
      for (int i = 0; i < buf_len; ++i) {
        const float fbk = i >= d ? line[i - d] : 0;
        lp += 0.45f * (fbk - lp);
        line[i] = send[i] + lp * 0.8f;
        wet[i] += line[i] * 0.25f;
      }
      free(line);
    }
    static const float ad[2] = {0.005f, 0.0017f};
    for (int a = 0; a < 2; ++a) {
      const int d = (int)(ad[a] * SR);
      float *o = calloc((size_t)buf_len, sizeof(float));
      for (int i = 0; i < buf_len; ++i) {
        const float xd = i >= d ? wet[i - d] : 0, yd = i >= d ? o[i - d] : 0;
        o[i] = -0.7f * wet[i] + xd + 0.7f * yd;
      }
      memcpy(wet, o, sizeof(float) * (size_t)buf_len);
      free(o);
    }
    for (int i = 0; i < buf_len; ++i) buf[i] += wet[i] * fx_amount;
    free(wet);
  }
}

static int write_wav_rms(const char *path, float target_rms) {
  double sq = 0;
  float peak = 0;
  for (int i = 0; i < buf_len; ++i) { sq += (double)buf[i] * buf[i]; peak = fmaxf(peak, fabsf(buf[i])); }
  const float rms = (float)sqrt(sq / buf_len);
  float gain = rms > 0 ? target_rms / rms : 1.0f;
  if (peak * gain > 1.6f) gain = 1.6f / peak;  // the limiter takes the rest
  FILE *f = fopen(path, "wb");
  if (!f) return 1;
  const uint32_t data = (uint32_t)buf_len * 2;
  const uint32_t hdr[] = {0x46464952, 36 + data, 0x45564157, 0x20746d66, 16, 0x00010001, SR, SR * 2, 0x00100002, 0x61746164, data};
  fwrite(hdr, 4, 11, f);
  float dc = 0;
  for (int i = 0; i < buf_len; ++i) {
    float x = buf[i] * gain;
    dc += 0.0005f * (x - dc);
    x -= dc;
    x = tanhf(x) * 0.93f;  // soft limiter, never past 0.93
    const int16_t s = (int16_t)lrintf(x * 32000.0f);
    fwrite(&s, 2, 1, f);
  }
  fclose(f);
  return 0;
}

static int pack_main(const char *pack, int num, const char *out_path) {
  const Arch *arches;
  int narch, pack_id;
  if (!strcmp(pack, "snes")) { arches = ARCH_SNES; narch = 6; pack_id = 1; }
  else if (!strcmp(pack, "gb")) { arches = ARCH_GB; narch = 6; pack_id = 2; }
  else if (!strcmp(pack, "psx")) { arches = ARCH_PSX; narch = 5; pack_id = 3; }
  else return 2;
  init_gb_waves();
  rng_state = 2654435761u * (uint32_t)(pack_id * 1000 + num + 11);
  for (int i = 0; i < 16; ++i) rnd();
  nz_state = 0x9e3779b9u ^ (uint32_t)(pack_id * 7919 + num);

  const Arch *a = &arches[(num - 1) % narch];
  g.a = a;
  g.meter = (a->meter_alt && rndi(3) == 0) ? a->meter_alt : a->meter;
  g.S = g.meter == 4 ? 16 : 12;
  g.bpm = (float)(a->bpm_lo + rndi(a->bpm_hi - a->bpm_lo + 1));
  if (g.meter == 3 && a->meter == 4) g.bpm *= 1.15f;  // a waltz moves a bit faster
  const float beat = 60.0f / g.bpm;
  g.bar = g.meter == 4 ? 4 * beat : g.meter == 3 ? 3 * beat : 2 * beat;  // 6/8: two dotted-quarter beats
  g.step = g.bar / g.S;
  g.swing = g.meter == 4 ? a->swing : 0.0f;
  g_scale = a->scales[rndi(3)];
  const int minor = g_scale >= M_AEO;
  g_key = 60 + rndi(10) - 2;  // A#3 .. G4
  g.lead = (a->lead_alt != a->lead && rndi(3) == 0) ? a->lead_alt : a->lead;
  // Progressions that fit the mode: majors 0-7, minors 8-15.
  int pa = a->progs[rndi(4)], pb = a->progs[rndi(4)], pc = a->progs[rndi(4)];
  if ((pa >= 8) != minor) pa = minor ? 8 + rndi(8) : rndi(8);
  if ((pb >= 8) != minor) pb = minor ? 8 + rndi(8) : rndi(8);
  if ((pc >= 8) != minor) pc = minor ? 8 + rndi(8) : rndi(8);
  if (pb == pa) pb = minor ? 8 + (pa - 8 + 3) % 8 : (pa + 3) % 8;
  const Chord *progA = PROGS[pa], *progB = PROGS[pb], *progC = PROGS[pc];

  const float target = 85.0f + rndi(26);
  const int max_bars = (int)(140.0f / g.bar) + 16;
  buf_len = (int)((max_bars * g.bar + 6.0f) * SR);
  buf = calloc((size_t)buf_len, sizeof(float));
  send = calloc((size_t)buf_len, sizeof(float));
  fx_amount = a->fx == FX_ECHO ? 0.32f : a->fx == FX_REVERB ? (a->drums == D_AMBIENT ? 0.55f : 0.35f) : 0.0f;
  g_send = a->fx == FX_NONE ? 0.0f : 0.5f;

  Phrase phA, phB, phC;
  make_phrase(&phA, progA, a->density);
  make_phrase(&phB, progB, a->density > 0 && rndi(2) ? a->density - 1 : a->density);
  make_phrase(&phC, progC, a->density);
  const float lp1 = a->lead_p1;
  const int lead_oct = a->lead_oct + (g.lead == V_BELL2 || g.lead == V_MARIMBA ? 0 : 0);
  const int gb_decay = a->legato < 0.7f ? 6 : 0;

  float t = 0.0f;
  // Intro: the A chords without melody (2 or 4 bars).
  const int intro = (g.bar > 2.4f) ? 2 : 4;
  if (a->timp) {
    for (int k = 0; k < 6; ++k) play(V_TIMP, t + g.bar * (intro - 1) + k * g.bar / 8.0f, 0.1f, bass_note(&progA[0], 2), 0.05f + 0.02f * k, 0, 0);
  }
  for (int b = 0; b < intro; ++b) {
    const Chord *ch = &progA[b % 8];
    render_bass(ch, &progA[(b + 1) % 8], t);
    render_acc(ch, t, b == 0);
    if (b >= intro - 2) render_drums(t, b + 8 - intro, 8, 0);
    t += g.bar;
  }
  // Body: A B A' C A'' B' ... until the target length.
  static const int order[] = {0, 1, 2, 3, 2, 1, 2, 0, 1, 3, 2, 1, 2};
  const int nsec = (int)(sizeof(order) / sizeof(order[0]));
  const int has_c = rndi(3) > 0;
  int key_shift = 0;
  for (int si = 0; si < nsec; ++si) {
    int sec = order[si];
    if (sec == 3 && !has_c) continue;
    if (si >= 3 && t + 8 * g.bar > target) break;
    const int is_last_a = sec == 2 && (si + 2 >= nsec || t + 16 * g.bar > target);
    if (a->modulate && is_last_a && si >= 4) key_shift = 2;
    const int saved_key = g_key;
    g_key += key_shift;
    const Phrase *ph = sec == 1 ? &phB : sec == 3 ? &phC : &phA;
    const Chord *prog = sec == 1 ? progB : sec == 3 ? progC : progA;
    const int lv = sec == 3 && a->lead_alt != g.lead ? a->lead_alt : g.lead;
    const float lvol = lead_vol(lv);
    render_melody(ph, prog, t, lv, lvol, lead_oct, 0, lp1, gb_decay);
    const int with_counter = sec == 2 || (sec == 1 && si > 2) || sec == 3;
    if (with_counter) {
      switch (a->counter) {
        case CT_THIRDS:
          render_melody(ph, prog, t, a->counter_voice, lead_vol(a->counter_voice) * 0.55f, lead_oct, -2,
                        a->counter_voice == V_SQ ? 0.25f : 0.3f, gb_decay);
          break;
        case CT_GUIDE:
          render_guide(prog, t, a->counter_voice, lead_vol(a->counter_voice) * 0.5f, 8);
          break;
        case CT_ECHO:  // Game Boy "echo": the second channel a sixteenth later, quieter
          render_melody(ph, prog, t + g.step, V_SQ, lead_vol(V_SQ) * 0.35f, lead_oct, 0, 0.125f, gb_decay);
          break;
        default: break;
      }
    }
    for (int b = 0; b < 8; ++b) {
      const float tb = t + b * g.bar;
      render_bass(&prog[b], &prog[(b + 1) % 8], tb);
      if (!(a->lead == V_SQ && with_counter && a->counter == CT_THIRDS)) render_acc(&prog[b], tb, b == 0);
      if (sec != 3 || b >= 4 || a->drums == D_GBBATTLE || a->drums == D_RACE) render_drums(tb, b, 8, b == 0);
      if (a->timp && b == 0 && sec != 3) play(V_TIMP, tb, 0.5f, bass_note(&prog[0], 0), 0.14f, 0, 0);
    }
    t += 8 * g.bar;
    g_key = saved_key;
    if (key_shift && is_last_a) {  // the modulated A is the last section; the ending stays up there
      g_key = saved_key + key_shift;
      break;
    }
  }
  // Ending: two bars on the tonic, the melody's tonic held, a final hit.
  const Chord tonic = {0, minor ? Q_MIN : Q_MAJ};
  render_bass(&tonic, &tonic, t);
  lead_note(g.lead, t, g.bar * 1.6f, g_key + lead_oct, lead_vol(g.lead) * 0.9f, lp1, 0);
  {
    int vo[4];
    const int nt = voicing(&tonic, 64, vo);
    const int pv = a->pad_voice >= 0 ? a->pad_voice : (a->lead == V_SQ ? V_SQ : V_STR);
    for (int k = 0; k < nt; ++k) play(pv, t, g.bar * 1.6f, vo[k], pv == V_SQ ? 0.035f : 0.06f, pv == V_SQ ? 0.25f : 0.06f, pv == V_SQ ? 4 : 0.3f);
    if (a->drums != D_NONE && a->drums < D_GBROCK) { play(V_KICK2, t, 0.1f, 0, 0.3f, 0, 0); play(V_CRASH, t, 1, 0, 0.06f, 0, 0); }
    if (a->drums >= D_GBROCK) play(V_NOISE, t, 0.6f, 0, 0.08f, 2000, 12);
    if (a->timp) play(V_TIMP, t, 0.5f, bass_note(&tonic, 0), 0.2f, 0, 0);
  }
  t += 2 * g.bar;
  const float end = t + (a->fx == FX_NONE ? 0.6f : 2.5f);
  if ((int)(end * SR) < buf_len) buf_len = (int)(end * SR);
  apply_fx(a->fx, beat);
  // Fade the last half second.
  const int fl = SR / 2;
  for (int i = 0; i < fl && i < buf_len; ++i) buf[buf_len - 1 - i] *= (float)i / fl;
  fprintf(stderr, "%s %d: %s meter %d bpm %.0f scale %d key %d lead %d %.1f s\n", pack, num, a->name, g.meter, g.bpm,
          g_scale, g_key, g.lead, (float)buf_len / SR);
  const float target_rms = pack_id == 2 ? 0.18f : 0.168f;
  return write_wav_rms(out_path, target_rms);
}

int main(int argc, char **argv) {
  if (argc == 3) return zen_main(atoi(argv[1]), argv[2]);  // the original 20 ("16Bit Zen")
  if (argc == 4 && !strcmp(argv[1], "zen")) return zen_main(atoi(argv[2]), argv[3]);
  if (argc == 4) return pack_main(argv[1], atoi(argv[2]), argv[3]);
  fprintf(stderr, "usage: %s [zen|snes|gb|psx] <n> <out.wav>\n", argv[0]);
  return 1;
}
