#pragma once

#include <SDL.h>
#include <array>
#include <cstdint>
#include <string>

namespace portal {

enum class Action : std::size_t {
  Up = 0,
  Down,
  Left,
  Right,
  Confirm,
  Cancel,
  Options,   // Triangle
  Square,
  L1,
  R1,
  VshMenu,   // Select
  Start,
  Home,
  Menu,      // Trimui MENU button / M on PC
  FnSwitch,  // Trimui FN switch / F3 on PC
  Count
};

struct InputState {
  std::array<bool, static_cast<std::size_t>(Action::Count)> pressed{};
  std::array<bool, static_cast<std::size_t>(Action::Count)> held{};
  bool quit_requested = false;
  int analog_x = 0;  // -32768..32767
  int analog_y = 0;
  std::string text_input;
  bool backspace_pressed = false;

  bool is_pressed(Action a) const {
    return pressed[static_cast<std::size_t>(a)];
  }
  bool is_held(Action a) const {
    return held[static_cast<std::size_t>(a)];
  }
};

class InputManager {
 public:
  InputManager() = default;
  ~InputManager();

  void init();
  void poll(bool swap_xo, InputState& state);

 private:
  SDL_GameController* controller_ = nullptr;
  int prev_stick_dir_x_ = 0;
  int prev_stick_dir_y_ = 0;

  void open_first_controller();
};

}  // namespace portal
