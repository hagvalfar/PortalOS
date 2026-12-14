#include "core/input.hpp"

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
    case SDLK_HOME: return Action::Home;
    default: return Action::Count;
  }
}

Action map_controller_button(Uint8 button, bool swap_xo) {
  switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return Action::Up;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return Action::Down;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return Action::Left;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return Action::Right;
#ifdef PORTAL_TARGET_TG5050
    // Trimui gamecontrollerdb maps Nintendo-style: South=B, East=A
    case SDL_CONTROLLER_BUTTON_B: return swap_xo ? Action::Cancel : Action::Confirm;
    case SDL_CONTROLLER_BUTTON_A: return swap_xo ? Action::Confirm : Action::Cancel;
#else
    // Standard SDL/Xbox mapping: South=A (Cross), East=B (Circle)
    case SDL_CONTROLLER_BUTTON_A: return swap_xo ? Action::Cancel : Action::Confirm;
    case SDL_CONTROLLER_BUTTON_B: return swap_xo ? Action::Confirm : Action::Cancel;
#endif
    case SDL_CONTROLLER_BUTTON_Y: return Action::Options;  // North / Triangle
    case SDL_CONTROLLER_BUTTON_X: return Action::Square;   // West / Square
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return Action::L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Action::R1;
    case SDL_CONTROLLER_BUTTON_BACK: return Action::VshMenu;  // Select
    case SDL_CONTROLLER_BUTTON_START: return Action::Start;
    case SDL_CONTROLLER_BUTTON_GUIDE: return Action::Home;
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
}

void InputManager::open_first_controller() {
  if (controller_) return;
  const int count = SDL_NumJoysticks();
  for (int i = 0; i < count; ++i) {
    if (SDL_IsGameController(i)) {
      controller_ = SDL_GameControllerOpen(i);
      if (controller_) break;
    }
  }
}

void InputManager::init() {
  open_first_controller();
}

void InputManager::poll(bool swap_xo, InputState& state) {
  state.pressed.fill(false);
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
        const Action a = map_controller_button(ev.cbutton.button, swap_xo);
        if (a != Action::Count) {
          trigger_action(state, a);
        }
        break;
      }
      case SDL_CONTROLLERBUTTONUP: {
        const Action a = map_controller_button(ev.cbutton.button, swap_xo);
        if (a != Action::Count) {
          release_action(state, a);
        }
        break;
      }
      default:
        break;
    }
  }

  if (controller_) {
    const int ax = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTX);
    const int ay = SDL_GameControllerGetAxis(controller_, SDL_CONTROLLER_AXIS_LEFTY);
    state.analog_x = ax;
    state.analog_y = ay;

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
