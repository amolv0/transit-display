#!/usr/bin/env python3
"""Compare small-text legibility options at the panel's real (no-AA) resolution.

Renders the two small mono lines (direction + secondary) with no anti-aliasing,
then magnifies 4x with nearest-neighbor so we see exactly which physical pixels
light up -- i.e. what baked bitmap fonts will look like on the panel. Stacks the
candidates with labels into one comparison image.
"""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_DISPLAY = os.path.join(HERE, "fonts", "InterTight.ttf")
FONT_MONO = os.path.join(HERE, "fonts", "JetBrainsMono.ttf")
BLACK, WHITE = (0, 0, 0), (255, 255, 255)
ZOOM = 4

_cache = {}


def font(path, size, weight):
    key = (path, size, weight)
    if key not in _cache:
        f = ImageFont.truetype(path, size)
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            pass
        _cache[key] = f
    return _cache[key]


def draw_tracked(draw, x, y, text, f, tracking, weight_runs=None):
    """Draw text with letter tracking, no AA. weight_runs unused here (single font)."""
    cursor = x
    for ch in text:
        draw.text((cursor, y), ch, font=f, fill=BLACK, anchor="la")
        cursor += f.getlength(ch) + tracking
    return cursor


def render_line_strip(label, mono_path, size, weight, dir_text, sec_text, width=360):
    h = 44
    img = Image.new("RGB", (width, h), WHITE)
    d = ImageDraw.Draw(img)
    d.fontmode = "1"  # no anti-aliasing
    f = font(mono_path, size, weight)
    draw_tracked(d, 2, 4, dir_text, f, 2.42)
    draw_tracked(d, 2, 22, sec_text, f, 0.44)
    # Zoom with nearest neighbor to expose the pixel grid.
    img = img.resize((width * ZOOM, h * ZOOM), Image.NEAREST)
    # Label band on top.
    out = Image.new("RGB", (img.width, img.height + 28), WHITE)
    out.paste(img, (0, 28))
    ld = ImageDraw.Draw(out)
    lf = ImageFont.truetype(FONT_DISPLAY, 18)
    ld.text((6, 4), label, font=lf, fill=BLACK)
    ld.line([0, 27, out.width, 27], fill=BLACK, width=1)
    return out


def main():
    dir_text = "INBOUND \u00b7 DOWNTOWN"
    sec_text = "then 19 min \u00b7 4\u2032 walk"
    candidates = [
        ("A  spec: 11px / 400", FONT_MONO, 11, 400),
        ("B  12px / 400", FONT_MONO, 12, 400),
        ("C  12px / 500 (medium)", FONT_MONO, 12, 500),
        ("D  13px / 500", FONT_MONO, 13, 500),
    ]
    strips = [render_line_strip(lbl, p, s, w, dir_text, sec_text) for (lbl, p, s, w) in candidates]
    total_h = sum(s.height for s in strips) + 12 * (len(strips) - 1)
    out = Image.new("RGB", (strips[0].width, total_h), WHITE)
    y = 0
    for s in strips:
        out.paste(s, (0, y))
        y += s.height + 12
    out_path = os.path.join(HERE, "preview", "legibility-compare.png")
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    out.save(out_path)
    print(f"wrote {out_path}")


if __name__ == "__main__":
    main()
