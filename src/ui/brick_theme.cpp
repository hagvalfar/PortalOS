#include "ui/brick_theme.hpp"

namespace portal {
namespace {

constexpr Color4 rgb(unsigned hex, float a = 1.0f) {
  return {static_cast<float>((hex >> 16) & 0xFF) / 255.0f, static_cast<float>((hex >> 8) & 0xFF) / 255.0f,
          static_cast<float>(hex & 0xFF) / 255.0f, a};
}

}  // namespace

const std::vector<BrickTheme>& brick_themes() {
  // id, English, German, bg top, bg bottom, card, card focused, text, sub,
  // dim, 4 accents, text on accent, radius, scanlines, pixel
  static const std::vector<BrickTheme> kThemes = {
      // The boot logo: dark blue, crimson / amber / teal / cobalt.
      {"portal", "Portal", "Portal", rgb(0x0A0D14), rgb(0x121826), rgb(0x192030), rgb(0x263148), rgb(0xF4F8FF),
       rgb(0x9EC8F0), rgb(0x7A89A1), {rgb(0xE63946), rgb(0xF4A261), rgb(0x2A9D8F), rgb(0x4895EF)}, rgb(0x0A0D14),
       12.0f, 0.10f, false},
      // 16-colour fantasy-console palette, pixel font, square tiles.
      {"pixel", "Pixel 16", "Pixel 16", rgb(0x1A1C2C), rgb(0x29366F), rgb(0x333C57), rgb(0x566C86), rgb(0xF4F4F4),
       rgb(0x94B0C2), rgb(0x8398B0), {rgb(0xB13E53), rgb(0xEF7D57), rgb(0x38B764), rgb(0x41A6F6)}, rgb(0x1A1C2C),
       0.0f, 0.12f, true},
      // Four greens of an early handheld LCD.
      {"lcd", "Green LCD", "LCD-Grün", rgb(0x9BBC0F), rgb(0x8BAC0F), rgb(0x8BAC0F), rgb(0x6F8F0B), rgb(0x0F380F),
       rgb(0x306230), rgb(0x306230, 0.8f), {rgb(0x0F380F), rgb(0x306230), rgb(0x0F380F), rgb(0x306230)},
       rgb(0x9BBC0F), 4.0f, 0.06f, false},
      // Grey pocket handheld with maroon and blue buttons.
      {"pocket", "Pocket Grey", "Pocket-Grau", rgb(0xCBCBC3), rgb(0xB2B2AA), rgb(0xBDBDB5), rgb(0xA4A49C),
       rgb(0x202020), rgb(0x3E3E3E), rgb(0x5E5E5E), {rgb(0x8B1E3F), rgb(0x3A3A8C), rgb(0x202020), rgb(0x6E6E6E)},
       rgb(0xF0F0E8), 10.0f, 0.04f, false},
      // 8-bit console in red and cream.
      {"redcream", "Red & Cream", "Rot & Creme", rgb(0xF1E9D2), rgb(0xE4D9BC), rgb(0xE8DDC2), rgb(0xD6C7A3),
       rgb(0x3A2A1E), rgb(0x8E2C2C), rgb(0x8A7A66), {rgb(0xB22222), rgb(0xC9A227), rgb(0x3A2A1E), rgb(0x7A1F1F)},
       rgb(0xF1E9D2), 6.0f, 0.04f, false},
      // 16-bit lavender with four coloured face buttons.
      {"super", "Super Lilac", "Super-Lila", rgb(0x2B2540), rgb(0x3D3359), rgb(0x3A3254), rgb(0x4E4470),
       rgb(0xF0EEF7), rgb(0xC9C2E0), rgb(0x8F86AD), {rgb(0xD2322D), rgb(0xF5C518), rgb(0x2E9E4B), rgb(0x3C5EC9)},
       rgb(0x1E1A2E), 14.0f, 0.08f, false},
      // Black 16-bit console with red and gold.
      {"mega", "Mega Black", "Mega-Schwarz", rgb(0x0B0B0B), rgb(0x1A1A1A), rgb(0x1E1E1E), rgb(0x2E2E2E),
       rgb(0xF2F2F2), rgb(0xC9C9C9), rgb(0x8A8A8A), {rgb(0xE4002B), rgb(0xFFB81C), rgb(0xB8B8B8), rgb(0x1E64C8)},
       rgb(0x0B0B0B), 4.0f, 0.10f, false},
      // Grey 32-bit disc console with its four button colours.
      {"disc", "Grey Disc", "Graue Disc", rgb(0x2E3138), rgb(0x3B3F48), rgb(0x444955), rgb(0x585E6D),
       rgb(0xF5F5F5), rgb(0xBFC6D4), rgb(0x8D94A3), {rgb(0x3EB489), rgb(0xE0443E), rgb(0x5B8DEF), rgb(0xE68FC2)},
       rgb(0x1E2026), 8.0f, 0.06f, false},
      // Navy with an orange swirl.
      {"swirl", "Swirl Orange", "Swirl-Orange", rgb(0x0E1A2B), rgb(0x14263D), rgb(0x1B2F4A), rgb(0x25406A),
       rgb(0xF7F9FC), rgb(0xF5B070), rgb(0x8CA0BD), {rgb(0xF57C20), rgb(0xFFB067), rgb(0xE85D04), rgb(0x4AA3DF)},
       rgb(0x0E1A2B), 16.0f, 0.06f, false},
      // Red on black, like a stereo headset display.
      {"redvision", "Red Vision", "Rote Brille", rgb(0x000000), rgb(0x0C0000), rgb(0x1A0000), rgb(0x360000),
       rgb(0xFF2A2A), rgb(0xCC1E1E), rgb(0x8A1414), {rgb(0xFF0000), rgb(0xB00000), rgb(0xFF5050), rgb(0x800000)},
       rgb(0x000000), 2.0f, 0.16f, false},
      // Arcade cabinet neon.
      {"neon", "Arcade Neon", "Arcade-Neon", rgb(0x07010F), rgb(0x12021F), rgb(0x1B0830), rgb(0x2C0F4D),
       rgb(0xFFFFFF), rgb(0x6EF3FF), rgb(0x9A7FC2), {rgb(0xFF2BD6), rgb(0x00E5FF), rgb(0xFFE600), rgb(0x7CFF4F)},
       rgb(0x07010F), 12.0f, 0.12f, false},
      // Synthwave sunset.
      {"outrun", "Outrun", "Outrun", rgb(0x1B0B3A), rgb(0x4A1450), rgb(0x2A1150), rgb(0x431A6E), rgb(0xFFF3E6),
       rgb(0xFFB86B), rgb(0xB08BD0), {rgb(0xFF3D7F), rgb(0xFF9E3D), rgb(0xFFD23F), rgb(0x3DD9FF)}, rgb(0x1B0B3A),
       12.0f, 0.10f, false},
      // Amber monochrome monitor.
      {"amber", "CRT Amber", "CRT-Bernstein", rgb(0x0D0700), rgb(0x150B00), rgb(0x1E1200), rgb(0x352200),
       rgb(0xFFB000), rgb(0xE09A00), rgb(0x8A5E00), {rgb(0xFFB000), rgb(0xCC8C00), rgb(0xFFCC4D), rgb(0x996900)},
       rgb(0x0D0700), 2.0f, 0.18f, false},
      // Green phosphor monitor.
      {"phosphor", "CRT Phosphor", "CRT-Phosphor", rgb(0x000A02), rgb(0x001405), rgb(0x00200A), rgb(0x003814),
       rgb(0x33FF66), rgb(0x22CC52), rgb(0x117A33), {rgb(0x33FF66), rgb(0x22CC52), rgb(0x99FFB3), rgb(0x117A33)},
       rgb(0x000A02), 2.0f, 0.18f, false},
      // Woodgrain console of the early days.
      {"wood", "Woodgrain", "Holzdekor", rgb(0x2A1A10), rgb(0x3A2416), rgb(0x4A2F1C), rgb(0x60402A), rgb(0xF3E6D3),
       rgb(0xE8B77C), rgb(0xA8896B), {rgb(0xD9542B), rgb(0xE8A33C), rgb(0xC08040), rgb(0xF3E6D3)}, rgb(0x2A1A10),
       8.0f, 0.06f, false},
  };
  return kThemes;
}

int brick_theme_index(const std::string& id) {
  const auto& all = brick_themes();
  for (int i = 0; i < static_cast<int>(all.size()); ++i) {
    if (id == all[i].id) return i;
  }
  return 0;
}

const BrickTheme& brick_theme(const std::string& id) { return brick_themes()[brick_theme_index(id)]; }

const char* brick_theme_name(const BrickTheme& t, bool german) { return german ? t.name_de : t.name_en; }

void draw_brick_background(Renderer& r, const BrickTheme& t, float w, float h) {
  constexpr int kBands = 24;
  for (int i = 0; i < kBands; ++i) {
    const float f = static_cast<float>(i) / (kBands - 1);
    const Color4 c{t.bg_top.r + (t.bg_bottom.r - t.bg_top.r) * f, t.bg_top.g + (t.bg_bottom.g - t.bg_top.g) * f,
                   t.bg_top.b + (t.bg_bottom.b - t.bg_top.b) * f, 1.0f};
    r.draw_rect(0.0f, h * i / kBands, w, h / kBands + 1.0f, c);
  }
  if (t.scanlines > 0.0f) {
    for (float y = 1.0f; y < h; y += 4.0f) r.draw_rect(0.0f, y, w, 1.0f, {0.0f, 0.0f, 0.0f, t.scanlines});
  }
}

}  // namespace portal
