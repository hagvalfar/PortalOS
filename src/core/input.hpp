#pragma once

#include <SDL.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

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
  L2,
  R2,
  L3,
  R3,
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
  std::array<bool, 24> raw_btn_held{};
  std::array<bool, 24> raw_btn_pressed{};
  int last_raw_button = -1;
  bool quit_requested = false;
  int analog_x = 0;  // -32768..32767
  int analog_y = 0;
  int right_x = 0;
  int right_y = 0;
  int l2_axis = 0;
  int r2_axis = 0;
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

  bool load_keyremap(const std::string& path);
  bool save_keyremap(const std::string& path) const;
  void reset_keyremap();
  void set_action_button(Action a, int sdl_button);
  int get_action_button(Action a) const;
  std::string controller_name() const;

 private:
  SDL_GameController* controller_ = nullptr;
  int prev_stick_dir_x_ = 0;
  int prev_stick_dir_y_ = 0;
  bool prev_l2_held_ = false;
  bool prev_r2_held_ = false;
  std::array<int, static_cast<std::size_t>(Action::Count)> custom_buttons_{};
  bool custom_initialized_ = false;
  std::vector<int> evdev_fds_;
  Uint32 last_menu_ms_ = 0;

  void ensure_custom_init();
  Action resolve_controller_button(Uint8 button, bool swap_xo) const;
  void open_first_controller();
  void open_evdev_special_keys();
  void poll_evdev_special_keys(InputState& state);
};

}  // namespace portal
