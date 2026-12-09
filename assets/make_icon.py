# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sk Md Jannatul Naeem
"""Render the NetSpeedMeter icon at every Windows size and pack it into a .ico.

Each size is drawn separately (small sizes get thicker, simpler arrows)
so the icon stays crisp in the tray at 16 px and sharp at 256 px.
"""
import struct
import io
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
SS = 8  # supersampling factor

DOWN = (52, 211, 153)   # emerald  – download
UP = (251, 146, 60)     # orange   – upload


def lerp(a, b, t):
    return a + (b - a) * t


def gradient(n, top, bottom):
    """Diagonal gradient, n x n, RGBA."""
    y, x = np.mgrid[0:n, 0:n].astype(np.float32) / max(n - 1, 1)
    t = np.clip(0.75 * y + 0.25 * x, 0, 1)[..., None]
    top = np.array(top, np.float32)
    bottom = np.array(bottom, np.float32)
    rgb = top * (1 - t) + bottom * t
    a = np.full((n, n, 1), 255, np.float32)
    return Image.fromarray(np.concatenate([rgb, a], -1).astype(np.uint8), "RGBA")


def arrow(draw, cx, top, bottom, shaft_w, head_w, head_h, pointing_down, color, s):
    """Draw a bold arrow; coordinates are fractions of the icon, s = pixel size."""
    hs, hh = shaft_w / 2, head_w / 2
    if pointing_down:
        shaft = [(cx - hs, top), (cx + hs, top), (cx + hs, bottom - head_h), (cx - hs, bottom - head_h)]
        head = [(cx - hh, bottom - head_h), (cx + hh, bottom - head_h), (cx, bottom)]
    else:
        shaft = [(cx - hs, top + head_h), (cx + hs, top + head_h), (cx + hs, bottom), (cx - hs, bottom)]
        head = [(cx, top), (cx + hh, top + head_h), (cx - hh, top + head_h)]
    # small overlap so shaft and head join without a seam
    if pointing_down:
        shaft[2] = (shaft[2][0], shaft[2][1] + 0.01)
        shaft[3] = (shaft[3][0], shaft[3][1] + 0.01)
    else:
        shaft[0] = (shaft[0][0], shaft[0][1] - 0.01)
        shaft[1] = (shaft[1][0], shaft[1][1] - 0.01)
    px = lambda pts: [(x * s, y * s) for x, y in pts]
    draw.polygon(px(shaft), fill=color)
    draw.polygon(px(head), fill=color)
    # round the shaft's tail end
    r = hs * s
    ty = top if pointing_down else bottom
    draw.ellipse([cx * s - r, ty * s - r, cx * s + r, ty * s + r], fill=color)


def render(size):
    n = size * SS
    small = size <= 24
    margin = 0.0 if size <= 20 else (0.04 if small else 0.06)
    radius = 0.20 if small else 0.23

    # --- background tile ---------------------------------------------------
    tile = gradient(n, (37, 99, 235), (15, 23, 62))
    mask = Image.new("L", (n, n), 0)
    md = ImageDraw.Draw(mask)
    m = margin * n
    md.rounded_rectangle([m, m, n - m - 1, n - m - 1], radius=radius * n, fill=255)

    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    img.paste(tile, (0, 0), mask)

    # soft top highlight (large sizes only)
    if size >= 48:
        hl = Image.new("L", (n, n), 0)
        hd = ImageDraw.Draw(hl)
        hd.ellipse([-0.3 * n, -0.95 * n, 1.3 * n, 0.42 * n], fill=38)
        hl = hl.filter(ImageFilter.GaussianBlur(n * 0.04))
        hl = Image.fromarray(np.minimum(np.array(hl), np.array(mask)))
        white = Image.new("RGBA", (n, n), (255, 255, 255, 255))
        img = Image.composite(white, img, hl).copy()
        img.putalpha(mask)

    # thin inner border for definition on light backgrounds
    if size >= 32:
        bd = ImageDraw.Draw(img)
        bw = max(1, int(n * 0.012))
        bd.rounded_rectangle([m + bw / 2, m + bw / 2, n - m - 1 - bw / 2, n - m - 1 - bw / 2],
                             radius=radius * n, outline=(255, 255, 255, 40), width=bw)

    # --- arrows ------------------------------------------------------------
    d = ImageDraw.Draw(img)
    if small:
        shaft_w, head_w, head_h = 0.17, 0.42, 0.27
        cxd, cxu = 0.30, 0.70
        top, bottom = 0.14, 0.86
    else:
        shaft_w, head_w, head_h = 0.125, 0.32, 0.21
        cxd, cxu = 0.355, 0.645
        top, bottom = 0.20, 0.80
    off = 0.0 if small else 0.035
    arrow(d, cxd, top + off, bottom + off, shaft_w, head_w, head_h, True, DOWN, n)
    arrow(d, cxu, top - off, bottom - off, shaft_w, head_w, head_h, False, UP, n)

    return img.resize((size, size), Image.LANCZOS)


def bmp_entry(im):
    """32-bit BGRA DIB with AND mask, as stored inside .ico files."""
    w, h = im.size
    a = np.array(im.convert("RGBA"))
    bgra = a[:, :, [2, 1, 0, 3]][::-1].tobytes()  # bottom-up
    header = struct.pack("<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, len(bgra), 0, 0, 0, 0)
    row = ((w + 31) // 32) * 4
    andmask = bytearray()
    for y in range(h - 1, -1, -1):
        bits = bytearray(row)
        for x in range(w):
            if a[y, x, 3] == 0:
                bits[x // 8] |= 0x80 >> (x % 8)
        andmask += bits
    return header + bgra + bytes(andmask)


def write_ico(path, images):
    entries, blobs = [], []
    for im in images:
        w = im.size[0]
        if w >= 256:
            buf = io.BytesIO()
            im.save(buf, "PNG", optimize=True)
            blob = buf.getvalue()
        else:
            blob = bmp_entry(im)
        entries.append(w)
        blobs.append(blob)
    out = bytearray(struct.pack("<HHH", 0, 1, len(images)))
    offset = 6 + 16 * len(images)
    for w, blob in zip(entries, blobs):
        b = 0 if w >= 256 else w
        out += struct.pack("<BBBBHHII", b, b, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    for blob in blobs:
        out += blob
    with open(path, "wb") as f:
        f.write(out)


if __name__ == "__main__":
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    imgs = [render(s) for s in SIZES]
    write_ico(f"{outdir}/app.ico", imgs)
    imgs[-1].save(f"{outdir}/icon_256.png")
    # contact sheet for checking by eye: every size, at 1x and enlarged
    sheet = Image.new("RGBA", (1100, 330), (243, 244, 246, 255))
    x = 10
    for im in imgs:
        sheet.paste(im, (x, 10), im)
        x += im.size[0] + 10
    x = 10
    for im in imgs[:5]:
        big = im.resize((im.size[0] * 6, im.size[1] * 6), Image.NEAREST)
        sheet.paste(big, (x, 300 - big.size[1] + 25), big)
        x += big.size[0] + 12
    sheet.save(f"{outdir}/icon_sheet.png")
    print("ok", [im.size for im in imgs])
