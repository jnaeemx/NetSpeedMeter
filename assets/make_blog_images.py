# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
"""Make the 1200 x 630 cover pictures for blog posts (shown in the blog list and
when a post is shared on WhatsApp, Facebook, X, LinkedIn, Discord ...).

Add a line to POSTS for a new post, then run from the repository root:
    python3 assets/make_blog_images.py
Writes website/blog/covers/<name>.jpg
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_icon import render, DOWN, UP  # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "website", "blog", "covers")
FONT_DIRS = ["/usr/share/fonts/truetype/dejavu", "C:/Windows/Fonts"]

# name: (title, line under the title, numbers shown on the meter)
POSTS = {
    "taskbar-guide": ("Show internet speed on the Windows 11 taskbar", "A free meter next to the clock, in a minute", ("12.5", "MB/s", "850", "KB/s")),
    "mbps-vs-mb-per-second": ("Mbps vs MB/s", "Why downloads look 8 times slower than your internet plan", ("94.6", "Mbps", "9.8", "Mbps")),
    "why-is-my-internet-slow-windows-11": ("Why is my internet slow on Windows 11?", "10 checks that find the cause", ("0.31", "MB/s", "2.4", "KB/s")),
    "which-apps-use-internet-windows-11": ("Which apps are using my internet?", "Find them on Windows 11, live and over the last 30 days", ("8.4", "MB/s", "1.2", "MB/s")),
    "save-mobile-data-hotspot-windows-11": ("Save mobile data on a hotspot", "Stop Windows 11 from eating your data plan", ("96", "KB/s", "12", "KB/s")),
}


def font(name, size):
    for d in FONT_DIRS:
        p = os.path.join(d, name)
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


def wrap(draw, text, f, width):
    words, lines, line = text.split(), [], ""
    for w in words:
        test = (line + " " + w).strip()
        if draw.textlength(test, font=f) <= width:
            line = test
        else:
            lines.append(line)
            line = w
    lines.append(line)
    return lines


def background(w, h):
    col = Image.new("RGB", (1, 256))
    top, bottom = (23, 71, 201), (10, 26, 82)
    for y in range(256):
        t = y / 255
        col.putpixel((0, y), tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)))
    img = col.resize((w, h), Image.BICUBIC).convert("RGBA")
    glow = Image.new("L", (w, h), 0)
    ImageDraw.Draw(glow).ellipse([w * .55, -h * .3, w * 1.3, h * .9], fill=90)
    glow = glow.filter(ImageFilter.GaussianBlur(90))
    light = Image.new("RGBA", (w, h), (140, 200, 255, 255))
    return Image.composite(light, img, glow)


def cover(title, subtitle, nums):
    W, H = 1200, 630
    img = background(W, H)
    d = ImageDraw.Draw(img)

    logo = render(256).resize((64, 64), Image.LANCZOS)
    img.alpha_composite(logo, (72, 64))
    d.text((152, 80), "Net Speed Meter", font=font("DejaVuSans-Bold.ttf", 30), fill=(255, 255, 255))

    size = 68
    while True:
        tf = font("DejaVuSans-Bold.ttf", size)
        lines = wrap(d, title, tf, 1000)
        if len(lines) <= 3 or size <= 48:
            break
        size -= 4
    y = 180
    for ln in lines:
        d.text((72, y), ln, font=tf, fill=(255, 255, 255))
        y += int(size * 1.18)
    sf = font("DejaVuSans.ttf", 32)
    for ln in wrap(d, subtitle, sf, 1000)[:2]:
        d.text((72, y + 12), ln, font=sf, fill=(214, 224, 255))
        y += 42

    # taskbar strip with the meter
    bar_y = H - 78
    d.rectangle([0, bar_y, W, H], fill=(28, 30, 38))
    for i, c in enumerate([(96, 165, 250), (251, 191, 36), (165, 180, 252), (94, 234, 212)]):
        x = 470 + i * 56
        d.rounded_rectangle([x, bar_y + 20, x + 38, bar_y + 58], radius=9, fill=c)
    nf = font("DejaVuSans-Bold.ttf", 22)
    uf = font("DejaVuSans.ttf", 22)
    wx, wy = W - 346, bar_y + 9
    d.rounded_rectangle([wx, wy, wx + 190, wy + 60], radius=9, fill=(30, 31, 36), outline=(110, 231, 161), width=3)
    rows = [("\u2193", DOWN, nums[0], nums[1]), ("\u2191", UP, nums[2], nums[3])]
    for i, (arrow, colr, n, u) in enumerate(rows):
        ry = wy + 4 + i * 27
        d.text((wx + 14, ry), arrow, font=nf, fill=colr)
        d.text((wx + 96 - d.textlength(n, font=nf), ry), n, font=nf, fill=(245, 245, 247))
        d.text((wx + 104, ry), u, font=uf, fill=(170, 172, 182))
    cf = font("DejaVuSans.ttf", 20)
    d.text((W - 132, bar_y + 14), "10:42 AM", font=cf, fill=(255, 255, 255))
    d.text((W - 132, bar_y + 40), "12/10/2026", font=cf, fill=(255, 255, 255))
    return img.convert("RGB")


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, (title, subtitle, nums) in POSTS.items():
        path = os.path.join(OUT, name + ".jpg")
        cover(title, subtitle, nums).save(path, quality=86, optimize=True, progressive=True)
        print("wrote", os.path.relpath(path), os.path.getsize(path) // 1024, "KB")


if __name__ == "__main__":
    main()
