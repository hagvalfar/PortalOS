#include <SDL.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/hardware.hpp"
#include "core/input.hpp"
#include "ui/renderer.hpp"
#include "ui/xmb.hpp"

int main(int argc, char* argv[]) {
  portal::PortalConfig cfg;
  bool fullscreen = false;
  bool skip_coldboot_override = false;
  bool resize_ui = false;
  bool ota_ui = false;
#ifdef PORTAL_TARGET_TRIMUI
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
    else if (arg == "--ota-ui") ota_ui = true;
  }

  // Line-buffered: log lines reach portal.log even if the process hangs.
  std::setvbuf(stdout, nullptr, _IOLBF, 0);
  // TZ is changed later (apply_timezone) while worker threads may read the
  // environment. With TZ already present glibc's setenv only swaps that
  // entry's pointer and never reallocates environ under a reader.
  if (!std::getenv("TZ")) setenv("TZ", "UTC0", 1);
  const bool mark_boot = !resize_ui && !ota_ui;
  if (mark_boot) portal::boot_mark(cfg.data_root, skip_coldboot_override ? "start (return)" : "start");

  const std::string config_path = cfg.data_root + "/PortalOS/portal.conf";
  portal::load_config(config_path, cfg);
  if (mark_boot) portal::boot_mark(cfg.data_root, "config loaded");
  if (!cli_data_root.empty()) cfg.data_root = cli_data_root;
  if (!cli_assets_root.empty()) cfg.assets_root = cli_assets_root;

  const Uint32 sdl_flags =
      (resize_ui || ota_ui) ? SDL_INIT_VIDEO : (SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER);
  // One subsystem at a time, each with its own boot step: the SDL start
  // varies from 1.5 to 10 s on the Brick and the steps show which part.
  bool sdl_ok = SDL_Init(0) == 0;
  struct { Uint32 flag; const char* name; } subsystems[] = {
      {SDL_INIT_VIDEO, "SDL video"}, {SDL_INIT_AUDIO, "SDL audio"},
      {SDL_INIT_GAMECONTROLLER, "SDL controller"}};
  for (const auto& sub : subsystems) {
    if (!sdl_ok || !(sdl_flags & sub.flag)) continue;
    sdl_ok = SDL_InitSubSystem(sub.flag) == 0;
    if (mark_boot && sdl_ok) portal::boot_mark(cfg.data_root, sub.name);
  }
  if (!sdl_ok) {
    std::cerr << "[PortalOS] SDL_Init failed: " << SDL_GetError() << "\n";
    return 1;
  }

  if (mark_boot) portal::boot_mark(cfg.data_root, "SDL ready");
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

#ifdef PORTAL_TARGET_RG40XXV
  constexpr int kInitW = 640;
  constexpr int kInitH = 480;
#elif defined(PORTAL_TARGET_TG3040)
  constexpr int kInitW = 1024;
  constexpr int kInitH = 768;
#else
  constexpr int kInitW = portal::Renderer::kWidth;
  constexpr int kInitH = portal::Renderer::kHeight;
#endif
  int win_w = kInitW, win_h = kInitH;
#ifndef PORTAL_TARGET_TRIMUI
  // PC preview of another panel, e.g. PORTAL_WINDOW=1024x768 for the Brick.
  if (const char* ws = std::getenv("PORTAL_WINDOW")) std::sscanf(ws, "%dx%d", &win_w, &win_h);
#endif
  SDL_Window* window = SDL_CreateWindow("PortalOS", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                        win_w, win_h, flags);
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
  if (mark_boot) portal::boot_mark(cfg.data_root, "window ready");

  int draw_w = win_w;
  int draw_h = win_h;
  SDL_GL_GetDrawableSize(window, &draw_w, &draw_h);

  int exit_code = 0;
  {
    portal::Renderer renderer;
    if (!renderer.init(cfg.assets_root)) {
      SDL_GL_DeleteContext(gl_ctx);
      SDL_DestroyWindow(window);
      SDL_Quit();
      return 1;
    }
    renderer.set_viewport_size(draw_w, draw_h);

    portal::InputManager input_mgr;
    input_mgr.init();
    input_mgr.load_keyremap(cfg.data_root + "/PortalOS/keyremap.conf");
    portal::InputState input;

    portal::XmbApp app(cfg, config_path);
    app.set_input_manager(&input_mgr);
    if (resize_ui) app.set_resize_ui_mode(true);
    if (ota_ui) app.set_ota_ui_mode(true);
    // Restart after a game or a resize: straight into the XMB. Not stored in
    // the config, unlike the "Skip Coldboot" setting.
    if (skip_coldboot_override) app.set_fast_start(true);
    app.init();
    if (mark_boot) portal::boot_mark(cfg.data_root, "init done");
    bool first_frame = mark_boot;

#ifndef PORTAL_TARGET_TRIMUI
    // Development (PC only): PORTAL_PREVIEW_SCREEN opens a screen directly
    // (store, appstore, myapps, myapps-menu; PORTAL_PREVIEW_IP replaces the
    // IP shown for services); PORTAL_SCREENSHOT=<file.ppm> saves
    // frame PORTAL_SCREENSHOT_FRAME (default 120) and quits.
    if (const char* screen = std::getenv("PORTAL_PREVIEW_SCREEN")) app.open_preview_screen(screen);
    const char* shot_path = std::getenv("PORTAL_SCREENSHOT");
    const int shot_frame =
        std::getenv("PORTAL_SCREENSHOT_FRAME") ? std::atoi(std::getenv("PORTAL_SCREENSHOT_FRAME")) : 120;
    int frame_no = 0;
#endif

    Uint64 prev_ticks = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());

    // Idle: no input for 2 s in PortalRetro (no animations there) -> draw
    // ~12 frames per second instead of 60. Input is still read every 16 ms,
    // and the first input draws at full rate again.
    Uint32 last_activity = SDL_GetTicks();
    int idle_skip = 0;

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

      bool active = !input.text_input.empty() || input.backspace_pressed;
      for (std::size_t i = 0; i < input.held.size() && !active; ++i) active = input.held[i] || input.pressed[i];
      for (bool b : input.raw_btn_held) active = active || b;
      constexpr int kDead = 8000;
      active = active || std::abs(input.analog_x) > kDead || std::abs(input.analog_y) > kDead ||
               std::abs(input.right_x) > kDead || std::abs(input.right_y) > kDead;
      const Uint32 ticks = SDL_GetTicks();
      if (active) last_activity = ticks;
      if (!first_frame && app.can_idle() && ticks - last_activity > 2000) {
        if (++idle_skip < 5) {
          SDL_Delay(16);
          continue;
        }
        idle_skip = 0;
      } else {
        idle_skip = 0;
      }

      app.render(renderer);
#ifndef PORTAL_TARGET_TRIMUI
      if (shot_path && ++frame_no == shot_frame) {
        const int w = draw_w, h = draw_h;
        std::vector<unsigned char> px(static_cast<std::size_t>(w) * h * 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        if (FILE* f = std::fopen(shot_path, "wb")) {
          std::fprintf(f, "P6\n%d %d\n255\n", w, h);
          for (int y = h - 1; y >= 0; --y) {
            for (int x = 0; x < w; ++x) std::fwrite(&px[(static_cast<std::size_t>(y) * w + x) * 4], 1, 3, f);
          }
          std::fclose(f);
        }
        break;
      }
#endif
      renderer.end_frame(window);
      if (first_frame) {
        first_frame = false;
        portal::boot_mark(cfg.data_root, "first frame");
        // runportal.sh waits for this before it brings up Wi-Fi (so its
        // driver modules do not compete with the GPU driver's start) and
        // before it switches the speaker back on.
        if (FILE* ff = std::fopen("/tmp/portal_first_frame", "w")) std::fclose(ff);
      }
    }

    renderer.shutdown();
#ifdef PORTAL_TARGET_TRIMUI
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
