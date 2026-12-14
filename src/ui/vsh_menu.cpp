#include "ui/vsh_menu.hpp"

#include <array>
#include <string>

namespace portal {
namespace {

constexpr int kItemCount = 10;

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
    case 0:
      cfg.cpu_profile = static_cast<CpuProfile>(cycle_int(static_cast<int>(cfg.cpu_profile), 0, 3, lr));
      config_dirty = true;
      break;
    case 1:
      cfg.fan_mode = static_cast<FanMode>(cycle_int(static_cast<int>(cfg.fan_mode), 0, 2, lr));
      config_dirty = true;
      break;
    case 2:
      cfg.ppsspp_backend =
          static_cast<PpssppBackend>(cycle_int(static_cast<int>(cfg.ppsspp_backend), 0, 1, lr));
      config_dirty = true;
      break;
    case 3:
      cfg.ppsspp_resolution = cycle_int(cfg.ppsspp_resolution, 1, 3, lr);
      config_dirty = true;
      break;
    case 4:
      cfg.swap_xo = !cfg.swap_xo;
      config_dirty = true;
      break;
    case 5:
      cfg.skip_coldboot = !cfg.skip_coldboot;
      config_dirty = true;
      break;
    case 6:
      if (input.is_pressed(Action::Confirm)) return VshAction::TriggerUsbTransfer;
      break;
    case 7:
      if (input.is_pressed(Action::Confirm)) return VshAction::Reboot;
      break;
    case 8:
      if (input.is_pressed(Action::Confirm)) return VshAction::Shutdown;
      break;
    case 9:
      if (input.is_pressed(Action::Confirm)) return VshAction::Close;
      break;
    default:
      break;
  }
  return VshAction::None;
}

void VshMenu::render(Renderer& r, const PortalConfig& cfg) const {
  r.draw_rect(0, 0, Renderer::kWidth, Renderer::kHeight, {0.0f, 0.0f, 0.0f, 0.45f});

  const float box_w = 560.0f;
  const float box_h = 436.0f;
  const float bx = (Renderer::kWidth - box_w) * 0.5f;
  const float by = (Renderer::kHeight - box_h) * 0.5f;

  r.draw_rounded_rect(bx, by, box_w, box_h, 16.0f, {0.06f, 0.10f, 0.18f, 0.90f});
  r.draw_rounded_rect_outline(bx, by, box_w, box_h, 16.0f, 2.0f, {0.42f, 0.76f, 1.0f, 0.85f});
  r.draw_rounded_rect(bx + 8.0f, by + 8.0f, box_w - 16.0f, 40.0f, 10.0f,
                      {0.10f, 0.24f, 0.44f, 0.85f});
  r.draw_text("PORTALOS VSH MENU", Renderer::kWidth * 0.5f, by + 16.0f, 21,
              {0.92f, 0.97f, 1.0f, 1.0f}, true);

  const std::array<std::pair<std::string, std::string>, kItemCount> rows = {{
      {"CPU PROFILE", to_string(cfg.cpu_profile)},
      {"FAN MODE", to_string(cfg.fan_mode)},
      {"PPSSPP BACKEND", to_string(cfg.ppsspp_backend)},
      {"PPSSPP RESOLUTION", std::to_string(cfg.ppsspp_resolution) + "x PSP"},
      {"SWAP X / O", cfg.swap_xo ? "O = OK (JP)" : "X = OK (EU/US)"},
      {"SKIP COLDBOOT", cfg.skip_coldboot ? "Enabled" : "Disabled"},
      {"USB MASS STORAGE", "Mount SD ->"},
      {"REBOOT DEVICE", "Restart ->"},
      {"SHUTDOWN DEVICE", "Power Off ->"},
      {"EXIT VSH MENU", ""},
  }};

  for (int i = 0; i < kItemCount; ++i) {
    const float ry = by + 64.0f + i * 34.0f;
    const bool sel = (i == selected_);
    if (sel) {
      r.draw_pill_glow(bx + 14.0f, ry - 4.0f, box_w - 28.0f, 32.0f, 9.0f,
                       {0.22f, 0.52f, 0.88f, 0.55f});
    }
    const Color4 col = sel ? Color4{1.0f, 1.0f, 0.65f, 1.0f} : Color4{0.88f, 0.93f, 1.0f, 0.90f};
    r.draw_text(rows[i].first, bx + 28.0f, ry, 18, col);
    if (!rows[i].second.empty()) {
      r.draw_text(rows[i].second, bx + box_w - 28.0f, ry, 18, col, false, true);
    }
  }
}

}  // namespace portal
