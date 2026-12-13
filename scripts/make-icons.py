#!/usr/bin/env python3
"""Generate smooth, anti-aliased 128x128 PSP-style XMB category & submenu icons."""

import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

S = 512  # 4x supersampling -> 128x128
OUT_SIZE = 128
W = (255, 255, 255, 255)
W_SOFT = (255, 255, 255, 195)
TRANSPARENT = (0, 0, 0, 0)


def finish_icon(img: Image.Image, out_path: Path) -> None:
    glow = img.filter(ImageFilter.GaussianBlur(radius=10))
    alpha = glow.getchannel("A").point(lambda a: int(a * 0.45))
    glow.putalpha(alpha)
    combined = Image.alpha_composite(glow, img)
    resized = combined.resize((OUT_SIZE, OUT_SIZE), Image.Resampling.LANCZOS)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    resized.save(out_path, "PNG")


def make_gear(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    cx, cy = S // 2, S // 2
    teeth = 8
    outer_r = 178
    inner_r = 132
    pts = []
    for i in range(teeth * 4):
        ang = (i * 2.0 * math.pi) / (teeth * 4)
        r = outer_r if (i % 4 in (0, 1)) else inner_r
        pts.append((cx + math.cos(ang) * r, cy + math.sin(ang) * r))
    d.polygon(pts, fill=W)
    d.ellipse([cx - 64, cy - 64, cx + 64, cy + 64], fill=TRANSPARENT)
    d.ellipse([cx - 88, cy - 88, cx + 88, cy + 88], outline=W_SOFT, width=10)
    finish_icon(img, out_path)


def make_store_bag(out_path: Path) -> None:
    """Minimalist shopping bag silhouette without outer box/border."""
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    # Tapered shopping bag body
    bag = [(146, 176), (366, 176), (392, 404), (120, 404)]
    d.polygon(bag, fill=W)
    # Soft rounded bottom corners feel via small circles or thick outline
    d.rounded_rectangle([126, 360, 386, 412], radius=24, fill=W)
    # Handle arc above bag
    d.arc([192, 92, 320, 224], start=180, end=360, fill=W, width=26)
    # Subtle cut-out smile/handle accent inside bag (like modern store bag)
    d.arc([204, 214, 308, 296], start=0, end=180, fill=TRANSPARENT, width=20)
    finish_icon(img, out_path)


def make_sub_cfw(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    for y, kx in [(166, 200), (256, 320), (346, 230)]:
        d.rounded_rectangle([110, y - 10, 402, y + 10], radius=10, fill=W_SOFT)
        d.ellipse([kx - 28, y - 28, kx + 28, y + 28], fill=W)
    finish_icon(img, out_path)


def make_sub_clock(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    d.ellipse([108, 108, 404, 404], outline=W, width=26)
    d.line([256, 256, 256, 162], fill=W, width=24)
    d.line([256, 256, 336, 296], fill=W, width=22)
    d.ellipse([238, 238, 274, 274], fill=W)
    finish_icon(img, out_path)


def make_sub_refresh(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    d.arc([120, 120, 392, 392], start=35, end=315, fill=W, width=28)
    d.polygon([(354, 128), (412, 186), (324, 198)], fill=W)
    finish_icon(img, out_path)


def make_sub_info(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    d.ellipse([112, 112, 400, 400], outline=W, width=26)
    d.ellipse([236, 166, 276, 206], fill=W)
    d.rounded_rectangle([238, 232, 274, 348], radius=14, fill=W)
    finish_icon(img, out_path)


def make_sub_music_note(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    d.polygon([(194, 142), (372, 112), (372, 156), (194, 186)], fill=W)
    d.rounded_rectangle([190, 142, 222, 342], radius=12, fill=W)
    d.rounded_rectangle([340, 114, 372, 312], radius=12, fill=W)
    d.ellipse([126, 302, 226, 384], fill=W)
    d.ellipse([276, 272, 376, 354], fill=W)
    finish_icon(img, out_path)


def make_sub_video(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([104, 144, 408, 368], radius=36, outline=W, width=24)
    d.polygon([(224, 204), (224, 308), (316, 256)], fill=W)
    finish_icon(img, out_path)


def make_sub_app(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    for x in (136, 272):
        for y in (136, 272):
            d.rounded_rectangle([x, y, x + 104, y + 104], radius=24, fill=W)
    finish_icon(img, out_path)


def make_sub_theme_store(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    # Artist palette / theme icon
    d.ellipse([108, 126, 404, 386], outline=W, width=26)
    for px, py in [(190, 220), (256, 182), (324, 220), (210, 298)]:
        d.ellipse([px - 22, py - 22, px + 22, py + 22], fill=W)
    d.ellipse([292, 286, 352, 342], fill=TRANSPARENT, outline=W, width=16)
    finish_icon(img, out_path)


def make_sub_app_store(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    # Download box / package
    d.rounded_rectangle([126, 232, 386, 388], radius=32, outline=W, width=24)
    d.rounded_rectangle([240, 114, 272, 260], radius=12, fill=W)
    d.polygon([(194, 232), (318, 232), (256, 302)], fill=W)
    finish_icon(img, out_path)


def make_status_wifi(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    cx, cy = S // 2, 376
    for r in (250, 175, 100):
        d.arc([cx - r, cy - r, cx + r, cy + r], start=225, end=315, fill=W, width=32)
    d.ellipse([cx - 28, cy - 28, cx + 28, cy + 28], fill=W)
    finish_icon(img, out_path)


def make_status_bt(out_path: Path) -> None:
    img = Image.new("RGBA", (S, S), TRANSPARENT)
    d = ImageDraw.Draw(img)
    cx = S // 2
    pts = [
        (cx - 84, 174),
        (cx + 88, 332),
        (cx, 412),
        (cx, 100),
        (cx + 88, 180),
        (cx - 84, 338),
    ]
    d.line(pts, fill=W, width=30, joint="curve")
    finish_icon(img, out_path)


if __name__ == "__main__":
    root = Path(__file__).resolve().parent.parent / "assets" / "icons"
    make_gear(root / "cat_settings.png")
    make_store_bag(root / "cat_store.png")
    make_sub_cfw(root / "sub_cfw.png")
    make_sub_clock(root / "sub_clock.png")
    make_sub_refresh(root / "sub_refresh.png")
    make_sub_info(root / "sub_info.png")
    make_sub_music_note(root / "sub_music_note.png")
    make_sub_video(root / "sub_video.png")
    make_sub_app(root / "sub_app.png")
    make_sub_theme_store(root / "sub_theme_store.png")
    make_sub_app_store(root / "sub_app_store.png")
    make_status_wifi(root / "status_wifi.png")
    make_status_bt(root / "status_bt.png")
    print(f"Updated gear, store bag, status wifi/bt, and 9 submenu icons in {root}")
