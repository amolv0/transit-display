#!/usr/bin/env python3
"""
Explore the 511 SFMTA GTFS-RT TripUpdates feed.

Usage:
    pip install gtfs-realtime-bindings protobuf
    export TOKEN="your-511-api-key"
    python explore_511.py

Fetches live data from api.511.org, decodes the protobuf, and prints
route/stop/arrival info for key MUNI lines.
"""

import csv
import os
import sys
import urllib.request
from datetime import datetime, timezone
from collections import defaultdict

from google.transit import gtfs_realtime_pb2

API_BASE = "https://api.511.org/Transit"
AGENCY = "SF"  # SFMTA

ROUTES_OF_INTEREST = ["N", "T", "J", "K", "L", "M", "F", "5", "30", "38", "22"]


def get_token():
    token = os.environ.get("511_OPEN_DATA_TOKEN") or os.environ.get("TOKEN_511")
    if not token:
        print("Set 511_OPEN_DATA_TOKEN or TOKEN_511 env var")
        sys.exit(1)
    return token


def fetch_trip_updates(token):
    url = f"{API_BASE}/TripUpdates?api_key={token}&agency={AGENCY}"
    req = urllib.request.Request(url)
    with urllib.request.urlopen(req) as resp:
        data = resp.read()
    feed = gtfs_realtime_pb2.FeedMessage()
    feed.ParseFromString(data)
    return feed, len(data)


def fetch_gtfs_static(token, filename):
    """Download and cache the GTFS static zip."""
    cache_dir = "/tmp/sfmta_gtfs"
    cache_file = os.path.join(cache_dir, filename)
    if os.path.exists(cache_file):
        return cache_file

    zip_path = "/tmp/sfmta_gtfs.zip"
    if not os.path.exists(zip_path):
        url = f"{API_BASE}/datafeeds?api_key={token}&operator_id={AGENCY}"
        urllib.request.urlretrieve(url, zip_path)

    if not os.path.exists(cache_dir):
        import zipfile
        with zipfile.ZipFile(zip_path) as z:
            z.extractall(cache_dir)

    return cache_file


def load_csv(path):
    with open(path) as f:
        return list(csv.DictReader(f))


def main():
    token = get_token()

    print("Fetching GTFS-RT TripUpdates from 511.org...")
    feed, raw_size = fetch_trip_updates(token)

    now = datetime.now(timezone.utc)
    ts = datetime.fromtimestamp(feed.header.timestamp, tz=timezone.utc)

    print(f"Feed timestamp: {ts.isoformat()}")
    print(f"Raw protobuf size: {raw_size:,} bytes")
    print(f"Total entities: {len(feed.entity)}")
    print()

    # Load static GTFS for names
    stops_file = fetch_gtfs_static(token, "stops.txt")
    routes_file = fetch_gtfs_static(token, "routes.txt")
    dirs_file = fetch_gtfs_static(token, "directions.txt")

    stops = {r["stop_id"]: r for r in load_csv(stops_file)}
    routes = {r["route_id"]: r for r in load_csv(routes_file)}
    directions = {(r["route_id"], int(r["direction_id"])): r["direction"]
                  for r in load_csv(dirs_file)}

    # Print route info
    print("=" * 80)
    print("ROUTE INFO (colors are official SFMTA hex)")
    print("=" * 80)
    for rid in ROUTES_OF_INTEREST:
        if rid in routes:
            r = routes[rid]
            color = f"#{r.get('route_color', 'N/A')}"
            print(f"  {rid:>5s}  {r['route_long_name']:<40s}  color={color}")
            for d in [0, 1]:
                key = (rid, d)
                if key in directions:
                    print(f"         dir={d}: {directions[key]}")

    # Collect arrivals
    print()
    print("=" * 80)
    print(f"UPCOMING ARRIVALS (next 60 min from {now.isoformat()})")
    print("=" * 80)

    for route_id in ROUTES_OF_INTEREST:
        arrivals_by_stop = defaultdict(list)

        for entity in feed.entity:
            if not entity.HasField("trip_update"):
                continue
            tu = entity.trip_update
            if tu.trip.route_id != route_id:
                continue

            direction = tu.trip.direction_id
            for stu in tu.stop_time_update:
                arr_time = None
                if stu.arrival and stu.arrival.time:
                    arr_time = stu.arrival.time
                elif stu.departure and stu.departure.time:
                    arr_time = stu.departure.time
                if arr_time is None:
                    continue

                delta_min = (arr_time - now.timestamp()) / 60
                if delta_min < -2 or delta_min > 60:
                    continue

                stop_info = stops.get(stu.stop_id, {})
                stop_name = stop_info.get("stop_name", "???")
                arrivals_by_stop[(stu.stop_id, stop_name, direction)].append(delta_min)

        if not arrivals_by_stop:
            continue

        r = routes.get(route_id, {})
        dir_names = {0: directions.get((route_id, 0), "dir0"),
                     1: directions.get((route_id, 1), "dir1")}

        print(f"\n--- {route_id}: {r.get('route_long_name', '')} (#{r.get('route_color', '')}) ---")
        for (sid, sname, d), mins in sorted(arrivals_by_stop.items(),
                                             key=lambda x: (x[0][2], min(x[1]))):
            mins_sorted = sorted(mins)[:3]
            mins_str = ", ".join(f"{m:.0f}m" for m in mins_sorted)
            print(f"  [{dir_names[d]:>12s}]  stop={sid:>6s}  "
                  f"{sname:<45s}  {mins_str}")


if __name__ == "__main__":
    main()
