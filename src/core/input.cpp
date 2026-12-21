#include <cstdio>
#include "core/input.hpp"
#include "core/hardware.hpp"

#include <fcntl.h>
#include <linux/input.h>
#include <unistd.h>

#include <fstream>
#include <sstream>

namespace portal {
namespace {

constexpr int kStickDeadzone = 16000;

void trigger_action(InputState& state, Action a) {
  const auto idx = static_cast<std::size_t>(a);
  state.pressed[idx] = true;
  state.held[idx] = true;
}

void release_action(InputState& state, Action a) {
  state.held[static_cast<std::size_t>(a)] = false;
}

Action map_keycode(SDL_Keycode key, bool swap_xo) {
  switch (key) {
    case SDLK_UP:
    case SDLK_w: return Action::Up;
    case SDLK_DOWN:
    case SDLK_s: return Action::Down;
    case SDLK_LEFT:
    case SDLK_a: return Action::Left;
    case SDLK_RIGHT:
    case SDLK_d: return Action::Right;
    case SDLK_RETURN:
    case SDLK_SPACE:
    case SDLK_z: return swap_xo ? Action::Cancel : Action::Confirm;
    case SDLK_ESCAPE:
    case SDLK_BACKSPACE:
    case SDLK_x: return swap_xo ? Action::Confirm : Action::Cancel;
    case SDLK_t: return Action::Options;
    case SDLK_f: return Action::Square;
    case SDLK_q: return Action::L1;
    case SDLK_e: return Action::R1;
    case SDLK_TAB:
    case SDLK_F1: return Action::VshMenu;
    case SDLK_F2: return Action::Start;
    case SDLK_F3: return Action::FnSwitch;
    case SDLK_F4:
    case SDLK_m:
    case SDLK_MENU: return Action::Menu;
    case SDLK_HOME:
    case SDLK_AC_HOME: return Action::Home;
    default: return Action::Count;
  }
}

Action map_controller_button(Uint8 button, bool swap_xo) {
  switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return Action::Up;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return Action::Down;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return Action::Left;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return Action::Right;
#ifdef PORTAL_TARGET_TRIMUI
    // Trimui Nintendo-style labels on Xbox-positional SDL mapping:
    // East(SDL B)=A (Confirm), South(SDL A)=B (Cancel), North(SDL Y)=X (Options), West(SDL X)=Y (Square)
    case SDL_CONTROLLER_BUTTON_B: return swap_xo ? Action::Cancel : Action::Confirm;
    case SDL_CONTROLLER_BUTTON_A: return swap_xo ? Action::Confirm : Action::Cancel;
    case SDL_CONTROLLER_BUTTON_Y: return Action::Options;  // North / physical X
    case SDL_CONTROLLER_BUTTON_X: return Action::Square;   // West / physical Y
#else
    // Standard SDL/Xbox mapping: South=A (Cross), East=B (Circle), North=Y, West=X
    case SDL_CONTROLLER_BUTTON_A: return swap_xo ? Action::Cancel : Action::Confirm;
    case SDL_CONTROLLER_BUTTON_B: return swap_xo ? Action::Confirm : Action::Cancel;
    case SDL_CONTROLLER_BUTTON_Y: return Action::Options;  // North / Triangle
    case SDL_CONTROLLER_BUTTON_X: return Action::Square;   // West / Square
#endif
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return Action::L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Action::R1;
#ifndef PORTAL_TARGET_A133P
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return Action::L3;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return Action::R3;
#endif
    case SDL_CONTROLLER_BUTTON_BACK: return Action::VshMenu;  // Select
    case SDL_CONTROLLER_BUTTON_START: return Action::Start;
#ifdef PORTAL_TARGET_A133P
    // Trimui Smart Pro (TG5040) has no Home button; Guide/BTN_MODE is the physical MENU button.
    case SDL_CONTROLLER_BUTTON_GUIDE: return Action::Menu;
#else
    case SDL_CONTROLLER_BUTTON_GUIDE: return Action::Home;
#endif
    case SDL_CONTROLLER_BUTTON_MISC1: return Action::Menu;
    default: return Action::Count;
  }
}

}  // namespace

InputManager::~InputManager() {
  if (controller_) {
    SDL_GameControllerClose(controller_);
    controller_ = nullptr;
  }
  for (int fd : evdev_fds_) {
    if (fd >= 0) close(fd);
  }
  evdev_fds_.clear();
}

void InputManager::open_evdev_special_keys() {
  if (!evdev_fds_.empty()) return;
  auto has_key = [](int fd, int code) -> bool {
    unsigned char bits[(KEY_MAX + 7) / 8] = {};
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(bits)), bits) < 0) return false;
    return (bits[code / 8] & (1 << (code % 8))) != 0;
  };
  for (int i = 0; i < 16; ++i) {
    const std::string dev = "/dev/input/event" + std::to_string(i);
    int fd = open(dev.c_str(), O_RDONLY | O_NONBLOCK);
    if (fd < 0) continue;
    if (has_key(fd, KEY_HOME) || has_key(fd, KEY_HOMEPAGE) || has_key(fd, KEY_MENU) ||
        has_key(fd, BTN_MODE)) {
      evdev_fds_.push_back(fd);
    } else {
      close(fd);
    }
  }
}

void InputManager::poll_evdev_special_keys(InputState& state) {
  struct input_event ev {};
  for (int fd : evdev_fds_) {
    while (read(fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
      if (ev.type != EV_KEY) continue;
      Action a = Action::Count;
#ifdef PORTAL_TARGET_A133P
      if (ev.code == KEY_MENU || ev.code == BTN_MODE || ev.code == KEY_HOME || ev.code == KEY_HOMEPAGE) {
        a = Action::Menu;
      }
#else
      if (ev.code == KEY_HOME || ev.code == KEY_HOMEPAGE || ev.code == BTN_MODE) {
        a = Action::Home;
      } else if (ev.code == KEY_MENU) {
        a = Action::Menu;
      }
#endif
      if (a != Action::Count) {
        if (ev.value == 1) {
#ifdef PORTAL_TARGET_A133P
          const Uint32 now = SDL_GetTicks();
          if (a == Action::Menu && now - last_menu_ms_ < 250) continue;
          if (a == Action::Menu) last_menu_ms_ = now;
#endif
          trigger_action(state, a);
        } else if (ev.value == 0) {
          release_action(state, a);
        }
      }
    }
  }
}

void InputManager::open_first_controller() {
  if (controller_) return;
  const int count = SDL_NumJoysticks();
  for (int i = 0; i < count; ++i) {
#ifdef PORTAL_TARGET_A133P
    // Log every joystick with GUID and mapping: PPSSPP (SDL3) needs a mapping
    // that matches this GUID for MENU (guide) to reach its pause menu.
    char guid[64] = {};
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof(guid));
    char* mapping = SDL_GameControllerMappingForDeviceIndex(i);
    std::fprintf(stderr, "[PortalOS Input] joystick %d '%s' guid=%s gamecontroller=%d mapping=%s\n", i,
                 SDL_JoystickNameForIndex(i) ? SDL_JoystickNameForIndex(i) : "?", guid,
                 SDL_IsGameController(i) ? 1 : 0, mapping ? mapping : "(none)");
    if (mapping) SDL_free(mapping);
#endif
    if (!controller_ && SDL_IsGameController(i)) {
      controller_ = SDL_GameControllerOpen(i);
    }
  }
}

void InputManager::ensure_custom_init() {
  if (custom_initialized_) return;
  custom_buttons_.fill(-1);
  custom_initialized_ = true;
}

void InputManager::reset_keyremap() {
  custom_buttons_.fill(-1);
  custom_initialized_ = true;
}

void InputManager::set_action_button(Action a, int sdl_button) {
  ensure_custom_init();
  const auto idx = static_cast<std::size_t>(a);
  if (idx < custom_buttons_.size()) {
    custom_buttons_[idx] = sdl_button;
  }
}

int InputManager::get_action_button(Action a) const {
  if (!custom_initialized_) return -1;
  const auto idx = static_cast<std::size_t>(a);
  return (idx < custom_buttons_.size()) ? custom_buttons_[idx] : -1;
}

bool InputManager::load_keyremap(const std::string& path) {
  reset_keyremap();
  std::ifstream f(path);
  if (!f.is_open()) return false;
  std::string line;
  while (std::getline(f, line)) {
    const auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    const std::string key = line.substr(0, eq);
    int val = -1;
    try {
      val = std::stoi(line.substr(eq + 1));
    } catch (...) {
      continue;
    }
    if (val < 0 || val >= 24) continue;
    if (key == "confirm") set_action_button(Action::Confirm, val);
    else if (key == "cancel") set_action_button(Action::Cancel, val);
    else if (key == "options") set_action_button(Action::Options, val);
    else if (key == "square") set_action_button(Action::Square, val);
    else if (key == "l1") set_action_button(Action::L1, val);
    else if (key == "r1") set_action_button(Action::R1, val);
    else if (key == "vsh") set_action_button(Action::VshMenu, val);
    else if (key == "start") set_action_button(Action::Start, val);
    else if (key == "home") set_action_button(Action::Home, val);
    else if (key == "menu") set_action_button(Action::Menu, val);
    else if (key == "fn") set_action_button(Action::FnSwitch, val);
  }
  return true;
}

bool InputManager::save_keyremap(const std::string& path) const {
  std::ostringstream f;
  auto write_if = [&](const char* name, Action a) {
    const int b = get_action_button(a);
    if (b >= 0) f << name << "=" << b << "\n";
  };
  write_if("confirm", Action::Confirm);
  write_if("cancel", Action::Cancel);
  write_if("options", Action::Options);
  write_if("square", Action::Square);
  write_if("l1", Action::L1);
  write_if("r1", Action::R1);
  write_if("vsh", Action::VshMenu);
  write_if("start", Action::Start);
  write_if("home", Action::Home);
  write_if("menu", Action::Menu);
  write_if("fn", Action::FnSwitch);
  return write_file_atomic(path, f.str());
}

std::string InputManager::controller_name() const {
  if (!controller_) return "None";
  const char* n = SDL_GameControllerName(controller_);
  return n ? std::string(n) : std::string("SDL GameController");
}

Action InputManager::resolve_controller_button(Uint8 button, bool swap_xo) const {
  if (custom_initialized_) {
    for (std::size_t i = 0; i < custom_buttons_.size(); ++i) {
      if (custom_buttons_[i] == static_cast<int>(button)) {
        return static_cast<Action>(i);
      }
    }
  }
  return map_controller_button(button, swap_xo);
}

void InputManager::init() {
  ensure_custom_init();
  open_first_controller();
  open_evdev_special_keys();
}

void InputManager::poll(bool swap_xo, InputState& state) {
  state.pressed.fill(false);
  state.raw_btn_pressed.fill(false);
  state.last_raw_button = -1;
  state.text_input.clear();
  state.backspace_pressed = false;

  SDL_Event ev;
  while (SDL_PollEvent(&ev)) {
    switch (ev.type) {
      case SDL_QUIT:
        state.quit_requested = true;
        break;
      case SDL_CONTROLLERDEVICEADDED:
        open_first_controller();
        break;
      case SDL_CONTROLLERDEVICEREMOVED:
        if (controller_ &&
            ev.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller_))) {
          SDL_GameControllerClose(controller_);
          controller_ = nullptr;
        }
        break;
      case SDL_TEXTINPUT:
        state.text_input += ev.text.text;
        break;
      case SDL_KEYDOWN: {
        if (ev.key.keysym.sym == SDLK_BACKSPACE) {
          state.backspace_pressed = true;
        }
        const Action a = map_keycode(ev.key.keysym.sym, swap_xo);
        if (a != Action::Count) {
          trigger_action(state, a);
        }
        break;
      }
      case SDL_KEYUP: {
        const Action a = map_keycode(ev.key.keysym.sym, swap_xo);
        if (a != Action::Count) {
          release_action(state, a);
        }
        break;
      }
      case SDL_CONTROLLERBUTTONDOWN: {
        if (ev.cbutton.button < state.raw_btn_held.size()) {
          state.raw_btn_held[ev.cbutton.button] = true;
          state.raw_btn_pressed[ev.cbutton.button] = true;
        }
        state.last_raw_button = ev.cbutton.button;
        const Action a = resolve_controller_button(ev.cbutton.button, swap_xo);
        if (a != Action::Count) {
#ifdef PORTAL_TARGET_A133P
          if (a == Action::Menu) {
            const Uint32 now = SDL_GetTicks();
            if (now - last_menu_ms_ < 250) break;
            last_menu_ms_ = now;
          }
#endif
          trigger_action(state, a);
        }
        break;
      }
      case SDL_CONTROLLERBUTTONUP: {
        if (ev.cbutton.button < state.raw_btn_held.size()) {
          state.raw_btn_held[ev.cbutton.button] = false;
        }
        const Action a = resolve_controller_button(ev.cbutton.button, swap_xo);
        if (a != Action::Count) {
          release_action(state, a);
        }
        break;
      }
      case SDL_JOYBUTTONDOWN: {
        if (ev.jbutton.button < state.raw_btn_held.size()) {
          state.raw_btn_held[ev.jbutton.button] = true;
          state.raw_btn_pressed[ev.jbutton.button] = true;
        }
        if (state.last_raw_button < 0) state.last_raw_button = ev.jbutton.button;
#ifdef PORTAL_TARGET_A133P
        // Trimui Smart Pro MENU button is raw joystick button 8 (b8); if SDL's
        // built-in GameController map doesn't map it to Guide, handle it here.
        if (ev.jbutton.button == 8) {
          const Uint32 now = SDL_GetTicks();
          if (now - last_menu_ms_ >= 250) {
            last_menu_ms_ = now;
            trigger_action(state, Action::Menu);
          }
        }
#endif
        break;
      }
      case SDL_JOYBUTTONUP: {
        if (ev.jbutton.button < state.raw_btn_held.size()) {
          state.raw_btn_held[ev.jbutton.button] = false;
        }
        break;
      }
      default:
        break;
    }
  }

  poll_evdev_special_keys(state);
#ifdef PORTAL_TARGET_A133P
  // Holding MENU quits a game (portal-powerd); that press must not open the
  // VSH menu once PortalOS is back, so MENU is ignored right after start.
  if (SDL_GetTicks() < 2500) {
    state.pressed[static_cast<std::size_t>(Action::Menu)] = false;
  }
#endif

  if (controller_) {
    const int ax = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTX);
    const int ay = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTY);
    state.analog_x = ax;
    state.analog_y = ay;
    state.right_x = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_RIGHTX);
    state.right_y = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_RIGHTY);
    state.l2_axis = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    state.r2_axis = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    const bool l2_held = (state.l2_axis > 8000);
    const bool r2_held = (state.r2_axis > 8000);
    state.held[static_cast<std::size_t>(Action::L2)] = l2_held;
    state.held[static_cast<std::size_t>(Action::R2)] = r2_held;
    if (l2_held && !prev_l2_held_) trigger_action(state, Action::L2);
    if (r2_held && !prev_r2_held_) trigger_action(state, Action::R2);
    prev_l2_held_ = l2_held;
    prev_r2_held_ = r2_held;

    const int dir_x = (ax < -kStickDeadzone) ? -1 : ((ax > kStickDeadzone) ? 1 : 0);
    const int dir_y = (ay < -kStickDeadzone) ? -1 : ((ay > kStickDeadzone) ? 1 : 0);

    if (dir_x != prev_stick_dir_x_) {
      if (dir_x < 0) trigger_action(state, Action::Left);
      if (dir_x > 0) trigger_action(state, Action::Right);
      prev_stick_dir_x_ = dir_x;
    }
    if (dir_y != prev_stick_dir_y_) {
      if (dir_y < 0) trigger_action(state, Action::Up);
      if (dir_y > 0) trigger_action(state, Action::Down);
      prev_stick_dir_y_ = dir_y;
    }
  }
}

}  // namespace portal
