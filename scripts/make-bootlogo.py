#!/usr/bin/env python3
"""Generate the 1280x720 24-bit uncompressed Windows BMP bootlogo for PortalOS."""

from __future__ import annotations

import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path


def find_font() -> str:
    candidates = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSansBold.ttf",
    ]
    for path in candidates:
        if os.path.exists(path):
            return path
    return ""


def generate_bootlogo(out_path: Path) -> None:
    if not shutil.which("ffmpeg"):
        raise RuntimeError("ffmpeg is required to render the bootlogo")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    font = find_font()
    font_opt = f":fontfile={font}" if font else ""

    # Pure black 1280x720 canvas with a subtle PSP-inspired cool cyan/white horizontal sheen
    # and centered PortalOS branding.
    vf = (
        "drawbox=x=0:y=358:w=1280:h=2:color=0x1E4A7A@0.55:t=fill,"
        "drawbox=x=240:y=358:w=800:h=2:color=0x58B4FF@0.65:t=fill,"
        "drawbox=x=460:y=358:w=360:h=2:color=0xFFFFFF@0.85:t=fill,"
        f"drawtext=text='PortalOS'{font_opt}:fontcolor=0xFFFFFF:fontsize=78:"
        "x=(w-text_w)/2:y=(h-text_h)/2-24:shadowcolor=0x3898FF@0.45:shadowx=0:shadowy=0,"
        f"drawtext=text='TRIMUI SMART PRO S  •  PORTABLE SYSTEM'{font_opt}:fontcolor=0x9EC8F0:fontsize=18:"
        "x=(w-text_w)/2:y=(h-text_h)/2+42"
    )

    cmd = [
        "ffmpeg",
        "-y",
        "-f",
        "lavfi",
        "-i",
        "color=c=0x000000:s=1280x720:d=1",
        "-vf",
        vf,
        "-frames:v",
        "1",
        "-pix_fmt",
        "bgr24",
        "-vcodec",
        "bmp",
        str(out_path),
    ]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)


def verify_bmp(path: Path) -> None:
    data = path.read_bytes()
    if len(data) < 54 or data[:2] != b"BM":
        raise ValueError("Invalid BMP signature")
    width, height, planes, bpp, compression = struct.unpack("<iiHH I", data[18:34])
    if width != 1280 or abs(height) != 720 or planes != 1 or bpp != 24 or compression != 0:
        raise ValueError(
            f"Unexpected BMP format: {width}x{height}, planes={planes}, bpp={bpp}, comp={compression}"
        )
    print(f"Verified bootlogo BMP: {path} ({width}x{abs(height)}, {bpp}-bit, {len(data)} bytes)")


if __name__ == "__main__":
    root = Path(__file__).resolve().parent.parent
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else root / "assets" / "boot" / "bootlogo.bmp"
    generate_bootlogo(target)
    verify_bmp(target)
