#!/usr/bin/env python3
"""Generates the PortalOS logo set.

The logo is a stylised landscape handheld (TG5050 proportions: wide body,
centred 16:9 screen, d-pad and stick on the left, ABXY and stick on the right)
above the "PortalOS" wordmark.

Outputs:
  assets-src/logo/emblem.svg             the handheld alone (vector source)
  assets-src/logo/bootscreens/<id>.html  1280x720 bootscreen sources
  assets/boot/emblem.png                 white emblem for the XMB (transparent)
  assets/icons/app_portalos.png          launcher icon for the stock Apps menu
  assets/boot/bootscreens/<id>.png       rendered bootscreens + <id>_thumb.png
  assets/boot/bootlogo.bmp               bootloader logo (1280x720, 24-bit BMP like the stock one)
  docs/img/logo-dark.png, logo-light.png wordmark lockups for README / site
  docs/img/emblem.svg                    favicon / web emblem

Needs ImageMagick 7 (`magick`) and Firefox: everything is rendered as a
headless Firefox screenshot (SVG filters, PortalSans). Transparent files are
drawn white on black and the brightness becomes the alpha channel.
`--bootscreens` also re-renders the 1280x720 bootscreens.
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FONT_BOLD = ROOT / "assets/fonts/PortalSans-Bold.ttf"
FONT_REG = ROOT / "assets/fonts/PortalSans.ttf"
SUBTITLE = "TRIMUI SMART PRO S  •  PORTABLE SYSTEM"


def console(stroke: str, fill: str = "none", sw: float = 6, screen_fill: str = "none",
            detail: str | None = None, extra: str = "") -> str:
    """The handheld in a 1000 x 420 box."""
    d = detail or stroke
    body = ("M120,20 H880 Q990,20 995,130 L1000,300 Q1002,410 890,410 "
            "Q820,410 780,370 H220 Q180,410 110,410 Q-2,410 0,300 L5,130 Q10,20 120,20 Z")
    abxy = "".join(
        f'<circle cx="{875 + dx}" cy="{150 + dy}" r="19" fill="none" stroke="{d}" stroke-width="{sw * 0.7:g}"/>'
        for dx, dy in ((0, -40), (40, 0), (0, 40), (-40, 0)))
    return f'''
  <path d="{body}" fill="{fill}" stroke="{stroke}" stroke-width="{sw:g}" {extra}/>
  <path d="M150,20 Q160,6 260,6 H330 Q350,6 352,20" fill="none" stroke="{d}" stroke-width="{sw * 0.7:g}"/>
  <path d="M648,20 Q650,6 670,6 H740 Q840,6 850,20" fill="none" stroke="{d}" stroke-width="{sw * 0.7:g}"/>
  <rect x="245" y="62" width="510" height="287" rx="14" fill="{screen_fill}" stroke="{d}" stroke-width="{sw * 0.8:g}"/>
  <path d="M110,112 h30 v30 h30 v30 h-30 v30 h-30 v-30 h-30 v-30 h30 z" fill="none" stroke="{d}" stroke-width="{sw * 0.7:g}" stroke-linejoin="round"/>
  <circle cx="125" cy="295" r="46" fill="none" stroke="{d}" stroke-width="{sw * 0.7:g}"/>
  <circle cx="125" cy="295" r="26" fill="none" stroke="{d}" stroke-width="{sw * 0.5:g}"/>
  {abxy}
  <circle cx="875" cy="295" r="46" fill="none" stroke="{d}" stroke-width="{sw * 0.7:g}"/>
  <circle cx="875" cy="295" r="26" fill="none" stroke="{d}" stroke-width="{sw * 0.5:g}"/>
  <rect x="440" y="372" width="40" height="10" rx="5" fill="{d}"/>
  <rect x="520" y="372" width="40" height="10" rx="5" fill="{d}"/>'''


def emblem_svg(color: str, sw: float = 16) -> str:
    pad = sw
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{-pad:g} {-pad:g} {1000 + 2 * pad:g} {420 + 2 * pad:g}" '
            f'width="{1000 + 2 * pad:g}" height="{420 + 2 * pad:g}">{console(color, sw=sw)}</svg>\n')


DEFS = '''<defs>
  <linearGradient id="sheen" x1="0" x2="1"><stop offset="0" stop-color="#58B4FF" stop-opacity="0"/>
    <stop offset=".5" stop-color="#fff" stop-opacity=".9"/><stop offset="1" stop-color="#58B4FF" stop-opacity="0"/></linearGradient>
  <linearGradient id="body" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#1d2533"/><stop offset="1" stop-color="#07090d"/></linearGradient>
  <linearGradient id="scr" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#0b2a55"/><stop offset="1" stop-color="#02060d"/></linearGradient>
  <linearGradient id="rim" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#58B4FF" stop-opacity=".15"/>
    <stop offset=".5" stop-color="#9fd3ff" stop-opacity=".8"/><stop offset="1" stop-color="#58B4FF" stop-opacity=".15"/></linearGradient>
  <radialGradient id="halo" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#3898FF" stop-opacity=".35"/><stop offset="1" stop-color="#3898FF" stop-opacity="0"/></radialGradient>
  <filter id="glow" x="-20%" y="-20%" width="140%" height="140%"><feGaussianBlur stdDeviation="6" result="b"/>
    <feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>
</defs>'''


def page(body: str, sub_y: int, font_dir: Path) -> str:
    return f'''<!DOCTYPE html><html><head><meta charset="utf-8"><style>
@font-face {{ font-family: PB; src: url("{font_dir}/PortalSans-Bold.ttf"); }}
@font-face {{ font-family: PR; src: url("{font_dir}/PortalSans.ttf"); }}
html,body {{ margin:0; width:1280px; height:720px; overflow:hidden; background:#000; }}
svg {{ display:block; }} text {{ font-family: PB; }} .sub {{ font-family: PR; letter-spacing: 6px; }}
</style></head><body>
<svg width="1280" height="720" viewBox="0 0 1280 720" xmlns="http://www.w3.org/2000/svg">{DEFS}
{body}
<text class="sub" x="640" y="{sub_y}" font-size="17" fill="#9EC8F0" text-anchor="middle">{SUBTITLE}</text>
</svg></body></html>
'''


# id -> (body, subtitle y). "emblem" is the default bootscreen.
BOOTSCREENS = {
    "emblem": (f'''
<g transform="translate(500,190) scale(.28)" filter="url(#glow)">{console("#fff", sw=16)}</g>
<rect x="340" y="378" width="600" height="2" fill="url(#sheen)" opacity=".8"/>
<text x="640" y="460" font-size="78" fill="#fff" text-anchor="middle">PortalOS</text>''', 505),
    "silhouette": (f'''
<g transform="translate(140,148)" opacity=".26">{console("#cfe6ff", sw=5)}</g>
<rect x="0" y="358" width="1280" height="2" fill="url(#sheen)" opacity=".7"/>
<text x="640" y="372" font-size="82" fill="#fff" text-anchor="middle" filter="url(#glow)">PortalOS</text>''', 420),
    "glass": (f'''
<ellipse cx="640" cy="360" rx="620" ry="300" fill="url(#halo)"/>
<g transform="translate(140,150)">{console("url(#rim)", fill="url(#body)", sw=4, screen_fill="url(#scr)", detail="#4a6c93")}</g>
<path d="M385,330 C520,280 640,380 895,300" fill="none" stroke="#9fd3ff" stroke-opacity=".35" stroke-width="3"/>
<path d="M385,345 C530,300 650,395 895,318" fill="none" stroke="#9fd3ff" stroke-opacity=".18" stroke-width="2"/>
<text x="640" y="370" font-size="64" fill="#fff" text-anchor="middle" filter="url(#glow)">PortalOS</text>''', 610),
    "wave": (f'''
<path d="M0,470 C260,380 470,560 760,450 S1140,380 1280,430" fill="none" stroke="#58B4FF" stroke-opacity=".55" stroke-width="3"/>
<path d="M0,490 C280,410 480,585 770,475 S1150,410 1280,455" fill="none" stroke="#58B4FF" stroke-opacity=".25" stroke-width="2"/>
<path d="M0,450 C240,360 470,530 750,430 S1130,360 1280,405" fill="none" stroke="#fff" stroke-opacity=".18" stroke-width="1.5"/>
<g transform="translate(390,130) scale(.5)" filter="url(#glow)">{console("#58B4FF", sw=8, detail="#9fd3ff")}</g>
<text x="640" y="490" font-size="74" fill="#fff" text-anchor="middle">PortalOS</text>''', 535),
    "classic": ('''
<rect x="0" y="358" width="1280" height="2" fill="#1E4A7A" opacity=".55"/>
<rect x="240" y="358" width="800" height="2" fill="#58B4FF" opacity=".65"/>
<rect x="460" y="358" width="360" height="2" fill="#fff" opacity=".85"/>
<text x="640" y="362" font-size="78" fill="#fff" text-anchor="middle">PortalOS</text>''', 412),
}


def run(*cmd: str) -> None:
    subprocess.run(cmd, check=True)


class Renderer:
    """Headless Firefox screenshots. The snap build cannot read /tmp, so the
    work directory lives under ~/snap/firefox/common when that exists."""

    def __init__(self) -> None:
        self.firefox = shutil.which("firefox")
        base = Path.home() / "snap/firefox/common"
        self.work = Path(tempfile.mkdtemp(prefix="portalos-logo-", dir=base if base.is_dir() else None))
        (self.work / "prof").mkdir()
        shutil.copy(FONT_BOLD, self.work / "PortalSans-Bold.ttf")
        shutil.copy(FONT_REG, self.work / "PortalSans.ttf")

    def shot(self, name: str, html: str, w: int, h: int) -> Path:
        src = self.work / f"{name}.html"
        src.write_text(html)
        png = self.work / f"{name}.png"
        subprocess.run([self.firefox, "--headless", "--no-remote", "--profile", str(self.work / "prof"),
                        f"--window-size={w},{h}", "--screenshot", str(png), src.as_uri()],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
        return png

    def close(self) -> None:
        shutil.rmtree(self.work, ignore_errors=True)


def mono_page(svg_body: str, w: int, h: int) -> str:
    """White artwork on black; turned into colour + alpha by to_alpha()."""
    return f'''<!DOCTYPE html><html><head><meta charset="utf-8"><style>
@font-face {{ font-family: PB; src: url("PortalSans-Bold.ttf"); }}
html,body {{ margin:0; width:{w}px; height:{h}px; overflow:hidden; background:#000; }}
svg {{ display:block; }} text {{ font-family: PB; }}
</style></head><body><svg width="{w}" height="{h}" xmlns="http://www.w3.org/2000/svg">{svg_body}</svg></body></html>
'''


def to_alpha(png: Path, color: str, out: Path, extra: tuple[str, ...] = ()) -> None:
    run("magick", str(png), "-colorspace", "gray", "-alpha", "copy", "-fill", color, "-colorize", "100",
        *extra, "-depth", "8", str(out))


def render_emblems(r: Renderer) -> None:
    src = ROOT / "assets-src/logo"
    src.mkdir(parents=True, exist_ok=True)
    (src / "emblem.svg").write_text(emblem_svg("#ffffff"))
    (ROOT / "docs/img").mkdir(parents=True, exist_ok=True)
    (ROOT / "docs/img/emblem.svg").write_text(emblem_svg("#ffffff"))
    # Emblem alone, 512 x 224 (1032 x 452 viewBox scaled by 0.496).
    emblem = f'<g transform="translate(8,8) scale(.496)">{console("#fff", sw=16)}</g>'
    png = r.shot("emblem", mono_page(emblem, 512, 224), 512, 224)
    to_alpha(png, "#ffffff", ROOT / "assets/boot/emblem.png")
    # Launcher icon for the stock Apps menu: emblem on a dark rounded tile.
    tmp = r.work / "emblem_alpha.png"
    to_alpha(png, "#ffffff", tmp)
    run("magick", "-size", "256x256", "xc:none", "-fill", "#10151d",
        "-draw", "roundrectangle 0,0 255,255 40,40",
        "(", str(tmp), "-resize", "208x", ")", "-gravity", "center", "-composite",
        "-depth", "8", str(ROOT / "assets/icons/app_portalos.png"))
    # Wordmark lockup for README / website, 640 x 360.
    lock = (f'<g transform="translate(170,16) scale(.3)">{console("#fff", sw=16)}</g>'
            '<text x="320" y="300" font-size="112" fill="#fff" text-anchor="middle">PortalOS</text>')
    png = r.shot("lockup", mono_page(lock, 640, 340), 640, 340)
    to_alpha(png, "#ffffff", ROOT / "docs/img/logo-dark.png")
    to_alpha(png, "#14181f", ROOT / "docs/img/logo-light.png")


def render_bootscreens(r: Renderer) -> None:
    src = ROOT / "assets-src/logo/bootscreens"
    src.mkdir(parents=True, exist_ok=True)
    out = ROOT / "assets/boot/bootscreens"
    out.mkdir(parents=True, exist_ok=True)
    for bid, (body, sub_y) in BOOTSCREENS.items():
        (src / f"{bid}.html").write_text(page(body, sub_y, Path("../../../assets/fonts")))
        png = r.shot(bid, page(body, sub_y, Path(".")), 1280, 720)
        run("magick", str(png), "-alpha", "off", "-depth", "8", str(out / f"{bid}.png"))
        run("magick", str(png), "-alpha", "off", "-resize", "256x144", "-depth", "8",
            str(out / f"{bid}_thumb.png"))
        print(f"bootscreen {bid}")


# The bootloader logo, shown centred on black right after power-on. It
# replaces bootlogo.bmp on the boot-resource partition (see
# target/tg5050/install_bootlogo.sh) and uses the stock file's format: the
# TG5050 ships a 396x66 Windows BMP, 40-byte header, 24 bpp, uncompressed,
# rows bottom-up. The bootloader draws it 1:1 without scaling, so the logo
# has the panel's size (TG5040/TG5050 1280x720, TG3040 1024x768).
UBOOT_LOGO_SIZE = (1280, 720)


def write_bootlogo() -> None:
    import struct
    w, h = UBOOT_LOGO_SIZE
    src = ROOT / "assets/boot/bootscreens/emblem.png"
    raw = subprocess.run(["magick", str(src),
                          "-resize", f"{w}x{h}!", "-alpha", "off", "-depth", "8", "bgr:-"],
                         check=True, stdout=subprocess.PIPE).stdout
    assert len(raw) == w * h * 3, len(raw)
    row = w * 3
    pad = b"\0" * ((4 - row % 4) % 4)
    pixels = b"".join(raw[y * row:(y + 1) * row] + pad for y in range(h - 1, -1, -1))
    header = struct.pack("<2sIHHI", b"BM", 54 + len(pixels), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, 0, 2834, 2834, 0, 0)
    (ROOT / "assets/boot/bootlogo.bmp").write_bytes(header + info + pixels)


def write_bmp24(img, out_path: Path) -> None:
    """Writes a 24-bit uncompressed bottom-up Windows BMP (40-byte BITMAPINFOHEADER)."""
    import struct
    rgb = img.convert("RGB")
    w, h = rgb.size
    raw = rgb.tobytes()
    row_bytes = w * 3
    pad = b"\0" * ((4 - row_bytes % 4) % 4)
    rows = []
    for y in range(h - 1, -1, -1):
        start = y * row_bytes
        row = bytearray(row_bytes)
        # RGB -> BGR
        for i in range(0, row_bytes, 3):
            row[i] = raw[start + i + 2]
            row[i + 1] = raw[start + i + 1]
            row[i + 2] = raw[start + i]
        rows.append(bytes(row) + pad)
    pixels = b"".join(rows)
    header = struct.pack("<2sIHHI", b"BM", 54 + len(pixels), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, 0, 2834, 2834, 0, 0)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(header + info + pixels)


def write_bmp32(img, out_path: Path) -> None:
    """32-bit BGRA, uncompressed (BI_RGB), bottom-up: the format of the TG5040's
    stock bootlogo.bmp (396x66, 32 bpp, 40-byte header)."""
    import struct
    rgb = img.convert("RGB")
    w, h = rgb.size
    raw = rgb.tobytes()
    rows = []
    for y in range(h - 1, -1, -1):
        row = bytearray(w * 4)
        src = raw[y * w * 3:(y + 1) * w * 3]
        row[0::4] = src[2::3]
        row[1::4] = src[1::3]
        row[2::4] = src[0::3]
        row[3::4] = b"\xff" * w
        rows.append(bytes(row))
    pixels = b"".join(rows)
    header = struct.pack("<2sIHHI", b"BM", 54 + len(pixels), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 32, 0, len(pixels), 2834, 2834, 0, 0)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(header + info + pixels)


def render_retro_artwork(w: int, h: int, subtitle: str, vertical_icon: bool = False,
                         plain: bool = False):
    """Renders a retro-inspired dark PortalOS bootlogo with CRT scanlines and classic color stripes.
    plain=True: black background without glow and corner brackets, for logos
    that are cropped to their content (see crop_to_content)."""
    from PIL import Image, ImageDraw, ImageFont

    img = Image.new("RGB", (w, h), (0, 0, 0) if plain else (8, 10, 15))
    draw = ImageDraw.Draw(img)

    # Subtle radial vignette / phosphor glow behind center
    cx, cy = w // 2, h // 2
    max_r = max(w, h) * 0.65
    for y in range(0 if plain else h):
        dy = (y - cy) / max_r
        # CRT scanlines: slightly dim every odd row
        scan = 0.80 if (y % 2 == 1) else 1.0
        for x in range(w):
            dx = (x - cx) / max_r
            d2 = dx * dx + dy * dy
            glow = max(0.0, 1.0 - d2 * 1.6)
            r = int((8 + 14 * glow) * scan)
            g = int((10 + 20 * glow) * scan)
            b = int((15 + 32 * glow) * scan)
            img.putpixel((x, y), (r, g, b))

    s = min(w / 448.0, h / 252.0)

    # Retro framing corner brackets
    m = int(14 * s)
    bl = int(18 * s)
    bc = (48, 72, 104)
    for (x0, y0, sx, sy) in () if plain else ((m, m, 1, 1), (w - 1 - m, m, -1, 1),
                            (m, h - 1 - m, 1, -1), (w - 1 - m, h - 1 - m, -1, -1)):
        draw.line([(x0, y0), (x0 + sx * bl, y0)], fill=bc, width=max(1, int(2 * s)))
        draw.line([(x0, y0), (x0, y0 + sy * bl)], fill=bc, width=max(1, int(2 * s)))

    # Classic retro 4-color accent stripes (Game Boy / SNES / PS1 inspired)
    stripes = [
        (230, 57, 70),    # Crimson
        (244, 162, 97),   # Amber
        (42, 157, 143),   # Teal
        (72, 149, 239),   # Cobalt
    ]
    stripe_w = int(280 * s)
    stripe_x0 = cx - stripe_w // 2
    stripe_y = int(cy + 14 * s)
    band_h = max(2, int(3 * s))
    gap = max(1, int(2 * s))
    for i, col in enumerate(stripes):
        y0 = stripe_y + i * (band_h + gap)
        draw.rectangle([stripe_x0, y0, stripe_x0 + stripe_w, y0 + band_h - 1], fill=col)

    # Pixel-geometric handheld icon centered above the wordmark
    icon_cy = int(cy - 62 * s)
    lw = max(2, int(2.5 * s))
    if vertical_icon:
        # Vertical Trimui Brick silhouette
        bw, bh = int(46 * s), int(64 * s)
        x0, y0 = cx - bw // 2, icon_cy - bh // 2
        draw.rounded_rectangle([x0, y0, x0 + bw, y0 + bh], radius=int(7 * s),
                               fill=(16, 22, 34), outline=(185, 220, 255), width=lw)
        # 4:3 screen
        sw, sh = int(34 * s), int(26 * s)
        sx0, sy0 = cx - sw // 2, y0 + int(7 * s)
        draw.rectangle([sx0, sy0, sx0 + sw, sy0 + sh], fill=(24, 62, 118), outline=(96, 180, 255), width=max(1, int(1.5 * s)))
        # D-pad (left) & ABXY (right)
        dp_x, dp_y = x0 + int(13 * s), y0 + int(46 * s)
        dp_r = max(2, int(4 * s))
        draw.line([(dp_x - dp_r, dp_y), (dp_x + dp_r, dp_y)], fill=(210, 230, 250), width=max(2, int(2 * s)))
        draw.line([(dp_x, dp_y - dp_r), (dp_x, dp_y + dp_r)], fill=(210, 230, 250), width=max(2, int(2 * s)))
        ab_x, ab_y = x0 + bw - int(13 * s), y0 + int(46 * s)
        br = max(1, int(2 * s))
        for dx, dy, col in ((0, -4, stripes[3]), (4, 0, stripes[0]), (0, 4, stripes[2]), (-4, 0, stripes[1])):
            px, py = ab_x + int(dx * s), ab_y + int(dy * s)
            draw.ellipse([px - br, py - br, px + br, py + br], fill=col)
    else:
        # Landscape Trimui Smart Pro silhouette
        bw, bh = int(84 * s), int(38 * s)
        x0, y0 = cx - bw // 2, icon_cy - bh // 2
        draw.rounded_rectangle([x0, y0, x0 + bw, y0 + bh], radius=int(12 * s),
                               fill=(16, 22, 34), outline=(185, 220, 255), width=lw)
        sw, sh = int(46 * s), int(26 * s)
        sx0, sy0 = cx - sw // 2, icon_cy - sh // 2
        draw.rectangle([sx0, sy0, sx0 + sw, sy0 + sh], fill=(24, 62, 118), outline=(96, 180, 255), width=max(1, int(1.5 * s)))
        dp_x, dp_y = x0 + int(10 * s), icon_cy
        dp_r = max(2, int(4 * s))
        draw.line([(dp_x - dp_r, dp_y), (dp_x + dp_r, dp_y)], fill=(210, 230, 250), width=max(2, int(2 * s)))
        draw.line([(dp_x, dp_y - dp_r), (dp_x, dp_y + dp_r)], fill=(210, 230, 250), width=max(2, int(2 * s)))
        ab_x, ab_y = x0 + bw - int(10 * s), icon_cy
        br = max(1, int(2 * s))
        for dx, dy, col in ((0, -4, stripes[3]), (4, 0, stripes[0]), (0, 4, stripes[2]), (-4, 0, stripes[1])):
            px, py = ab_x + int(dx * s), ab_y + int(dy * s)
            draw.ellipse([px - br, py - br, px + br, py + br], fill=col)

    # Wordmark: PORTAL OS with subtle cyan retro offset shadow
    font_title = ImageFont.truetype(str(FONT_BOLD), max(16, int(36 * s)))
    font_sub = ImageFont.truetype(str(FONT_REG), max(9, int(11 * s)))
    title = "PORTAL OS"
    tb = draw.textbbox((0, 0), title, font=font_title)
    tw, th = tb[2] - tb[0], tb[3] - tb[1]
    tx = cx - tw // 2
    ty = int(cy - 26 * s)
    off = max(1, int(2 * s))
    draw.text((tx + off, ty + off), title, font=font_title, fill=(32, 92, 160))
    draw.text((tx, ty), title, font=font_title, fill=(244, 248, 255))

    # Spaced retro subtitle below the 4-color stripe ribbon
    spaced = "  ".join(subtitle) if len(subtitle) < 12 else subtitle
    sb = draw.textbbox((0, 0), spaced, font=font_sub)
    sw_t = sb[2] - sb[0]
    sub_y = stripe_y + len(stripes) * (band_h + gap) + int(12 * s)
    draw.text((cx - sw_t // 2, sub_y), spaced, font=font_sub, fill=(158, 200, 240))

    return img


def crop_to_content(img, pad: int = 16):
    """Crops a plain (black) logo to its non-black content plus padding. The
    bootloader centres the BMP on a black screen, so this looks the same as
    the full-size image but needs a fraction of the space."""
    bbox = img.convert("L").point(lambda v: 255 if v > 0 else 0).getbbox()
    if not bbox:
        return img
    x0, y0, x1, y1 = bbox
    # Keep it centred: equal margins left/right and top/bottom.
    w, h = img.size
    mx = max(0, min(x0, w - x1) - pad)
    my = max(0, min(y0, h - y1) - pad)
    return img.crop((mx, my, w - mx, h - my))


def write_retro_bootlogos() -> None:
    """Generates retro-inspired 24-bit BMP bootlogos for TG3040 (4:3), TG5040 & TG5050 (16:9),
    plus a 1280x720 retro bootscreen PNG & thumbnail."""
    boot_dir = ROOT / "assets/boot"
    boot_dir.mkdir(parents=True, exist_ok=True)
    # Device-specific 24-bit BMP bootlogos
    # The Brick's bootloader draws the BMP 1:1 without scaling, so the logo
    # fills the 1024x768 panel (448x336 looked tiny on the device).
    # TG3040 and TG5040: mmcblk0p1 holds only 4 MB although its FAT claims
    # 8 MB, and about 2 MB of it are taken. A full-screen logo does not fit
    # (on the TG5040 it came out 70% garbage), so these two are drawn on black
    # and cropped to the content; the bootloader centres them on black.
    write_bmp24(crop_to_content(render_retro_artwork(1024, 768, "TRIMUI BRICK  •  RETRO EDITION",
                                                     vertical_icon=True, plain=True)),
                boot_dir / "bootlogo-tg3040.bmp")
    # TG5040: 32 bpp like its stock logo (the TG5050 and the Brick use 24 bpp).
    write_bmp32(crop_to_content(render_retro_artwork(1280, 720, "TRIMUI SMART PRO  •  PORTABLE SYSTEM",
                                                     vertical_icon=False, plain=True)),
                boot_dir / "bootlogo-tg5040.bmp")
    write_bmp24(render_retro_artwork(1280, 720, "TRIMUI SMART PRO S  •  PORTABLE SYSTEM", vertical_icon=False),
                boot_dir / "bootlogo-tg5050.bmp")
    write_bmp24(render_retro_artwork(1280, 720, "PORTABLE RETRO SYSTEM", vertical_icon=False),
                boot_dir / "bootlogo.bmp")
    # Also generate retro bootscreen PNG + thumb (1280x720)
    bs_dir = boot_dir / "bootscreens"
    bs_dir.mkdir(parents=True, exist_ok=True)
    bs = render_retro_artwork(1280, 720, "PORTABLE RETRO SYSTEM", vertical_icon=False)
    bs.save(bs_dir / "retro.png")
    bs.resize((256, 144)).save(bs_dir / "retro_thumb.png")
    print("retro bootlogos generated: bootlogo.bmp, bootlogo-tg3040.bmp, bootlogo-tg5040.bmp, bootlogo-tg5050.bmp, bootscreens/retro.png")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--bootscreens", action="store_true", help="also re-render the bootscreens")
    ap.add_argument("--retro-bootlogos", action="store_true", help="generate retro-inspired 24-bit BMP bootlogos (no Firefox needed)")
    args = ap.parse_args()
    if args.retro_bootlogos:
        write_retro_bootlogos()
        raise SystemExit(0)
    if not shutil.which("firefox"):
        raise SystemExit("firefox is required (headless screenshots)")
    r = Renderer()
    try:
        render_emblems(r)
        if args.bootscreens:
            render_bootscreens(r)
    finally:
        r.close()
    write_bootlogo()
    write_retro_bootlogos()
    print("done")
