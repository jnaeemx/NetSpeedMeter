# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
"""Make the installer's branded pictures from the app icon design.

Writes into installer/:
  welcome.bmp  164 x 314  left side of the Welcome and Finish pages
  header.bmp   150 x 57   logo in the top-right corner of the other pages

NSIS needs plain 24-bit BMP files at exactly these sizes. Everything is drawn
4x larger and scaled down, so the text and the logo edges are smooth.

Run from the repository root:  python3 assets/make_installer_images.py
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_icon import render, DOWN, UP  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "installer")
FONT_DIRS = ["/usr/share/fonts/truetype/dejavu", "C:/Windows/Fonts"]
AUTHOR = "Sk Md Jannatul Naeem"
K = 4  # supersampling factor


def font(name, size):
    for d in FONT_DIRS:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def gradient(w, h, top, bottom):
    """Mostly vertical gradient, like the icon's tile."""
    col = Image.new("RGB", (1, 256))
    for y in range(256):
        t = y / 255
        col.putpixel((0, y), tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)))
    return col.resize((w, h), Image.BICUBIC)


def centered(d, y, text, f, fill, w):
    x0, _, x1, _ = d.textbbox((0, 0), text, font=f)
    d.text(((w - (x1 - x0)) / 2 - x0, y), text, font=f, fill=fill)


def welcome():
    W, H = 164 * K, 314 * K
    img = gradient(W, H, (37, 99, 235), (12, 18, 48)).convert("RGBA")

    # soft light from the top, as on the icon
    glow = Image.new("L", (W, H), 0)
    ImageDraw.Draw(glow).ellipse([-0.4 * W, -0.35 * H, 1.4 * W, 0.32 * H], fill=40)
    glow = glow.filter(ImageFilter.GaussianBlur(W * 0.3))
    img = Image.composite(Image.new("RGBA", (W, H), (255, 255, 255, 255)), img, glow)

    logo = render(256).resize((96 * K, 96 * K), Image.LANCZOS)
    img.alpha_composite(logo, ((W - logo.width) // 2, 58 * K))

    d = ImageDraw.Draw(img)
    centered(d, 172 * K, "Net Speed Meter", font("DejaVuSans-Bold.ttf", 15 * K), (255, 255, 255), W)

    # "↓ Download   ↑ Upload" in the app's colours
    f = font("DejaVuSans.ttf", 11 * K)
    parts = [("\u2193 ", DOWN), ("Download", (214, 224, 255)), ("    ", None), ("\u2191 ", UP), ("Upload", (214, 224, 255))]
    widths = [d.textlength(t, font=f) for t, _ in parts]
    x = (W - sum(widths)) / 2
    for (t, c), wdt in zip(parts, widths):
        if c:
            d.text((x, 198 * K), t, font=f, fill=c)
        x += wdt

    centered(d, 268 * K, "Free & open source", font("DejaVuSans.ttf", 10 * K), (160, 178, 230), W)
    centered(d, 284 * K, "by " + AUTHOR, font("DejaVuSans.ttf", 10 * K), (214, 224, 255), W)

    return img.convert("RGB").resize((164, 314), Image.LANCZOS)


def header():
    W, H = 150 * K, 57 * K
    img = Image.new("RGBA", (W, H), (255, 255, 255, 255))
    size = 44 * K
    logo = render(256).resize((size, size), Image.LANCZOS)
    img.alpha_composite(logo, (W - size - 8 * K, (H - size) // 2))
    return img.convert("RGB").resize((150, 57), Image.LANCZOS)


def main():
    os.makedirs(OUT, exist_ok=True)
    welcome().save(os.path.join(OUT, "welcome.bmp"))
    header().save(os.path.join(OUT, "header.bmp"))
    print("wrote installer/welcome.bmp and installer/header.bmp")


if __name__ == "__main__":
    main()
