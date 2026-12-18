// PortalRetro background music: a tiny 16-bit style synthesizer and composer.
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

int main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "usage: %s <seed> <out.wav>\n", argv[0]);
    return 1;
  }
  const int seed = atoi(argv[1]);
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

  FILE *f = fopen(argv[2], "wb");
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
