#!/usr/bin/env python3
"""Return success only when a named Settings row is visibly selected.

Tesseract locates the row label. A blank right-edge sample compares the row's
selection fill with adjacent list rows, avoiding assumptions about row index or
navigation event count.
"""

from __future__ import annotations

import argparse
import csv
import subprocess
import sys
from collections import defaultdict


def normalized(value: str) -> str:
    return "".join(character for character in value.upper() if character.isalnum())


def image_size(path: str) -> tuple[int, int]:
    result = subprocess.run(
        ["identify", "-format", "%w %h", path],
        check=True,
        capture_output=True,
        text=True,
    )
    width, height = (int(part) for part in result.stdout.split())
    if width < 300 or height < 500:
        raise ValueError(f"unexpected screenshot size: {width}x{height}")
    return width, height


def text_bounds(path: str, needle: str) -> tuple[int, int, int, int] | None:
    result = subprocess.run(
        ["tesseract", path, "stdout", "--psm", "6", "tsv"],
        check=True,
        capture_output=True,
        text=True,
    )
    target = normalized(needle)
    lines: dict[tuple[str, str, str, str], list[dict[str, str]]] = defaultdict(list)
    for row in csv.DictReader(result.stdout.splitlines(), delimiter="\t"):
        if row.get("level") != "5" or not row.get("text", "").strip():
            continue
        key = (row["page_num"], row["block_num"], row["par_num"], row["line_num"])
        lines[key].append(row)
    matches = []
    for words in lines.values():
        if target not in normalized(" ".join(word["text"] for word in words)):
            continue
        left = min(int(word["left"]) for word in words)
        top = min(int(word["top"]) for word in words)
        right = max(int(word["left"]) + int(word["width"]) for word in words)
        bottom = max(int(word["top"]) + int(word["height"]) for word in words)
        confidence = max(float(word["conf"]) for word in words)
        matches.append((confidence, left, top, right, bottom))
    if not matches:
        return None
    _, left, top, right, bottom = max(matches)
    return left, top, right, bottom


def mean_patch(path: str, x: int, y: int, width: int, height: int) -> float:
    size = 5
    x = max(0, min(width - size, x - size // 2))
    y = max(0, min(height - size, y - size // 2))
    result = subprocess.run(
        [
            "convert",
            path,
            "-crop",
            f"{size}x{size}+{x}+{y}",
            "+repage",
            "-colorspace",
            "gray",
            "-format",
            "%[fx:mean]",
            "info:",
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    return float(result.stdout)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("image")
    parser.add_argument("label")
    args = parser.parse_args()
    try:
        width, height = image_size(args.image)
        bounds = text_bounds(args.image, args.label)
        if bounds is None:
            return 2  # The row is not currently visible; keep navigating.
        _, top, _, bottom = bounds
        center_y = (top + bottom) // 2
        # Base list selection fills the row to the right edge. Compare a blank
        # gutter pixel against samples outside the row; OCR text cannot affect it.
        # Sample within the row's blank center-right area, before arrows and
        # toggle values. The outer edge of the display is outside the highlight.
        x = round(width * 0.72)
        offset = max(12, round(height * 0.045))
        selected = mean_patch(args.image, x, center_y, width, height)
        above = mean_patch(args.image, x, center_y - offset, width, height)
        below = mean_patch(args.image, x, center_y + offset, width, height)
        adjacent = (above + below) / 2
        if selected < adjacent - 0.15:
            return 0
        return 1
    except (OSError, subprocess.CalledProcessError, ValueError, KeyError) as error:
        print(f"Settings row selection detector failed: {error}", file=sys.stderr)
        return 3


if __name__ == "__main__":
    raise SystemExit(main())
