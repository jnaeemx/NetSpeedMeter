# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
"""Make the website's images from the app icon design.

Writes into website/: favicon.ico, icon-32.png, icon-192.png, icon-512.png,
apple-touch-icon.png and og-image.png (the 1200x630 picture shown when the
link is shared on social media and chat apps).

Run from the repository root:  python3 assets/make_web_images.py
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_icon import render  # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "website")
FONT_DIRS = ["/usr/share/fonts/truetype/dejavu", "C:/Windows/Fonts"]


def font(name, size):
    for d in FONT_DIRS:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def gradient(w, h, top, bottom):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        for x in range(w):
            t = min(1.0, 0.8 * y / h + 0.2 * x / w)
            px[x, y] = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
    return img


def og_image():
    W, H = 1200, 630
    img = gradient(W, H, (29, 78, 216), (8, 12, 38)).convert("RGBA")
    d = ImageDraw.Draw(img)

    icon = render(256).resize((200, 200), Image.LANCZOS)
    img.alpha_composite(icon, (80, 92))

    bold = font("DejaVuSans-Bold.ttf", 76)
    reg = font("DejaVuSans.ttf", 34)
    small = font("DejaVuSans.ttf", 26)
    d.text((310, 110), "Net Speed Meter", font=bold, fill=(255, 255, 255))
    d.text((314, 210), "Free internet speed meter", font=reg, fill=(203, 213, 255))
    d.text((314, 254), "for Windows 11 and 10", font=reg, fill=(203, 213, 255))

    # the widget, as the app draws it
    wx, wy, ww, wh = 314, 352, 400, 150
    d.rounded_rectangle([wx, wy, wx + ww, wy + wh], radius=22, fill=(30, 31, 36), outline=(72, 74, 84), width=2)
    num = font("DejaVuSans-Bold.ttf", 46)
    unit = font("DejaVuSans.ttf", 34)
    rows = [("\u2193", (74, 222, 128), "12.5", "MB/s"), ("\u2191", (251, 146, 60), "850", "KB/s")]
    for i, (arrow, col, n, u) in enumerate(rows):
        y = wy + 16 + i * 64
        d.text((wx + 28, y), arrow, font=num, fill=col)
        nw = d.textlength(n, font=num)
        d.text((wx + 220 - nw, y), n, font=num, fill=(245, 245, 247))
        d.text((wx + 238, y + 8), u, font=unit, fill=(170, 172, 182))

    d.text((80, 560), "Free  \u00b7  Open source  \u00b7  No ads  \u00b7  No tracking", font=small, fill=(165, 180, 252))
    d.text((W - 80 - d.textlength("by Sk Md Jannatul Naeem", font=small), 560),
           "by Sk Md Jannatul Naeem", font=small, fill=(165, 180, 252))
    img.convert("RGB").save(os.path.join(OUT, "og-image.png"), optimize=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    sizes = {16: render(16), 32: render(32), 48: render(48)}
    sizes[48].save(os.path.join(OUT, "favicon.ico"), sizes=[(16, 16), (32, 32), (48, 48)],
                   append_images=[sizes[16], sizes[32]])
    sizes[32].save(os.path.join(OUT, "icon-32.png"), optimize=True)
    render(256).resize((192, 192), Image.LANCZOS).save(os.path.join(OUT, "icon-192.png"), optimize=True)
    big = render(256).resize((512, 512), Image.LANCZOS)
    big.save(os.path.join(OUT, "icon-512.png"), optimize=True)
    # Apple touch icons should not be transparent
    touch = Image.new("RGBA", (180, 180), (15, 23, 62, 255))
    touch.alpha_composite(render(256).resize((180, 180), Image.LANCZOS))
    touch.convert("RGB").save(os.path.join(OUT, "apple-touch-icon.png"), optimize=True)
    og_image()
    print("website images written to", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
