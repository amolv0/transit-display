#!/usr/bin/env python3
"""Compare 1-bit glyph baking strategies for the route-name font (22px/600).

Direct 1-bit rasterization can mangle thin features (e.g. the arm of 'r'). A
supersample-then-threshold pass often yields more balanced 1-bit glyphs. Renders
sample words with each strategy, zoomed, for side-by-side inspection.
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_DISPLAY = os.path.join(HERE, "fonts", "InterTight.ttf")
SAMPLE = "Third  Bayview Hunters Point"
SIZE, WEIGHT = 22, 600
ZOOM = 5


def load(size, weight):
    f = ImageFont.truetype(FONT_DISPLAY, size)
    try:
        f.set_variation_by_axes([weight])
    except Exception:
        pass
    return f


def direct_1bit(text):
    f = load(SIZE, WEIGHT)
    img = Image.new("L", (560, 40), 0)
    d = ImageDraw.Draw(img)
    d.fontmode = "1"
    d.text((4, 4), text, font=f, fill=255, anchor="la")
    return img.point(lambda v: 255 if v > 127 else 0)


def supersample_threshold(text, factor=4, thresh=128):
    f = load(SIZE * factor, WEIGHT)
    big = Image.new("L", (560 * factor, 40 * factor), 0)
    d = ImageDraw.Draw(big)  # AA on (default)
    d.text((4 * factor, 4 * factor), text, font=f, fill=255, anchor="la")
    small = big.resize((560, 40), Image.LANCZOS)
    return small.point(lambda v: 255 if v > thresh else 0)


def aa_threshold(text, thresh=110):
    f = load(SIZE, WEIGHT)
    img = Image.new("L", (560, 40), 0)
    d = ImageDraw.Draw(img)  # AA on
    d.text((4, 4), text, font=f, fill=255, anchor="la")
    return img.point(lambda v: 255 if v > thresh else 0)


def label_zoom(strip, label):
    z = strip.convert("RGB").resize((strip.width * ZOOM, strip.height * ZOOM), Image.NEAREST)
    out = Image.new("RGB", (z.width, z.height + 26), (255, 255, 255))
    out.paste(z, (0, 26))
    d = ImageDraw.Draw(out)
    d.text((6, 4), label, font=ImageFont.truetype(FONT_DISPLAY, 16), fill=(0, 0, 0))
    d.line([0, 25, out.width, 25], fill=(0, 0, 0))
    # invert so black text on white (strips were white-on-black)
    return out


def main():
    strips = [
        (direct_1bit(SAMPLE), "A  direct 1-bit (current bake)"),
        (supersample_threshold(SAMPLE), "B  supersample 4x + threshold"),
        (aa_threshold(SAMPLE), "C  AA + threshold @110"),
    ]
    # Strips are white-on-black; invert to black-on-white for viewing.
    imgs = [label_zoom(Image.eval(s, lambda v: 255 - v), lbl) for (s, lbl) in strips]
    total_h = sum(i.height for i in imgs) + 12 * (len(imgs) - 1)
    out = Image.new("RGB", (imgs[0].width, total_h), (255, 255, 255))
    y = 0
    for i in imgs:
        out.paste(i, (0, y))
        y += i.height + 12
    p = os.path.join(HERE, "preview", "glyph-quality.png")
    out.save(p)
    print(f"wrote {p}")


if __name__ == "__main__":
    main()
