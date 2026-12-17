#include "ui/renderer.hpp"

#include <cstring>
#include "core/hardware.hpp"

#ifdef PORTAL_HAS_SDL_IMAGE
#include <SDL_image.h>
#endif

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <vector>

namespace portal {
namespace {

#if PORTAL_USE_GLES3
const char* kQuadVertexShader = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
uniform vec4 uRect;
uniform vec2 uScreen;
out vec2 vUv;
void main() {
  vec2 px = uRect.xy + aPos * uRect.zw;
  vec2 ndc = vec2((px.x / uScreen.x) * 2.0 - 1.0,
                  1.0 - (px.y / uScreen.y) * 2.0);
  gl_Position = vec4(ndc, 0.0, 1.0);
  vUv = aUv;
}
)";

const char* kSolidFragmentShader = R"(#version 300 es
precision mediump float;
uniform vec4 uColor;
out vec4 FragColor;
void main() {
  FragColor = uColor;
}
)";

const char* kTexFragmentShader = R"(#version 300 es
precision mediump float;
in vec2 vUv;
uniform sampler2D uTex;
uniform vec4 uColor;
out vec4 FragColor;
void main() {
  FragColor = texture(uTex, vUv) * uColor;
}
)";

const char* kRoundedFragmentShader = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform vec2 uSize;
uniform float uRadius;
uniform float uThickness;
uniform float uSoftness;
uniform vec4 uColor;
out vec4 FragColor;

float sdRoundedBox(vec2 p, vec2 b, float r) {
  vec2 q = abs(p) - b + vec2(r);
  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

void main() {
  vec2 halfSize = uSize * 0.5;
  vec2 p = (vUv - 0.5) * uSize;
  float r = min(uRadius, min(halfSize.x, halfSize.y));
  float d = sdRoundedBox(p, halfSize - vec2(max(uSoftness, 1.0)), r);

  float alpha = 0.0;
  if (uSoftness > 0.5) {
    alpha = exp(-max(d, 0.0) / uSoftness) * smoothstep(uSoftness * 2.5, 0.0, d);
    if (d < 0.0) alpha = 1.0;
  } else if (uThickness > 0.0) {
    float outer = 1.0 - smoothstep(-0.75, 0.75, d);
    float inner = 1.0 - smoothstep(-0.75, 0.75, d + uThickness);
    alpha = clamp(outer - inner, 0.0, 1.0);
  } else {
    alpha = 1.0 - smoothstep(-0.75, 0.75, d);
  }
  FragColor = vec4(uColor.rgb, uColor.a * alpha);
}
)";

const char* kWaveVertexShader = R"(#version 300 es
layout(location = 0) in vec2 aPos;
out vec2 vUv;
void main() {
  vUv = aPos;
  gl_Position = vec4(aPos * 2.0 - 1.0, 0.0, 1.0);
}
)";

const char* kWaveFragmentShader = R"(#version 300 es
precision highp float;
in vec2 vUv;
uniform float uTime;
uniform vec3 uPrimary;
uniform vec3 uSecondary;
uniform float uSpeed;
uniform float uAmp;
uniform float uIntensity;
out vec4 FragColor;

// Soft translucent light sheet in the style of the PSP/PS3 XMB waves: a thin
// bright rim along a slowly moving curve plus a faint fill below it.
float waveSheet(vec2 uv, float phase, float freq, float amp, float yOff, float width) {
  float s1 = sin(uv.x * freq + uTime * uSpeed * 0.35 + phase);
  float s2 = sin(uv.x * (freq * 0.55) - uTime * uSpeed * 0.22 + phase * 1.7);
  float curve = yOff + (s1 * 0.6 + s2 * 0.4) * amp * uAmp;
  float dist = uv.y - curve;
  float rim = exp(-abs(dist) / max(width, 0.002));
  float fill = smoothstep(-width * 18.0, 0.0, dist) * step(dist, 0.0) * 0.35;
  return rim + fill;
}

void main() {
  vec2 uv = vUv;
  // xmb-menu-es-de look: clean vertical gradient, primary at the top and
  // secondary at the bottom, multiplied by a near-white wave layer that is a
  // little darker at the top (~0.86) than at the bottom (~0.97).
  float t = 1.0 - uv.y;
  vec3 col = mix(uPrimary, uSecondary, t);
  float shade = mix(0.86, 0.97, t);

  // One soft light band at roughly 52-65% of the screen height.
  float band = waveSheet(uv, 0.3, 2.4, 0.060, 0.430, 0.010) * 0.55
             + waveSheet(uv, 2.1, 1.9, 0.080, 0.405, 0.016) * 0.40
             + waveSheet(uv, 4.0, 3.1, 0.050, 0.455, 0.007) * 0.35;
  band *= uIntensity;
  shade = min(1.0, shade + band * 0.22);
  col *= shade;
  col = mix(col, vec3(1.0), clamp(band * 0.16, 0.0, 0.30));

  // uIntensity < 1 is used by the coldboot fade-in.
  col *= mix(0.12, 1.0, uIntensity);
  FragColor = vec4(col, 1.0);
}
)";
#else
const char* kQuadVertexShader = R"(#version 100
attribute vec2 aPos;
attribute vec2 aUv;
uniform vec4 uRect;
uniform vec2 uScreen;
varying vec2 vUv;
void main() {
  vec2 px = uRect.xy + aPos * uRect.zw;
  vec2 ndc = vec2((px.x / uScreen.x) * 2.0 - 1.0,
                  1.0 - (px.y / uScreen.y) * 2.0);
  gl_Position = vec4(ndc, 0.0, 1.0);
  vUv = aUv;
}
)";

const char* kSolidFragmentShader = R"(#version 100
precision mediump float;
uniform vec4 uColor;
void main() {
  gl_FragColor = uColor;
}
)";

const char* kTexFragmentShader = R"(#version 100
precision mediump float;
varying vec2 vUv;
uniform sampler2D uTex;
uniform vec4 uColor;
void main() {
  gl_FragColor = texture2D(uTex, vUv) * uColor;
}
)";

const char* kRoundedFragmentShader = R"(#version 100
precision highp float;
varying vec2 vUv;
uniform vec2 uSize;
uniform float uRadius;
uniform float uThickness;
uniform float uSoftness;
uniform vec4 uColor;

float sdRoundedBox(vec2 p, vec2 b, float r) {
  vec2 q = abs(p) - b + vec2(r);
  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

void main() {
  vec2 halfSize = uSize * 0.5;
  vec2 p = (vUv - 0.5) * uSize;
  float r = min(uRadius, min(halfSize.x, halfSize.y));
  float d = sdRoundedBox(p, halfSize - vec2(max(uSoftness, 1.0)), r);

  float alpha = 0.0;
  if (uSoftness > 0.5) {
    alpha = exp(-max(d, 0.0) / uSoftness) * smoothstep(uSoftness * 2.5, 0.0, d);
    if (d < 0.0) alpha = 1.0;
  } else if (uThickness > 0.0) {
    float outer = 1.0 - smoothstep(-0.75, 0.75, d);
    float inner = 1.0 - smoothstep(-0.75, 0.75, d + uThickness);
    alpha = clamp(outer - inner, 0.0, 1.0);
  } else {
    alpha = 1.0 - smoothstep(-0.75, 0.75, d);
  }
  gl_FragColor = vec4(uColor.rgb, uColor.a * alpha);
}
)";

const char* kWaveVertexShader = R"(#version 100
attribute vec2 aPos;
attribute vec2 aUv;
varying vec2 vUv;
void main() {
  vUv = aPos;
  gl_Position = vec4(aPos * 2.0 - 1.0, 0.0, 1.0);
}
)";

const char* kWaveFragmentShader = R"(#version 100
precision highp float;
varying vec2 vUv;
uniform float uTime;
uniform vec3 uPrimary;
uniform vec3 uSecondary;
uniform float uSpeed;
uniform float uAmp;
uniform float uIntensity;

// Soft translucent light sheet in the style of the PSP/PS3 XMB waves: a thin
// bright rim along a slowly moving curve plus a faint fill below it.
float waveSheet(vec2 uv, float phase, float freq, float amp, float yOff, float width) {
  float s1 = sin(uv.x * freq + uTime * uSpeed * 0.35 + phase);
  float s2 = sin(uv.x * (freq * 0.55) - uTime * uSpeed * 0.22 + phase * 1.7);
  float curve = yOff + (s1 * 0.6 + s2 * 0.4) * amp * uAmp;
  float dist = uv.y - curve;
  float rim = exp(-abs(dist) / max(width, 0.002));
  float fill = smoothstep(-width * 18.0, 0.0, dist) * step(dist, 0.0) * 0.35;
  return rim + fill;
}

void main() {
  vec2 uv = vUv;
  // xmb-menu-es-de look: clean vertical gradient, primary at the top and
  // secondary at the bottom, multiplied by a near-white wave layer that is a
  // little darker at the top (~0.86) than at the bottom (~0.97).
  float t = 1.0 - uv.y;
  vec3 col = mix(uPrimary, uSecondary, t);
  float shade = mix(0.86, 0.97, t);

  // One soft light band at roughly 52-65% of the screen height.
  float band = waveSheet(uv, 0.3, 2.4, 0.060, 0.430, 0.010) * 0.55
             + waveSheet(uv, 2.1, 1.9, 0.080, 0.405, 0.016) * 0.40
             + waveSheet(uv, 4.0, 3.1, 0.050, 0.455, 0.007) * 0.35;
  band *= uIntensity;
  shade = min(1.0, shade + band * 0.22);
  col *= shade;
  col = mix(col, vec3(1.0), clamp(band * 0.16, 0.0, 0.30));

  // uIntensity < 1 is used by the coldboot fade-in.
  col *= mix(0.12, 1.0, uIntensity);
  gl_FragColor = vec4(col, 1.0);
}
)";
#endif

std::string find_font_file(const std::string& assets_root) {
  const std::vector<std::string> candidates = {
      assets_root + "/fonts/PortalSans.ttf",
      assets_root + "/fonts/PortalSans.otf",
      "/usr/share/fonts/truetype/lato/Lato-Regular.ttf",
      "/usr/share/fonts/truetype/lato/Lato-Light.ttf",
      "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
      "/usr/trimui/res/font/font.ttf",
  };
  for (const auto& p : candidates) {
    if (path_exists(p)) return p;
  }
  return {};
}

}  // namespace

Renderer::~Renderer() {
  shutdown();
}

GLuint Renderer::compile_shader(GLenum type, const char* src) {
  GLuint sh = glCreateShader(type);
  glShaderSource(sh, 1, &src, nullptr);
  glCompileShader(sh);
  GLint ok = 0;
  glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[512];
    glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
    std::cerr << "[PortalOS] Shader compile error: " << log << "\n";
    glDeleteShader(sh);
    return 0;
  }
  return sh;
}

GLuint Renderer::link_program(const char* vs_src, const char* fs_src) {
  GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
  GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);
  if (!vs || !fs) {
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return 0;
  }
  GLuint prog = glCreateProgram();
  glAttachShader(prog, vs);
  glAttachShader(prog, fs);
  glBindAttribLocation(prog, 0, "aPos");
  glBindAttribLocation(prog, 1, "aUv");
  glLinkProgram(prog);
  glDeleteShader(vs);
  glDeleteShader(fs);
  GLint ok = 0;
  glGetProgramiv(prog, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[512];
    glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
    std::cerr << "[PortalOS] Program link error: " << log << "\n";
    glDeleteProgram(prog);
    return 0;
  }
  return prog;
}

bool Renderer::init(const std::string& assets_root) {
  if (TTF_Init() != 0) {
    std::cerr << "[PortalOS] TTF_Init failed: " << TTF_GetError() << "\n";
    return false;
  }
#ifdef PORTAL_HAS_SDL_IMAGE
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
#endif

  const std::string font_path = find_font_file(assets_root);
  if (font_path.empty()) {
    std::cerr << "[PortalOS] No TTF font found!\n";
    return false;
  }

  font_path_ = font_path;
  // Optional bold face for titles (>= kBoldFromPx), like the reference theme.
  {
    const std::string bold = assets_root + "/fonts/PortalSans-Bold.ttf";
    std::error_code ec;
    if (std::filesystem::exists(bold, ec)) font_bold_path_ = bold;
  }
  default_font_path_ = font_path_;
  default_bold_path_ = font_bold_path_;
  font_small_ = TTF_OpenFont(font_path.c_str(), 17);
  font_med_ = TTF_OpenFont(font_path.c_str(), 22);
  font_large_ = TTF_OpenFont(font_path.c_str(), 30);
  font_title_ = TTF_OpenFont(font_path.c_str(), 66);
  if (!font_small_ || !font_med_ || !font_large_ || !font_title_) {
    std::cerr << "[PortalOS] Failed to open font: " << font_path << "\n";
    return false;
  }

  quad_program_ = link_program(kQuadVertexShader, kSolidFragmentShader);
  tex_program_ = link_program(kQuadVertexShader, kTexFragmentShader);
  wave_program_ = link_program(kWaveVertexShader, kWaveFragmentShader);
  rounded_program_ = link_program(kQuadVertexShader, kRoundedFragmentShader);
  if (!quad_program_ || !tex_program_ || !wave_program_ || !rounded_program_) return false;

  const float verts[] = {
      0.0f, 0.0f, 0.0f, 0.0f,
      1.0f, 0.0f, 1.0f, 0.0f,
      0.0f, 1.0f, 0.0f, 1.0f,
      1.0f, 1.0f, 1.0f, 1.0f,
  };
#if PORTAL_USE_GLES3
  glGenVertexArrays(1, &quad_vao_);
  glGenBuffers(1, &quad_vbo_);
  glBindVertexArray(quad_vao_);
  glBindBuffer(GL_ARRAY_BUFFER, quad_vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<void*>(2 * sizeof(float)));
  glBindVertexArray(0);
#else
  glGenBuffers(1, &quad_vbo_);
  glBindBuffer(GL_ARRAY_BUFFER, quad_vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif

  // Load smooth anti-aliased category icons
  const std::array<const char*, static_cast<std::size_t>(CategoryIcon::Count)> icon_names = {{
      "cat_settings.png",
      "cat_photo.png",
      "cat_music.png",
      "cat_video.png",
      "cat_game.png",
      "cat_store.png",
  }};
  for (std::size_t i = 0; i < icon_names.size(); ++i) {
    // Load category icons outside image_cache_ so cache eviction (when scrolling
    // through >96 game covers/PIC1s) never deletes them and leaves cat_icons_
    // pointing at recycled GL texture IDs.
    cat_icons_[i] = load_texture_uncached(assets_root + "/icons/" + icon_names[i]);
  }

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  return true;
}

void Renderer::shutdown() {
  for (auto& [_, t] : text_cache_) {
    if (t.tex) glDeleteTextures(1, &t.tex);
  }
  text_cache_.clear();

  for (auto& [_, img] : image_cache_) {
    GLuint tex = img.tex;
    if (tex) glDeleteTextures(1, &tex);
  }
  image_cache_.clear();
  for (GLuint tex : cat_icons_) {
    if (tex) glDeleteTextures(1, &tex);
  }
  cat_icons_.fill(0);

  if (quad_vbo_) { glDeleteBuffers(1, &quad_vbo_); quad_vbo_ = 0; }
#if PORTAL_USE_GLES3
  if (quad_vao_) { glDeleteVertexArrays(1, &quad_vao_); quad_vao_ = 0; }
#endif
  if (quad_program_) { glDeleteProgram(quad_program_); quad_program_ = 0; }
  if (tex_program_) { glDeleteProgram(tex_program_); tex_program_ = 0; }
  if (wave_program_) { glDeleteProgram(wave_program_); wave_program_ = 0; }
  if (rounded_program_) { glDeleteProgram(rounded_program_); rounded_program_ = 0; }

  auto close_font = [](TTF_Font*& f) {
    if (f) { TTF_CloseFont(f); f = nullptr; }
  };
  for (auto& [_, f] : sized_fonts_) close_font(f);
  sized_fonts_.clear();
  close_font(font_small_);
  close_font(font_med_);
  close_font(font_large_);
  close_font(font_title_);

#ifdef PORTAL_HAS_SDL_IMAGE
  IMG_Quit();
#endif
  if (TTF_WasInit()) TTF_Quit();
}

template <typename Map>
void Renderer::evict_lru(Map& cache, std::size_t limit, std::uint64_t frame) {
  std::vector<std::pair<std::uint64_t, typename Map::iterator>> order;
  order.reserve(cache.size());
  for (auto it = cache.begin(); it != cache.end(); ++it) order.emplace_back(it->second.last_used, it);
  std::sort(order.begin(), order.end(),
            [](const auto& a, const auto& b) { return a.first < b.first; });
  const std::size_t target = limit * 3 / 4;
  std::size_t remaining = cache.size();
  for (auto& [used, it] : order) {
    if (remaining <= target || used + 1 >= frame) break;
    if (it->second.tex) glDeleteTextures(1, &it->second.tex);
    cache.erase(it);
    --remaining;
  }
}

void Renderer::begin_frame(int vp_w, int vp_h) {
  // Evict cached images only between frames: textures fetched earlier in a
  // frame must stay valid until it has been drawn.
  ++frame_;
  if (image_cache_.size() > kImageCacheLimit) evict_lru(image_cache_, kImageCacheLimit, frame_);
  if (text_cache_.size() > kTextCacheLimit) evict_lru(text_cache_, kTextCacheLimit, frame_);
  if (missing_images_.size() > 1024) missing_images_.clear();
  glViewport(0, 0, vp_w > 0 ? vp_w : vp_w_, vp_h > 0 ? vp_h : vp_h_);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::set_clip_rect(float x, float y, float w, float h) {
  GLint vp[4] = {0, 0, vp_w_, vp_h_};
  glGetIntegerv(GL_VIEWPORT, vp);
  const float sx = static_cast<float>(vp[2]) / logical_w_;
  const float sy = static_cast<float>(vp[3]) / logical_h_;
  glEnable(GL_SCISSOR_TEST);
  glScissor(vp[0] + static_cast<GLint>(x * sx), vp[1] + static_cast<GLint>(vp[3] - (y + h) * sy),
            static_cast<GLsizei>(w * sx), static_cast<GLsizei>(h * sy));
}

void Renderer::clear_clip_rect() { glDisable(GL_SCISSOR_TEST); }

void Renderer::end_frame(SDL_Window* window) {
  SDL_GL_SwapWindow(window);
}

void Renderer::draw_xmb_wave(float time_sec, const ThemeSpec& theme, bool use_monthly,
                             float intensity) {
  RgbColor pri = theme.wave_primary;
  RgbColor sec = theme.wave_secondary;

  if (use_monthly && theme.use_monthly_colors) {
    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
    localtime_r(&now, &tm_now);
    const int m = std::clamp(tm_now.tm_mon, 0, 11);
    const RgbColor mc = theme.monthly_colors[m];
    pri = {mc.r * 0.42f, mc.g * 0.42f, mc.b * 0.42f};
    sec = mc;
  }

  glUseProgram(wave_program_);
  glUniform1f(glGetUniformLocation(wave_program_, "uTime"), time_sec);
  glUniform3f(glGetUniformLocation(wave_program_, "uPrimary"), pri.r, pri.g, pri.b);
  glUniform3f(glGetUniformLocation(wave_program_, "uSecondary"), sec.r, sec.g, sec.b);
  glUniform1f(glGetUniformLocation(wave_program_, "uSpeed"), theme.wave_speed);
  glUniform1f(glGetUniformLocation(wave_program_, "uAmp"), theme.wave_amplitude);
  glUniform1f(glGetUniformLocation(wave_program_, "uIntensity"), intensity);

#if PORTAL_USE_GLES3
  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
#else
  glBindBuffer(GL_ARRAY_BUFFER, quad_vbo_);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<void*>(2 * sizeof(float)));
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif
}

void Renderer::draw_quad_internal(GLuint prog,
                                  float x,
                                  float y,
                                  float w,
                                  float h,
                                  Color4 color,
                                  GLuint tex) {
  glUseProgram(prog);
  glUniform4f(glGetUniformLocation(prog, "uRect"), x, y, w, h);
  glUniform2f(glGetUniformLocation(prog, "uScreen"), static_cast<float>(logical_w_),
              static_cast<float>(logical_h_));
  glUniform4f(glGetUniformLocation(prog, "uColor"), color.r, color.g, color.b, color.a);
  if (tex != 0) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
  }
#if PORTAL_USE_GLES3
  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
#else
  glBindBuffer(GL_ARRAY_BUFFER, quad_vbo_);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<void*>(2 * sizeof(float)));
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
#endif
}

void Renderer::draw_rect(float x, float y, float w, float h, Color4 color) {
  draw_quad_internal(quad_program_, x, y, w, h, color, 0);
}

void Renderer::draw_rounded_rect(float x, float y, float w, float h, float radius, Color4 color) {
  glUseProgram(rounded_program_);
  glUniform2f(glGetUniformLocation(rounded_program_, "uSize"), w, h);
  glUniform1f(glGetUniformLocation(rounded_program_, "uRadius"), radius);
  glUniform1f(glGetUniformLocation(rounded_program_, "uThickness"), 0.0f);
  glUniform1f(glGetUniformLocation(rounded_program_, "uSoftness"), 0.0f);
  draw_quad_internal(rounded_program_, x, y, w, h, color, 0);
}

void Renderer::draw_rounded_rect_outline(float x, float y, float w, float h, float radius,
                                         float thickness, Color4 color) {
  glUseProgram(rounded_program_);
  glUniform2f(glGetUniformLocation(rounded_program_, "uSize"), w, h);
  glUniform1f(glGetUniformLocation(rounded_program_, "uRadius"), radius);
  glUniform1f(glGetUniformLocation(rounded_program_, "uThickness"), thickness);
  glUniform1f(glGetUniformLocation(rounded_program_, "uSoftness"), 0.0f);
  draw_quad_internal(rounded_program_, x, y, w, h, color, 0);
}

void Renderer::draw_pill_glow(float x, float y, float w, float h, float radius, Color4 color) {
  glUseProgram(rounded_program_);
  glUniform2f(glGetUniformLocation(rounded_program_, "uSize"), w, h);
  glUniform1f(glGetUniformLocation(rounded_program_, "uRadius"), radius);
  glUniform1f(glGetUniformLocation(rounded_program_, "uThickness"), 0.0f);
  glUniform1f(glGetUniformLocation(rounded_program_, "uSoftness"), 10.0f);
  draw_quad_internal(rounded_program_, x, y, w, h, color, 0);
}

void Renderer::draw_texture(GLuint tex, float x, float y, float w, float h, float alpha,
                            Color4 tint) {
  if (!tex) return;
  draw_quad_internal(tex_program_, x, y, w, h, {tint.r, tint.g, tint.b, tint.a * alpha}, tex);
}

void Renderer::set_ui_font(const std::string& regular, const std::string& bold, bool ascii_symbols) {
  const std::string reg = regular.empty() ? default_font_path_ : regular;
  const std::string bld = regular.empty() ? default_bold_path_ : bold;
  if (reg == font_path_ && bld == font_bold_path_ && ascii_symbols == ascii_symbols_) return;
  std::error_code ec;
  if (!std::filesystem::exists(reg, ec)) return;
  font_path_ = reg;
  font_bold_path_ = bld;
  ascii_symbols_ = ascii_symbols;
  for (auto& [_, f] : sized_fonts_) {
    if (f) TTF_CloseFont(f);
  }
  sized_fonts_.clear();
  for (auto& [_, t] : text_cache_) {
    if (t.tex) glDeleteTextures(1, &t.tex);
  }
  text_cache_.clear();
  fit_cache_.clear();
}

std::string Renderer::fit_text(const std::string& text, int size_px, float max_w) {
  const int limit = static_cast<int>(max_w);
  std::string key = std::to_string(size_px) + '|' + std::to_string(limit) + '|' + text;
  if (auto it = fit_cache_.find(key); it != fit_cache_.end()) return it->second;
  std::string out = text;
  if (measure_text_width(text, size_px) > limit) {
    // Longest prefix (on a UTF-8 boundary) that fits with "...": binary search.
    std::vector<std::size_t> cuts;
    for (std::size_t i = 1; i < text.size(); ++i) {
      if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) cuts.push_back(i);
    }
    std::size_t lo = 0, hi = cuts.size();  // cuts[0..lo) fit
    while (lo < hi) {
      const std::size_t mid = (lo + hi + 1) / 2;
      if (measure_text_width(text.substr(0, cuts[mid - 1]) + "...", size_px) <= limit) {
        lo = mid;
      } else {
        hi = mid - 1;
      }
    }
    out = (lo > 0 ? text.substr(0, cuts[lo - 1]) : std::string()) + "...";
  }
  if (fit_cache_.size() > 2048) fit_cache_.clear();
  fit_cache_.emplace(std::move(key), out);
  return out;
}

std::string Renderer::ascii_text(const std::string& text) const {
  static const std::pair<const char*, const char*> kMap[] = {
      {"\xe2\x86\x90", "<"}, {"\xe2\x86\x92", ">"}, {"\xe2\x86\x91", "^"},
      {"\xe2\x86\x93", "v"}, {"\xe2\x98\x85", "*"},
  };
  std::string out = text;
  for (const auto& [from, to] : kMap) {
    for (std::size_t pos = out.find(from); pos != std::string::npos; pos = out.find(from, pos)) {
      out.replace(pos, std::strlen(from), to);
    }
  }
  return out;
}

TTF_Font* Renderer::font_for_size(int size_px) const {
  const int size = std::clamp(size_px, 10, 96);
  const bool bold = size >= kBoldFromPx && !font_bold_path_.empty();
  const int key = bold ? -size : size;
  auto it = sized_fonts_.find(key);
  if (it != sized_fonts_.end() && it->second) return it->second;
  if (it == sized_fonts_.end() && !font_path_.empty()) {
    TTF_Font* f = TTF_OpenFont((bold ? font_bold_path_ : font_path_).c_str(), size);
    sized_fonts_[key] = f;  // remember failures too, so we do not retry every frame
    if (f) return f;
  }
  if (size_px >= 48) return font_title_;
  if (size_px >= 27) return font_large_;
  if (size_px >= 20) return font_med_;
  return font_small_;
}

int Renderer::measure_text_width(const std::string& text, int size_px) {
  if (text.empty()) return 0;
  if (ascii_symbols_ && text.find('\xe2') != std::string::npos) {
    const std::string alt = ascii_text(text);
    if (alt != text) return measure_text_width(alt, size_px);
  }
  TTF_Font* f = font_for_size(size_px);
  int w = 0, h = 0;
  if (TTF_SizeUTF8(f, text.c_str(), &w, &h) == 0) return w;
  return static_cast<int>(text.size() * (size_px * 0.55f));
}

int Renderer::text_height(int size_px) {
  TTF_Font* f = font_for_size(size_px);
  return f ? TTF_FontHeight(f) : size_px;
}

void Renderer::draw_glyph_centered(const std::string& ch, float cx, float cy, int size_px,
                                   Color4 color) {
  TTF_Font* f = font_for_size(size_px);
  if (!f || ch.empty()) return;
  int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
  if (TTF_GlyphMetrics(f, static_cast<Uint16>(static_cast<unsigned char>(ch[0])), &minx, &maxx, &miny, &maxy,
                         &advance) != 0) {
    draw_text(ch, cx, cy - text_height(size_px) * 0.5f, size_px, color, true);
    return;
  }
  // draw_text places the line box at (x, y); the baseline is at y + ascent.
  const float x = cx - static_cast<float>(minx + maxx) * 0.5f;
  const float y = cy - static_cast<float>(TTF_FontAscent(f)) + static_cast<float>(maxy + miny) * 0.5f;
  draw_text(ch, std::round(x), std::round(y), size_px, color);
}

void Renderer::draw_text(const std::string& text,
                         float x,
                         float y,
                         int size_px,
                         Color4 color,
                         bool centered,
                         bool right_aligned) {
  if (text.empty()) return;
  if (ascii_symbols_ && text.find('\xe2') != std::string::npos) {
    const std::string alt = ascii_text(text);
    if (alt != text) {
      draw_text(alt, x, y, size_px, color, centered, right_aligned);
      return;
    }
  }
  const std::string key = std::to_string(size_px) + "|" + text;
  auto it = text_cache_.find(key);
  if (it == text_cache_.end()) {
    TTF_Font* f = font_for_size(size_px);
    SDL_Color white{255, 255, 255, 255};
    SDL_Surface* surf = TTF_RenderUTF8_Blended(f, text.c_str(), white);
    if (!surf) return;
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(surf);
    if (!rgba) return;

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgba->w, rgba->h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 rgba->pixels);

    TextTexture tt{tex, rgba->w, rgba->h, 0};
    SDL_FreeSurface(rgba);
    it = text_cache_.emplace(key, tt).first;
  }
  it->second.last_used = frame_;

  float draw_x = x;
  if (centered) draw_x -= it->second.w * 0.5f;
  else if (right_aligned) draw_x -= static_cast<float>(it->second.w);

  draw_quad_internal(tex_program_, draw_x + 1.5f, y + 1.5f, static_cast<float>(it->second.w),
                     static_cast<float>(it->second.h), {0.0f, 0.0f, 0.0f, color.a * 0.55f},
                     it->second.tex);
  draw_quad_internal(tex_program_, draw_x, y, static_cast<float>(it->second.w),
                     static_cast<float>(it->second.h), color, it->second.tex);
}

void Renderer::draw_category_icon(CategoryIcon icon, float cx, float cy, float size, Color4 color) {
  const auto idx = static_cast<std::size_t>(icon);
  if (idx < cat_icons_.size() && cat_icons_[idx] != 0) {
    draw_texture(cat_icons_[idx], cx - size * 0.5f, cy - size * 0.5f, size, size, 1.0f, color);
    return;
  }
  // Minimal rounded fallback if icon PNG is missing
  draw_rounded_rect_outline(cx - size * 0.35f, cy - size * 0.35f, size * 0.70f, size * 0.70f,
                            size * 0.18f, 2.5f, color);
}

namespace {
// Averages f x f blocks: rgba (RGBA32) scaled down by the integer factor f.
SDL_Surface* box_downscale(SDL_Surface* src, int f) {
  const int w = std::max(1, src->w / f), h = std::max(1, src->h / f);
  SDL_Surface* dst = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
  if (!dst) return nullptr;
  const auto* sp = static_cast<const unsigned char*>(src->pixels);
  auto* dp = static_cast<unsigned char*>(dst->pixels);
  const unsigned n = static_cast<unsigned>(f * f);
  for (int y = 0; y < h; ++y) {
    unsigned char* drow = dp + static_cast<std::size_t>(y) * dst->pitch;
    for (int x = 0; x < w; ++x) {
      unsigned sum[4] = {0, 0, 0, 0};
      for (int yy = 0; yy < f; ++yy) {
        const unsigned char* p = sp + static_cast<std::size_t>(y * f + yy) * src->pitch + static_cast<std::size_t>(x * f) * 4;
        for (int xx = 0; xx < f; ++xx, p += 4) {
          sum[0] += p[0];
          sum[1] += p[1];
          sum[2] += p[2];
          sum[3] += p[3];
        }
      }
      for (int c = 0; c < 4; ++c) drow[x * 4 + c] = static_cast<unsigned char>(sum[c] / n);
    }
  }
  return dst;
}
}  // namespace

GLuint Renderer::load_image_thumb(const std::string& path, int max_dim, int* out_w, int* out_h) {
  if (path.empty()) return 0;
  const std::string key = path + "#" + std::to_string(max_dim);
  auto it = image_cache_.find(key);
  if (it != image_cache_.end()) {
    it->second.last_used = frame_;
    if (out_w) *out_w = it->second.w;
    if (out_h) *out_h = it->second.h;
    return it->second.tex;
  }
  auto miss = missing_images_.find(key);
  if (miss != missing_images_.end() && frame_ - miss->second < kMissingRetryFrames) return 0;
  int w = 0, h = 0;
  const GLuint tex = load_texture_uncached(path, &w, &h, max_dim);
  if (!tex) {
    missing_images_[key] = frame_;
    return 0;
  }
  if (out_w) *out_w = w;
  if (out_h) *out_h = h;
  image_cache_[key] = CachedImage{tex, w, h, frame_};
  return tex;
}

bool Renderer::image_thumb_cached(const std::string& path, int max_dim) const {
  return image_cache_.count(path + "#" + std::to_string(max_dim)) > 0;
}

GLuint Renderer::load_texture_uncached(const std::string& path, int* out_w, int* out_h, int max_dim) {
  if (path.empty() || !path_exists(path)) return 0;

  SDL_Surface* surf = nullptr;
#ifdef PORTAL_HAS_SDL_IMAGE
  surf = IMG_Load(path.c_str());
#else
  surf = SDL_LoadBMP(path.c_str());
#endif
  if (!surf) return 0;

  SDL_Surface* rgba = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_RGBA32, 0);
  SDL_FreeSurface(surf);
  if (!rgba) return 0;
  {
    const int limit = max_dim > 0 ? std::min(max_dim, kMaxTextureDim) : kMaxTextureDim;
    const int longer = std::max(rgba->w, rgba->h);
    if (longer > limit) {
      const int f = (longer + limit - 1) / limit;
      if (SDL_Surface* small = box_downscale(rgba, f)) {
        SDL_FreeSurface(rgba);
        rgba = small;
      }
    }
  }

  const int img_w = rgba->w;
  const int img_h = rgba->h;
  if (out_w) *out_w = img_w;
  if (out_h) *out_h = img_h;

  GLuint tex = 0;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, rgba->w, rgba->h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               rgba->pixels);
  SDL_FreeSurface(rgba);
  // Icons are mostly drawn smaller than their source; mipmaps keep thin
  // strokes clean. GLES2 only allows them for power-of-two sizes.
  auto is_pot = [](int v) { return v > 0 && (v & (v - 1)) == 0; };
  if (is_pot(img_w) && is_pot(img_h)) {
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  }
  return tex;
}

GLuint Renderer::load_image_texture(const std::string& path, int* out_w, int* out_h) {
  if (path.empty()) return 0;
  auto it = image_cache_.find(path);
  if (it != image_cache_.end()) {
    it->second.last_used = frame_;
    if (out_w) *out_w = it->second.w;
    if (out_h) *out_h = it->second.h;
    return it->second.tex;
  }

  auto miss = missing_images_.find(path);
  if (miss != missing_images_.end() && frame_ - miss->second < kMissingRetryFrames) return 0;

  int img_w = 0, img_h = 0;
  std::error_code ec;
  const GLuint tex =
      std::filesystem::is_regular_file(path, ec) ? load_texture_uncached(path, &img_w, &img_h) : 0;
  if (!tex) {
    missing_images_[path] = frame_;
    return 0;
  }
  if (miss != missing_images_.end()) missing_images_.erase(miss);
  if (out_w) *out_w = img_w;
  if (out_h) *out_h = img_h;
  image_cache_[path] = CachedImage{tex, img_w, img_h, frame_};
  return tex;
}

}  // namespace portal
