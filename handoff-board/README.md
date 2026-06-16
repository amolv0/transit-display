# Grouped Board (clock times) — Home Transit Display · Firmware Handoff

Frame-perfect implementation package for the **locked all-lines board** on a
**Waveshare ESP32-S3 PhotoPainter** (800×480, 6-color Spectra E Ink).

This is the design source of truth. Not firmware — everything a firmware agent
needs to render the design pixel-accurately and refresh it correctly.

---

## What's in here

| File | Purpose |
|---|---|
| `board-spec.json` | **Machine-readable layout.** Absolute pixel coordinates, fonts, colors, anchors, the data model, the clock-time + catchable logic, and the refresh strategy. Authoritative for *structure & behavior*. |
| `reference/board-fresh.png` | **Ground-truth render**, exactly 800×480, only the 6 palette colors. Diff your output against it. |
| `reference/board-stale.png` | The "reconnecting" state (NOW stamp gains ` · RECONNECTING`). |
| `reference/board-annotated.png` | The board with coordinate guide-lines — a visual index into `board-spec.json`. |

The live, interactive prototype (`Transit Board Drafts.html`, board component in
`boards/boards-ab.jsx` → `BoardGroupedClock`) lives one level up if you want to
see it move or re-render the references.

---

## The design in one paragraph

A calm, comprehensive wall board — **all five routes, both directions each, on
screen at once**, no rotation. A header carries the configured address (left) and
a `NOW HH:MM` anchor (right). Below, five route groups in equal bands: a colored
**42×42 square badge** + route name on the left; the two directions on the right,
each showing its **next departure as a clock time (large)** and the **following
one (small)**. Color appears only in the badge.

---

## Two ideas that drive everything

**1. Clock times, not countdowns — because the panel can't refresh often.**
A countdown ("4 MIN") goes stale and *lies* between the rare repaints. An absolute
clock time ("10:46") is correct whenever it's read. So the board stays honest in
the gaps, and we can refresh seldom. Show **two** times per direction (next +
following) so a row stays useful even right after a departure leaves.

**2. Silent catchable filter.**
```
catchable = arrivals.filter(min => min >= walkMinutes)
shown     = catchable.slice(0,2).map(min => clock(now + min))
```
Only show departures you can physically reach. No strikethroughs; if none are
catchable, draw `—`. `now` comes from the device RTC/NTP.

---

## Refresh strategy (the other half of the design)

The panel does a full **~20–25s flashy repaint**, no partial mode, and frequent
refreshes age it. So repaint **rarely and only on meaningful change** —
event-driven, not on a timer:

1. Recompute predictions in the background (~every 60s) **without** repainting.
2. Repaint only when a **shown** value would change — the soonest departure in
   some direction has passed its catchable threshold (a new time must replace it),
   or a shown clock time shifted ≥ 1 min.
3. Floor the cadence (never more than once per few minutes; batch pending
   changes into one repaint). Quiet hours / refresh-on-motion overnight.

Because the times are absolute, the board is **correct between repaints** — never
"N minutes behind." That's what makes "comprehensive + static" work on this panel.

---

## ⚠️ 1-bit rendering — read before you draw text

This panel has **no gray and no anti-aliasing**. Two consequences:

- **Hierarchy is by SIZE and WEIGHT only — never opacity/tint.** (An earlier draft
  used 50%-gray for the secondary time; removed, because gray can't render here.
  The small clock time is secondary purely by being 16px vs 30px.)
- **Small text is fragile.** The 12px direction labels and 16px secondary times
  sit near the legibility floor at 127 DPI. **Do not scale a vector font and
  threshold it** — thin stems break up (you can see this in the reference PNGs,
  which are threshold-quantized browser renders, so their small text looks thinner
  and rougher than a proper render will). **Bake hinted bitmap fonts at each exact
  pixel size.** If on-device legibility is still poor, bumping the 12px labels to
  13–14px and the 16px secondary to 18px is layout-safe.

If you ever quantize an image to the palette, route low-saturation pixels to
black/white by luminance and only saturated pixels to the chroma colors — naive
nearest-RGB matching tints black text green on this palette.

---

## Suggested build sequence

1. **Panel + palette bring-up.** Confirm the 6 colors map to your Spectra indices;
   render `reference/board-fresh.png` from flash/SD to validate before going live.
2. **Bake fonts.** Inter Tight (400/500/600/700) for display, JetBrains Mono (400)
   for labels — hinted bitmaps at the exact sizes in the spec.
3. **Static layout pass.** Hard-code the sample data, render from `board-spec.json`,
   diff against `board-fresh.png`. Watch: uniform 42×42 badges at x40; route names
   single-line from x98; the two right-hand time columns (next right-edged at x690,
   following right-edged at x760); group separators on the *top* of groups 2–5.
4. **Data + clock + filter.** Wire 511 GTFS-RT → `rowSchema`, apply the catchable
   filter, compute the two clock times per direction.
5. **Event-driven refresh loop.** Implement the change-gating above; full repaint
   only when a shown value changes.
```
