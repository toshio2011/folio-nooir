#!/usr/bin/env python3
"""Assert the settings recovery notice remains readable and inside the display."""

from __future__ import annotations

import csv
import re
import subprocess
import sys


def normalized(value: str) -> str:
    return re.sub(r"[^A-Z0-9]", "", value.upper())


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: assert_settings_recovery_notice_bounds.py IMAGE", file=sys.stderr)
        return 2
    image = sys.argv[1]
    size = subprocess.run(
        ["identify", "-format", "%w %h", image], check=True, capture_output=True, text=True
    )
    width, height = (int(value) for value in size.stdout.split())
    result = subprocess.run(
        ["tesseract", image, "stdout", "--psm", "6", "tsv"],
        check=True,
        capture_output=True,
        text=True,
    )
    rows = []
    for row in csv.DictReader(result.stdout.splitlines(), delimiter="\\t"):
        if row.get("level") != "5" or not row.get("text", "").strip():
            continue
        try:
            top = int(row["top"])
            left = int(row["left"])
            word_width = int(row["width"])
            word_height = int(row["height"])
            confidence = float(row["conf"])
        except (TypeError, ValueError):
            continue
        if confidence >= 10 and top >= height // 2:
            rows.append((top, left, word_width, word_height, row["text"]))
    phrase = normalized(" ".join(item[4] for item in sorted(rows)))
    required = ("RECOVERY", "PENDING", "PROFILE", "RESTORE", "SAVING")
    missing = [word for word in required if word not in phrase]
    if missing:
        print(f"Recovery notice OCR missing {missing}; observed={phrase}", file=sys.stderr)
        return 1
    margin = max(4, round(width * 0.005))
    errors = []
    for top, left, word_width, word_height, word in rows:
        token = normalized(word)
        if token not in required and token not in {"SETTINGS", "IS", "APPLY", "A", "TO"}:
            continue
        right = left + word_width
        if left < margin or right > width - margin:
            errors.append(f"{word!r} bounds=({left},{top},{right},{top + word_height})")
    if errors:
        print(f"Recovery notice text touches/clips display edge {width}x{height}: {errors}", file=sys.stderr)
        return 1
    print(f"PASS recovery notice OCR and horizontal bounds for {width}x{height}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
