#include <SDL.h>
#include <unistd.h>

#include <iostream>
#include <string>

#include "core/config.hpp"
#include "core/input.hpp"
#include "ui/renderer.hpp"
#include "ui/xmb.hpp"

int main(int argc, char* argv[]) {
  portal::PortalConfig cfg;
  bool fullscreen = false;
  bool skip_coldboot_override = false;
  bool resize_ui = false;
#ifdef PORTAL_TARGET_TG5050
  fullscreen = true;
  cfg.data_root = "/mnt/SDCARD";
  cfg.assets_root = "/mnt/SDCARD/PortalOS/assets";
#endif

  std::string cli_data_root;
  std::string cli_assets_root;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--data-root" && i + 1 < argc) {
      cli_data_root = argv[++i];
      cfg.data_root = cli_data_root;
    } else if (arg == "--assets" && i + 1 < argc) {
      cli_assets_root = argv[++i];
      cfg.assets_root = cli_assets_root;
    } else if (arg == "--fullscreen") fullscreen = true;
    else if (arg == "--windowed") fullscreen = false;
    else if (arg == "--skip-coldboot") skip_coldboot_override = true;
    else if (arg == "--resize-ui") resize_ui = true;
  }

  const std::string config_path = cfg.data_root + "/PortalOS/portal.conf";
  portal::load_config(config_path, cfg);
  if (!cli_data_root.empty()) cfg.data_root = cli_data_root;
  if (!cli_assets_root.empty()) cfg.assets_root = cli_assets_root;

  const Uint32 sdl_flags =
      resize_ui ? SDL_INIT_VIDEO : (SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER);
  if (SDL_Init(sdl_flags) != 0) {
    std::cerr << "[PortalOS] SDL_Init failed: " << SDL_GetError() << "\n";
    return 1;
  }

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#if PORTAL_USE_GLES3
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#endif
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

  Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN;
  if (fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

  SDL_Window* window = SDL_CreateWindow("PortalOS", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                        portal::Renderer::kWidth, portal::Renderer::kHeight, flags);
  if (!window) {
    std::cerr << "[PortalOS] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
    SDL_Quit();
    return 1;
  }

  SDL_GLContext gl_ctx = SDL_GL_CreateContext(window);
  if (!gl_ctx) {
    std::cerr << "[PortalOS] SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  SDL_GL_SetSwapInterval(1);

  int exit_code = 0;
  {
    portal::Renderer renderer;
    if (!renderer.init(cfg.assets_root)) {
      SDL_GL_DeleteContext(gl_ctx);
      SDL_DestroyWindow(window);
      SDL_Quit();
      return 1;
    }

    portal::InputManager input_mgr;
    input_mgr.init();
    input_mgr.load_keyremap(cfg.data_root + "/PortalOS/keyremap.conf");
    portal::InputState input;

    portal::XmbApp app(cfg, config_path);
    app.set_input_manager(&input_mgr);
    if (resize_ui) app.set_resize_ui_mode(true);
    // Restart after a game or a resize: straight into the XMB. Not stored in
    // the config, unlike the "Skip Coldboot" setting.
    if (skip_coldboot_override) app.set_fast_start(true);
    app.init();

    Uint64 prev_ticks = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());

    while (true) {
      const Uint64 now = SDL_GetPerformanceCounter();
      float dt = static_cast<float>((now - prev_ticks) / freq);
      prev_ticks = now;
      if (dt > 0.1f) dt = 0.016f;

      input_mgr.poll(cfg.swap_xo, input);
      const auto res = app.update(dt, input);
      if (res.should_quit) {
        exit_code = res.exit_code;
        break;
      }

      app.render(renderer);
      renderer.end_frame(window);
    }

    renderer.shutdown();
#ifdef PORTAL_TARGET_TG5050
    // On TG5050, Mix_CloseAudio()/SDL_Quit()/thread joins can deadlock ALSA/Mali on exit.
    // Release GL/window cleanly and terminate immediately so runportal.sh gets exit_code.
    SDL_GL_DeleteContext(gl_ctx);
    SDL_DestroyWindow(window);
    std::cout.flush();
    std::cerr.flush();
    _exit(exit_code);
#endif
  }

  SDL_GL_DeleteContext(gl_ctx);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return exit_code;
}
