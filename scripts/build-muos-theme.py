#!/usr/bin/env python3
"""Build PortalRetro.muxthm — an authentic PortalRetro theme for muOS (640x480).

Uses the exact 15 color palettes from src/ui/brick_theme.cpp, PortalSans fonts,
original PortalOS UI sounds, and generates wallpapers + preview.png with Pillow.
"""

from __future__ import annotations

import shutil
import zipfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT_FILE = ROOT / "dist" / "PortalRetro.muxthm"
FONT_REG = ROOT / "assets" / "fonts" / "PortalSans.ttf"
FONT_BOLD = ROOT / "assets" / "fonts" / "PortalSans-Bold.ttf"
FONT_PIXEL = ROOT / "assets" / "fonts" / "PixelifySans.ttf"
SOUNDS = ROOT / "assets" / "sounds"

# Exact palettes from src/ui/brick_theme.cpp
# (id, name, bg_top, bg_bot, card, card_hi, text, sub, dim, accents[4], on_accent, radius, scanlines, pixel)
THEMES = [
    ("portal", "Portal", "0A0D14", "121826", "192030", "263148", "F4F8FF", "9EC8F0", "7A89A1",
     ["E63946", "F4A261", "2A9D8F", "4895EF"], "0A0D14", 12, 0.10, False),
    ("pixel", "Pixel 16", "1A1C2C", "29366F", "333C57", "566C86", "F4F4F4", "94B0C2", "8398B0",
     ["B13E53", "EF7D57", "38B764", "41A6F6"], "1A1C2C", 0, 0.12, True),
    ("lcd", "Green LCD", "9BBC0F", "8BAC0F", "8BAC0F", "6F8F0B", "0F380F", "306230", "306230",
     ["0F380F", "306230", "0F380F", "306230"], "9BBC0F", 4, 0.06, False),
    ("pocket", "Pocket Grey", "CBCBC3", "B2B2AA", "BDBDB5", "A4A49C", "202020", "3E3E3E", "5E5E5E",
     ["8B1E3F", "3A3A8C", "202020", "6E6E6E"], "F0F0E8", 10, 0.04, False),
    ("redcream", "Red and Cream", "F1E9D2", "E4D9BC", "E8DDC2", "D6C7A3", "3A2A1E", "8E2C2C", "8A7A66",
     ["B22222", "C9A227", "3A2A1E", "7A1F1F"], "F1E9D2", 6, 0.04, False),
    ("super", "Super Lilac", "2B2540", "3D3359", "3A3254", "4E4470", "F0EEF7", "C9C2E0", "8F86AD",
     ["D2322D", "F5C518", "2E9E4B", "3C5EC9"], "1E1A2E", 14, 0.08, False),
    ("mega", "Mega Black", "0B0B0B", "1A1A1A", "1E1E1E", "2E2E2E", "F2F2F2", "C9C9C9", "8A8A8A",
     ["E4002B", "FFB81C", "B8B8B8", "1E64C8"], "0B0B0B", 4, 0.10, False),
    ("disc", "Grey Disc", "2E3138", "3B3F48", "444955", "585E6D", "F5F5F5", "BFC6D4", "8D94A3",
     ["3EB489", "E0443E", "5B8DEF", "E68FC2"], "1E2026", 8, 0.06, False),
    ("swirl", "Swirl Orange", "0E1A2B", "14263D", "1B2F4A", "25406A", "F7F9FC", "F5B070", "8CA0BD",
     ["F57C20", "FFB067", "E85D04", "4AA3DF"], "0E1A2B", 16, 0.06, False),
    ("redvision", "Red Vision", "000000", "0C0000", "1A0000", "360000", "FF2A2A", "CC1E1E", "8A1414",
     ["FF0000", "B00000", "FF5050", "800000"], "000000", 2, 0.16, False),
    ("neon", "Arcade Neon", "07010F", "12021F", "1B0830", "2C0F4D", "FFFFFF", "6EF3FF", "9A7FC2",
     ["FF2BD6", "00E5FF", "FFE600", "7CFF4F"], "07010F", 12, 0.12, False),
    ("outrun", "Outrun", "1B0B3A", "4A1450", "2A1150", "431A6E", "FFF3E6", "FFB86B", "B08BD0",
     ["FF3D7F", "FF9E3D", "FFD23F", "3DD9FF"], "1B0B3A", 12, 0.10, False),
    ("amber", "CRT Amber", "0D0700", "150B00", "1E1200", "352200", "FFB000", "E09A00", "8A5E00",
     ["FFB000", "CC8C00", "FFCC4D", "996900"], "0D0700", 2, 0.18, False),
    ("phosphor", "CRT Phosphor", "000A02", "001405", "00200A", "003814", "33FF66", "22CC52", "117A33",
     ["33FF66", "22CC52", "99FFB3", "117A33"], "000A02", 2, 0.18, False),
    ("wood", "Woodgrain", "2A1A10", "3A2416", "4A2F1C", "60402A", "F3E6D3", "E8B77C", "A8896B",
     ["D9542B", "E8A33C", "C08040", "F3E6D3"], "2A1A10", 8, 0.06, False),
]


def hex_rgb(h: str) -> tuple[int, int, int]:
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16))


def make_wallpaper(theme, size: tuple[int, int] = (640, 480)) -> Image.Image:
    _, _, bg_top, bg_bot, card, _, _, _, _, accents, _, _, scanlines, _ = theme
    w, h = size
    c0 = hex_rgb(bg_top)
    c1 = hex_rgb(bg_bot)
    img = Image.new("RGBA", (w, h), (*c0, 255))
    draw = ImageDraw.Draw(img, "RGBA")

    bands = 24
    for i in range(bands):
        f = i / (bands - 1)
        col = (
            int(c0[0] + (c1[0] - c0[0]) * f),
            int(c0[1] + (c1[1] - c0[1]) * f),
            int(c0[2] + (c1[2] - c0[2]) * f),
            255,
        )
        y0 = int(h * i / bands)
        y1 = int(h * (i + 1) / bands) + 1
        draw.rectangle([0, y0, w, y1], fill=col)

    # Subtle CRT scanlines matching PortalRetro draw_brick_background()
    if scanlines > 0:
        sa = int(scanlines * 255)
        for y in range(1, h, 4):
            draw.line([(0, y), (w, y)], fill=(0, 0, 0, sa))

    # Signature 4-color PortalRetro header stripe
    bar_y = 44
    seg_w = w // 4
    for idx, acc in enumerate(accents):
        x0 = idx * seg_w
        x1 = w if idx == 3 else (idx + 1) * seg_w
        draw.rectangle([x0, bar_y, x1, bar_y + 3], fill=(*hex_rgb(acc), 240))

    # Subtle bottom divider above footer
    draw.line([(0, h - 42), (w, h - 42)], fill=(*hex_rgb(accents[3]), 90))
    return img.convert("RGB")


def make_preview(theme, size: tuple[int, int] = (640, 480)) -> Image.Image:
    _, name, _, _, card, card_hi, text, sub, dim, accents, on_acc, radius, _, is_pixel = theme
    base = make_wallpaper(theme, size).convert("RGBA")
    draw = ImageDraw.Draw(base, "RGBA")
    w, h = size
    font_path = FONT_PIXEL if is_pixel else FONT_BOLD
    f_title = ImageFont.truetype(str(font_path), 20)
    f_item = ImageFont.truetype(str(FONT_PIXEL if is_pixel else FONT_REG), 18)
    f_small = ImageFont.truetype(str(FONT_REG), 13)

    # Header
    draw.text((22, 12), "PORTALRETRO", font=f_title, fill=(*hex_rgb(text), 255))
    draw.text((w - 22, 15), "12:34", font=f_small, fill=(*hex_rgb(sub), 235), anchor="ra")

    # Menu cards
    items = ["Explore Content", "Favourites", "History", "Applications", "Configuration"]
    y0 = 76
    row_h = 56
    for i, label in enumerate(items):
        y = y0 + i * (row_h + 10)
        sel = i == 0
        bg_hex = card_hi if sel else card
        draw.rounded_rectangle([28, y, w - 28, y + row_h], radius=min(radius, 10),
                               fill=(*hex_rgb(bg_hex), 235 if sel else 185))
        if sel:
            draw.rounded_rectangle([28, y, w - 28, y + row_h], radius=min(radius, 10),
                                   outline=(*hex_rgb(accents[3]), 255), width=2)
            draw.rectangle([28, y + 8, 34, y + row_h - 8], fill=(*hex_rgb(accents[0]), 255))
        draw.text((50, y + 17), label, font=f_item,
                  fill=(*hex_rgb(text if sel else sub), 255))

    # Footer hints
    draw.text((24, h - 29), "A  Select     B  Back", font=f_small, fill=(*hex_rgb(sub), 230))
    draw.text((w - 24, h - 29), name, font=f_small, fill=(*hex_rgb(dim), 230), anchor="ra")
    return base.convert("RGB")


def scheme_ini(theme) -> str:
    _, _, bg_top, bg_bot, card, card_hi, text, sub, dim, accents, on_acc, radius, _, _ = theme
    a0, a1, a2, a3 = accents
    return f"""[background]
BACKGROUND={bg_top}
BACKGROUND_ALPHA=255

[font]
FONT_HEADER_PAD_TOP=0
FONT_HEADER_PAD_BOTTOM=0
FONT_HEADER_ICON_PAD_SIDE=4
FONT_FOOTER_PAD_TOP=0
FONT_FOOTER_PAD_BOTTOM=0
FONT_FOOTER_ICON_PAD_SIDE=4
FONT_MESSAGE_PAD_TOP=0
FONT_MESSAGE_PAD_BOTTOM=0
FONT_MESSAGE_ICON_PAD_SIDE=4
FONT_LIST_PAD_TOP=0
FONT_LIST_PAD_BOTTOM=0
FONT_LIST_ICON_PAD_SIDE=4
FONT_LIST_PAD_LEFT=24
FONT_LIST_PAD_RIGHT=24
FONT_LIST_GLYPH_PAD_LEFT=12
FONT_LIST_GLYPH_ALPHA=220
FONT_LIST_GLYPH_RECOLOUR={sub}
FONT_LIST_GLYPH_RECOLOUR_ALPHA=220

[status]
PADDING_RIGHT=10

[battery]
BATTERY_NORMAL={sub}
BATTERY_ACTIVE=48D597
BATTERY_LOW={a0}
BATTERY_NORMAL_ALPHA=255
BATTERY_ACTIVE_ALPHA=255
BATTERY_LOW_ALPHA=255

[network]
NETWORK_NORMAL={dim}
NETWORK_ACTIVE={a3}
NETWORK_NORMAL_ALPHA=200
NETWORK_ACTIVE_ALPHA=255

[bluetooth]
BLUETOOTH_NORMAL={dim}
BLUETOOTH_ACTIVE={a2}
BLUETOOTH_NORMAL_ALPHA=200
BLUETOOTH_ACTIVE_ALPHA=255

[date]
DATETIME_TEXT={sub}
DATETIME_ALPHA=255
PADDING_LEFT=10

[footer]
FOOTER_BACKGROUND={bg_bot}
FOOTER_BACKGROUND_ALPHA=220
FOOTER_TEXT={dim}
FOOTER_TEXT_ALPHA=255
FOOTER_HEIGHT=42

[header]
HEADER_BACKGROUND={bg_top}
HEADER_BACKGROUND_ALPHA=230
HEADER_TEXT={text}
HEADER_TEXT_ALPHA=255
HEADER_HEIGHT=44

[help]
HELP_BACKGROUND={card}
HELP_BACKGROUND_ALPHA=250
HELP_BORDER={a3}
HELP_BORDER_ALPHA=255
HELP_CONTENT={text}
HELP_TITLE={text}
HELP_RADIUS={radius}

[navigation]
ALIGNMENT=0
NAV_LR_GLYPH={sub}
NAV_LR_GLYPH_ALPHA=255
NAV_LR_TEXT={sub}
NAV_LR_TEXT_ALPHA=255
NAV_UD_GLYPH={sub}
NAV_UD_GLYPH_ALPHA=255
NAV_UD_TEXT={sub}
NAV_UD_TEXT_ALPHA=255
NAV_A_GLYPH={a2}
NAV_A_GLYPH_ALPHA=255
NAV_A_TEXT={text}
NAV_A_TEXT_ALPHA=255
NAV_B_GLYPH={a0}
NAV_B_GLYPH_ALPHA=255
NAV_B_TEXT={text}
NAV_B_TEXT_ALPHA=255
NAV_C_GLYPH={a1}
NAV_C_GLYPH_ALPHA=255
NAV_C_TEXT={text}
NAV_C_TEXT_ALPHA=255
NAV_X_GLYPH={a3}
NAV_X_GLYPH_ALPHA=255
NAV_X_TEXT={text}
NAV_X_TEXT_ALPHA=255
NAV_Y_GLYPH={a1}
NAV_Y_GLYPH_ALPHA=255
NAV_Y_TEXT={text}
NAV_Y_TEXT_ALPHA=255
NAV_Z_GLYPH={sub}
NAV_Z_GLYPH_ALPHA=255
NAV_Z_TEXT={text}
NAV_Z_TEXT_ALPHA=255
NAV_MENU_GLYPH={sub}
NAV_MENU_GLYPH_ALPHA=255
NAV_MENU_TEXT={sub}
NAV_MENU_TEXT_ALPHA=255

[list]
LIST_DEFAULT_BACKGROUND={card}
LIST_DEFAULT_BACKGROUND_ALPHA=140
LIST_DEFAULT_GRADIENT_START=0
LIST_DEFAULT_GRADIENT_STOP=200
LIST_DEFAULT_INDICATOR={card}
LIST_DEFAULT_INDICATOR_ALPHA=0
LIST_DEFAULT_TEXT={sub}
LIST_DEFAULT_TEXT_ALPHA=255
LIST_DISABLED_TEXT={dim}
LIST_DISABLED_TEXT_ALPHA=160
LIST_FOCUS_BACKGROUND={card_hi}
LIST_FOCUS_BACKGROUND_ALPHA=245
LIST_FOCUS_GRADIENT_START=0
LIST_FOCUS_GRADIENT_STOP=200
LIST_FOCUS_INDICATOR={a0}
LIST_FOCUS_INDICATOR_ALPHA=255
LIST_FOCUS_TEXT={text}
LIST_FOCUS_TEXT_ALPHA=255

[image_list]
IMAGE_LIST_RADIUS={radius}
IMAGE_LIST_RECOLOUR={a3}
IMAGE_LIST_RECOLOUR_ALPHA=0
IMAGE_PREVIEW_RADIUS={radius}
IMAGE_PREVIEW_RECOLOUR={a3}
IMAGE_PREVIEW_RECOLOUR_ALPHA=0

[charging]
CHARGER_BACKGROUND={bg_top}
CHARGER_BACKGROUND_ALPHA=245
CHARGER_TEXT={text}
CHARGER_TEXT_ALPHA=255
CHARGER_Y_POS=165

[verbose]
VERBOSE_BOOT_BACKGROUND={bg_top}
VERBOSE_BOOT_BACKGROUND_ALPHA=255
VERBOSE_BOOT_TEXT={sub}
VERBOSE_BOOT_TEXT_ALPHA=255
VERBOSE_BOOT_Y_POS=165

[keyboard]
OSK_BACKGROUND={card}
OSK_BACKGROUND_ALPHA=250
OSK_BORDER={a3}
OSK_BORDER_ALPHA=255
OSK_RADIUS={radius}
OSK_TEXT={text}
OSK_TEXT_ALPHA=255
OSK_TEXT_FOCUS={on_acc}
OSK_TEXT_FOCUS_ALPHA=255
OSK_ITEM_BACKGROUND={bg_bot}
OSK_ITEM_BACKGROUND_ALPHA=255
OSK_ITEM_BACKGROUND_FOCUS={a3}
OSK_ITEM_BACKGROUND_FOCUS_ALPHA=255
OSK_ITEM_BORDER={dim}
OSK_ITEM_BORDER_ALPHA=140
OSK_ITEM_BORDER_FOCUS={a3}
OSK_ITEM_BORDER_FOCUS_ALPHA=255
OSK_ITEM_RADIUS=6

[notification]
MSG_BACKGROUND={card_hi}
MSG_BACKGROUND_ALPHA=250
MSG_BORDER={a3}
MSG_BORDER_ALPHA=255
MSG_RADIUS={radius}
MSG_TEXT={text}
MSG_TEXT_ALPHA=255

[bar]
BAR_BACKGROUND={card}
BAR_BACKGROUND_ALPHA=250
BAR_BORDER={a3}
BAR_BORDER_ALPHA=255
BAR_RADIUS={radius}
BAR_PROGRESS_BACKGROUND={bg_top}
BAR_PROGRESS_BACKGROUND_ALPHA=255
BAR_PROGRESS_ACTIVE_BACKGROUND={a2}
BAR_PROGRESS_ACTIVE_BACKGROUND_ALPHA=255
BAR_PROGRESS_RADIUS={radius}
BAR_ICON={text}
BAR_ICON_ALPHA=255

[roll]
ROLL_TEXT={sub}
ROLL_TEXT_ALPHA=255
ROLL_BACKGROUND={card}
ROLL_BACKGROUND_ALPHA=240
ROLL_RADIUS={radius}
ROLL_SELECT_TEXT={text}
ROLL_SELECT_TEXT_ALPHA=255
ROLL_SELECT_BACKGROUND={card_hi}
ROLL_SELECT_BACKGROUND_ALPHA=255
ROLL_SELECT_RADIUS={radius}
ROLL_BORDER_COLOUR={a3}
ROLL_BORDER_ALPHA=255
ROLL_BORDER_RADIUS={radius}

[counter]
COUNTER_ENABLED=1
COUNTER_ALIGNMENT=2
COUNTER_PADDING_AROUND=10
COUNTER_PADDING_SIDE=14
COUNTER_PADDING_TOP=56
COUNTER_BORDER_COLOUR={a3}
COUNTER_BORDER_ALPHA=180
COUNTER_BORDER_WIDTH=1
COUNTER_RADIUS={radius}
COUNTER_BACKGROUND={card}
COUNTER_BACKGROUND_ALPHA=200
COUNTER_TEXT={sub}
COUNTER_TEXT_ALPHA=255
COUNTER_TEXT_FADE_TIME=24

[misc]
CONTENT_PADDING_LEFT=0
CONTENT_PADDING_TOP=6
CONTENT_HEIGHT=388
CONTENT_WIDTH=640
ITEM_HEIGHT=48
NAVIGATION_TYPE=0
STATIC_ALIGNMENT=0
IMAGE_OVERLAY=0
ANIMATED_BACKGROUND=0
"""


def main() -> None:
    stage = ROOT / "build" / "muos-theme-stage"
    if stage.exists():
        shutil.rmtree(stage)

    (stage / "scheme").mkdir(parents=True)
    (stage / "font").mkdir(parents=True)
    (stage / "sound").mkdir(parents=True)
    (stage / "alternate").mkdir(parents=True)
    (stage / "640x480" / "scheme").mkdir(parents=True)
    (stage / "640x480" / "image" / "wall").mkdir(parents=True)

    # Metadata
    (stage / "name.txt").write_text("PortalRetro\n", encoding="utf-8")
    (stage / "version.txt").write_text("1.0.0\n", encoding="utf-8")
    (stage / "credits.txt").write_text(
        "PortalRetro Theme for muOS\nCreated for PortalOS (https://github.com/hagvalfar/PortalOS)\nFonts: PortalSans (OFL), PixelifySans (OFL)\n",
        encoding="utf-8",
    )

    # Fonts & UI sounds
    shutil.copy2(FONT_REG, stage / "font" / "default.ttf")
    for dst_name, src_name in [
        ("navigate.wav", "scroll.wav"),
        ("confirm.wav", "select.wav"),
        ("back.wav", "back.wav"),
        ("startup.wav", "retro_launch.wav"),
    ]:
        src = SOUNDS / src_name
        if src.exists():
            shutil.copy2(src, stage / "sound" / dst_name)

    # Primary PortalRetro theme ("portal")
    primary = THEMES[0]
    (stage / "scheme" / "global.ini").write_text(scheme_ini(primary), encoding="utf-8")
    (stage / "640x480" / "scheme" / "default.ini").write_text(scheme_ini(primary), encoding="utf-8")
    make_wallpaper(primary).save(stage / "640x480" / "image" / "wall" / "default.png")
    make_preview(primary).save(stage / "640x480" / "preview.png")

    # All 14 additional PortalRetro palettes as selectable muOS alternates
    for th in THEMES[1:]:
        alt_name = th[1]
        (stage / "alternate" / f"{alt_name}.ini").write_text(scheme_ini(th), encoding="utf-8")

    # Package as .muxthm (standard zip with root entries, no wrapper folder)
    OUT_FILE.parent.mkdir(parents=True, exist_ok=True)
    if OUT_FILE.exists():
        OUT_FILE.unlink()

    with zipfile.ZipFile(OUT_FILE, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for path in sorted(stage.rglob("*")):
            if path.is_file():
                zf.write(path, path.relative_to(stage).as_posix())

    print(f"[PortalOS] Built muOS theme: {OUT_FILE} ({OUT_FILE.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
