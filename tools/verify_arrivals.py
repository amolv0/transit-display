#!/usr/bin/env python3
"""
Fetch live 511 TripUpdates and print ETAs for each direction in config.json.

Usage:
    pip install gtfs-realtime-bindings protobuf
    export OPEN_DATA_511_TOKEN="..."   # already in ~/.zshrc on your Mac
    python tools/verify_arrivals.py

Optional:
    python tools/verify_arrivals.py path/to/config.json
"""

from __future__ import annotations

import json
import os
import shutil
import ssl
import subprocess
import sys
import urllib.error
import urllib.request
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

import certifi
from google.transit import gtfs_realtime_pb2

API_URL = "https://api.511.org/Transit/TripUpdates?api_key={key}&agency=SF"
DEFAULT_CONFIG = Path(__file__).resolve().parent.parent / "apps" / "transit" / "config.json"
TZ = ZoneInfo("America/Los_Angeles")


def load_config(path: Path) -> dict:
    with open(path) as f:
        return json.load(f)


def get_api_key(cfg: dict) -> str:
    key = (
        os.environ.get("511_OPEN_DATA_TOKEN")
        or os.environ.get("OPEN_DATA_511_TOKEN")
        or os.environ.get("TOKEN_511")
        or cfg.get("api_key", "")
    )
    if not key or key == "REPLACE_WITH_511_TOKEN":
        print("Set OPEN_DATA_511_TOKEN in ~/.zshrc (or api_key in config.json)", file=sys.stderr)
        sys.exit(1)
    return key


def _http_get(url: str) -> bytes:
    """Fetch URL. Falls back to curl when Python 3.14 rejects 511.org's cert chain."""
    try:
        ctx = ssl.create_default_context(cafile=certifi.where())
        with urllib.request.urlopen(url, timeout=60, context=ctx) as resp:
            return resp.read()
    except urllib.error.URLError as e:
        if shutil.which("curl") is None:
            raise SystemExit(f"HTTPS fetch failed: {e}") from e
        print("Note: using curl (Python SSL rejected 511.org cert chain)", file=sys.stderr)
        proc = subprocess.run(
            ["curl", "-sfL", "--max-time", "60", url],
            capture_output=True,
            check=False,
        )
        if proc.returncode != 0:
            err = proc.stderr.decode().strip() or f"curl exit {proc.returncode}"
            raise SystemExit(f"curl failed: {err}") from e
        return proc.stdout


def fetch_feed(api_key: str) -> gtfs_realtime_pb2.FeedMessage:
    url = API_URL.format(key=api_key)
    data = _http_get(url)
    feed = gtfs_realtime_pb2.FeedMessage()
    feed.ParseFromString(data)
    print(f"Feed: {len(data) // 1024} KB, {len(feed.entity)} entities")
    if feed.header.timestamp:
        ts = datetime.fromtimestamp(feed.header.timestamp, tz=TZ)
        print(f"Feed time: {ts:%Y-%m-%d %H:%M:%S %Z}\n")
    return feed


def collect_arrivals(feed: gtfs_realtime_pb2.FeedMessage, cfg: dict) -> dict[tuple, list[int]]:
    """Key: (route, stop_id, direction_id) -> sorted arrival unix timestamps."""
    wanted: set[tuple[str, str, int]] = set()
    for grp in cfg["groups"]:
        route = grp["route"]
        for d in grp["dirs"]:
            wanted.add((route, d["stop_id"], d["direction_id"]))

    arrivals: dict[tuple, list[int]] = {k: [] for k in wanted}

    for entity in feed.entity:
        if not entity.HasField("trip_update"):
            continue
        tu = entity.trip_update
        if not tu.HasField("trip"):
            continue
        trip = tu.trip
        route = trip.route_id
        direction = trip.direction_id if trip.HasField("direction_id") else 0

        for stu in tu.stop_time_update:
            key = (route, stu.stop_id, direction)
            if key not in arrivals:
                continue
            ts = 0
            if stu.HasField("arrival") and stu.arrival.time:
                ts = stu.arrival.time
            elif stu.HasField("departure") and stu.departure.time:
                ts = stu.departure.time
            if ts:
                arrivals[key].append(ts)

    for key in arrivals:
        arrivals[key].sort()
    return arrivals


def fmt_clock(ts: int, now: datetime) -> str:
    dt = datetime.fromtimestamp(ts, tz=TZ)
    mins = max(0, int((dt - now).total_seconds() // 60))
    return f"{dt:%-I:%M %p} ({mins} min)"


def main() -> None:
    cfg_path = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_CONFIG
    cfg = load_config(cfg_path)
    api_key = get_api_key(cfg)
    feed = fetch_feed(api_key)

    now = datetime.now(tz=TZ)
    print(f"Now: {now:%Y-%m-%d %-I:%M:%S %p %Z}\n")

    arrivals = collect_arrivals(feed, cfg)

    for grp in cfg["groups"]:
        route = grp["route"]
        print(f"[{route}] {grp['name']}")
        for d in grp["dirs"]:
            key = (route, d["stop_id"], d["direction_id"])
            walk = d["walk_min"]
            label = d["label"]
            times = arrivals.get(key, [])
            floor_ts = int(now.timestamp()) + walk * 60
            catchable = [t for t in times if t >= floor_ts]

            print(f"  {label}")
            print(f"    stop {d['stop_id']}  dir={d['direction_id']}  walk={walk} min")
            if not catchable:
                print("    next: —")
            else:
                shown = catchable[:2]
                print(f"    next:     {fmt_clock(shown[0], now)}")
                if len(shown) > 1:
                    print(f"    following: {fmt_clock(shown[1], now)}")
                raw = [t for t in times if t >= int(now.timestamp())][:3]
                if raw and raw != shown[: len(raw)]:
                    print(f"    (all upcoming: {', '.join(fmt_clock(t, now) for t in raw)})")
        print()


if __name__ == "__main__":
    main()
