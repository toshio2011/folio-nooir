#!/usr/bin/env python3
"""Seed a deterministic Bookish Recent shelf for simulator screenshots."""

from __future__ import annotations

import argparse
import json
from pathlib import Path


def seed(sd_root: Path, count: int) -> None:
    # The simulator's CROSSPOINT_SIM_SD points at the directory mapped to `/`
    # on the virtual card. Keep fixture files and `.crosspoint` at that root,
    # matching the existing X3/X4 native smoke runner.
    sd_root.mkdir(parents=True, exist_ok=True)
    state_dir = sd_root / ".crosspoint"
    state_dir.mkdir(parents=True, exist_ok=True)
    entries = []
    for index in range(1, count + 1):
        title = f"Bookish Sample {index:02d}"
        filename = f"{title}.txt"
        path = sd_root / filename
        if path.exists():
            raise FileExistsError(f"Refusing to overwrite simulator fixture: {path}")
        path.write_text(
            f"{title}\n\nSynthetic Bookish shelf visual fixture {index:02d}.\n",
            encoding="utf-8",
        )
        entries.append(
            {
                "path": f"/{filename}",
                "title": title,
                "author": f"Nooir Sample Author {index:02d}",
                "coverBmpPath": "",
                "synopsis": "Deterministic simulator-only spine sample.",
                "series": "",
                "xtcMetadataChecked": False,
                "progressPercent": 0,
                "readingSeconds": 0,
                "lastSessionSeconds": 0,
                "dailyReadingSeconds": 0,
                "dailyReadingDateKey": 0,
                "readingSessions": 0,
                "pagesTurned": 0,
            }
        )
    recent_path = state_dir / "recent.json"
    if recent_path.exists():
        raise FileExistsError(f"Refusing to overwrite simulator history fixture: {recent_path}")
    recent_path.write_text(json.dumps({"books": entries}, separators=(",", ":")) + "\n", encoding="utf-8")
    print(f"Seeded {count} deterministic recent books in {sd_root}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("sd_root", type=Path)
    parser.add_argument("--count", required=True, type=int, choices=(1, 5, 10, 20))
    args = parser.parse_args()
    seed(args.sd_root.resolve(), args.count)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
