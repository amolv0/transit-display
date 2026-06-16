# Transit Display

Firmware, design specs, and support tooling for a wall-mounted San Francisco MUNI arrivals display on the Waveshare ESP32-S3 PhotoPainter 7.3" Spectra 6 e-paper frame.

The project favors a calm, always-on board over kiosk-style countdowns. It shows all configured route directions on one 800x480 screen, renders only the panel's six native colors, and refreshes sparingly because each color e-paper repaint is slow and visually noticeable.

## Repository Map

- `apps/transit/` - ESP-IDF firmware app for the PhotoPainter.
- `shared/components/` - reusable ESP-IDF components for the e-paper panel, rendering, Wi-Fi, SD storage, HTTP, I2C, and time sync.
- `design/` - design exploration, font baking, legibility tooling, and rendered previews.
- `handoff/` - original editorial layout spec and reference images.
- `handoff-board/` - final grouped-board layout spec and reference images.
- `research/` - GTFS-Realtime and 511.org API findings.
- `tools/` - host preview, live-arrival verification, and SD-card config helpers.
- `docs/PROJECT_PLAN.md` - overall implementation and product plan.

## Hardware

- Waveshare ESP32-S3 PhotoPainter
- 800x480 Spectra 6 color e-paper panel
- 16 MB flash, 8 MB octal PSRAM
- SD card with `config.json` at the card root

## Configuration

Copy `apps/transit/main/secrets.h.example` to `apps/transit/main/secrets.h` and fill in Wi-Fi credentials. That file is ignored and should stay local.

The checked-in `apps/transit/config.json` is a template. It uses `REPLACE_WITH_511_TOKEN`; generate a private SD-card copy with:

```bash
export OPEN_DATA_511_TOKEN="..."
python tools/prepare_sd_config.py
```

Copy the generated `apps/transit/sd_config.json` to the SD card root as `config.json`.

## Firmware Build

Install ESP-IDF 5.4.x, then build from the app directory:

```bash
cd apps/transit
idf.py set-target esp32s3
idf.py build
```

Flash using the normal ESP-IDF workflow for the attached PhotoPainter board.

## Python Tools

```bash
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
python tools/verify_arrivals.py
```

`tools/verify_arrivals.py` fetches the live 511 GTFS-Realtime TripUpdates feed and prints the catchable arrivals for the configured stops.

## Design Source Of Truth

The board design is intentionally constrained by the panel:

- Six colors only: white, black, red, yellow, blue, green.
- No grayscale, gradients, or anti-aliased intermediate colors.
- Full-screen refresh only, so the UI uses clock times and change-gated repainting rather than second-by-second countdowns.
- The catchable-arrival filter hides departures the viewer cannot physically reach.

Start with `handoff-board/README.md` and `handoff-board/board-spec.json` for the final layout.
