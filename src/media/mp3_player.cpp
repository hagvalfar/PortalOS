#include "media/mp3_player.hpp"

#ifdef PORTAL_HAS_SDL_MIXER

#include <SDL2/SDL_mixer.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wtype-limits"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define DR_MP3_IMPLEMENTATION
#include "media/dr_mp3.h"

#define DR_FLAC_IMPLEMENTATION
#include "media/dr_flac.h"

#define MINIMP4_IMPLEMENTATION
#include "media/minimp4.h"

#define MAAC_IMPLEMENTATION
#include "media/maac.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace portal {
namespace {

std::string lower_ext(const std::string& path) {
  const auto dot = path.rfind('.');
  if (dot == std::string::npos) return {};
  std::string ext = path.substr(dot);
  for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return ext;
}

int mp4_file_read(int64_t offset, void* buffer, size_t size, void* token) {
  FILE* f = static_cast<FILE*>(token);
  if (!f) return -1;
  if (std::fseek(f, static_cast<long>(offset), SEEK_SET) != 0) return -1;
  return std::fread(buffer, 1, size, f) == size ? 0 : -1;
}

inline std::int16_t clamp_s16(double v) {
  if (v > 32767.0) return 32767;
  if (v < -32768.0) return -32768;
  return static_cast<std::int16_t>(v);
}

constexpr double kPi = 3.14159265358979323846;

}  // namespace

enum class CodecKind { None, Mp3, Flac, M4a };

struct Mp3Player::Impl {
  CodecKind kind = CodecKind::None;

  // MP3
  drmp3 mp3{};

  // FLAC
  drflac* flac = nullptr;

  // M4A (MP4 + AAC-LC)
  FILE* m4a_file = nullptr;
  MP4D_demux_t mp4{};
  bool mp4_open = false;
  unsigned m4a_track = 0;
  unsigned m4a_sample_idx = 0;
  unsigned m4a_sample_count = 0;
  maac_raw aac{};
  maac_bitreader br{};
  maac_channel ch[2]{};
  std::vector<std::uint8_t> pkt_buf;
  std::vector<std::int16_t> m4a_pcm;  // decoded interleaved frames waiting to be consumed
  std::size_t m4a_pcm_pos = 0;        // in frames

  // Output / resampling state
  int out_freq = 44100;
  int out_channels = 2;
  std::uint32_t src_rate = 44100;
  std::uint32_t src_ch = 2;
  double src_pos = 0.0;
  std::vector<std::int16_t> src_buf;  // interleaved frames (src_ch samples per frame)
  std::size_t src_frames = 0;
  std::uint64_t played_frames = 0;
  std::uint64_t total_frames = 0;
  bool eof = false;

  ~Impl() {
    if (kind == CodecKind::Mp3) {
      drmp3_uninit(&mp3);
    } else if (kind == CodecKind::Flac && flac) {
      drflac_close(flac);
      flac = nullptr;
    } else if (kind == CodecKind::M4a) {
      if (mp4_open) {
        MP4D_close(&mp4);
        mp4_open = false;
      }
      if (m4a_file) {
        std::fclose(m4a_file);
        m4a_file = nullptr;
      }
    }
  }

  // Decode next AAC frame from M4A into m4a_pcm. Returns false on EOF/fatal error.
  bool decode_next_m4a_frame() {
    m4a_pcm.clear();
    m4a_pcm_pos = 0;
    while (m4a_sample_idx < m4a_sample_count) {
      unsigned frame_bytes = 0;
      unsigned dts = 0, pts = 0, dur = 0;
      int is_sync = 0;
      const MP4D_file_offset_t off = MP4D_frame_offset(
          &mp4, m4a_track, m4a_sample_idx++, &frame_bytes, &dts, &pts, &dur, &is_sync);
      if (frame_bytes == 0 || !m4a_file) continue;

      pkt_buf.resize(frame_bytes + 8, 0);
      if (std::fseek(m4a_file, static_cast<long>(off), SEEK_SET) != 0) return false;
      if (std::fread(pkt_buf.data(), 1, frame_bytes, m4a_file) != frame_bytes) return false;

      maac_bitreader_init(&br);
      br.data = pkt_buf.data();
      br.len = static_cast<maac_u32>(frame_bytes);
      br.pos = 0;

      const MAAC_RESULT res = maac_raw_decode(&aac, &br);
      if (res != MAAC_OK) continue;

      const maac_u16 n = ch[0].n_samples;
      if (n == 0) continue;

      const std::uint32_t sc = src_ch;
      m4a_pcm.resize(static_cast<std::size_t>(n) * sc);
      for (maac_u16 i = 0; i < n; ++i) {
        m4a_pcm[static_cast<std::size_t>(i) * sc] = clamp_s16(static_cast<double>(ch[0].samples[i]));
        if (sc >= 2) {
          const double rval = (ch[1].n_samples > i) ? static_cast<double>(ch[1].samples[i])
                                                    : static_cast<double>(ch[0].samples[i]);
          m4a_pcm[static_cast<std::size_t>(i) * sc + 1] = clamp_s16(rval);
        }
      }
      return true;
    }
    return false;
  }

  // Reads up to `frames` interleaved S16 frames in source rate/channels.
  std::size_t read_source_frames(std::int16_t* dst, std::size_t frames) {
    if (kind == CodecKind::Mp3) {
      return static_cast<std::size_t>(
          drmp3_read_pcm_frames_s16(&mp3, static_cast<drmp3_uint64>(frames), dst));
    }
    if (kind == CodecKind::Flac && flac) {
      return static_cast<std::size_t>(
          drflac_read_pcm_frames_s16(flac, static_cast<drflac_uint64>(frames), dst));
    }
    if (kind == CodecKind::M4a) {
      std::size_t total = 0;
      const std::uint32_t sc = src_ch;
      while (total < frames) {
        const std::size_t avail = (m4a_pcm.size() / sc) - m4a_pcm_pos;
        if (avail == 0) {
          if (!decode_next_m4a_frame()) break;
          continue;
        }
        const std::size_t take = std::min(avail, frames - total);
        std::memcpy(dst + total * sc, m4a_pcm.data() + m4a_pcm_pos * sc,
                    take * sc * sizeof(std::int16_t));
        m4a_pcm_pos += take;
        total += take;
      }
      return total;
    }
    return 0;
  }
};

Mp3Player::~Mp3Player() {
  stop();
  shutdown_analyzer();
}

void Mp3Player::init_analyzer() {
  if (!analyzer_installed_) {
    Mix_SetPostMix(&Mp3Player::postmix_callback, this);
    analyzer_installed_ = true;
  }
}

void Mp3Player::shutdown_analyzer() {
  if (analyzer_installed_) {
    Mix_SetPostMix(nullptr, nullptr);
    analyzer_installed_ = false;
  }
}

bool Mp3Player::supports_extension(const std::string& path) {
  const std::string ext = lower_ext(path);
  return ext == ".mp3" || ext == ".flac" || ext == ".m4a";
}

bool Mp3Player::play(const std::string& path) {
  stop();

  const std::string ext = lower_ext(path);
  auto* next = new Impl();

  if (ext == ".mp3") {
    if (!drmp3_init_file(&next->mp3, path.c_str(), nullptr)) {
      std::fprintf(stderr, "[PortalOS] dr_mp3 failed to open: %s\n", path.c_str());
      delete next;
      return false;
    }
    next->kind = CodecKind::Mp3;
    next->src_rate = next->mp3.sampleRate > 0 ? next->mp3.sampleRate : 44100;
    next->src_ch = next->mp3.channels > 0 ? next->mp3.channels : 2;
    next->total_frames = drmp3_get_pcm_frame_count(&next->mp3);
  } else if (ext == ".flac") {
    next->flac = drflac_open_file(path.c_str(), nullptr);
    if (!next->flac) {
      std::fprintf(stderr, "[PortalOS] dr_flac failed to open: %s\n", path.c_str());
      delete next;
      return false;
    }
    next->kind = CodecKind::Flac;
    next->src_rate = next->flac->sampleRate > 0 ? next->flac->sampleRate : 44100;
    next->src_ch = next->flac->channels > 0 ? next->flac->channels : 2;
    next->total_frames = next->flac->totalPCMFrameCount;
  } else if (ext == ".m4a") {
    next->kind = CodecKind::M4a;
    next->m4a_file = std::fopen(path.c_str(), "rb");
    if (!next->m4a_file) {
      std::fprintf(stderr, "[PortalOS] m4a fopen failed: %s\n", path.c_str());
      delete next;
      return false;
    }
    std::fseek(next->m4a_file, 0, SEEK_END);
    const long fsize = std::ftell(next->m4a_file);
    std::fseek(next->m4a_file, 0, SEEK_SET);
    if (fsize <= 0 || !MP4D_open(&next->mp4, mp4_file_read, next->m4a_file, fsize)) {
      std::fprintf(stderr, "[PortalOS] minimp4 failed to parse: %s\n", path.c_str());
      delete next;
      return false;
    }
    next->mp4_open = true;

    // Find first AAC audio track
    bool found = false;
    for (unsigned t = 0; t < next->mp4.track_count; ++t) {
      const MP4D_track_t& tr = next->mp4.track[t];
      if (tr.handler_type == MP4D_HANDLER_TYPE_SOUN && tr.sample_count > 0 &&
          tr.dsi && tr.dsi_bytes >= 2) {
        next->m4a_track = t;
        next->m4a_sample_count = tr.sample_count;
        next->src_rate = tr.SampleDescription.audio.samplerate_hz > 0
                             ? tr.SampleDescription.audio.samplerate_hz
                             : 44100;
        next->src_ch = (tr.SampleDescription.audio.channelcount >= 2) ? 2 : 1;
        found = true;
        break;
      }
    }
    if (!found) {
      std::fprintf(stderr, "[PortalOS] m4a has no supported AAC audio track: %s\n", path.c_str());
      delete next;
      return false;
    }

    maac_raw_init(&next->aac);
    maac_channel_init(&next->ch[0]);
    maac_channel_init(&next->ch[1]);
    next->aac.out_channels = next->ch;
    next->aac.num_out_channels = static_cast<maac_u32>(next->src_ch);
    const MP4D_track_t& tr = next->mp4.track[next->m4a_track];
    if (maac_raw_config(&next->aac, tr.dsi, static_cast<maac_u32>(tr.dsi_bytes)) != MAAC_OK) {
      std::fprintf(stderr, "[PortalOS] miniaac config failed (unsupported profile, e.g. ALAC/HE-AAC): %s\n",
                   path.c_str());
      delete next;
      return false;
    }
    next->total_frames = static_cast<std::uint64_t>(next->m4a_sample_count) * 1024ULL;
  } else {
    delete next;
    return false;
  }

  int freq = 44100;
  Uint16 fmt = 0;
  int ch = 2;
  if (Mix_QuerySpec(&freq, &fmt, &ch)) {
    next->out_freq = freq > 0 ? freq : 44100;
    next->out_channels = ch > 0 ? ch : 2;
  }

  {
    std::lock_guard<std::mutex> lock(mutex_);
    impl_ = next;
    paused_.store(false);
    eof_.store(false);
    pos_sec_.store(0.0);
    dur_sec_.store(next->src_rate > 0
                       ? static_cast<double>(next->total_frames) / static_cast<double>(next->src_rate)
                       : 0.0);
    active_.store(true);
  }
  Mix_HookMusic(&Mp3Player::audio_callback, this);
  return true;
}

bool Mp3Player::seek_relative(int delta_sec) {
  std::lock_guard<std::mutex> lock(mutex_);
  Impl* d = impl_;
  if (!d || !active_.load() || d->src_rate == 0) return false;

  const std::int64_t cur = static_cast<std::int64_t>(d->played_frames);
  const std::int64_t delta = static_cast<std::int64_t>(delta_sec) * static_cast<std::int64_t>(d->src_rate);
  std::int64_t target = std::max<std::int64_t>(0, cur + delta);
  if (d->total_frames > 0 && target >= static_cast<std::int64_t>(d->total_frames)) {
    target = static_cast<std::int64_t>(d->total_frames) - static_cast<std::int64_t>(d->src_rate);
    if (target < 0) target = 0;
  }

  bool ok = false;
  if (d->kind == CodecKind::Mp3) {
    ok = drmp3_seek_to_pcm_frame(&d->mp3, static_cast<drmp3_uint64>(target)) != 0;
  } else if (d->kind == CodecKind::Flac && d->flac) {
    ok = drflac_seek_to_pcm_frame(d->flac, static_cast<drflac_uint64>(target)) != 0;
  } else if (d->kind == CodecKind::M4a) {
    unsigned idx = static_cast<unsigned>(target / 1024);
    if (idx >= d->m4a_sample_count && d->m4a_sample_count > 0) idx = d->m4a_sample_count - 1;
    d->m4a_sample_idx = idx;
    d->m4a_pcm.clear();
    d->m4a_pcm_pos = 0;
    target = static_cast<std::int64_t>(idx) * 1024;
    ok = true;
  }
  if (!ok) return false;

  d->played_frames = static_cast<std::uint64_t>(target);
  d->src_frames = 0;
  d->src_pos = 0.0;
  d->eof = false;
  eof_.store(false);
  pos_sec_.store(static_cast<double>(d->played_frames) / static_cast<double>(d->src_rate));
  return true;
}

void Mp3Player::set_paused(bool paused) { paused_.store(paused); }

void Mp3Player::stop() {
  if (active_.exchange(false)) {
    Mix_HookMusic(nullptr, nullptr);
  }
  paused_.store(false);
  eof_.store(false);
  pos_sec_.store(0.0);
  dur_sec_.store(0.0);
  std::lock_guard<std::mutex> lock(mutex_);
  if (impl_) {
    delete impl_;
    impl_ = nullptr;
  }
}

void Mp3Player::postmix_callback(void* udata, std::uint8_t* stream, int len) {
  auto* self = static_cast<Mp3Player*>(udata);
  if (!self || !stream || len < 4) return;

  auto* s16 = reinterpret_cast<std::int16_t*>(stream);
  const std::size_t frames = static_cast<std::size_t>(len) / (sizeof(std::int16_t) * 2);
  if (frames == 0) return;

  // Lightweight real-time 2-band software EQ (low shelf ~180 Hz, high shelf ~4 kHz)
  const int preset = self->eq_preset_.load(std::memory_order_relaxed);
  if (preset != 0) {
    float bass_gain = 0.0f;
    float mid_gain = 0.0f;
    float treble_gain = 0.0f;
    switch (static_cast<AudioEqPreset>(preset)) {
      case AudioEqPreset::BassBoost: bass_gain = 0.55f; treble_gain = 0.10f; break;
      case AudioEqPreset::Vocal:     bass_gain = -0.18f; mid_gain = 0.30f; treble_gain = 0.12f; break;
      case AudioEqPreset::Warm:      bass_gain = 0.30f; treble_gain = -0.22f; break;
      case AudioEqPreset::Treble:    bass_gain = -0.10f; treble_gain = 0.48f; break;
      default: break;
    }
    constexpr float kLpAlpha = 0.025f;  // ~180 Hz at 44.1 kHz
    constexpr float kHpAlpha = 0.42f;   // ~4 kHz split
    float lp_l = self->eq_lp_l_, lp_r = self->eq_lp_r_;
    float hp_l = self->eq_hp_l_, hp_r = self->eq_hp_r_;
    for (std::size_t i = 0; i < frames; ++i) {
      const float in_l = static_cast<float>(s16[i * 2]);
      const float in_r = static_cast<float>(s16[i * 2 + 1]);
      lp_l += kLpAlpha * (in_l - lp_l);
      lp_r += kLpAlpha * (in_r - lp_r);
      hp_l += kHpAlpha * (in_l - hp_l);
      hp_r += kHpAlpha * (in_r - hp_r);
      const float high_l = in_l - hp_l;
      const float high_r = in_r - hp_r;
      const float mid_l = hp_l - lp_l;
      const float mid_r = hp_r - lp_r;
      const float out_l = in_l + bass_gain * lp_l + mid_gain * mid_l + treble_gain * high_l;
      const float out_r = in_r + bass_gain * lp_r + mid_gain * mid_r + treble_gain * high_r;
      s16[i * 2] = clamp_s16(out_l);
      s16[i * 2 + 1] = clamp_s16(out_r);
    }
    self->eq_lp_l_ = lp_l;
    self->eq_lp_r_ = lp_r;
    self->eq_hp_l_ = hp_l;
    self->eq_hp_r_ = hp_r;
  }

  std::unique_lock<std::mutex> lock(self->vis_mutex_, std::try_to_lock);
  if (!lock.owns_lock()) return;

  // Downsample/copy the latest 256 mono samples into the ring buffer
  const std::size_t take = std::min<std::size_t>(frames, self->pcm_ring_.size());
  const std::size_t start = frames - take;
  for (std::size_t i = 0; i < take; ++i) {
    const float l = static_cast<float>(s16[(start + i) * 2]) / 32768.0f;
    const float r = static_cast<float>(s16[(start + i) * 2 + 1]) / 32768.0f;
    self->pcm_ring_[self->pcm_write_] = 0.5f * (l + r);
    self->pcm_write_ = (self->pcm_write_ + 1) & (self->pcm_ring_.size() - 1);
  }
  self->pcm_dirty_.store(true);
}

void Mp3Player::get_vis_data(AudioVisData& out) {
  std::array<float, 256> samples{};
  bool has_new = false;
  {
    std::lock_guard<std::mutex> lock(vis_mutex_);
    has_new = pcm_dirty_.exchange(false);
    const std::size_t n = pcm_ring_.size();
    for (std::size_t i = 0; i < n; ++i) {
      samples[i] = pcm_ring_[(pcm_write_ + i) & (n - 1)];
    }
  }

  if (!has_new) {
    // Gentle decay when paused or silent
    for (float& b : smoothed_.bands) b *= 0.88f;
    for (float& w : smoothed_.wave) w *= 0.85f;
    smoothed_.energy *= 0.88f;
    smoothed_.bass *= 0.88f;
    out = smoothed_;
    return;
  }

  // 64-point oscilloscope waveform (with light smoothing)
  double rms_sum = 0.0;
  for (std::size_t i = 0; i < 64; ++i) {
    const float s = samples[i * 4];
    smoothed_.wave[i] = smoothed_.wave[i] * 0.35f + s * 0.65f;
  }
  for (float s : samples) rms_sum += static_cast<double>(s) * s;
  const float rms = static_cast<float>(std::sqrt(rms_sum / 256.0));
  const float target_energy = std::clamp(rms * 2.8f, 0.0f, 1.0f);
  smoothed_.energy = smoothed_.energy * 0.65f + target_energy * 0.35f;

  // 24 logarithmic frequency bands via Goertzel over 256-sample Hann-windowed buffer
  static const float kBandHz[24] = {
      55.0f,   75.0f,   100.0f,  135.0f,  180.0f,  240.0f,
      320.0f,  420.0f,  560.0f,  740.0f,  980.0f,  1300.0f,
      1700.0f, 2200.0f, 2900.0f, 3800.0f, 5000.0f, 6500.0f,
      8200.0f, 10200.0f, 12500.0f, 14800.0f, 17000.0f, 19200.0f,
  };
  constexpr float kSampleRate = 44100.0f;

  float bass_acc = 0.0f;
  for (int b = 0; b < 24; ++b) {
    const float omega = static_cast<float>(2.0 * kPi * kBandHz[b] / kSampleRate);
    const float coeff = 2.0f * std::cos(omega);
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f;
    for (int i = 0; i < 256; ++i) {
      // Hann window
      const float win = 0.5f * (1.0f - std::cos(static_cast<float>(2.0 * kPi * i / 255.0)));
      s0 = samples[static_cast<std::size_t>(i)] * win + coeff * s1 - s2;
      s2 = s1;
      s1 = s0;
    }
    const float power = std::max(0.0f, s1 * s1 + s2 * s2 - coeff * s1 * s2);
    const float mag = std::sqrt(power) / 48.0f;
    // Slight perceptual treble boost so high bands are lively too
    const float boost = 1.0f + static_cast<float>(b) * 0.09f;
    const float target = std::clamp(std::log1p(mag * boost * 3.2f) * 0.52f, 0.0f, 1.0f);
    // Fast attack, smooth release
    const float alpha = (target > smoothed_.bands[b]) ? 0.55f : 0.22f;
    smoothed_.bands[b] = smoothed_.bands[b] * (1.0f - alpha) + target * alpha;
    if (b < 5) bass_acc += smoothed_.bands[b];
  }
  smoothed_.bass = std::clamp(bass_acc / 5.0f, 0.0f, 1.0f);

  out = smoothed_;
}

void Mp3Player::audio_callback(void* udata, std::uint8_t* stream, int len) {
  std::memset(stream, 0, static_cast<std::size_t>(len));
  auto* self = static_cast<Mp3Player*>(udata);
  if (!self || !self->active_.load() || self->paused_.load()) return;

  std::lock_guard<std::mutex> lock(self->mutex_);
  Impl* d = self->impl_;
  if (!d || d->eof) return;

  auto* out = reinterpret_cast<std::int16_t*>(stream);
  const int out_ch = d->out_channels;
  const int out_frames = len / (static_cast<int>(sizeof(std::int16_t)) * out_ch);
  if (out_frames <= 0) return;

  // Fast path: exact rate match + stereo S16
  if (d->src_rate == static_cast<std::uint32_t>(d->out_freq) &&
      d->src_ch == static_cast<std::uint32_t>(out_ch)) {
    const std::size_t got = d->read_source_frames(out, static_cast<std::size_t>(out_frames));
    d->played_frames += got;
    if (d->src_rate > 0) {
      self->pos_sec_.store(static_cast<double>(d->played_frames) / static_cast<double>(d->src_rate),
                           std::memory_order_relaxed);
    }
    if (got == 0) {
      d->eof = true;
      self->eof_.store(true);
    }
    return;
  }

  // General path: linear resampling + mono/stereo adaptation
  const double step = static_cast<double>(d->src_rate) / static_cast<double>(d->out_freq);
  const std::uint32_t sc = d->src_ch;
  auto ensure_frames = [&](std::size_t needed) {
    while (d->src_frames < needed && !d->eof) {
      constexpr std::size_t kChunk = 1024;
      d->src_buf.resize((d->src_frames + kChunk) * sc);
      const std::size_t got = d->read_source_frames(d->src_buf.data() + d->src_frames * sc, kChunk);
      d->src_frames += got;
      if (got == 0) d->eof = true;
    }
  };

  for (int i = 0; i < out_frames; ++i) {
    const std::size_t i0 = static_cast<std::size_t>(d->src_pos);
    const std::size_t i1 = i0 + 1;
    ensure_frames(i1 + 1);
    if (i0 >= d->src_frames) {
      d->eof = true;
      self->eof_.store(true);
      break;
    }
    const std::size_t i1c = std::min(i1, d->src_frames - 1);
    const double frac = d->src_pos - static_cast<double>(i0);
    auto sample = [&](std::size_t frame, std::uint32_t c) -> std::int16_t {
      const std::uint32_t cc = (c < sc) ? c : 0;
      const double s0 = static_cast<double>(d->src_buf[frame * sc + cc]);
      const double s1 = static_cast<double>(d->src_buf[i1c * sc + cc]);
      return static_cast<std::int16_t>(s0 + (s1 - s0) * frac);
    };
    for (int c = 0; c < out_ch; ++c) {
      out[i * out_ch + c] = sample(i0, static_cast<std::uint32_t>(c));
    }
    d->src_pos += step;
  }

  // Discard consumed source frames
  const std::size_t consume = static_cast<std::size_t>(d->src_pos);
  d->played_frames += consume;
  if (d->src_rate > 0) {
    self->pos_sec_.store(static_cast<double>(d->played_frames) / static_cast<double>(d->src_rate),
                         std::memory_order_relaxed);
  }
  if (consume > 0 && consume < d->src_frames) {
    const std::size_t rem = d->src_frames - consume;
    std::memmove(d->src_buf.data(), d->src_buf.data() + consume * sc,
                 rem * sc * sizeof(std::int16_t));
    d->src_frames = rem;
    d->src_pos -= static_cast<double>(consume);
  } else if (consume >= d->src_frames) {
    d->src_frames = 0;
    d->src_pos = 0.0;
  }
}

}  // namespace portal

#else

namespace portal {
struct Mp3Player::Impl {};
Mp3Player::~Mp3Player() = default;
void Mp3Player::init_analyzer() {}
void Mp3Player::shutdown_analyzer() {}
bool Mp3Player::supports_extension(const std::string&) { return false; }
bool Mp3Player::play(const std::string&) { return false; }
bool Mp3Player::seek_relative(int) { return false; }
void Mp3Player::set_paused(bool) {}
void Mp3Player::stop() {}
void Mp3Player::get_vis_data(AudioVisData& out) { out = AudioVisData{}; }
void Mp3Player::audio_callback(void*, std::uint8_t*, int) {}
void Mp3Player::postmix_callback(void*, std::uint8_t*, int) {}
}  // namespace portal

#endif
