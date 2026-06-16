#!/usr/bin/env python3
"""Host-side renderer that mirrors what the firmware will draw on the panel.

Renders the Editorial layout (from handoff/editorial-spec.json) at 800x480 using
the real fonts and our actual stop config, so we can vet legibility and layout on
the Mac before flashing or staging the SD card. The layout constants here are the
source the firmware renderer will mirror.

Key fix vs the design mockup: the route name is forced to a single line
(fit-then-truncate) so it can never collide with the direction line below it.
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFont

# When set, simulate the panel: no font anti-aliasing (bitmap-font look) so we can
# honestly judge small-text legibility at the 6-color, no-grayscale constraint.
PANEL_SIM = "--panel" in sys.argv

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_DISPLAY = os.path.join(HERE, "fonts", "InterTight.ttf")
FONT_MONO = os.path.join(HERE, "fonts", "JetBrainsMono.ttf")

# Spectra 6 display colors (what each index looks like on-panel).
PALETTE = {
    "black": (0, 0, 0),
    "white": (255, 255, 255),
    "yellow": (245, 197, 66),
    "red": (232, 56, 79),
    "blue": (59, 125, 216),
    "green": (76, 175, 80),
}

# Layout constants (absolute px) from editorial-spec.json.
CANVAS = (800, 480)
RAIL_TEXT_X = 28
DIVIDER_X = 76
CONTENT_L = 108
CONTENT_R = 764
REGION_TOP = 28
REGION_BOT = 452
BAND_TOPS = [28, 169.33, 310.67]
BAND_RULES_Y = [169.33, 310.67]
BADGE_SIZE = 28
NAME_X = 148
HERO_RIGHT = 764
MIN_GAP = 8

_font_cache = {}


def font(path, size, weight):
    key = (path, size, weight)
    if key not in _font_cache:
        f = ImageFont.truetype(path, size)
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            pass
        _font_cache[key] = f
    return _font_cache[key]


def tracked_width(f, text, tracking):
    if not text:
        return 0
    w = sum(f.getlength(ch) for ch in text)
    return w + tracking * (len(text) - 1)


def draw_tracked(draw, x, y, text, f, fill, tracking, anchor="la"):
    cursor = x
    for ch in text:
        draw.text((cursor, y), ch, font=f, fill=fill, anchor=anchor)
        cursor += f.getlength(ch) + tracking
    return cursor


def fit_name(name, max_w, max_size=22, min_size=15, weight=600):
    """Return (font, text) for a single-line name that fits max_w; truncate if needed."""
    for size in range(max_size, min_size - 1, -1):
        f = font(FONT_DISPLAY, size, weight)
        if tracked_width(f, name, -0.22) <= max_w:
            return f, name
    # Still too long at min size: truncate with ellipsis.
    f = font(FONT_DISPLAY, min_size, weight)
    ell = "\u2026"
    s = name
    while s and tracked_width(f, s + ell, -0.22) > max_w:
        s = s[:-1]
    return f, (s + ell if s else ell)


def draw_vertical_rail(img, draw, address, timestamp, page_idx, num_pages):
    # Address: vertical, reads bottom-to-top. Render horizontal then rotate 90 CCW.
    def vtext(text, f, tracking, size):
        w = int(tracked_width(f, text, tracking)) + 4
        h = size + 8
        tmp = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        td = ImageDraw.Draw(tmp)
        draw_tracked(td, 0, 0, text, f, PALETTE["black"], tracking, anchor="la")
        return tmp.rotate(90, expand=True)

    addr_img = vtext(address.upper(), font(FONT_DISPLAY, 11, 600), 3.52, 11)
    img.paste(addr_img, (RAIL_TEXT_X - 2, REGION_TOP), addr_img)

    ts_img = vtext(timestamp.upper(), font(FONT_MONO, 10, 400), 1.8, 10)
    img.paste(ts_img, (RAIL_TEXT_X - 2, REGION_BOT - ts_img.height), ts_img)

    # Page indicator squares, centered ~x=39, stacked above timestamp.
    sq, gap, cx = 5, 6, 39
    total_h = num_pages * sq + (num_pages - 1) * gap
    y0 = 300
    for i in range(num_pages):
        x0 = cx - sq // 2
        yy = y0 + i * (sq + gap)
        if i == page_idx:
            draw.rectangle([x0, yy, x0 + sq, yy + sq], fill=PALETTE["black"])
        else:
            draw.rectangle([x0, yy, x0 + sq, yy + sq], outline=PALETTE["black"], width=1)


def draw_band(img, draw, band_top, row):
    bt = band_top
    # Badge
    badge_color = PALETTE[row["color"]]
    bx, by = CONTENT_L, bt + 37.16
    draw.rectangle([bx, by, bx + BADGE_SIZE, by + BADGE_SIZE], fill=badge_color)
    glyph_color = PALETTE["black"] if row["color"] == "yellow" else PALETTE["white"]
    bf = font(FONT_DISPLAY, 15, 700)
    draw.text((bx + BADGE_SIZE / 2, by + BADGE_SIZE / 2), row["route"],
              font=bf, fill=glyph_color, anchor="mm")

    # Route name: single line, fit-or-truncate. Cap width so it never reaches the numeral.
    name_max_w = 430
    nf, ntext = fit_name(row["name"], name_max_w)
    draw_tracked(draw, NAME_X, bt + 38.16, ntext, nf, PALETTE["black"], -0.22, anchor="la")

    # Direction line (mono, uppercase, tracked). 12px/500 chosen for no-AA legibility.
    df = font(FONT_MONO, 12, 500)
    draw_tracked(draw, NAME_X, bt + 71.16, row["dir"].upper(), df, PALETTE["black"], 2.42, anchor="la")

    # Secondary line: "then N min · W' walk" with the minute number bolder.
    if row.get("secondary") is not None:
        sf = font(FONT_MONO, 12, 500)
        sfb = font(FONT_MONO, 12, 700)
        y = bt + 90.16
        x = draw_tracked(draw, NAME_X, y, "then ", sf, PALETTE["black"], 0.44, anchor="la")
        x = draw_tracked(draw, x, y, str(row["secondary"]), sfb, PALETTE["black"], 0.44, anchor="la")
        draw_tracked(draw, x, y, f" min \u00b7 {row['walk']}\u2032 walk", sf, PALETTE["black"], 0.44, anchor="la")

    # Hero numeral, right-anchored as a group with MIN.
    hero = row["hero"]
    mf = font(FONT_DISPLAY, 12, 600)
    min_w = tracked_width(mf, "MIN", 2.64)
    min_left = HERO_RIGHT - min_w
    baseline = bt + 110
    draw_tracked(draw, min_left, baseline, "MIN", mf, PALETTE["black"], 2.64, anchor="ls")

    hf = font(FONT_DISPLAY, 96, 300)
    htext = str(hero)
    hbbox = draw.textbbox((0, 0), htext, font=hf, anchor="ls")
    hwidth = hbbox[2] - hbbox[0]
    hero_right = min_left - MIN_GAP
    draw.text((hero_right - hwidth, baseline), htext, font=hf, fill=PALETTE["black"], anchor="ls")


def render_page(address, timestamp, page_idx, num_pages, rows, out_path):
    img = Image.new("RGB", CANVAS, PALETTE["white"])
    draw = ImageDraw.Draw(img)
    if PANEL_SIM:
        draw.fontmode = "1"  # disable text anti-aliasing (bitmap-font look)

    draw.line([DIVIDER_X, REGION_TOP, DIVIDER_X, REGION_BOT], fill=PALETTE["black"], width=1)
    for i, ry in enumerate(BAND_RULES_Y):
        if i < len(rows) - 1:
            draw.line([CONTENT_L, ry, CONTENT_R, ry], fill=PALETTE["black"], width=1)

    draw_vertical_rail(img, draw, address, timestamp, page_idx, num_pages)
    for i, row in enumerate(rows):
        draw_band(img, draw, BAND_TOPS[i], row)

    img.save(out_path)
    print(f"wrote {out_path}")


# Real stop config near 250 King St (10 route+directions -> 4 pages of 3).
# Hero/secondary minutes are sample values; live data fills these on-device.
PAGES = [
    [
        {"route": "N", "name": "Judah", "dir": "Outbound \u00b7 Ocean Beach", "color": "blue", "hero": 4, "secondary": 16, "walk": 1},
        {"route": "N", "name": "Judah", "dir": "Inbound \u00b7 Downtown", "color": "blue", "hero": 9, "secondary": 22, "walk": 1},
        {"route": "T", "name": "Third", "dir": "Northbound \u00b7 Chinatown", "color": "red", "hero": 7, "secondary": 19, "walk": 1},
    ],
    [
        {"route": "T", "name": "Third", "dir": "Southbound \u00b7 Sunnydale", "color": "red", "hero": 5, "secondary": 18, "walk": 1},
        {"route": "15", "name": "Bayview Hunters Point", "dir": "Inbound \u00b7 Downtown", "color": "green", "hero": 6, "secondary": 21, "walk": 4},
        {"route": "15", "name": "Bayview Hunters Point", "dir": "Outbound \u00b7 Bayview", "color": "green", "hero": 11, "secondary": 26, "walk": 4},
    ],
    [
        {"route": "30", "name": "Stockton", "dir": "Inbound \u00b7 Downtown", "color": "yellow", "hero": 18, "secondary": 33, "walk": 5},
        {"route": "30", "name": "Stockton", "dir": "Outbound \u00b7 Marina", "color": "yellow", "hero": 12, "secondary": 27, "walk": 5},
        {"route": "45", "name": "Union/Stockton", "dir": "Inbound \u00b7 Downtown", "color": "yellow", "hero": 8, "secondary": 23, "walk": 5},
    ],
    [
        {"route": "45", "name": "Union/Stockton", "dir": "Outbound \u00b7 Marina", "color": "yellow", "hero": 14, "secondary": 29, "walk": 5},
    ],
]

if __name__ == "__main__":
    out_dir = os.path.join(HERE, "preview")
    os.makedirs(out_dir, exist_ok=True)
    suffix = "-panel" if PANEL_SIM else ""
    for i, rows in enumerate(PAGES):
        render_page("250 King St", "Updated 10:42", i, max(4, len(PAGES)),
                    rows, os.path.join(out_dir, f"preview-page-{i+1}{suffix}.png"))
