# Design Brief: Wall-Mounted Color E-Paper Transit Display

## What this is

A premium, wall-mounted ambient display that shows real-time public-transit
arrivals (San Francisco MUNI -- trains + buses) near a configured location. It
should feel like **a piece of furniture / a framed art object**, not a gadget or
a transit-kiosk screen. Think Apple Store signage or a Muji wall piece: calm,
glanceable, intentional. It hangs on a wall, always on, USB-C powered.

It's also meant to be **giftable** -- configured per recipient for their home and
the lines they care about.

## The hardware (and its hard constraints -- please design around these)

Device: **Waveshare ESP32-S3 PhotoPainter**, a 7.3" color e-paper photo frame.

- **Display: E Ink Spectra 6 (E6), 800 x 480 px, ~127 DPI, in a solid wood frame.**
- **Exactly 6 colors. Every pixel must be one of:** white, black, red, yellow,
  blue, green. No grays, no gradients, no anti-aliasing, no intermediate colors.
  (Text is effectively 1-bit black-on-white.)
- **THE BIG CONSTRAINT -- refresh:** This is full-frame-only color e-paper.
  - Every update repaints the **entire screen** and takes **~20-25 seconds**.
  - During refresh the panel **flashes/cycles through colors** (looks like a
    strobe/"seizure") -- this is inherent to how the 4-pigment color e-ink works,
    not a bug.
  - **No partial refresh. No region/line-by-line updates. No fast monochrome
    mode.** (Unlike B/W e-paper readers or Kaleido color readers, which can do
    fast partial updates. This panel trades that away for vivid saturated color.)
  - Implication: you **cannot** refresh frequently or rotate pages every few
    seconds without it flashing constantly and looking broken. The panel wants
    **infrequent, calm, full-screen updates.**
  - Power/wear: frequent full refreshes also age the panel. Fewer is better.

So the central design tension this brief is asking you to solve is below.

## The core design problem

The owner wants **comprehensive** transit info -- ideally **all** the relevant
lines and directions near them, with **current** timings -- because the value is
in seeing the whole picture at a glance ("what are all my options right now?").

But the panel can only do **slow, full-screen, flashy refreshes**, so:
- We can't smoothly rotate through many pages of lines (constant flashing).
- We can't update every 30s (constant flashing).

**How do we deliver maximal, comprehensive transit value on a display that can
only repaint fully, slowly (~20-25s), and with a visible flash -- while still
feeling calm and premium?**

We're explicitly open to rethinking the information model, layout, density,
update strategy, and interaction. Challenge our assumptions.

## What we have today (current design -- "Editorial")

A validated layout we like aesthetically (renders beautifully on the real panel):
- A narrow vertical left rail: the configured address (read bottom-to-top), a
  page-indicator, and an "UPDATED HH:MM" stamp.
- Up to **3 rows per page**, each row = a colored route badge (e.g. blue `N`, red
  `T`, green `15`, yellow `30`), the destination name, a direction line, and --
  as the hero element -- the **next arrival as a huge numeral** ("4 MIN"), with a
  small secondary line ("then 16 min · 1' walk").
- Core behavior: a **"catchable" filter** -- it only shows arrivals you can
  physically reach given the walk time to the stop (an arrival in 3 min at a
  5-min-walk stop is silently hidden; the next reachable one is shown). This is
  well-liked and should probably survive.
- We currently paginate 10 route+directions across 4 pages, rotating every ~30s
  -- which is exactly what triggers the constant flashing we're trying to escape.

The "3 big rows" density is generous/editorial. It may be too sparse for the
"show me everything" goal -- denser layouts are very much on the table.

## The data we have to work with

- Source: 511 SF Bay Area GTFS-Realtime API (arrival predictions in minutes).
- Near the owner's home (250 King St, by 4th & King Caltrain), there are ~10
  relevant route+direction pairs: N Judah (both dirs), T Third (both), 15
  Bayview Hunters Point (both), 30 Stockton (both), 45 Union/Stockton (both).
- Per line we know: route id, route color, destination/direction, the next
  several arrival times (minutes), and the walking distance/time to each stop.
- Arrival predictions realistically only need minute resolution; they shift
  gradually, not every second.

## Constraints any design must respect

- 800 x 480 px, landscape.
- Strictly the 6 palette colors; text is 1-bit black (no AA). Small text must
  survive with no anti-aliasing -- legible bitmap-friendly type.
- Fonts in use: Inter Tight (display) + JetBrains Mono (labels), but open to change.
- Full-screen refresh only, ~20-25s, with flashing. Design should **minimize how
  often a refresh is needed** and make each refresh feel intentional.
- Calm, premium, "furniture not gadget" aesthetic. Color used for meaning (route
  identity / urgency), not decoration.

## What we're asking you for

Ideas and directions (sketches/mockups welcome) for an information architecture +
update strategy that resolves the tension. Some provocations to react to:

1. Is there a **single dense, comprehensive layout** (all ~10 lines at once) that
   stays calm and legible at 800x480 with 6 colors -- so we never rotate at all,
   and only refresh occasionally when things change?
2. What's the right **update strategy** given ~20-25s flashy refreshes? (e.g.,
   refresh only when displayed values change meaningfully; refresh on a slow
   cadence; quiet hours; a deliberate "page-turn" feel.)
3. How should we **prioritize/sort** when everything can't be equally prominent --
   by soonest catchable arrival? by line? Should there be a "leaving now" focus
   zone plus a comprehensive overview?
4. How to make the **flash feel intentional** rather than broken -- is there a
   visual treatment, cadence, or framing that makes the occasional full repaint
   feel like a calm "turning of the page"?
5. Should color be used more sparingly (mostly monochrome with color only for
   urgency/identity) to keep it calm and legible?
6. Is rotation ever acceptable if it's slow and change-gated, or should we commit
   to a static comprehensive board?

Deliverable we'd love: one or more layout directions (ideally 800x480 mockups in
the 6-color palette) plus a recommended update/refresh strategy, with rationale.
```
