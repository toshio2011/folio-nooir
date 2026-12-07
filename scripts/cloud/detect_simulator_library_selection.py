#!/usr/bin/env python3
"""Detect the selected row in the native simulator's synthetic Library list.

The focused row uses a patterned grayscale fill in a blank right-side gutter.
That signal remains readable when OCR distorts the selected filename or the
Library detail card shows metadata from a previously opened book.
"""

from __future__ import annotations

import argparse
import subprocess
import sys


ROW_CENTER_Y_FRACTIONS = (0.40625, 0.455, 0.505, 0.555, 0.605)
SELECTED_MEAN_THRESHOLD = 0.97


def image_geometry(image: str) -> tuple[int, int]:
    result = subprocess.run(
        ["identify", "-format", "%w %h", image],
        check=True,
        capture_output=True,
        text=True,
    )
    width, height = (int(value) for value in result.stdout.split())
    return width, height


def gutter_mean(image: str, width: int, height: int, row: int, touch: bool) -> float:
    # The SDL Library has a stable five-row synthetic fixture viewport. Scale
    # probe dimensions with the captured image so alternate simulator sizes
    # preserve the same sample area.
    scale = min(width / 480.0, height / 800.0)
    # Touch library rows use wider labels than the button-only layout. Probe
    # the far-right blank edge there so long filenames cannot look like a
    # second selected row.
    crop_width = max(1, round((10 if touch else 30) * scale))
    crop_height = max(1, round(15 * scale))
    x = max(0, width - round((40 if touch else 55) * scale))
    y = round(ROW_CENTER_Y_FRACTIONS[row] * height) - crop_height // 2
    y = max(0, min(height - crop_height, y))
    result = subprocess.run(
        [
            "convert",
            image,
            "-crop",
            f"{crop_width}x{crop_height}+{x}+{y}",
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
    parser.add_argument("image", help="captured SDL simulator Library screenshot")
    parser.add_argument(
        "--touch",
        action="store_true",
        help="sample the blank edge of wider touchscreen Library rows",
    )
    args = parser.parse_args()

    try:
        width, height = image_geometry(args.image)
        if width < 300 or height < 500:
            raise ValueError(f"unexpected simulator screenshot dimensions: {width}x{height}")
        means = [gutter_mean(args.image, width, height, row, args.touch) for row in range(5)]
        selected = [index for index, mean in enumerate(means) if mean < SELECTED_MEAN_THRESHOLD]
        if len(selected) != 1:
            formatted = ",".join(f"{mean:.4f}" for mean in means)
            raise ValueError(f"expected one selected Library row; gutter means were [{formatted}]")
        print(selected[0] + 1)
        return 0
    except (OSError, subprocess.CalledProcessError, ValueError) as error:
        print(f"Library selection detection failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
