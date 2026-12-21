// PortalRetro media: the Music and Pictures tabs, the retro music player and
// the photo viewer. The player keeps everything of the XMB's (play/pause,
// L1/R1 track, Left/Right +-10 s, EQ, repeat/shuffle, five visualizers,
// SELECT key lock with the screen off); its input is XmbApp::update_frame's,
// only the look is PortalRetro's, in the colours of the chosen theme.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/i18n.hpp"
#include "ui/brick_draw.hpp"
#include "ui/brick_theme.hpp"
#include "ui/xmb.hpp"

namespace portal {
namespace {

constexpr float kMargin = brick::kMargin;
constexpr float kH = brick::kHeight;
constexpr float kContentY = brick::kContentY;

Color4 with_alpha(Color4 c, float a) { return {c.r, c.g, c.b, c.a * a}; }

Color4 mix(Color4 a, Color4 b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

std::string mmss(double sec) {
  if (sec < 0.0) sec = 0.0;
  const int s = static_cast<int>(sec);
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%d:%02d", s / 60, s % 60);
  return buf;
}

// Corner radius in the theme's style: square in the pixel look.
float corner(const BrickTheme& th, float r) { return th.pixel ? 0.0f : std::min(r, th.radius); }

// An image fitted into a box (letterboxed), centred.
void draw_fitted(Renderer& r, GLuint tex, int iw, int ih, float x, float y, float w, float h, float a = 1.0f) {
  if (!tex || iw <= 0 || ih <= 0) return;
  const float s = std::min(w / iw, h / ih);
  const float dw = iw * s, dh = ih * s;
  r.draw_texture(tex, x + (w - dw) * 0.5f, y + (h - dh) * 0.5f, dw, dh, a);
}

// Record placeholder for songs without cover art: a disc of rings (squares
// in the pixel look) with the label in the accent colour.
void draw_record(Renderer& r, const BrickTheme& th, float x, float y, float s, Color4 accent, float spin) {
  const float cx = x + s * 0.5f, cy = y + s * 0.5f;
  const bool round = !th.pixel;
  for (int i = 0; i < 6; ++i) {
    const float d = s * (0.86f - i * 0.1f);
    const Color4 c = i % 2 ? mix(th.card, th.bg_top, 0.6f) : mix(th.card_hi, th.bg_top, 0.4f);
    r.draw_rounded_rect(cx - d * 0.5f, cy - d * 0.5f, d, d, round ? d * 0.5f : 0.0f, c);
  }
  const float l = s * 0.28f;
  r.draw_rounded_rect(cx - l * 0.5f, cy - l * 0.5f, l, l, round ? l * 0.5f : 0.0f, accent);
  // A highlight that turns while the song plays.
  const float hx = cx + std::cos(spin) * s * 0.3f, hy = cy + std::sin(spin) * s * 0.3f;
  const float hs = s * 0.05f;
  r.draw_rounded_rect(hx - hs * 0.5f, hy - hs * 0.5f, hs, hs, round ? hs * 0.5f : 0.0f, with_alpha(th.text, 0.5f));
  const float hole = s * 0.05f;
  r.draw_rounded_rect(cx - hole * 0.5f, cy - hole * 0.5f, hole, hole, round ? hole * 0.5f : 0.0f, th.bg_top);
}

const char* rep_key(int mode) {
  static const char* k[4] = {"music.rep_off", "music.rep_all", "music.rep_one", "music.rep_shuffle"};
  return k[mode & 3];
}
const char* vis_key(int mode) {
  static const char* k[5] = {"music.vis_led", "music.vis_mirror", "music.vis_scope", "music.vis_pulse",
                             "music.vis_rain"};
  return k[((mode % 5) + 5) % 5];
}
constexpr const char* kEqNames[5] = {"Flat", "Bass", "Vocal", "Warm", "Treble"};

}  // namespace

int XmbApp::brick_photo_cols() const { return brick::width() >= 1200.0f ? 5 : 4; }

void XmbApp::open_music_player_at(int music_index) {
  if (music_index < 0 || music_index >= static_cast<int>(music_.size())) return;
  // The song that plays already: back to the player without starting over.
  const bool same = music_index == music_cursor_ && (music_playing_ || music_paused_ || mp3_player_.is_active());
  if (!same) play_music_index(music_index);
  music_vis_peaks_.fill(0.0f);
  screen_ = AppScreen::MusicPlayer;
}

XmbUpdateResult XmbApp::update_brick_media_tab(const InputState& input) {
  XmbUpdateResult res;
  const int tab = static_cast<int>(brick_tab_);
  const std::vector<BrickItem> items = brick_items(brick_tab_);
  const int count = static_cast<int>(items.size());
  int& cursor = brick_cursor_[tab];
  cursor = count > 0 ? std::clamp(cursor, 0, count - 1) : 0;
  auto move = [&](int d) {
    if (count <= 0) return;
    const int next = std::clamp(cursor + d, 0, count - 1);
    if (next != cursor) {
      cursor = next;
      play_sfx(sfx_scroll_);
    }
  };

  if (brick_tab_ == BrickTab::Photos) {
    const int cols = brick_photo_cols();
    if (input.is_pressed(Action::Left) && cursor % cols > 0) move(-1);
    if (input.is_pressed(Action::Right) && cursor % cols < cols - 1 && cursor + 1 < count) move(1);
    if (input.is_pressed(Action::Up) && cursor >= cols) move(-cols);
    if (input.is_pressed(Action::Down) && cursor + cols < count) move(cols);
    if (input.is_pressed(Action::Confirm) && count > 0) {
      play_sfx(sfx_select_);
      photo_cursor_ = items[cursor].index;
      photo_zoom_ = 1.0f;
      photo_pan_x_ = photo_pan_y_ = 0.0f;
      screen_ = AppScreen::PhotoViewer;
    }
    return res;
  }

  // Music: the search row, then the songs.
  if (input.is_pressed(Action::Up)) move(-1);
  if (input.is_pressed(Action::Down)) move(1);
  if (input.is_pressed(Action::Left)) move(-8);
  if (input.is_pressed(Action::Right)) move(8);
  if (music_.empty()) return res;
  if (input.is_pressed(Action::Square)) {
    play_sfx(sfx_scroll_);
    music_sort_ = static_cast<MusicSort>((static_cast<int>(music_sort_) + 1) % 3);
    rebuild_visible_music();
    const char* skey = music_sort_ == MusicSort::Title    ? "music.sort_title"
                       : music_sort_ == MusicSort::Artist ? "music.sort_artist"
                                                          : "music.sort_album";
    show_toast(std::string(tr(cfg_.language, "music.sort_prefix")) + tr(cfg_.language, skey));
    return res;
  }
  // R2 cycles active .m3u playlist (All songs -> Playlist 1 -> ... -> All).
  if (input.is_pressed(Action::R2) && !music_playlists_.empty()) {
    play_sfx(sfx_scroll_);
    const int npl = static_cast<int>(music_playlists_.size());
    music_playlist_index_++;
    if (music_playlist_index_ >= npl) music_playlist_index_ = -1;
    rebuild_visible_music();
    cursor = 0;
    if (music_playlist_index_ < 0) {
      show_toast(cfg_.language == Language::German ? "Playlist: Alle Titel" : "Playlist: All songs");
    } else {
      show_toast(std::string("Playlist: ") + music_playlists_[music_playlist_index_].name);
    }
    return res;
  }
  if (count == 0) return res;
  const BrickItem& it = items[cursor];
  if (input.is_pressed(Action::Options)) {
    if (it.kind == BrickItem::Kind::Search) {
      if (!music_search_query_.empty()) {
        play_sfx(sfx_back_);
        music_search_query_.clear();
        rebuild_visible_music();
        show_toast(tr(cfg_.language, "toast.search_cleared"));
      }
    } else if (it.kind == BrickItem::Kind::Track) {
      play_sfx(sfx_select_);
      music_delete_target_idx_ = it.index;
      music_delete_cursor_ = 1;  // Cancel first
      music_delete_confirm_open_ = true;
    }
    return res;
  }
  if (input.is_pressed(Action::Confirm)) {
    play_sfx(sfx_select_);
    if (it.kind == BrickItem::Kind::Search) {
      osk_row_ = 1;
      osk_col_ = 0;
      osk_shift_ = false;
      music_search_open_ = true;
    } else if (it.kind == BrickItem::Kind::Track) {
      open_music_player_at(it.index);
    }
  }
  return res;
}

void XmbApp::render_brick_music_tab(Renderer& r, float slide) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  const float W = brick::width();
  if (music_.empty()) {
    r.draw_text(tr(lang, "brick.no_music"), W * 0.5f, 340.0f, 24, th.sub, true);
    r.draw_text(tr(lang, "brick.no_music_sub"), W * 0.5f, 380.0f, 18, th.dim, true);
    return;
  }
  const char* skey = music_sort_ == MusicSort::Title    ? "music.sort_title"
                     : music_sort_ == MusicSort::Artist ? "music.sort_artist"
                                                        : "music.sort_album";
  const std::vector<BrickItem> items = brick_items(BrickTab::Music);
  std::vector<brick::Row> rows;
  for (const auto& it : items) {
    brick::Row row;
    if (it.kind == BrickItem::Kind::Search) {
      row.title = music_search_query_.empty() ? tr(lang, "music.search")
                                              : std::string(tr(lang, "music.search_active")) + music_search_query_;
      row.sub = std::to_string(visible_music_indices_.size()) + " " + tr(lang, "music.results") + "  •  " +
                tr(lang, "music.sort_prefix") + tr(lang, skey);
      if (music_playlist_index_ >= 0 &&
          music_playlist_index_ < static_cast<int>(music_playlists_.size())) {
        row.sub += "  •  " + music_playlists_[music_playlist_index_].name;
      } else if (!music_playlists_.empty()) {
        row.sub += "  •  R2 Playlist";
      }
      row.icon = cfg_.assets_root + "/icons/cat_music.png";
      row.tag = music_search_query_.empty() ? "" : tr(lang, "brick.search_clear");
      row.tone = brick::Tone::Dim;
    } else {
      const MediaEntry& m = music_[it.index];
      row.title = m.display_name;
      std::string sub = m.artist;
      if (!m.album.empty()) sub += (sub.empty() ? "" : "  •  ") + m.album;
      if (sub.empty()) sub = m.extension;
      row.sub = sub;
      row.icon = m.cover_path.empty() ? cfg_.assets_root + "/icons/sub_music_note.png" : m.cover_path;
      if (it.index == music_cursor_ && (music_playing_ || music_paused_)) {
        row.tag = tr(lang, music_paused_ ? "brick.music_paused" : "brick.music_playing");
        row.tone = music_paused_ ? brick::Tone::Accent : brick::Tone::Good;
      }
    }
    rows.push_back(std::move(row));
  }
  brick::list(r, th, rows, brick_cursor_[static_cast<int>(BrickTab::Music)], kContentY + slide, 76.0f, 2);
}

void XmbApp::render_brick_photo_tab(Renderer& r, float slide) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  const float W = brick::width();
  const int n = static_cast<int>(photos_.size());
  if (n == 0) {
    r.draw_text(tr(lang, "brick.no_photos"), W * 0.5f, 340.0f, 24, th.sub, true);
    r.draw_text(tr(lang, "brick.no_photos_sub"), W * 0.5f, 380.0f, 18, th.dim, true);
    return;
  }
  const int cols = brick_photo_cols();
  const int cur = std::clamp(brick_cursor_[static_cast<int>(BrickTab::Photos)], 0, n - 1);
  const float gap = 16.0f;
  const float tw = (W - 2.0f * kMargin - gap * (cols - 1)) / cols;
  const float th_h = std::round(tw * 0.68f);
  constexpr int kRows = 3;
  const int first_row = std::clamp(cur / cols - 1, 0, std::max(0, (n - 1) / cols - (kRows - 1)));
  const float y0 = kContentY + 6.0f + slide;
  // Photos are scaled down when loaded; one new photo per frame keeps the
  // tab responsive while the thumbnails come in.
  int loads = 0;
  for (int i = first_row * cols; i < n && i < (first_row + kRows) * cols; ++i) {
    const float x = kMargin + (i % cols) * (tw + gap);
    const float y = y0 + (i / cols - first_row) * (th_h + gap);
    const bool sel = i == cur;
    brick::card(r, th, x, y, tw, th_h, sel);
    const std::string& path = photos_[i].path;
    GLuint tex = 0;
    int iw = 0, ih = 0;
    if (r.image_thumb_cached(path, 320) || loads++ < 1) tex = r.load_image_thumb(path, 320, &iw, &ih);
    if (tex) {
      draw_fitted(r, tex, iw, ih, x + 6.0f, y + 6.0f, tw - 12.0f, th_h - 12.0f);
    } else {
      r.draw_rect(x + tw * 0.5f - 18.0f, y + th_h * 0.5f - 2.0f, 36.0f, 4.0f, with_alpha(th.dim, 0.6f));
    }
    if (sel) brick::focus(r, th, x, y, tw, th_h, th.accent[3]);
  }
  const float iy = y0 + kRows * (th_h + gap) + 2.0f;
  r.draw_rect(kMargin, iy + 3.0f, 6.0f, 24.0f, th.accent[3]);
  r.draw_text(brick::fit(r, photos_[cur].display_name, 21, W - 2.0f * kMargin - 140.0f), kMargin + 18.0f, iy, 21,
              th.text);
  char pos[32];
  std::snprintf(pos, sizeof(pos), "%d / %d", cur + 1, n);
  r.draw_text(pos, W - kMargin, iy + 3.0f, 18, th.dim, false, true);
}

void XmbApp::render_brick_photo_viewer(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  const int n = static_cast<int>(photos_.size());
  photo_cursor_ = std::clamp(photo_cursor_, 0, n - 1);
  char pos[32];
  std::snprintf(pos, sizeof(pos), "%d / %d", photo_cursor_ + 1, n);
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, photos_[photo_cursor_].display_name, pos, 3);
  const float W = brick::width();
  // The picture area between title and footer, darkened like a light box.
  const float ax = kMargin, ay = kContentY - 14.0f, aw = W - 2.0f * kMargin, ah = brick::kFooterY - 18.0f - ay;
  r.draw_rect(ax, ay, aw, ah, with_alpha(mix(th.bg_top, {0.0f, 0.0f, 0.0f, 1.0f}, 0.7f), 0.92f));
  int iw = 0, ih = 0;
  const GLuint tex = r.load_image_thumb(photos_[photo_cursor_].path, Renderer::kMaxTextureDim, &iw, &ih);
  if (tex && iw > 0 && ih > 0) {
    const float s = std::min((aw - 16.0f) / iw, (ah - 16.0f) / ih) * photo_zoom_;
    const float dw = iw * s, dh = ih * s;
    // The viewer's pan is in XMB units (1280 wide): scale to this page.
    const float k = aw / 1280.0f;
    float px = ax + (aw - dw) * 0.5f + photo_pan_x_ * k * 1.6f;
    float py = ay + (ah - dh) * 0.5f + photo_pan_y_ * k * 1.6f;
    if (dw > aw) px = std::clamp(px, ax + aw - dw, ax);
    if (dh > ah) py = std::clamp(py, ay + ah - dh, ay);
    r.set_clip_rect(ax, ay, aw, ah);
    r.draw_texture(tex, px, py, dw, dh, 1.0f);
    r.clear_clip_rect();
  } else {
    r.draw_text(tr(lang, "brick.photo_loading"), W * 0.5f, ay + ah * 0.5f - 12.0f, 20, th.dim, true);
  }
  if (photo_zoom_ > 1.0f) {
    char z[16];
    std::snprintf(z, sizeof(z), "%.1fx", photo_zoom_);
    brick::card(r, th, W - kMargin - 96.0f, ay + 12.0f, 84.0f, 34.0f, true);
    r.draw_text(z, W - kMargin - 54.0f, ay + 18.0f, 18, th.text, true);
  }
  brick::page_end(r, th,
                  {{"B", tr(lang, "help.back")}, {"L1", tr(lang, "brick.zoom_out")}, {"R1", tr(lang, "brick.zoom_in")}},
                  tr(lang, photo_zoom_ > 1.0f ? "brick.photo_pan" : "brick.photo_browse"));
}

void XmbApp::render_brick_music_player(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  const MediaEntry& track = music_[music_cursor_];
  int pos_in_list = -1;
  for (int i = 0; i < static_cast<int>(visible_music_indices_.size()); ++i) {
    if (visible_music_indices_[i] == music_cursor_) pos_in_list = i;
  }
  char pos[48];
  if (pos_in_list >= 0) {
    std::snprintf(pos, sizeof(pos), "%d / %d", pos_in_list + 1, static_cast<int>(visible_music_indices_.size()));
  } else {
    pos[0] = '\0';
  }
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, tr(lang, "brick.player_title"), pos, 2);
  const float W = brick::width();
  const Color4 lo = th.accent[2], mid = th.accent[1], hi = th.accent[0], line = th.accent[3];

  // Cover (or a record) on the left.
  const float cs = 268.0f, cx = kMargin, cy = kContentY - 8.0f;
  brick::card(r, th, cx, cy, cs, cs, false);
  int iw = 0, ih = 0;
  const GLuint ctex = track.cover_path.empty() ? 0 : r.load_image_thumb(track.cover_path, 512, &iw, &ih);
  if (ctex) {
    draw_fitted(r, ctex, iw, ih, cx + 8.0f, cy + 8.0f, cs - 16.0f, cs - 16.0f);
  } else {
    draw_record(r, th, cx + 14.0f, cy + 14.0f, cs - 28.0f, lo, music_paused_ ? 0.6f : time_sec_ * 2.2f);
  }

  // Song, artist, album, state and options on the right.
  const float ix = cx + cs + 32.0f, iw_max = W - kMargin - ix;
  const std::string state = tr(lang, music_paused_ ? "brick.music_paused" : "brick.music_playing");
  const float sw = static_cast<float>(r.measure_text_width(state, 16)) + 28.0f;
  r.draw_rounded_rect(ix, cy + 2.0f, sw, 30.0f, corner(th, 15.0f), music_paused_ ? mid : lo);
  r.draw_text(state, ix + sw * 0.5f, cy + 8.0f, 16, th.on_accent, true);
  r.draw_text(brick::fit(r, track.display_name, 30, iw_max), ix, cy + 48.0f, 30, th.text);
  if (!track.artist.empty()) r.draw_text(brick::fit(r, track.artist, 21, iw_max), ix, cy + 94.0f, 21, th.sub);
  if (!track.album.empty()) r.draw_text(brick::fit(r, track.album, 18, iw_max), ix, cy + 124.0f, 18, th.dim);

  float bx = ix;
  auto badge = [&](const std::string& text, Color4 c) {
    const float w = static_cast<float>(r.measure_text_width(text, 15)) + 24.0f;
    brick::card(r, th, bx, cy + 162.0f, w, 30.0f, false);
    r.draw_rect(bx, cy + 162.0f, 4.0f, 30.0f, c);
    r.draw_text(text, bx + w * 0.5f + 2.0f, cy + 168.0f, 15, th.sub, true);
    bx += w + 10.0f;
  };
  badge(std::string("EQ ") + kEqNames[music_eq_mode_ % 5], hi);
  badge(tr(lang, rep_key(music_repeat_mode_)), mid);
  badge(tr(lang, vis_key(music_vis_mode_)), line);
  badge(music_sleep_remaining_sec_ > 0.0f ? (std::string("Sleep ") + mmss(music_sleep_remaining_sec_))
                                           : std::string(tr(lang, "music.sleep_off")),
        music_sleep_remaining_sec_ > 0.0f ? hi : th.dim);

  // Progress: a row of blocks like an LED bar.
  const double pos_s = mp3_player_.is_active() ? mp3_player_.position_sec() : 0.0;
  const double dur_s = mp3_player_.is_active() ? mp3_player_.duration_sec() : 0.0;
  const float frac = dur_s > 0.5 ? static_cast<float>(std::clamp(pos_s / dur_s, 0.0, 1.0)) : 0.0f;
  const float py = cy + 214.0f;
  constexpr int kSeg = 32;
  const float seg_gap = 3.0f, seg_w = (iw_max - seg_gap * (kSeg - 1)) / kSeg;
  const int lit = static_cast<int>(std::round(frac * kSeg));
  for (int i = 0; i < kSeg; ++i) {
    const Color4 c = i < lit ? lo : with_alpha(th.card_hi, 0.55f);
    r.draw_rect(ix + i * (seg_w + seg_gap), py, seg_w, 12.0f, c);
  }
  r.draw_text(mmss(pos_s), ix, py + 22.0f, 16, th.sub);
  if (dur_s > 0.5) r.draw_text(mmss(dur_s), W - kMargin, py + 22.0f, 16, th.dim, false, true);
  // The keys without a place in the footer.
  r.draw_text(brick::fit(r, tr(lang, "brick.music_help"), 14, iw_max - 140.0f), ix + iw_max * 0.5f, py + 24.0f, 14,
              th.dim, true);

  // Visualizer.
  const float vx = kMargin, vy = cy + cs + 22.0f, vw = W - 2.0f * kMargin, vh = brick::kFooterY - 14.0f - vy;
  brick::card(r, th, vx, vy, vw, vh, false);
  AudioVisData vis{};
  mp3_player_.get_vis_data(vis);
  const bool quiet = music_paused_;
  const int mode = ((music_vis_mode_ % 5) + 5) % 5;
  const Color4 off = with_alpha(th.card_hi, 0.35f);
  auto band = [&](int b) { return quiet ? 0.04f : std::clamp(vis.bands[b], 0.0f, 1.0f); };
  auto seg_color = [&](float t) { return t < 0.6f ? lo : (t < 0.85f ? mid : hi); };

  if (mode == 0 || mode == 1) {
    // 0: LED spectrum with peak hold. 1: the same mirrored around the middle.
    const float pad = 22.0f;
    const float col_w = (vw - 2.0f * pad) / 24.0f;
    const float bw = std::floor(col_w * 0.72f);
    const float seg_h = 8.0f, sg = 3.0f;
    const bool mirror = mode == 1;
    const float avail = mirror ? (vh - 2.0f * pad) * 0.5f : vh - 2.0f * pad;
    const int nseg = std::max(4, static_cast<int>(avail / (seg_h + sg)));
    const float base = mirror ? vy + vh * 0.5f : vy + vh - pad;
    for (int b = 0; b < 24; ++b) {
      const float v = band(b);
      if (v >= music_vis_peaks_[b]) {
        music_vis_peaks_[b] = v;
      } else {
        music_vis_peaks_[b] = std::max(v, music_vis_peaks_[b] - 0.01f);
      }
      const int on = static_cast<int>(std::round(v * nseg));
      const int peak = std::min(nseg - 1, static_cast<int>(std::round(music_vis_peaks_[b] * nseg)));
      const float x = vx + pad + b * col_w + (col_w - bw) * 0.5f;
      for (int s = 0; s < nseg; ++s) {
        const float t = static_cast<float>(s) / nseg;
        const Color4 c = s < on ? seg_color(t) : (!mirror && s == peak && peak > 0 ? th.text : off);
        const float y_up = base - (s + 1) * (seg_h + sg) + sg;
        r.draw_rect(x, y_up, bw, seg_h, c);
        if (mirror) r.draw_rect(x, base + s * (seg_h + sg) + sg, bw, seg_h, s < on ? with_alpha(c, 0.45f) : off);
      }
    }
  } else if (mode == 2) {
    // Oscilloscope: a grid and the wave in blocks.
    const float mid_y = vy + vh * 0.5f, amp = vh * 0.40f;
    for (int g = 1; g < 4; ++g) r.draw_rect(vx + 16.0f, vy + vh * g / 4.0f, vw - 32.0f, 1.0f, with_alpha(th.dim, 0.25f));
    for (int g = 1; g < 8; ++g) r.draw_rect(vx + vw * g / 8.0f, vy + 12.0f, 1.0f, vh - 24.0f, with_alpha(th.dim, 0.18f));
    const float step = (vw - 40.0f) / 63.0f, bs = th.pixel ? 8.0f : 6.0f;
    float prev = mid_y;
    for (int i = 0; i < 64; ++i) {
      const float s = quiet ? 0.0f : std::clamp(vis.wave[i], -1.0f, 1.0f);
      const float x = vx + 20.0f + i * step;
      const float y = mid_y - s * amp;
      const float top = std::min(prev, y), h = std::max(2.0f, std::fabs(prev - y));
      r.draw_rect(x - 1.5f, top, 3.0f, h, with_alpha(line, 0.55f));
      r.draw_rect(x - bs * 0.5f, y - bs * 0.5f, bs, bs, line);
      prev = y;
    }
  } else if (mode == 3) {
    // Pulse: rings (squares in the pixel look) on the bass, spokes of blocks.
    const float ccx = vx + vw * 0.5f, ccy = vy + vh * 0.5f;
    const float pulse = quiet ? 0.08f : std::clamp(vis.bass, 0.0f, 1.0f);
    const bool round = !th.pixel;
    for (int ring = 3; ring >= 0; --ring) {
      const float d = 40.0f + ring * 26.0f + pulse * 46.0f;
      const Color4 c = ring == 0 ? lo : with_alpha(ring % 2 ? mid : lo, 0.18f + 0.1f * (3 - ring));
      r.draw_rounded_rect(ccx - d * 0.5f, ccy - d * 0.5f, d, d, round ? d * 0.5f : 0.0f, c);
    }
    const float spin = time_sec_ * 0.5f;
    for (int b = 0; b < 24; ++b) {
      const float ang = spin + b * (6.2831853f / 24.0f);
      const float len = 20.0f + band(b) * (vh * 0.42f - 60.0f);
      for (int k = 0; k < 5; ++k) {
        const float f = k / 4.0f;
        const float rad = 58.0f + pulse * 23.0f + len * f;
        const float s = 8.0f - f * 3.0f;
        r.draw_rect(ccx + std::cos(ang) * rad * 1.5f - s * 0.5f, ccy + std::sin(ang) * rad - s * 0.5f, s, s,
                    with_alpha(seg_color(f), 0.5f + 0.5f * f));
      }
    }
  } else {
    // Rain: falling blocks, faster and brighter with the music.
    constexpr int kCols = 32;
    const float cw = (vw - 24.0f) / kCols;
    for (int c = 0; c < kCols; ++c) {
      const float v = band(c * 24 / kCols);
      const float speed = 50.0f + 40.0f * ((c * 37) % 7) + v * 220.0f;
      for (int k = 0; k < 3; ++k) {
        const float y = std::fmod(time_sec_ * speed + c * 53.0f + k * vh / 3.0f, vh - 24.0f);
        const float bs = cw * 0.55f;
        const float fade = 1.0f - y / vh;
        r.draw_rect(vx + 12.0f + c * cw + (cw - bs) * 0.5f, vy + 12.0f + y, bs, bs,
                    with_alpha(seg_color(v), (0.25f + 0.75f * v) * (0.4f + 0.6f * fade)));
      }
    }
    r.draw_rect(vx + 12.0f, vy + vh - 14.0f, (vw - 24.0f) * (quiet ? 0.05f : std::clamp(vis.energy, 0.0f, 1.0f)), 4.0f,
                hi);
  }

  if (music_dap_hold_) {
    // Key lock: the screen is off; this shows while it turns off and on.
    r.draw_rect(0.0f, 0.0f, W, kH, with_alpha(th.bg_top, 0.97f));
    r.draw_text(tr(lang, "brick.music_hold"), W * 0.5f, kH * 0.40f, 30, th.text, true);
    r.draw_text(brick::fit(r, track.display_name, 20, W - 2.0f * kMargin), W * 0.5f, kH * 0.48f, 20, th.sub, true);
    r.draw_text(tr(lang, "brick.music_unlock"), W * 0.5f, kH * 0.55f, 17, th.dim, true);
    brick::page_end(r, th, {}, "");
    return;
  }
  brick::page_end(r, th,
                  {{"A", tr(lang, "help.play_pause")},
                   {"B", tr(lang, "help.back")},
                   {"X", tr(lang, "brick.music_repeat")},
                   {"Y", "EQ"},
                   {"R2", "Sleep"}},
                  "");
}

void XmbApp::render_brick_music_search(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  const std::string status = std::to_string(visible_music_indices_.size()) + " " + tr(lang, "music.results");
  brick::page_begin(r, th, cfg_.clock_12h, cfg_.show_battery_percent, tr(lang, "music.search_title"), status, 2);
  render_brick_osk(r, kContentY - 6.0f, tr(lang, "music.search_hint"), music_search_query_,
                   tr(lang, "brick.search_start"));
  brick::page_end(r, th, {{"A", tr(lang, "help.select")}, {"B", tr(lang, "help.back")}}, "");
}

void XmbApp::render_brick_music_delete(Renderer& r) {
  const BrickTheme& th = brick_theme(cfg_.brick_theme);
  const Language lang = cfg_.language;
  r.set_logical_size(static_cast<int>(brick::width()), static_cast<int>(kH));
  std::string title = tr(lang, "music.confirm_delete_title");
  if (music_delete_target_idx_ >= 0 && music_delete_target_idx_ < static_cast<int>(music_.size())) {
    title += "  " + music_[music_delete_target_idx_].display_name;
  }
  brick::dialog(r, th, title, {tr(lang, "gameopt.confirm_delete_btn"), tr(lang, "home.cancel")},
                music_delete_cursor_, 0);
  r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
}

}  // namespace portal
