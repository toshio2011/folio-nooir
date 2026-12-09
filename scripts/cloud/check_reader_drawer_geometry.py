#!/usr/bin/env python3
"""Assert Reader drawer screenshot geometry and navigation hint readability."""

import csv
import re
import subprocess
import sys
import tempfile
from collections import defaultdict


image, tsv_path, footer_text_path, selected_y_text, dark_text, profile = sys.argv[1:]
selected_y = int(selected_y_text)
dark = dark_text == "1"


def fail(message):
    raise SystemExit(message)


def normalized(text):
    return re.sub(r"[^a-z0-9]", "", text.lower())


width, height = map(
    int, subprocess.check_output(["identify", "-format", "%w %h", image], text=True).split()
)
pixels = subprocess.check_output(
    ["convert", image, "-colorspace", "Gray", "-depth", "8", "gray:-"]
)
if len(pixels) != width * height:
    fail("Could not read grayscale screenshot pixels")
min_rule = int((width - 16) * 0.70)


def longest_rule(y):
    values = pixels[y * width + 8 : y * width + width - 8]
    longest = current = 0
    for value in values:
        on_rule = value > 223 if dark else value < 32
        current = current + 1 if on_rule else 0
        longest = max(longest, current)
    return longest


rule_candidates = [
    (longest_rule(y), y)
    for y in range(height * 28 // 100, height * 90 // 100)
    if longest_rule(y) >= min_rule
]
if not rule_candidates:
    fail("Partial drawer top boundary is missing")
panel_rule = min(rule_candidates, key=lambda candidate: candidate[1])
if panel_rule[1] < height * 30 // 100:
    fail(f"Reader drawer covers too much of the reading page: panel begins at y={panel_rule[1]}")

# The approved partial sheet keeps rounded top corners in both button and touch
# profiles. A square profile draws its top border into the outer two pixels.
panel_top_left = pixels[panel_rule[1] * width + 2]
panel_top_right = pixels[panel_rule[1] * width + width - 3]
top_left_has_border = panel_top_left > 223 if dark else panel_top_left < 32
top_right_has_border = panel_top_right > 223 if dark else panel_top_right < 32
if top_left_has_border or top_right_has_border:
    fail("Reader drawer top corners are square or extend to the screen edge")

header_rule = min(
    ((run, y) for run, y in rule_candidates if y >= panel_rule[1] + 16 and y <= panel_rule[1] + height // 5),
    key=lambda candidate: candidate[1],
    default=(0, 0),
)
footer_rule = max(
    ((longest_rule(y), y) for y in range(height * 3 // 4, height * 96 // 100)),
    default=(0, 0),
)
if header_rule[0] < min_rule:
    fail(f"Header separator geometry missing: longest run={header_rule[0]}px")
if footer_rule[0] < min_rule:
    fail(f"Footer separator geometry missing: longest run={footer_rule[0]}px")
if not (panel_rule[1] < header_rule[1] < footer_rule[1] and footer_rule[1] > height * 0.75):
    fail("Header/footer separators are outside their expected screen regions")

lines = defaultdict(list)
with open(tsv_path, newline="", encoding="utf-8") as stream:
    for word in csv.DictReader(stream, delimiter="\t"):
        if word.get("level") == "5" and word.get("text", "").strip():
            key = (word["page_num"], word["block_num"], word["par_num"], word["line_num"])
            lines[key].append(word)

ocr_lines = []
for words in lines.values():
    text = " ".join(word["text"] for word in words)
    xs = [int(word["left"]) for word in words]
    ys = [int(word["top"]) for word in words]
    rights = [int(word["left"]) + int(word["width"]) for word in words]
    bottoms = [int(word["top"]) + int(word["height"]) for word in words]
    ocr_lines.append(
        {
            "text": text,
            "norm": normalized(text),
            "x": min(xs),
            "y": min(ys),
            "right": max(rights),
            "bottom": max(bottoms),
        }
    )
ocr_lines.sort(key=lambda line: (line["y"], line["x"]))
# Tesseract's full-screen pass can omit a selected row because its label is
# white on a black highlight. Re-read just that bounded row with inverted,
# thresholded pixels, then map the OCR coordinates back to the screenshot.
selected_crop_height = max(32, height // 10)
selected_crop_top = max(0, min(height - selected_crop_height, selected_y - selected_crop_height // 2))
selected_crop_filter = [] if dark else ["-negate"]
with tempfile.TemporaryDirectory(prefix="nooir-reader-row-") as temp_dir:
    crop = f"{temp_dir}/selected-row.png"
    subprocess.check_call(
        [
            "convert",
            image,
            "-crop",
            f"{width}x{selected_crop_height}+0+{selected_crop_top}",
            *selected_crop_filter,
            "-threshold",
            "50%",
            crop,
        ]
    )
    selected_tsv = subprocess.check_output(["tesseract", crop, "stdout", "--psm", "6", "tsv"], text=True)
selected_words = defaultdict(list)
for word in csv.DictReader(selected_tsv.splitlines(), delimiter="\t"):
    if word.get("level") == "5" and word.get("text", "").strip():
        key = (word["page_num"], word["block_num"], word["par_num"], word["line_num"])
        selected_words[key].append(word)
for words in selected_words.values():
    text = " ".join(word["text"] for word in words)
    line = {
        "text": text,
        "norm": normalized(text),
        "x": min(int(word["left"]) for word in words),
        "y": selected_crop_top + min(int(word["top"]) for word in words),
        "right": max(int(word["left"]) + int(word["width"]) for word in words),
        "bottom": selected_crop_top + max(int(word["top"]) + int(word["height"]) for word in words),
    }
    if "linespacing" in line["norm"] and not any("linespacing" in existing["norm"] for existing in ocr_lines):
        ocr_lines.append(line)
ocr_lines.sort(key=lambda line: (line["y"], line["x"]))
header = next((line for line in ocr_lines if "readeroptions" in line["norm"]), None)
font_size = next((line for line in ocr_lines if "readerfontsize" in line["norm"]), None)
if header is None or font_size is None:
    fail("Reader Options header or Font Size row was not OCR-readable")
tab_zone_bottom = panel_rule[1] + height * 12 // 100
tab_text = [line["norm"] for line in ocr_lines if panel_rule[1] < line["y"] < tab_zone_bottom]
missing_categories = [
    label for label in ("reader", "display", "controls")
    if not any(label in line for line in tab_text)
]
if missing_categories:
    # The normal full-frame OCR pass misses labels at the smallest supported
    # UI scale even when they remain visually readable. Re-read just the tab
    # strip at higher resolution before treating that as a geometry failure.
    tab_top = panel_rule[1]
    tab_height = max(1, tab_zone_bottom - tab_top)
    with tempfile.TemporaryDirectory(prefix="nooir-reader-tabs-") as temp_dir:
        crop = f"{temp_dir}/reader-tabs.png"
        dark_polarity = ["-negate"] if dark else []
        subprocess.check_call(
            [
                "convert",
                image,
                "-crop",
                f"{width}x{tab_height}+0+{tab_top}",
                "+repage",
                "-colorspace",
                "Gray",
                *dark_polarity,
                "-resize",
                "300%",
                "-threshold",
                "55%",
                crop,
            ]
        )
        tab_ocr = subprocess.check_output(["tesseract", crop, "stdout", "--psm", "6"], text=True)
    tab_text.extend(normalized(line) for line in tab_ocr.splitlines())
    missing_categories = [
        label for label in ("reader", "display", "controls")
        if not any(label in line for line in tab_text)
    ]
pixel_fallback_categories = []
if missing_categories:
    # The tab glyphs render at different sizes across X3/X4 and touch profiles.
    # Keep OCR as the primary label check; if OCR cannot identify a visible
    # label, verify the label-only strip has enough foreground pixels against
    # its local tab background. The icon row is above this bounded strip.
    tab_bounds = {
        "reader": (int(width * 0.06), int(width * 0.32)),
        "display": (int(width * 0.37), int(width * 0.63)),
        "controls": (int(width * 0.69), int(width * 0.97)),
    }
    label_top = panel_rule[1] + height * 5 // 100
    label_bottom = min(height, panel_rule[1] + height * 8 // 100)
    for label in list(missing_categories):
        x0, x1 = tab_bounds[label]
        samples = [
            pixels[y * width + x]
            for y in range(label_top, label_bottom)
            for x in range(x0, x1)
        ]
        if not samples:
            continue
        background = sorted(samples)[len(samples) // 2]
        foreground_pixels = sum(value < 96 for value in samples) if background > 127 else sum(
            value > 159 for value in samples
        )
        minimum_foreground_pixels = max(80, len(samples) // 50)
        if foreground_pixels >= minimum_foreground_pixels:
            pixel_fallback_categories.append(label)
            missing_categories.remove(label)
if missing_categories:
    fail("Reader category labels lack OCR or visible contrast: " + ", ".join(missing_categories))
page_text = next(
    (
        line
        for line in ocr_lines
        if line["y"] < panel_rule[1]
        and ("cloudsmoke" in line["norm"] or "cloudsimulator" in line["norm"])
    ),
    None,
)
if page_text is None:
    fail("Underlying EPUB page content is not visible above the Reader drawer")
if not (header["y"] >= panel_rule[1] + height * 6 // 100 and header["y"] < header_rule[1] and
        font_size["y"] > header_rule[1]):
    fail("Header or first settings rows cross the header boundary")
if font_size["bottom"] >= footer_rule[1]:
    fail("Font Size row crosses the footer boundary")
if not (header["bottom"] < selected_y < footer_rule[1]):
    fail("Selected row falls outside the content region")

row_tokens = (
    "readerfontfamily",
    "readerfontsize",
    "linespacing",
    "screenmargin",
    "wordspacing",
    "characterspacing",
    "textdarkness",
    "hyphenation",
    "topstatusbar",
    "bottomstatusbar",
    "readerpresets",
    "settings",
)
rows = [line for line in ocr_lines if any(token in line["norm"] for token in row_tokens)]
if len(rows) < 4:
    fail("Too few Reader setting rows were OCR-detected")
horizontal_margin = max(2, width // 100)
for row in rows:
    if row["x"] < horizontal_margin or row["right"] > width - horizontal_margin:
        fail(f"Setting row text reaches the display edge: {row['text']}")
    if row["y"] < header_rule[1] or row["bottom"] > footer_rule[1]:
        fail(f"Setting row outside content bounds: {row['text']}")
for before, after in zip(rows, rows[1:]):
    if before["bottom"] > after["y"]:
        fail(f"Setting rows overlap: {before['text']} / {after['text']}")

with open(footer_text_path, encoding="utf-8") as stream:
    footer = normalized(stream.read())
if profile in ("simulator_x4pro_touch", "simulator_picco_touch"):
    if not all(token in footer for token in ("taprowtoselect", "tapvaluetochange", "swipetoscroll", "tapoutsidetoclose")):
        fail("Touch navigation hints were not OCR-readable in the contrast-normalized crop")
else:
    if not re.search(r"up[a-z]?downselect", footer) or "okopen" not in footer or "backclose" not in footer:
        fail("Button navigation hints were not OCR-readable in the contrast-normalized crop")

print(
    f"PASS {width}x{height}: page visible above drawer top y={panel_rule[1]}, "
    f"header rule y={header_rule[1]}, "
    f"{len(rows)} non-overlapping rows, selected row y={selected_y}, "
    f"footer rule y={footer_rule[1]}, footer hints readable, "
    f"tab pixel fallback={','.join(pixel_fallback_categories) or 'none'}"
)
