#!/usr/bin/env python3
"""Generates sce_sys/icon0.png (512x512) and pic0/pic1.png (1920x1080).
Requires Pillow. Run from the repository root: python3 tools/make_artwork.py"""
import math
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

FONTS = "assets/fonts"
ACCENT = (91, 124, 250)
ACCENT2 = (155, 108, 246)
GREEN = (47, 211, 160)


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


def diagonal_gradient(w, h, c1, c2):
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        for x in range(w):
            t = (x / w * 0.6 + y / h * 0.4)
            px[x, y] = tuple(int(c1[i] + (c2[i] - c1[i]) * t) for i in range(3))
    return img


def download_glyph(draw, cx, cy, s, color, width):
    h = s // 2
    draw.line([(cx, cy - h), (cx, cy + h // 3)], fill=color, width=width)
    draw.line([(cx - h // 2, cy - h // 6), (cx, cy + h // 3)], fill=color, width=width, joint="curve")
    draw.line([(cx + h // 2, cy - h // 6), (cx, cy + h // 3)], fill=color, width=width, joint="curve")
    draw.line([(cx - h, cy + h // 2), (cx - h, cy + h), (cx + h, cy + h), (cx + h, cy + h // 2)],
              fill=color, width=width, joint="curve")
    r = width // 2
    for (x, y) in [(cx, cy - h), (cx - h // 2, cy - h // 6), (cx + h // 2, cy - h // 6),
                   (cx - h, cy + h // 2), (cx + h, cy + h // 2)]:
        draw.ellipse([x - r, y - r, x + r, y + r], fill=color)


def icon():
    S = 512 * 2
    img = diagonal_gradient(S, S, (40, 58, 160), (120, 70, 220))
    glow = Image.new("L", (S, S), 0)
    ImageDraw.Draw(glow).ellipse([-200, -300, 700, 500], fill=90)
    glow = glow.filter(ImageFilter.GaussianBlur(120))
    img = Image.composite(Image.new("RGB", (S, S), (255, 255, 255)), img, glow.point(lambda v: v // 3))
    d = ImageDraw.Draw(img)
    # globe ring behind the arrow
    cx, cy = S // 2, S // 2 - 70
    d.ellipse([cx - 250, cy - 250, cx + 250, cy + 250], outline=(255, 255, 255, 60), width=10)
    d.ellipse([cx - 120, cy - 250, cx + 120, cy + 250], outline=(200, 210, 255), width=8)
    d.line([(cx - 250, cy), (cx + 250, cy)], fill=(200, 210, 255), width=8)
    overlay = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    od = ImageDraw.Draw(overlay)
    od.ellipse([cx - 200, cy - 200, cx + 200, cy + 200], fill=(14, 20, 48, 235))
    img.paste(overlay, (0, 0), overlay)
    d = ImageDraw.Draw(img)
    download_glyph(d, cx, cy, 230, (255, 255, 255), 34)
    # PKG badge
    bx, by = cx + 120, cy + 110
    d.rounded_rectangle([bx - 30, by - 10, bx + 190, by + 90], radius=50, fill=GREEN)
    d.text((bx + 80, by + 40), "PKG", font=font("Poppins-Bold.ttf", 66), fill=(6, 42, 31), anchor="mm")
    d.text((S // 2, S - 170), "OpenWorld", font=font("Poppins-Bold.ttf", 150), fill=(255, 255, 255), anchor="mm")
    d.text((S // 2, S - 60), "BROWSER  ·  FILES", font=font("Poppins-SemiBold.ttf", 58), fill=(205, 215, 255),
           anchor="mm")
    img.resize((512, 512), Image.LANCZOS).save("sce_sys/icon0.png")


def background(path, with_text):
    W, H = 1920, 1080
    img = Image.new("RGB", (W, H), (10, 15, 31))
    px = img.load()
    for y in range(H):
        t = y / H
        c = tuple(int(a + (b - a) * t) for a, b in zip((10, 15, 31), (14, 22, 48)))
        for x in range(W):
            px[x, y] = c
    glow = Image.new("RGB", (W, H), (0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse([-300, -500, 900, 500], fill=ACCENT)
    gd.ellipse([1300, 600, 2300, 1500], fill=ACCENT2)
    glow = glow.filter(ImageFilter.GaussianBlur(260))
    img = Image.blend(img, glow, 0.25)
    d = ImageDraw.Draw(img)
    # subtle grid of dots
    for y in range(40, H, 60):
        for x in range(40, W, 60):
            d.ellipse([x - 1, y - 1, x + 1, y + 1], fill=(40, 52, 90))
    if with_text:
        d.text((W - 120, H - 190), "OpenWorld", font=font("Poppins-Bold.ttf", 110), fill=(235, 240, 255), anchor="rs")
        d.text((W - 124, H - 120), "PKG Browser & File Manager", font=font("Poppins-Regular.ttf", 44),
               fill=(160, 172, 210), anchor="rs")
        d.text((W - 124, H - 70), "by tec-ali", font=font("Poppins-SemiBold.ttf", 32),
               fill=(155, 108, 246), anchor="rs")
    img.save(path)


if __name__ == "__main__":
    os.makedirs("sce_sys", exist_ok=True)
    icon()
    background("sce_sys/pic0.png", True)
    background("sce_sys/pic1.png", True)
    print("artwork written to sce_sys/")
