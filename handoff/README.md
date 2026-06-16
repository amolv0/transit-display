# Editorial — Home Transit Display · Firmware Handoff

Frame-perfect implementation package for the **Editorial** layout on a
**Waveshare ESP32-S3 PhotoPainter** (800×480, 6-color Spectra E Ink).

This package is the design source of truth. It is not firmware — it's everything
a firmware agent needs to render the design pixel-accurately without guessing.

---

## What's in here

| File | Purpose |
|---|---|
| `editorial-spec.json` | **Machine-readable layout.** Absolute pixel coordinates, fonts, colors, anchors, the data model, the catchable-arrival filter, and pagination. Authoritative for *structure*. |
| `reference/editorial-page-1…4.png` | **Ground-truth renders**, exactly 800×480, containing only the 6 palette colors. Authoritative for *pixels*. Diff your output against these. |
| `reference/editorial-stale.png` | The "reconnecting" state. |
| `reference/editorial-annotated.png` | Page 1 with coordinate guide-lines overlaid — a visual index into `editorial-spec.json`. |

The live, interactive prototype (all six variants, with the Editorial source in
`variants/v1-editorial.jsx`) lives one level up in the main project if you want
to see the design move or re-render the references.

The two authorities divide cleanly: **JSON for where things go and how they're
typed; PNG for exactly how the result must look.** If they ever disagree, the
PNG wins for placement and the JSON wins for intent.

---

## The design in one paragraph

A calm wall object, not a kiosk. A narrow vertical chrome rail on the left
carries the configured **address** (read bottom-to-top), a **page indicator**
(stacked squares), and a **freshness stamp**. A single hairline divides the rail
from the content. The content is up to **three route rows**, each showing the
route badge, destination, direction, and — as the focal element — the **next
catchable arrival as a large numeral**, right-anchored, with a small `MIN`.

---

## The one idea that drives the logic: silent filtering

The display only ever shows arrivals you can physically reach.

```
catchable = arrivals.filter(minutes => minutes >= walkMinutes)
hero      = catchable[0]      // the big numeral
secondary = catchable[1]      // the "then X min" line
```

No strikethroughs, no red warnings, no "you just missed it." If a train comes in
3 minutes but the stop is a 5-minute walk, it isn't shown — the next reachable
one is. The walk time is printed small on the secondary line so the logic is
legible and trustworthy. If nothing is catchable, the hero numeral is an
em-dash `—` and the secondary line is omitted.

This is the single most important behavior to preserve. It's what makes the
object feel honest and quiet instead of anxious.

---

## Suggested firmware build sequence

1. **Panel bring-up.** Confirm the 6 palette colors map to your Spectra color
   indices (see `palette` in the JSON — verify indices against your datasheet).
   Render `reference/editorial-page-1.png` straight from an SD card / flash blob
   first to validate the panel + palette before you render anything dynamically.

2. **Bake fonts.** Inter Tight (weights 300/600/700) for display, JetBrains Mono
   (400/700) for the small labels. Bake bitmap glyph sets at the **exact pixel
   sizes** in the spec — especially the 96px/300 hero numerals, which carry the
   whole design. Render glyphs directly to black; see `rendering` notes about
   *not* nearest-color-matching antialiased grays (they tint green).

3. **Static layout pass.** Hard-code one page of sample data and render the full
   layout from `editorial-spec.json`. Diff against `editorial-page-1.png` until
   it matches. Watch the three anchors that are easy to get wrong:
   - the left-rail text is **vertical, bottom-to-top** (rotate 180° from a
     normal vertical baseline);
   - the hero numeral + `MIN` are a **right-anchored group** (right edge x=764),
     so the numeral grows leftward as it gains a digit;
   - the row separator rule is on the **bottom of bands 1 and 2 only**.

4. **Data + filter.** Wire your transit source (for SF/Bay Area: the 511.org
   real-time API). Map arrivals into the `rowSchema`, apply the catchable filter,
   then paginate at 3 rows/page.

5. **Refresh loop.** One full page per wake/refresh (6-color Spectra is
   full-refresh only, ~10–30s). Advance one page each cycle and wrap. Update the
   page indicator and the freshness stamp; show `RECONNECTING` if a fetch fails.

---

## Notes & caveats

- **Pagination cadence:** the browser prototype auto-pages every 6s. On the
  device that maps to "one page per refresh." If you keep WiFi up and page on a
  6s timer, that's fine per your note — just remember each page change is a full
  panel refresh.
- **Mono font in the references:** the reference PNGs rendered the small mono
  text with the platform `ui-monospace`, not JetBrains Mono (the prototype's CSS
  fell back). Bake JetBrains Mono for the device; the ~1px metric difference on
  those labels is immaterial.
- **Stray pixels:** the quantized references may contain a handful of stray
  palette pixels at glyph edges (artifact of capture). Treat sub-5px clusters as
  noise, not spec.
- **Address text length:** the rail comfortably fits ~12 uppercase characters
  vertically (e.g. `250 KING ST`). Longer addresses will need a smaller size or
  truncation — decide per your deployment.
```
