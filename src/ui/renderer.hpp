#pragma once

#if __has_include(<GLES3/gl3.h>)
#define PORTAL_USE_GLES3 1
#include <GLES3/gl3.h>
#elif __has_include(<KHR/khrplatform.h>) && __has_include(<GLES2/gl2.h>)
#define PORTAL_USE_GLES3 0
#include <GLES2/gl2.h>
#else
#define PORTAL_USE_GLES3 0
#define SDL_USE_BUILTIN_OPENGL_DEFINITIONS 1
#include <SDL_opengles2.h>
#endif
#include <SDL.h>
#include <SDL_ttf.h>

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>

#include "ui/theme_store.hpp"

namespace portal {

enum class CategoryIcon {
  Settings = 0,
  Photo = 1,
  Music = 2,
  Video = 3,
  Game = 4,
  Store = 5,
  Count = 6,
};

struct Color4 {
  float r = 1.0f;
  float g = 1.0f;
  float b = 1.0f;
  float a = 1.0f;
};

struct TextTexture {
  GLuint tex = 0;
  int w = 0;
  int h = 0;
  std::uint64_t last_used = 0;
};

class Renderer {
 public:
  static constexpr int kWidth = 1280;
  static constexpr int kHeight = 720;

  Renderer() = default;
  ~Renderer();

  bool init(const std::string& assets_root);
  void shutdown();

  // Coordinate space of the draw calls. Default kWidth x kHeight (stretched
  // to the viewport); the Brick home screen draws in its native 1024x768.
  void set_logical_size(int w, int h) {
    logical_w_ = w > 0 ? w : kWidth;
    logical_h_ = h > 0 ? h : kHeight;
  }
  int logical_width() const { return logical_w_; }
  int logical_height() const { return logical_h_; }
  int viewport_width() const { return vp_w_; }
  int viewport_height() const { return vp_h_; }
  void set_viewport_size(int w, int h) {
    if (w > 0) vp_w_ = w;
    if (h > 0) vp_h_ = h;
  }
  // Limits drawing to a rectangle in logical coordinates until
  // clear_clip_rect().
  void set_clip_rect(float x, float y, float w, float h);
  void clear_clip_rect();
  void begin_frame(int vp_w = 0, int vp_h = 0);
  void end_frame(SDL_Window* window);

  void draw_xmb_wave(float time_sec, const ThemeSpec& theme, bool use_monthly,
                     float intensity = 1.0f);
  void draw_rect(float x, float y, float w, float h, Color4 color);
  void draw_rounded_rect(float x, float y, float w, float h, float radius, Color4 color);
  void draw_rounded_rect_outline(float x, float y, float w, float h, float radius,
                                 float thickness, Color4 color);
  void draw_pill_glow(float x, float y, float w, float h, float radius, Color4 color);
  void draw_texture(GLuint tex, float x, float y, float w, float h, float alpha = 1.0f,
                    Color4 tint = {1.0f, 1.0f, 1.0f, 1.0f});

  void draw_text(const std::string& text,
                 float x,
                 float y,
                 int size_px,
                 Color4 color,
                 bool centered = false,
                 bool right_aligned = false);
  // Switches the font of all draw_text sizes; empty = the default
  // PortalSans pair. ascii_symbols: the font lacks arrows and the star, so
  // they are drawn as < > ^ v *. Cheap when nothing changes.
  void set_ui_font(const std::string& regular, const std::string& bold, bool ascii_symbols);
  int measure_text_width(const std::string& text, int size_px);
  // The text, cut with "..." to fit max_w. Cached per text, size and width
  // (lists call this for every row each frame; cutting means many measures).
  std::string fit_text(const std::string& text, int size_px, float max_w);
  // Height of a rendered line (the texture draw_text places at y).
  int text_height(int size_px);
  // Draws a single character optically centred on (cx, cy) using its glyph
  // box, not the line box (which includes descender space).
  void draw_glyph_centered(const std::string& ch, float cx, float cy, int size_px, Color4 color);

  void draw_category_icon(CategoryIcon icon, float cx, float cy, float size, Color4 color);

  GLuint load_image_texture(const std::string& path, int* out_w = nullptr, int* out_h = nullptr);
  // A photo scaled down to at most max_dim pixels on its longer side (own
  // cache entry); out_w/out_h give the scaled size. Large photos would not
  // fit the GPU's memory at full size.
  GLuint load_image_thumb(const std::string& path, int max_dim, int* out_w = nullptr, int* out_h = nullptr);
  // Whether load_image_thumb() returns at once (already loaded).
  bool image_thumb_cached(const std::string& path, int max_dim) const;

 private:
  GLuint quad_program_ = 0;
  GLuint tex_program_ = 0;
  GLuint wave_program_ = 0;
  GLuint rounded_program_ = 0;
  GLuint quad_vao_ = 0;
  GLuint quad_vbo_ = 0;

  std::array<GLuint, static_cast<std::size_t>(CategoryIcon::Count)> cat_icons_{};

  TTF_Font* font_small_ = nullptr;
  TTF_Font* font_med_ = nullptr;
  TTF_Font* font_large_ = nullptr;
  TTF_Font* font_title_ = nullptr;
  // Exact pixel sizes are opened on first use so draw_text(size_px) renders at
  // the requested size instead of snapping to one of the four presets above.
  std::string font_path_;
  int logical_w_ = kWidth;
  int logical_h_ = kHeight;
  int vp_w_ = kWidth;
  int vp_h_ = kHeight;
  std::string font_bold_path_;
  std::string default_font_path_;
  std::string default_bold_path_;
  bool ascii_symbols_ = false;
  std::string ascii_text(const std::string& text) const;
  static constexpr int kBoldFromPx = 30;
  mutable std::unordered_map<int, TTF_Font*> sized_fonts_;

  std::unordered_map<std::string, TextTexture> text_cache_;
  struct CachedImage {
    GLuint tex = 0;
    int w = 0;
    int h = 0;
    std::uint64_t last_used = 0;
  };
  std::unordered_map<std::string, CachedImage> image_cache_;
  // Paths that failed to load, with the frame of the last attempt. Retried
  // after kMissingRetryFrames so covers fetched later still show up, without
  // hitting the SD card every frame for a missing file.
  std::unordered_map<std::string, std::uint64_t> missing_images_;
  std::unordered_map<std::string, std::string> fit_cache_;  // cleared on a font change
  std::uint64_t frame_ = 0;
  static constexpr std::size_t kImageCacheLimit = 96;
  static constexpr std::size_t kTextCacheLimit = 512;
  static constexpr std::uint64_t kMissingRetryFrames = 180;
  // Evicts least-recently-used entries (never ones used this or last frame)
  // until the map is at 3/4 of its limit.
  template <typename Map>
  static void evict_lru(Map& cache, std::size_t limit, std::uint64_t frame);

  TTF_Font* font_for_size(int size_px) const;
  // max_dim: scale down to at most this many pixels on the longer side
  // (box filter); every image is limited to kMaxTextureDim.
  GLuint load_texture_uncached(const std::string& path, int* out_w = nullptr, int* out_h = nullptr,
                               int max_dim = 0);
 public:
  static constexpr int kMaxTextureDim = 2048;

 private:
  GLuint compile_shader(GLenum type, const char* src);
  GLuint link_program(const char* vs_src, const char* fs_src);
  void draw_quad_internal(GLuint prog, float x, float y, float w, float h, Color4 color, GLuint tex);
};

}  // namespace portal
