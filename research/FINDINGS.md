# 511 GTFS-Realtime API Research Findings

Tested: 2026-04-20

## API Access

- **Endpoint**: `https://api.511.org/Transit/TripUpdates?api_key=KEY&agency=SF`
- **Token**: stored in `$511_OPEN_DATA_TOKEN` (in `.zshrc`)
- **Rate limit**: 60 requests per 3600 seconds (1 req/min is fine for 30s refresh with margin)
- **Response format**: Protocol Buffers (binary)
- **Response size**: ~897 KB for full SFMTA feed (all routes, all trips)
- **GTFS-RT version**: 1.0
- **Typical entity count**: ~1275 trip update entities

## Response Structure

Each entity contains a `trip_update` with:
- `trip.trip_id` -- unique trip identifier
- `trip.route_id` -- route name string (e.g., "N", "T", "30")
- `trip.direction_id` -- 0 or 1 (Outbound/Inbound or North/South)
- `stop_time_update[]` -- array of per-stop predictions:
  - `stop_id` -- numeric string (e.g., "15223")
  - `stop_sequence` -- order along route
  - `arrival.time` -- Unix timestamp of predicted arrival
  - `departure.time` -- Unix timestamp of predicted departure

## MUNI Route Colors (Official SFMTA)

These are the official `route_color` values from the GTFS static data.
On the Spectra 6 display (black, white, red, yellow, blue, green), we'll map
each to the closest available color.

| Route | Name              | Hex Color | Spectra 6 Mapping |
|-------|-------------------|-----------|-------------------|
| N     | JUDAH             | #005B95   | BLUE              |
| T     | THIRD             | #BF2B45   | RED               |
| J     | CHURCH            | #A96614   | YELLOW            |
| K     | INGLESIDE         | #437C93   | BLUE              |
| L     | TARAVAL           | #942D83   | RED               |
| M     | OCEAN VIEW        | #008547   | GREEN             |
| F     | MARKET & WHARVES  | #B49A36   | YELLOW            |
| 5     | FULTON            | #005B95   | BLUE              |
| 30    | STOCKTON          | #005B95   | BLUE              |
| 38    | GEARY             | #005B95   | BLUE              |
| 22    | FILLMORE          | #005B95   | BLUE              |

Note: Many bus routes share the same blue (#005B95). On the display, we may
want to differentiate bus pills by using green or different styling (e.g.,
rounded vs square) rather than relying only on color.

## Route Directions

| Route | dir=0      | dir=1      |
|-------|------------|------------|
| N     | Outbound   | Inbound    |
| T     | North      | South      |
| J     | Outbound   | Inbound    |
| K     | Outbound   | Inbound    |
| L     | Outbound   | Inbound    |
| M     | Outbound   | Inbound    |
| F     | Outbound   | Inbound    |
| 5     | Outbound   | Inbound    |
| 30    | Outbound   | Inbound    |
| 38    | Outbound   | Inbound    |
| 22    | Outbound   | Inbound    |

## Home Stop Config (250 King St / 4th & King)

All stops within ~50m of home. Every active route+direction pair included.
UI uses page rotation (4-5 rows per page, cycles each refresh).

| Route | Direction | stop_id | Stop Name          | Walk  | Color   | Spectra 6 |
|-------|-----------|---------|--------------------|-------|---------|-----------|
| N     | Outbound  | 15240   | King St & 4th St   | ~37m  | #005B95 | BLUE      |
| N     | Inbound   | 15239   | King St & 4th St   | ~44m  | #005B95 | BLUE      |
| T     | North     | 17166   | 4th St & King St   | ~20m  | #BF2B45 | RED       |
| T     | South     | 17397   | 4th St & King St   | ~32m  | #BF2B45 | RED       |
| 15    | Inbound   | 17167   | 3rd St & King St   | ~282m | #005B95 | BLUE      |
| 15    | Outbound  | 17168   | 3rd St & King St   | ~292m | #005B95 | BLUE      |
| 30    | Inbound   | 16516   | 4th St & Townsend  | ~373m | #005B95 | BLUE      |
| 30    | Outbound  | 16515   | 4th St & Townsend  | ~373m | #005B95 | BLUE      |
| 45    | Inbound   | 16516   | 4th St & Townsend  | ~373m | #005B95 | BLUE      |
| 45    | Outbound  | 16515   | 4th St & Townsend  | ~373m | #005B95 | BLUE      |

Walk times (approximate, at ~80m/min walking pace):
- N, T stops: <1 min walk
- 15 stops: ~3-4 min walk
- 30, 45 stops: ~5 min walk

## UI Design: Page Rotation

With 10 route+direction entries, display rotates through pages of 4-5 rows.
Each page shows:
- Route pill (colored), destination + direction, walk time, next 2 arrivals
- Footer: `Page 1/3 · Updated 2:32 PM`

Page rotation happens on each data refresh cycle (30-60s). E-paper refresh
is ~12s, so the display shows each page for the sleep interval before cycling.

Row layout:
```
[N]  Outbound    <1m walk    4 min  11 min
[T]  Chinatown    1m walk    7 min  19 min
[30] Stockton     5m walk    3 min  16 min
[45] Union St     5m walk   12 min  28 min
```

Arrival times that are within the walk time are dimmed or marked with a
warning indicator (e.g., strikethrough or lighter color) since you can't
make it in time.

## Key Stop IDs (reference: N-Judah full route)

Inbound (toward downtown):
- `15223` -- Judah/La Playa/Ocean Beach (terminus)
- `15210` -- Judah St & 34th Ave
- `15204` -- Judah St & 25th Ave
- `15200` -- Judah St & 19th Ave
- `15194` -- Judah St & 9th Ave
- `13911` -- Carl St & Cole St
- `14448` -- Duboce Ave & Church St
- `15417` -- Metro Powell Station/Downtown
- `15731` -- Metro Montgomery Station/Downtown
- `16992` -- Metro Embarcadero Station

Outbound (toward Ocean Beach):
- `17217` -- Metro Embarcadero Station
- `16994` -- Metro Montgomery Station/Outbound
- `14447` -- Duboce Ave & Church St
- `13909` -- Carl St & Cole St
- `15193` -- Judah St & 9th Ave
- `15203` -- Judah St & 25th Ave
- `15211` -- Judah St & 40th Ave
- `17219` -- Judah/La Playa/Ocean Beach (terminus)

## Static GTFS Data

Available at: `https://api.511.org/Transit/datafeeds?api_key=KEY&operator_id=SF`
Returns a ZIP containing:
- `stops.txt` -- stop_id, stop_name, lat, lon (~306 KB)
- `routes.txt` -- route_id, route_short_name, route_long_name, route_color
- `directions.txt` -- route_id, direction_id, direction (name)
- `trips.txt`, `stop_times.txt`, `shapes.txt`, etc.

## Memory Considerations for ESP32-S3

- Raw protobuf response: ~897 KB
- ESP32-S3 PhotoPainter PSRAM: 8 MB (8192 KB)
- Response fits comfortably in PSRAM with room to spare
- nanopb can decode incrementally (streaming) if needed, but with 8MB
  we can buffer the entire response and decode in place
- We only need TripUpdates, not VehiclePositions or ServiceAlerts
- Could also request per-route feeds if 511 supports it, but the full
  SFMTA feed works fine

## API Endpoints Available

- `TripUpdates` -- arrival predictions (this is what we use)
- `VehiclePositions` -- real-time vehicle locations (not needed)
- `ServiceAlerts` -- disruption alerts (could display in v2)
- `datafeeds` -- static GTFS ZIP download

## Next Steps

1. ~~Pick exact stop_ids for home config~~ DONE -- see Home Stop Config above
2. Generate nanopb C headers from gtfs-realtime.proto
3. Write ESP-IDF firmware to fetch + decode + render
4. Implement page rotation logic (track current page index, cycle on each refresh)
