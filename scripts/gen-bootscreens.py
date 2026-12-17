#!/usr/bin/env python3
"""Renders the extra PortalOS bootscreens (1280x720 PNG + 256x144 thumb).

Original designs in the style of handheld and console eras: no third-party
logos, names, mascots or trade dress. Needs Pillow and numpy:

  docker run --rm -v "$PWD":/repo -w /repo python:3.12-slim \
    sh -c "pip install -q pillow numpy && python scripts/gen-bootscreens.py"

Writes assets/boot/bootscreens/<id>.png and <id>_thumb.png. The names and
descriptions are the boot.<id> / boot.<id>_d strings (src/core/i18n.cpp,
assets/lang/*.lang).
"""
from __future__ import annotations

import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets/boot/bootscreens"
FONT_BOLD = str(ROOT / "assets/fonts/PortalSans-Bold.ttf")
FONT_REG = str(ROOT / "assets/fonts/PortalSans.ttf")
W, H = 1280, 720
SS = 2  # supersampling
SW, SH = W * SS, H * SS


# ---------------------------------------------------------------- helpers
def canvas(rgb=(0, 0, 0)) -> Image.Image:
    return Image.new("RGB", (SW, SH), rgb)


def vgrad(top, bottom, h=SH, w=SW) -> Image.Image:
    t = np.linspace(0.0, 1.0, h)[:, None, None]
    a = np.array(top, float)[None, None, :]
    b = np.array(bottom, float)[None, None, :]
    arr = (a + (b - a) * t) * np.ones((1, w, 1))
    return Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGB")


def radial(img: Image.Image, center, radius, color, strength=1.0) -> Image.Image:
    yy, xx = np.mgrid[0:SH, 0:SW]
    d = np.sqrt((xx - center[0]) ** 2 + (yy - center[1]) ** 2) / radius
    k = (np.clip(1.0 - d, 0, 1) ** 2 * strength)[:, :, None]
    base = np.asarray(img, float)
    out = base + (np.array(color, float)[None, None, :] - base) * k
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), "RGB")


def vignette(img: Image.Image, amount=0.55) -> Image.Image:
    yy, xx = np.mgrid[0:SH, 0:SW]
    d = np.sqrt(((xx - SW / 2) / (SW / 2)) ** 2 + ((yy - SH / 2) / (SH / 2)) ** 2) / math.sqrt(2)
    k = (1.0 - amount * d ** 2)[:, :, None]
    return Image.fromarray((np.asarray(img, float) * k).clip(0, 255).astype(np.uint8), "RGB")


def scanlines(img: Image.Image, dim=0.82, period=3 * SS) -> Image.Image:
    arr = np.asarray(img, float).copy()
    rows = (np.arange(SH) % period) >= period - SS
    arr[rows] *= dim
    return Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGB")


def glow_layer(draw_fn, radius=18, boost=1.6) -> Image.Image:
    """draw_fn(draw) paints on a black RGB layer; returns blurred copy plus sharp."""
    layer = Image.new("RGB", (SW, SH), (0, 0, 0))
    draw_fn(ImageDraw.Draw(layer))
    blur = layer.filter(ImageFilter.GaussianBlur(radius * SS))
    arr = np.asarray(blur, float) * boost + np.asarray(layer, float)
    return Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGB")


def add(img: Image.Image, layer: Image.Image) -> Image.Image:
    arr = np.asarray(img, float) + np.asarray(layer, float)
    return Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGB")


def font(size, bold=True):
    return ImageFont.truetype(FONT_BOLD if bold else FONT_REG, int(size * SS))


def text_center(d: ImageDraw.ImageDraw, cx, y, txt, f, fill, spacing=0):
    if spacing:
        txt = (" " * spacing).join(txt)
    w = d.textbbox((0, 0), txt, font=f)[2]
    d.text((cx - w / 2, y), txt, font=f, fill=fill)


def wordmark(d, cx, y, size=86, fill=(244, 248, 255), sub=None, sub_fill=(170, 200, 235), sub_size=20):
    text_center(d, cx, y, "PortalOS", font(size), fill)
    if sub:
        text_center(d, cx, y + size * SS * 1.22, sub.upper(), font(sub_size, False), sub_fill, spacing=1)


def handheld_h(d, cx, cy, w, color, width=5, screen=None, fill=None):
    """Generic wide handheld: rounded body, screen, d-pad, four buttons."""
    w *= SS
    h = w * 0.42
    x0, y0 = cx - w / 2, cy - h / 2
    r = h * 0.42
    d.rounded_rectangle([x0, y0, x0 + w, y0 + h], radius=r, outline=color, width=width * SS, fill=fill)
    sw_, sh_ = w * 0.48, h * 0.66
    sx, sy = cx - sw_ / 2, cy - sh_ / 2
    d.rounded_rectangle([sx, sy, sx + sw_, sy + sh_], radius=8 * SS, outline=color, width=max(2, width - 2) * SS,
                        fill=screen)
    px = x0 + w * 0.13
    a = h * 0.12
    t = a * 0.36
    d.rectangle([px - a, cy - t, px + a, cy + t], fill=color)
    d.rectangle([px - t, cy - a, px + t, cy + a], fill=color)
    bx = x0 + w * 0.87
    br = h * 0.045
    for dx, dy in ((0, -1), (1, 0), (0, 1), (-1, 0)):
        ox, oy = bx + dx * h * 0.1, cy + dy * h * 0.1
        d.ellipse([ox - br, oy - br, ox + br, oy + br], fill=color)
    return sx, sy, sw_, sh_


def handheld_v(d, cx, cy, h, color, width=5, screen=None, fill=None):
    """Generic upright handheld: screen on top, controls below."""
    h *= SS
    w = h * 0.62
    x0, y0 = cx - w / 2, cy - h / 2
    d.rounded_rectangle([x0, y0, x0 + w, y0 + h], radius=w * 0.12, outline=color, width=width * SS, fill=fill)
    sw_, sh_ = w * 0.80, h * 0.42
    sx, sy = cx - sw_ / 2, y0 + h * 0.07
    d.rounded_rectangle([sx, sy, sx + sw_, sy + sh_], radius=6 * SS, outline=color, width=max(2, width - 2) * SS,
                        fill=screen)
    py = y0 + h * 0.70
    px = x0 + w * 0.27
    a = w * 0.12
    t = a * 0.36
    d.rectangle([px - a, py - t, px + a, py + t], fill=color)
    d.rectangle([px - t, py - a, px + t, py + a], fill=color)
    br = w * 0.055
    for ox, oy in ((x0 + w * 0.70, py + w * 0.05), (x0 + w * 0.82, py - w * 0.06)):
        d.ellipse([ox - br, oy - br, ox + br, oy + br], fill=color)
    return sx, sy, sw_, sh_


def finish(img: Image.Image, name: str) -> None:
    out = img.resize((W, H), Image.LANCZOS)
    OUT.mkdir(parents=True, exist_ok=True)
    out.save(OUT / f"{name}.png", optimize=True)
    out.resize((256, 144), Image.LANCZOS).save(OUT / f"{name}_thumb.png", optimize=True)
    print("wrote", name)


CX, CY = SW // 2, SH // 2


# ---------------------------------------------------------------- designs
def brick_minimal():
    img = vgrad((14, 16, 22), (6, 7, 10))
    img = radial(img, (CX, CY - 60 * SS), 520 * SS, (30, 36, 48), 0.9)
    d = ImageDraw.Draw(img)
    handheld_v(d, CX, CY - 70 * SS, 300, (210, 216, 228), width=4, screen=(20, 24, 32))
    wordmark(d, CX, CY + 110 * SS, 64, sub="minimal", sub_size=17)
    finish(img, "brick_minimal")


def brick_neon_grid():
    img = vgrad((10, 2, 26), (40, 6, 60))
    d = ImageDraw.Draw(img)
    hz = int(SH * 0.62)
    for i in range(1, 28):  # perspective floor
        y = hz + (SH - hz) * (i / 27) ** 2.2
        d.line([(0, y), (SW, y)], fill=(255, 60, 200), width=2 * SS)
    for i in range(-24, 25):
        d.line([(CX + i * 60 * SS, hz), (CX + i * 420 * SS, SH)], fill=(255, 60, 200), width=2 * SS)

    def neon(g):
        handheld_v(g, CX, CY - 125 * SS, 230, (90, 240, 255), width=5)
    img = add(img, glow_layer(neon, 14, 1.4))
    d = ImageDraw.Draw(img)
    d.rectangle([0, hz - 2 * SS, SW, hz + 2 * SS], fill=(255, 140, 240))
    wordmark(d, CX, CY - 10 * SS, 56, fill=(255, 255, 255), sub="neon grid", sub_fill=(255, 150, 240), sub_size=16)
    finish(img, "brick_neon_grid")


LCD = [(22, 52, 46), (52, 96, 82), (128, 176, 150), (166, 204, 178)]  # own mint 4-shade LCD


def pixel_text(d, cx, y, txt, px, color):
    """5x7 pixel letters for the LCD looks."""
    glyphs = {
        "P": ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
        "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
        "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
        "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
        "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
        "L": ["10000", "10000", "10000", "10000", "10000", "10000", "11111"],
        "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
        " ": ["00000"] * 7,
    }
    total = len(txt) * 6 * px - px
    x = cx - total / 2
    for ch in txt:
        for r, row in enumerate(glyphs[ch]):
            for c, bit in enumerate(row):
                if bit == "1":
                    d.rectangle([x + c * px, y + r * px, x + (c + 1) * px - SS, y + (r + 1) * px - SS], fill=color)
        x += 6 * px


def lcd_screen(name, palette, frame, label):
    img = canvas(frame)
    img = radial(img, (CX, CY), 900 * SS, tuple(min(255, c + 18) for c in frame), 0.6)
    d = ImageDraw.Draw(img)
    sw_, sh_ = 880 * SS, 500 * SS
    sx, sy = CX - sw_ / 2, CY - sh_ / 2 - 20 * SS
    d.rounded_rectangle([sx - 30 * SS, sy - 30 * SS, sx + sw_ + 30 * SS, sy + sh_ + 30 * SS], radius=28 * SS,
                        fill=tuple(max(0, c - 10) for c in frame))
    d.rectangle([sx, sy, sx + sw_, sy + sh_], fill=palette[3])
    # dot-matrix grid
    g = 6 * SS
    for x in range(int(sx), int(sx + sw_), g):
        d.line([(x, sy), (x, sy + sh_)], fill=palette[2], width=1)
    for y in range(int(sy), int(sy + sh_), g):
        d.line([(sx, y), (sx + sw_, y)], fill=palette[2], width=1)
    pixel_text(d, CX, sy + sh_ * 0.30, "PORTAL OS", 15 * SS, palette[0])
    for i, c in enumerate(palette[:3]):
        d.rectangle([CX - 150 * SS + i * 105 * SS, sy + sh_ * 0.66, CX - 60 * SS + i * 105 * SS, sy + sh_ * 0.66 + 14 * SS],
                    fill=c)
    text_center(d, CX, sy + sh_ + 52 * SS, label.upper(), font(18, False), tuple(min(255, c + 90) for c in frame), spacing=1)
    finish(scanlines(img, 0.93, 4 * SS), name)


def brick_glass():
    img = vgrad((8, 14, 26), (2, 4, 10))
    img = radial(img, (CX, CY - 40 * SS), 600 * SS, (24, 60, 110), 0.7)
    body = Image.new("RGBA", (SW, SH), (0, 0, 0, 0))
    bd = ImageDraw.Draw(body)
    handheld_v(bd, CX, CY - 60 * SS, 340, (140, 200, 255, 200), width=3, screen=(10, 30, 60, 220), fill=(30, 60, 100, 90))
    img = Image.alpha_composite(img.convert("RGBA"), body).convert("RGB")

    def rim(g):
        handheld_v(g, CX, CY - 60 * SS, 340, (40, 120, 255), width=3)
    img = add(img, glow_layer(rim, 20, 1.2))
    d = ImageDraw.Draw(img)
    text_center(d, CX, CY - 150 * SS, "PortalOS", font(40), (230, 242, 255))
    wordmark(d, CX, CY + 150 * SS, 54, sub="glass", sub_size=16)
    finish(img, "brick_glass")


def wave_band(img, y0, amp, color, alpha, phase=0.0, freq=1.6, thick=60):
    arr = np.asarray(img, float)
    xs = np.arange(SW)
    yc = y0 + amp * np.sin(xs / SW * freq * 2 * math.pi + phase)
    yy = np.arange(SH)[:, None]
    dist = np.abs(yy - yc[None, :]) / (thick * SS)
    k = (np.clip(1 - dist, 0, 1) ** 2 * alpha)[:, :, None]
    arr = arr + (np.array(color, float)[None, None, :] - arr) * k
    return Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGB")


def smartpro_wave():
    img = vgrad((6, 20, 60), (2, 6, 22))
    for i, (ph, a) in enumerate([(0.0, 0.55), (0.9, 0.35), (1.8, 0.25), (2.6, 0.18)]):
        img = wave_band(img, SH * 0.66 + i * 18 * SS, 70 * SS, (120, 190, 255), a, ph, 1.3 + i * 0.15, 40 + i * 12)
    d = ImageDraw.Draw(img)
    handheld_h(d, CX, CY - 70 * SS, 560, (220, 236, 255), width=4, screen=(10, 24, 60))
    text_center(d, CX, CY - 100 * SS, "PortalOS", font(48), (240, 246, 255))
    text_center(d, CX, CY + 120 * SS, "WAVE", font(17, False), (150, 190, 240), spacing=1)
    finish(img, "smartpro_wave")


def smartpro_cyber():
    img = vgrad((6, 4, 16), (2, 2, 6))
    d = ImageDraw.Draw(img)
    rnd = random.Random(7)
    for _ in range(70):  # circuit traces
        x, y = rnd.randrange(0, SW), rnd.randrange(0, SH)
        c = (0, 90, 110) if rnd.random() < 0.5 else (90, 0, 90)
        pts = [(x, y)]
        for _ in range(4):
            if rnd.random() < 0.5:
                x += rnd.choice((-1, 1)) * rnd.randrange(40, 200) * SS
            else:
                y += rnd.choice((-1, 1)) * rnd.randrange(30, 120) * SS
            pts.append((x, y))
        d.line(pts, fill=c, width=2 * SS)
        d.ellipse([x - 4 * SS, y - 4 * SS, x + 4 * SS, y + 4 * SS], fill=c)

    def neon(g):
        handheld_h(g, CX - 4 * SS, CY - 60 * SS, 600, (255, 0, 200), width=4)
        handheld_h(g, CX + 4 * SS, CY - 60 * SS, 600, (0, 230, 255), width=4)
    img = add(img, glow_layer(neon, 16, 1.5))
    d = ImageDraw.Draw(img)
    text_center(d, CX + 3 * SS, CY - 97 * SS, "PortalOS", font(50), (255, 0, 200))
    text_center(d, CX, CY - 100 * SS, "PortalOS", font(50), (220, 255, 255))
    text_center(d, CX, CY + 140 * SS, "CYBER GLOW", font(17, False), (0, 230, 255), spacing=1)
    finish(scanlines(img, 0.88), "smartpro_cyber")


def smartpro_carbon():
    base = np.zeros((SH, SW, 3), float)
    yy, xx = np.mgrid[0:SH, 0:SW]
    cell = 12 * SS
    weave = (((xx // cell) + (yy // cell)) % 2).astype(float)
    shade = np.where(weave > 0, (xx % cell) / cell, (yy % cell) / cell)
    lum = 18 + 14 * np.sin(shade * math.pi)
    base[:] = lum[:, :, None]
    img = Image.fromarray(base.astype(np.uint8), "RGB")
    img = radial(img, (CX, CY - 80 * SS), 700 * SS, (60, 64, 70), 0.55)
    img = vignette(img, 0.7)
    d = ImageDraw.Draw(img)
    handheld_h(d, CX, CY - 70 * SS, 560, (150, 156, 166), width=3, screen=(8, 9, 11), fill=(26, 27, 30))
    text_center(d, CX, CY - 98 * SS, "PortalOS", font(48), (230, 232, 236))
    d.rectangle([CX - 120 * SS, CY + 118 * SS, CX + 120 * SS, CY + 121 * SS], fill=(200, 40, 40))
    text_center(d, CX, CY + 136 * SS, "MATTE CARBON", font(17, False), (160, 164, 172), spacing=1)
    finish(img, "smartpro_carbon")


def smartpro_horizon():
    sky = vgrad((10, 14, 40), (250, 140, 90), h=int(SH * 0.66))
    sea = vgrad((60, 40, 70), (8, 8, 20), h=SH - int(SH * 0.66))
    img = canvas()
    img.paste(sky, (0, 0))
    img.paste(sea, (0, int(SH * 0.66)))
    img = radial(img, (CX, int(SH * 0.66)), 380 * SS, (255, 220, 160), 0.9)
    d = ImageDraw.Draw(img)
    hz = int(SH * 0.66)
    for i in range(8):  # sun reflection
        y = hz + 14 * SS + i * 20 * SS
        half = (220 - i * 18) * SS
        d.rectangle([CX - half, y, CX + half, y + 5 * SS], fill=(255, 190, 140))
    handheld_h(d, CX, CY - 110 * SS, 480, (255, 246, 236), width=4, screen=(30, 20, 50))
    text_center(d, CX, CY - 134 * SS, "PortalOS", font(42), (255, 250, 244))
    text_center(d, CX, SH - 46 * SS, "HORIZON", font(17, False), (255, 220, 200), spacing=1)
    finish(img, "smartpro_horizon")


def crt_rainbow():
    img = vgrad((12, 12, 16), (4, 4, 6))
    img = radial(img, (CX, CY), 640 * SS, (30, 40, 52), 0.8)
    d = ImageDraw.Draw(img)
    cols = [(230, 57, 70), (244, 140, 60), (250, 210, 70), (80, 200, 120), (60, 150, 240), (140, 90, 220)]
    bw = 900 * SS
    for i, c in enumerate(cols):
        y = CY + 40 * SS + i * 14 * SS
        d.rectangle([CX - bw / 2, y, CX + bw / 2, y + 9 * SS], fill=c)
    wordmark(d, CX, CY - 120 * SS, 96, sub="crt scanline", sub_size=18)
    img = scanlines(img, 0.72, 3 * SS)
    img = vignette(img, 0.9)
    finish(img, "crt_rainbow")


def outrun():
    img = vgrad((14, 4, 40), (120, 20, 90), h=SH)
    hz = int(SH * 0.60)
    yy, xx = np.mgrid[0:SH, 0:SW]
    arr = np.asarray(img, float)
    sun_c = (CX, hz - 40 * SS)
    r = 230 * SS
    inside = ((xx - sun_c[0]) ** 2 + (yy - sun_c[1]) ** 2) < r * r
    t = np.clip((yy - (sun_c[1] - r)) / (2 * r), 0, 1)
    sun = np.stack([255 + 0 * t, 220 - 160 * t, 80 + 60 * t], -1)
    gaps = (yy > sun_c[1]) & (((yy - sun_c[1]) // (14 * SS)) % 2 == 1) & ((yy - sun_c[1]) % (14 * SS) < (yy - sun_c[1]) / (24 * SS))
    mask = inside & ~gaps & (yy < hz)
    arr[mask] = sun[mask]
    arr[yy >= hz] = [12, 2, 24]
    img = Image.fromarray(arr.clip(0, 255).astype(np.uint8), "RGB")
    d = ImageDraw.Draw(img)
    for i in range(1, 22):
        y = hz + (SH - hz) * (i / 21) ** 2
        d.line([(0, y), (SW, y)], fill=(0, 220, 255), width=2 * SS)
    for i in range(-20, 21):
        d.line([(CX + i * 40 * SS, hz), (CX + i * 300 * SS, SH)], fill=(0, 220, 255), width=2 * SS)
    d.line([(0, hz), (SW, hz)], fill=(255, 120, 230), width=3 * SS)

    def chrome(g):
        text_center(g, CX, 70 * SS, "PortalOS", font(92), (255, 120, 230))
    img = add(img, glow_layer(chrome, 12, 1.0))
    d = ImageDraw.Draw(img)
    text_center(d, CX, 70 * SS, "PortalOS", font(92), (255, 245, 255))
    text_center(d, CX, SH - 60 * SS, "SYNTHWAVE", font(18, False), (255, 200, 245), spacing=1)
    finish(img, "outrun")


def polygon():
    img = vgrad((30, 30, 36), (8, 8, 10))
    d = ImageDraw.Draw(img)
    rnd = random.Random(3)
    pts = [(rnd.randrange(-100, SW + 100), rnd.randrange(-100, SH + 100)) for _ in range(70)]
    for _ in range(90):  # flat-shaded shards
        a, b, c = rnd.sample(pts, 3)
        if abs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) > 0.25 * SW * SH:
            continue
        g = rnd.randrange(24, 62)
        d.polygon([a, b, c], fill=(g, g, g + 6))
    img = img.filter(ImageFilter.GaussianBlur(1 * SS))
    img = vignette(img, 0.6)
    d = ImageDraw.Draw(img)
    # a low-poly cube built from flat faces
    s = 90 * SS
    top = [(CX, CY - 200 * SS), (CX + s, CY - 150 * SS), (CX, CY - 100 * SS), (CX - s, CY - 150 * SS)]
    left = [(CX - s, CY - 150 * SS), (CX, CY - 100 * SS), (CX, CY + 0 * SS), (CX - s, CY - 50 * SS)]
    right = [(CX + s, CY - 150 * SS), (CX, CY - 100 * SS), (CX, CY), (CX + s, CY - 50 * SS)]
    d.polygon(top, fill=(235, 235, 240))
    d.polygon(left, fill=(150, 150, 160))
    d.polygon(right, fill=(90, 90, 100))
    wordmark(d, CX, CY + 60 * SS, 70, sub="polygon era", sub_fill=(190, 190, 200), sub_size=17)
    finish(img, "polygon")


def starfield():
    img = canvas((2, 3, 10))
    img = radial(img, (CX, CY), 700 * SS, (14, 20, 50), 0.9)
    d = ImageDraw.Draw(img)
    rnd = random.Random(11)
    for _ in range(700):  # streaks toward the centre
        ang = rnd.random() * 2 * math.pi
        r0 = rnd.uniform(60, 900) * SS
        ln = r0 * rnd.uniform(0.03, 0.12)
        x0, y0 = CX + math.cos(ang) * r0, CY + math.sin(ang) * r0 * 0.75
        x1, y1 = CX + math.cos(ang) * (r0 + ln), CY + math.sin(ang) * (r0 + ln) * 0.75
        b = int(120 + 135 * min(1, r0 / (700 * SS)))
        d.line([(x0, y0), (x1, y1)], fill=(b, b, min(255, b + 30)), width=max(1, int(SS * r0 / (500 * SS))))

    def rings(g):
        for i, c in enumerate([(70, 140, 255), (110, 90, 255), (60, 220, 255)]):
            rr = (150 + i * 34) * SS
            g.ellipse([CX - rr, CY - rr * 0.36 - 20 * SS, CX + rr, CY + rr * 0.36 - 20 * SS], outline=c, width=3 * SS)
    img = add(img, glow_layer(rings, 10, 1.2))
    d = ImageDraw.Draw(img)
    text_center(d, CX, CY - 72 * SS, "PortalOS", font(80), (245, 248, 255))
    text_center(d, CX, CY + 160 * SS, "WARP", font(18, False), (150, 190, 255), spacing=1)
    finish(img, "starfield")


def quad_stripe():
    img = vgrad((232, 230, 224), (205, 202, 196))
    d = ImageDraw.Draw(img)
    cols = [(42, 157, 143), (233, 111, 80), (244, 180, 60), (70, 100, 160)]
    for i, c in enumerate(cols):
        x = CX - 300 * SS + i * 150 * SS
        d.rounded_rectangle([x, CY + 30 * SS, x + 130 * SS, CY + 60 * SS], radius=15 * SS, fill=c)
    text_center(d, CX, CY - 120 * SS, "PortalOS", font(96), (52, 50, 58))
    text_center(d, CX, CY + 110 * SS, "QUAD STRIPE", font(18, False), (100, 98, 108), spacing=1)
    finish(img, "quad_stripe")


def arcade_neon():
    img = vgrad((8, 4, 18), (2, 1, 6))
    d = ImageDraw.Draw(img)
    for x in range(0, SW, 40 * SS):  # brick wall
        for y in range(0, SH, 24 * SS):
            off = (20 * SS) if (y // (24 * SS)) % 2 else 0
            d.rectangle([x + off, y, x + off + 38 * SS, y + 22 * SS], outline=(22, 14, 30), width=SS)

    def tubes(g):
        g.rounded_rectangle([CX - 470 * SS, CY - 200 * SS, CX + 470 * SS, CY + 90 * SS], radius=40 * SS,
                            outline=(255, 40, 120), width=6 * SS)
        text_center(g, CX, CY - 150 * SS, "PortalOS", font(110), (60, 220, 255))
        for i in range(5):
            x = CX - 160 * SS + i * 80 * SS
            g.ellipse([x - 16 * SS, CY + 150 * SS, x + 16 * SS, CY + 182 * SS],
                      outline=[(255, 220, 60), (60, 220, 255), (255, 40, 120), (120, 255, 120), (255, 140, 40)][i],
                      width=5 * SS)
    img = add(img, glow_layer(tubes, 14, 1.8))
    d = ImageDraw.Draw(img)
    text_center(d, CX, CY + 220 * SS, "INSERT COIN", font(18, False), (255, 220, 120), spacing=1)
    finish(img, "arcade_neon")


DESIGNS = {
    "brick_minimal": brick_minimal,
    "brick_neon_grid": brick_neon_grid,
    "brick_lcd": lambda: lcd_screen("brick_lcd", LCD, (40, 44, 52), "dot matrix"),
    "brick_glass": brick_glass,
    "smartpro_wave": smartpro_wave,
    "smartpro_cyber": smartpro_cyber,
    "smartpro_carbon": smartpro_carbon,
    "smartpro_horizon": smartpro_horizon,
    "crt_rainbow": crt_rainbow,
    "outrun": outrun,
    "polygon": polygon,
    "starfield": starfield,
    "quad_stripe": quad_stripe,
    "pocket_olive": lambda: lcd_screen("pocket_olive", [(40, 44, 30), (84, 90, 60), (150, 156, 110), (184, 188, 140)],
                                       (196, 196, 188), "pocket olive"),
    "arcade_neon": arcade_neon,
}

if __name__ == "__main__":
    names = sys.argv[1:] or list(DESIGNS)
    for n in names:
        DESIGNS[n]()
