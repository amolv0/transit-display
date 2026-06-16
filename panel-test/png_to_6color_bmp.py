#!/usr/bin/env python3
"""Convert an 800x480 reference PNG to a 24-bit BMP snapped to the Spectra 6 palette.

The reference renders are already quantized to the 6 palette colors, but capture
can leave a few stray pixels at glyph edges. We snap every pixel to the nearest of
the 6 exact palette colors (no dithering) so the stock PhotoPainter firmware's
nearest-color mapping has nothing ambiguous to resolve.
"""
import sys
from PIL import Image

# Spectra 6 palette (hex from editorial-spec.json; these are the only colors allowed).
PALETTE = {
    "black":  (0, 0, 0),
    "white":  (255, 255, 255),
    "yellow": (245, 197, 66),
    "red":    (232, 56, 79),
    "blue":   (59, 125, 216),
    "green":  (76, 175, 80),
}


def build_palette_image():
    pal = Image.new("P", (1, 1))
    flat = []
    for rgb in PALETTE.values():
        flat.extend(rgb)
    # Pad to 256 entries (PIL palette requires 256 RGB triples).
    flat.extend([0, 0, 0] * (256 - len(PALETTE)))
    pal.putpalette(flat)
    return pal


# The stock PhotoPainter firmware's BMP loader (EPD_SDcardBmpShakingColor) exact-matches
# pure-primary RGB values, NOT the design's display hexes. Map each design color to the
# primary encoding the firmware recognizes (which the panel then renders as its real Spectra hue).
STOCK_PRIMARY = {
    (0, 0, 0):       (0, 0, 0),        # black -> black (idx 0)
    (255, 255, 255): (255, 255, 255),  # white -> white (idx 1)
    (245, 197, 66):  (255, 255, 0),    # yellow -> pure yellow (idx 2)
    (232, 56, 79):   (255, 0, 0),      # red -> pure red (idx 3)
    (59, 125, 216):  (0, 0, 255),      # blue -> pure blue (idx 5)
    (76, 175, 80):   (0, 255, 0),      # green -> pure green (idx 6)
}


def convert(src, dst, stock=True):
    img = Image.open(src).convert("RGB")
    if img.size != (800, 480):
        print(f"WARNING: {src} is {img.size}, expected (800, 480)")
    pal = build_palette_image()
    snapped = img.quantize(palette=pal, dither=Image.Dither.NONE).convert("RGB")
    if stock:
        # Remap design palette -> pure primaries for the stock firmware loader.
        snapped = snapped.point(lambda v: v)  # ensure RGB mode materialized
        px = snapped.load()
        w, h = snapped.size
        for y in range(h):
            for x in range(w):
                px[x, y] = STOCK_PRIMARY.get(px[x, y], px[x, y])
    colors = snapped.getcolors(maxcolors=16)
    snapped.save(dst, format="BMP")
    return colors


if __name__ == "__main__":
    src, dst = sys.argv[1], sys.argv[2]
    colors = convert(src, dst)
    print(f"Wrote {dst}")
    print(f"Distinct colors ({len(colors)}):")
    for count, rgb in sorted(colors, reverse=True):
        print(f"  {rgb}  x{count}")
