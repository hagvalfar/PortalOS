#include "ui/vsh_menu.hpp"

#include "ui/brick_draw.hpp"
#include "core/hardware.hpp"

#include <array>
#include <filesystem>
#include <string>

#include "core/i18n.hpp"
#include "ui/style.hpp"

// The Brick has no built-in PPSSPP (a Store app with its own settings) and
// only a short coldboot: its quick menu leaves those rows out.
#ifndef PORTAL_TARGET_TG3040
#define PORTAL_VSH_PSP 1
#endif

namespace portal {
namespace {

enum VshRow {
  kRowCpu = 0,
#ifndef PORTAL_TARGET_A133P
  kRowFan,
#endif
#ifdef PORTAL_VSH_PSP
  kRowBackend,
  kRowRes,
  kRowPreset,
#endif
  kRowSwap,
#ifdef PORTAL_VSH_PSP
  kRowColdboot,
#endif
  kRowUsb,
  kRowReboot,
  kRowShutdown,
  kRowExit,
  kItemCount
};

#ifndef PORTAL_VSH_PSP
constexpr const char* kCpuKeys[4] = {"brick.cpu_save", "brick.cpu_auto", "brick.cpu_perf",
                                     "brick.cpu_max"};
#endif

int cycle_int(int val, int min_v, int max_v, int delta) {
  const int span = max_v - min_v + 1;
  return min_v + ((val - min_v + delta + span) % span);
}

}  // namespace

VshAction VshMenu::update(const InputState& input, PortalConfig& cfg, bool& config_dirty) {
  if (input.is_pressed(Action::VshMenu) || input.is_pressed(Action::Menu) ||
      input.is_pressed(Action::Cancel)) {
    return VshAction::Close;
  }
  if (input.is_pressed(Action::Up)) {
    selected_ = (selected_ - 1 + kItemCount) % kItemCount;
  }
  if (input.is_pressed(Action::Down)) {
    selected_ = (selected_ + 1) % kItemCount;
  }

  int lr = 0;
  if (input.is_pressed(Action::Left)) lr = -1;
  if (input.is_pressed(Action::Right) || input.is_pressed(Action::Confirm)) lr = 1;
  if (lr == 0) return VshAction::None;

  switch (selected_) {
    case kRowCpu:
      cfg.cpu_profile = static_cast<CpuProfile>(cycle_int(static_cast<int>(cfg.cpu_profile), 0, 3, lr));
      config_dirty = true;
      break;
#ifndef PORTAL_TARGET_A133P
    case kRowFan:
      cfg.fan_mode = static_cast<FanMode>(cycle_int(static_cast<int>(cfg.fan_mode), 0, 2, lr));
      apply_fan_mode(cfg.fan_mode);
      config_dirty = true;
      break;
#endif
#ifdef PORTAL_VSH_PSP
    case kRowBackend:
      cfg.ppsspp_backend =
          static_cast<PpssppBackend>(cycle_int(static_cast<int>(cfg.ppsspp_backend), 0, 1, lr));
      config_dirty = true;
      break;
    case kRowRes:
      cfg.ppsspp_resolution = cycle_int(cfg.ppsspp_resolution, 1, 3, lr);
      config_dirty = true;
      break;
    case kRowPreset:
      cfg.ppsspp_preset =
          static_cast<PpssppPreset>(cycle_int(static_cast<int>(cfg.ppsspp_preset), 0, 2, lr));
      config_dirty = true;
      break;
#endif
    case kRowSwap:
      cfg.swap_xo = !cfg.swap_xo;
      config_dirty = true;
      break;
#ifdef PORTAL_VSH_PSP
    case kRowColdboot:
      cfg.skip_coldboot = !cfg.skip_coldboot;
      config_dirty = true;
      break;
#endif
    case kRowUsb:
      if (input.is_pressed(Action::Confirm)) return VshAction::TriggerUsbTransfer;
      break;
    case kRowReboot:
      if (input.is_pressed(Action::Confirm)) return VshAction::Reboot;
      break;
    case kRowShutdown:
      if (input.is_pressed(Action::Confirm)) return VshAction::Shutdown;
      break;
    case kRowExit:
      if (input.is_pressed(Action::Confirm)) return VshAction::Close;
      break;
    default:
      break;
  }
  return VshAction::None;
}

void VshMenu::render(Renderer& r, const PortalConfig& cfg) const {
  const float box_w = 560.0f;
  const float box_h = 64.0f + static_cast<float>(kItemCount) * 34.0f + 32.0f;
  const float bx = (Renderer::kWidth - box_w) * 0.5f;
  const float by = (Renderer::kHeight - box_h) * 0.5f;

  auto draw_xmb_box = [&] {
    r.draw_rect(0, 0, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.45f});
    r.draw_rounded_rect(bx, by, box_w, box_h, style::kRadius, style::kSurface);
    r.draw_rounded_rect(bx + 8.0f, by + 8.0f, box_w - 16.0f, 40.0f, style::kRadius, style::kSurface);
    r.draw_text(tr(cfg.language, "vsh.title"), Renderer::kWidth * 0.5f, by + 16.0f, 21,
                {1.0f, 1.0f, 1.0f, 1.0f}, true);
  };

  const std::string swap_val = cfg.ps_button_icons
                                   ? (cfg.swap_xo ? tr(cfg.language, "cfw.swap_xo_o")
                                                  : tr(cfg.language, "cfw.swap_xo_x"))
                                   : (cfg.swap_xo ? tr(cfg.language, "cfw.swap_ab_b")
                                                  : tr(cfg.language, "cfw.swap_ab_a"));
  const std::array<std::pair<std::string, std::string>, kItemCount> rows = {{
#ifdef PORTAL_VSH_PSP
      {tr(cfg.language, "vsh.cpu"), to_string(cfg.cpu_profile)},
#else
      {tr(cfg.language, "brick.cpu"), tr(cfg.language, kCpuKeys[static_cast<int>(cfg.cpu_profile) & 3])},
#endif
#ifndef PORTAL_TARGET_A133P
      {tr(cfg.language, "vsh.fan"), to_string(cfg.fan_mode)},
#endif
#ifdef PORTAL_VSH_PSP
      {tr(cfg.language, "vsh.backend"), to_string(cfg.ppsspp_backend)},
      {tr(cfg.language, "vsh.res"), std::to_string(cfg.ppsspp_resolution) + "x PSP"},
      {tr(cfg.language, "vsh.preset"), to_string(cfg.ppsspp_preset)},
#endif
      {tr(cfg.language, "vsh.swap"), swap_val},
#ifdef PORTAL_VSH_PSP
      {tr(cfg.language, "vsh.coldboot"),
       cfg.skip_coldboot ? tr(cfg.language, "vsh.enabled") : tr(cfg.language, "vsh.disabled")},
#endif
      {tr(cfg.language, "vsh.usb"),
       tr(cfg.language, path_exists("/tmp/portal_mtp_active") ? "vsh.usb_on" : "vsh.usb_val")},
      {tr(cfg.language, "vsh.reboot"), tr(cfg.language, "vsh.reboot_val")},
      {tr(cfg.language, "vsh.shutdown"), tr(cfg.language, "vsh.shutdown_val")},
      {tr(cfg.language, "vsh.exit"), ""},
  }};

#ifdef PORTAL_TARGET_TG3040
  const bool retro = true;
#else
  const bool retro = cfg.boot_ui == "brick";
#endif
  if (retro) {
    // PortalRetro: a card in the theme over the home screen (which set the
    // drawing width this frame).
    const BrickTheme& th = brick_theme(cfg.brick_theme);
    const float W = brick::width();
    r.set_logical_size(static_cast<int>(W), static_cast<int>(brick::kHeight));
    const float w = 600.0f, row_h = 46.0f;
    const float h = 84.0f + static_cast<float>(kItemCount) * row_h + 16.0f;
    const float x = (W - w) * 0.5f, y = (brick::kHeight - h) * 0.5f;
    r.draw_rect(0.0f, 0.0f, W, brick::kHeight, {0.0f, 0.0f, 0.0f, 0.35f});
    brick::card(r, th, x, y, w, h, false);
    for (int k = 0; k < 4; ++k) r.draw_rect(x + k * w / 4.0f, y, w / 4.0f, 4.0f, th.accent[k]);
    r.draw_text(tr(cfg.language, "vsh.title"), x + 28.0f, y + 24.0f, 22, th.text);
    for (int i = 0; i < kItemCount; ++i) {
      const float ry = y + 72.0f + i * row_h;
      const bool sel = i == selected_;
      if (sel) {
        r.draw_rounded_rect(x + 14.0f, ry, w - 28.0f, row_h - 6.0f, th.pixel ? 0.0f : 8.0f,
                            {th.accent[3].r, th.accent[3].g, th.accent[3].b, 0.30f});
        r.draw_rect(x + 14.0f, ry + 8.0f, 4.0f, row_h - 22.0f, th.accent[3]);
      }
      r.draw_text(brick::fit(r, rows[i].first, 19, w * 0.55f), x + 32.0f, ry + 9.0f, 19, sel ? th.text : th.sub);
      if (!rows[i].second.empty()) {
        r.draw_text(brick::fit(r, rows[i].second, 17, w * 0.38f), x + w - 30.0f, ry + 11.0f, 17,
                    sel ? th.accent[3] : th.dim, false, true);
      }
    }
    r.set_logical_size(Renderer::kWidth, Renderer::kHeight);
    return;
  }

  draw_xmb_box();
  for (int i = 0; i < kItemCount; ++i) {
    const float ry = by + 64.0f + i * 34.0f;
    const bool sel = (i == selected_);
    if (sel) {
      r.draw_rounded_rect(bx + 14.0f, ry - 4.0f, box_w - 28.0f, 32.0f, style::kRadius, style::kFocus);
    }
    const Color4 col = sel ? Color4{1.0f, 1.0f, 1.0f, 1.0f} : Color4{0.80f, 0.80f, 0.80f, 0.90f};
    r.draw_text(rows[i].first, bx + 28.0f, ry, 18, col);
    if (!rows[i].second.empty()) {
      r.draw_text(rows[i].second, bx + box_w - 28.0f, ry, 18, col, false, true);
    }
  }
}

}  // namespace portal
