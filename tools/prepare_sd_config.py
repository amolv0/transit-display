#!/usr/bin/env python3
"""Write config.json for the SD card, injecting api_key from ~/.zshrc env."""

import json
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TEMPLATE = ROOT / "apps" / "transit" / "config.json"
OUT = ROOT / "apps" / "transit" / "sd_config.json"


def main() -> None:
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else OUT
    key = (
        os.environ.get("OPEN_DATA_511_TOKEN")
        or os.environ.get("511_OPEN_DATA_TOKEN")
        or os.environ.get("TOKEN_511")
    )
    if not key:
        print("OPEN_DATA_511_TOKEN not set — open a new terminal or: source ~/.zshrc", file=sys.stderr)
        sys.exit(1)

    cfg = json.loads(TEMPLATE.read_text())
    cfg["api_key"] = key
    out.write_text(json.dumps(cfg, indent=2) + "\n")
    print(f"Wrote {out}")
    print("Copy to SD card root as config.json")


if __name__ == "__main__":
    main()
