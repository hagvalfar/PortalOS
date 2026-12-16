#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

namespace portal {

// 64-bit-safe streaming MP3 player using dr_mp3 + SDL2_mixer Mix_HookMusic.
// Avoids libmad heap corruption / SIGSEGV in TG5040's stock SDL2_mixer 2.0.1.
class Mp3Player {
 public:
  Mp3Player() = default;
  ~Mp3Player();

  Mp3Player(const Mp3Player&) = delete;
  Mp3Player& operator=(const Mp3Player&) = delete;

  bool play(const std::string& path);
  void set_paused(bool paused);
  void stop();
  bool is_active() const { return active_.load(); }

 private:
  struct Impl;
  static void audio_callback(void* udata, std::uint8_t* stream, int len);

  std::mutex mutex_;
  Impl* impl_ = nullptr;
  std::atomic<bool> active_{false};
  std::atomic<bool> paused_{false};
};

}  // namespace portal
