#pragma once

#include "ui/renderer.hpp"

namespace portal::style {

// Menu look of xmb-menu-es-de (ES-DE popups): a flat dark surface without a
// border, white / light grey text and a flat white bar on the focused row.
inline constexpr Color4 kSurface{0.067f, 0.067f, 0.067f, 0.94f};
inline constexpr Color4 kSurfaceRaised{0.13f, 0.13f, 0.13f, 0.92f};
inline constexpr Color4 kFocus{1.0f, 1.0f, 1.0f, 0.16f};
inline constexpr Color4 kText{1.0f, 1.0f, 1.0f, 1.0f};
inline constexpr Color4 kTextDim{0.80f, 0.80f, 0.80f, 0.95f};
inline constexpr float kRadius = 6.0f;

}  // namespace portal::style
