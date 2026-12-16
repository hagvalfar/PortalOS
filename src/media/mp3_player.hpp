#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace portal {

enum class AudioEqPreset {
  Flat = 0,
  BassBoost = 1,
  Vocal = 2,
  Warm = 3,
  Treble = 4,
};

struct AudioVisData {
  std::array<float, 24> bands{};  // 24 logarithmic frequency bands [0..1]
  std::array<float, 64> wave{};   // 64 oscilloscope samples [-1..1]
  float energy = 0.0f;            // overall RMS energy [0..1]
  float bass = 0.0f;              // low-frequency punch [0..1]
};

// Unified 64-bit-safe streaming audio player for MP3 (dr_mp3), FLAC (dr_flac),
// and M4A/AAC-LC (minimp4 + miniaac) via SDL2_mixer Mix_HookMusic, plus a
// real-time Mix_SetPostMix analyzer & software EQ for all formats (incl. OGG/WAV).
class Mp3Player {
 public:
  Mp3Player() = default;
  ~Mp3Player();

  Mp3Player(const Mp3Player&) = delete;
  Mp3Player& operator=(const Mp3Player&) = delete;

  // Installs the Mix_SetPostMix tap (call once after Mix_OpenAudio).
  void init_analyzer();
  void shutdown_analyzer();

  // Returns true if extension is handled natively (.mp3, .flac, .m4a).
  static bool supports_extension(const std::string& path);

  bool play(const std::string& path);
  void set_paused(bool paused);
  void stop();
  bool is_active() const { return active_.load(); }
  bool is_eof() const { return eof_.load(); }

  // DAP controls: seek (+/- seconds), track timing, and real-time software EQ.
  bool seek_relative(int delta_sec);
  double position_sec() const { return pos_sec_.load(); }
  double duration_sec() const { return dur_sec_.load(); }
  void set_eq_preset(AudioEqPreset preset) { eq_preset_.store(static_cast<int>(preset)); }
  AudioEqPreset eq_preset() const { return static_cast<AudioEqPreset>(eq_preset_.load()); }

  // Copies the latest real-time spectrum/waveform snapshot for visualization.
  void get_vis_data(AudioVisData& out);

 private:
  struct Impl;
  static void audio_callback(void* udata, std::uint8_t* stream, int len);
  static void postmix_callback(void* udata, std::uint8_t* stream, int len);

  std::mutex mutex_;
  Impl* impl_ = nullptr;
  std::atomic<bool> active_{false};
  std::atomic<bool> paused_{false};
  std::atomic<bool> eof_{false};
  std::atomic<double> pos_sec_{0.0};
  std::atomic<double> dur_sec_{0.0};
  std::atomic<int> eq_preset_{0};
  bool analyzer_installed_ = false;

  // Lightweight stereo 2-band biquad EQ state (audio thread only)
  float eq_lp_l_ = 0.0f, eq_lp_r_ = 0.0f;
  float eq_hp_l_ = 0.0f, eq_hp_r_ = 0.0f;

  std::mutex vis_mutex_;
  std::array<float, 256> pcm_ring_{};
  std::size_t pcm_write_ = 0;
  std::atomic<bool> pcm_dirty_{false};
  AudioVisData smoothed_{};
};

}  // namespace portal
