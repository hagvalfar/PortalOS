#pragma once

#include <string>

#include "core/config.hpp"
#include "core/input.hpp"
#include "ui/renderer.hpp"

namespace portal {

enum class VshAction {
  None,
  Close,
  TriggerUsbTransfer,
  Reboot,
  Shutdown,
};

class VshMenu {
 public:
  VshAction update(const InputState& input, PortalConfig& cfg, bool& config_dirty);
  void render(Renderer& r, const PortalConfig& cfg) const;

 private:
  int selected_ = 0;
};

}  // namespace portal
