#include "media/mp3_player.hpp"

#ifdef PORTAL_HAS_SDL_MIXER

#include <SDL2/SDL_mixer.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wtype-limits"
#endif
#define DR_MP3_IMPLEMENTATION
#include "media/dr_mp3.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace portal {

struct Mp3Player::Impl {
  drmp3 mp3{};
  int out_freq = 44100;
  int out_channels = 2;
  std::uint32_t src_rate = 44100;
  std::uint32_t src_ch = 2;
  double src_pos = 0.0;
  std::vector<std::int16_t> src_buf;  // interleaved frames (src_ch samples per frame)
  std::size_t src_frames = 0;
  bool eof = false;
};

Mp3Player::~Mp3Player() { stop(); }

bool Mp3Player::play(const std::string& path) {
  stop();

  auto* next = new Impl();
  if (!drmp3_init_file(&next->mp3, path.c_str(), nullptr)) {
    std::fprintf(stderr, "[PortalOS] dr_mp3 failed to open: %s\n", path.c_str());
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
  next->src_rate = next->mp3.sampleRate > 0 ? next->mp3.sampleRate : 44100;
  next->src_ch = next->mp3.channels > 0 ? next->mp3.channels : 2;

  {
    std::lock_guard<std::mutex> lock(mutex_);
    impl_ = next;
    paused_.store(false);
    active_.store(true);
  }
  Mix_HookMusic(&Mp3Player::audio_callback, this);
  return true;
}

void Mp3Player::set_paused(bool paused) { paused_.store(paused); }

void Mp3Player::stop() {
  if (active_.exchange(false)) {
    Mix_HookMusic(nullptr, nullptr);
  }
  paused_.store(false);
  std::lock_guard<std::mutex> lock(mutex_);
  if (impl_) {
    drmp3_uninit(&impl_->mp3);
    delete impl_;
    impl_ = nullptr;
  }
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
    const drmp3_uint64 got = drmp3_read_pcm_frames_s16(&d->mp3, static_cast<drmp3_uint64>(out_frames), out);
    if (got == 0) d->eof = true;
    return;
  }

  // General path: linear resampling + mono/stereo adaptation
  const double step = static_cast<double>(d->src_rate) / static_cast<double>(d->out_freq);
  const std::uint32_t sc = d->src_ch;
  auto ensure_frames = [&](std::size_t needed) {
    while (d->src_frames < needed && !d->eof) {
      constexpr std::size_t kChunk = 1024;
      d->src_buf.resize((d->src_frames + kChunk) * sc);
      const drmp3_uint64 got = drmp3_read_pcm_frames_s16(
          &d->mp3, kChunk, d->src_buf.data() + d->src_frames * sc);
      d->src_frames += static_cast<std::size_t>(got);
      if (got == 0) d->eof = true;
    }
  };

  for (int i = 0; i < out_frames; ++i) {
    const std::size_t i0 = static_cast<std::size_t>(d->src_pos);
    const std::size_t i1 = i0 + 1;
    ensure_frames(i1 + 1);
    if (i0 >= d->src_frames) {
      d->eof = true;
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
bool Mp3Player::play(const std::string&) { return false; }
void Mp3Player::set_paused(bool) {}
void Mp3Player::stop() {}
void Mp3Player::audio_callback(void*, std::uint8_t*, int) {}
}  // namespace portal

#endif
