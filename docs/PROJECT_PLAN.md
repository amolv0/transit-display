# Transit Display Project Plan

## Goal

Build a public, reproducible personal project for a calm wall-mounted transit display: a Waveshare ESP32-S3 PhotoPainter firmware app, design source files, reference renders, and tooling for validating San Francisco MUNI arrivals from the 511 GTFS-Realtime feed.

## Product Direction

- Show all configured route directions on a single grouped board instead of rotating pages.
- Prefer absolute clock times over countdowns so the display remains truthful between slow e-paper refreshes.
- Apply the catchable-arrival filter before rendering so impossible departures are silently omitted.
- Refresh only when shown values materially change, with a floor between full-panel repaints.
- Preserve the six-color Spectra 6 palette exactly and render text as crisp 1-bit glyphs.

## Implementation Shape

- `handoff-board/board-spec.json` is the final layout contract for the comprehensive board.
- `design/` contains the exploration tools, font baking scripts, and preview renders that inform the firmware renderer.
- `shared/components/render_core/` renders the grouped board directly into the e-paper framebuffer.
- `apps/transit/components/transit_data/` loads SD-card config, parses GTFS-Realtime TripUpdates, applies catchability rules, and decides whether a repaint is due.
- `apps/transit/main/` wires Wi-Fi, SD config, live fetches, rendering, and panel refresh into the ESP-IDF application.

## Public Repository Hygiene

- Keep Wi-Fi credentials in `apps/transit/main/secrets.h`, which is ignored.
- Keep private 511 tokens out of Git; generate local SD-card config with `tools/prepare_sd_config.py`.
- Do not commit ESP-IDF build directories, local virtualenvs, generated `sdkconfig`, duplicate zip bundles, or factory firmware binaries.
- Commit design references, board specs, font assets, and panel-test bitmaps because they are part of the project source of truth.

## Near-Term Work

1. Build and flash the current firmware on the PhotoPainter.
2. Compare `tools/host_preview.c` output against `handoff-board/reference/board-fresh.png`.
3. Validate the live 511 feed with `tools/verify_arrivals.py` before running on-device.
4. Tune bitmap font sizes only if hardware legibility differs from the reference renders.
5. Add a small hardware bring-up note after the first clean end-to-end flash.
