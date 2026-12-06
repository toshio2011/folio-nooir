#!/usr/bin/env python3
"""Assert the Reader action menu is a page-preserving partial overlay."""

import csv
import re
import subprocess
import sys
import tempfile
from collections import defaultdict

image, tsv_path, profile = sys.argv[1:4]
expected_dark = sys.argv[4] == "1" if len(sys.argv) > 4 else None


def fail(message):
    raise SystemExit(message)


def normalized(text):
    return re.sub(r"[^a-z0-9]", "", text.lower())


width, height = map(
    int, subprocess.check_output(["identify", "-format", "%w %h", image], text=True).split()
)
pixels = subprocess.check_output(["convert", image, "-colorspace", "Gray", "-depth", "8", "gray:-"])
if len(pixels) != width * height:
    fail("Could not read grayscale action-menu screenshot")

# Infer the overlay paper polarity from a quiet region inside its lower half.
# Looking for either black or white pixels makes every bilevel row look like a
# separator and can mistake the Reader's page rule for the sheet edge.
sample = [
    pixels[y * width + x]
    for y in range(height * 45 // 100, height * 72 // 100)
    for x in range(width // 4, width * 3 // 4)
]
dark_paper = sum(value < 128 for value in sample) > len(sample) // 2
ink_is_light = dark_paper
if expected_dark is not None and dark_paper != expected_dark:
    fail(
        "Reader action-menu paper polarity does not match the requested mode: "
        f"expected {'dark' if expected_dark else 'light'} paper"
    )


def longest_panel_rule(y):
    longest = current = 0
    for value in pixels[y * width + 8 : y * width + width - 8]:
        on_rule = value > 223 if ink_is_light else value < 32
        current = current + 1 if on_rule else 0
        longest = max(longest, current)
    return longest


minimum_rule = int((width - 16) * 0.7)
candidates = [
    (longest_panel_rule(y), y)
    for y in range(height * 30 // 100, height * 80 // 100)
    if longest_panel_rule(y) >= minimum_rule
]
if not candidates:
    fail("Reader action-menu panel boundary is missing")
panel_rule = min(candidates, key=lambda candidate: candidate[1])[1]
if panel_rule < height * 30 // 100:
    fail(f"Reader action menu obscures too much page content: panel begins at y={panel_rule}")

lines = defaultdict(list)
with open(tsv_path, newline="", encoding="utf-8") as stream:
    for word in csv.DictReader(stream, delimiter="\t"):
        if word.get("level") == "5" and word.get("text", "").strip():
            key = (word["page_num"], word["block_num"], word["par_num"], word["line_num"])
            lines[key].append(word)

ocr_lines = []
for words in lines.values():
    text = " ".join(word["text"] for word in words)
    label_words = [
        word
        for word in words
        if normalized(word["text"]) in {"select", "chapter", "reader", "options", "bookmark", "dictionary"}
    ]
    if not label_words:
        label_words = words
    ocr_lines.append(
        {
            "text": text,
            "norm": normalized(text),
            "x": min(int(word["left"]) for word in words),
            "label_x": min(int(word["left"]) for word in label_words),
            "right": max(int(word["left"]) + int(word["width"]) for word in words),
            "y": min(int(word["top"]) for word in label_words),
            "bottom": max(int(word["top"]) + int(word["height"]) for word in label_words),
        }
    )

page = next(
    (
        line
        for line in ocr_lines
        if line["y"] < panel_rule
        # Use the Reader page body as its fingerprint. The book-title header is
        # also rendered inside the overlay and must not satisfy this check.
        and ("cloudsimulator" in line["norm"] or "textisusedbynative" in line["norm"])
    ),
    None,
)
if page is None:
    fail("Underlying reading page is not visible above the action menu")
side_gutter_leaks = [
    line
    for line in ocr_lines
    if panel_rule < line["y"] < height * 82 // 100
    and line["x"] < width // 20
    and ("cloudsimulator" in line["norm"] or "textisusedbynative" in line["norm"])
]
if side_gutter_leaks:
    fail("Reader page text leaks beside the action-menu sheet: " + side_gutter_leaks[0]["text"])
menu_rows = [
    line
    for line in ocr_lines
    if line["y"] > panel_rule
    and any(token in line["norm"] for token in ("selectchapter", "readeroptions", "bookmark", "dictionary"))
]
if len(menu_rows) < 2:
    fail("Reader action menu did not expose at least two readable actions")
menu_rows.sort(key=lambda line: line["y"])
if any(
    line["label_x"] < max(2, width // 100) or line["right"] > width - 2 or line["bottom"] >= height
    for line in menu_rows
):
    fail("Reader action text is clipped at the panel edges")
if any(before["bottom"] > after["y"] for before, after in zip(menu_rows, menu_rows[1:])):
    fail("Reader action rows overlap")

if profile in ("simulator_x4", "simulator_x3"):
    footer_top = height * 82 // 100
    footer_height = height - footer_top
    with tempfile.TemporaryDirectory(prefix="nooir-reader-menu-footer-") as temp_dir:
        crop = f"{temp_dir}/footer.png"
        subprocess.check_call(
            ["convert", image, "-crop", f"{width}x{footer_height}+0+{footer_top}",
             "+repage", "-resize", "200%", crop]
        )
        footer = normalized(
            subprocess.check_output(["tesseract", crop, "stdout", "--psm", "6"], text=True)
        )
    for expected in ("back", "select", "up", "down"):
        if expected not in footer:
            fail(f"Button navigation hint is not OCR-readable: {expected}")

print(
    f"PASS {width}x{height}: page content above action overlay y={panel_rule}; "
    f"{len(menu_rows)} readable, non-overlapping actions; profile={profile}"
)
