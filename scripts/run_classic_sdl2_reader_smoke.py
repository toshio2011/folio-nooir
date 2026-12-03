#!/usr/bin/env python3
"""Exercise S3 SDL2 reader entry, page turning, exit, and reopen per format.

This uses only the repository's generated simulator fixtures plus one synthetic
plain-text book. It launches the native host simulator; it does not execute or
flash an ESP32 firmware image.
"""

from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import json


ROOT = Path(__file__).resolve().parents[1]
SEEDS = ROOT / "tools" / "simulator-launchers" / "seed-books"
SIMULATOR = ROOT / ".pio" / "build" / "simulator_nooir167_x4classic" / "program"
FORMATS = (
    ("epub", "001-archive.epub", "EpubReader"),
    ("txt", "synthetic-multipage.txt", "TxtReader"),
    ("xtc", "500-original-manga.xtc", "XtcReader"),
    ("xtch", "501-original-manga-high-quality.xtch", "XtcReader"),
    ("cbz", "502-original-manga.cbz", "CbzReader"),
)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def synthetic_text() -> bytes:
    paragraphs = [
        f"Synthetic TXT reading fixture, paragraph {index:03d}. "
        "This original sentence provides enough wrapped content for multiple "
        "Classic reader pages and a deterministic page-turn check."
        for index in range(1, 161)
    ]
    return ("\n\n".join(paragraphs) + "\n").encode("utf-8")


def check_fixture(name: str, filename: str, activity: str, output: Path, program: Path, picco: bool) -> dict[str, object]:
    source = SEEDS / filename
    if name == "txt":
        source = output / "synthetic-text-source" / filename
        source.parent.mkdir(parents=True, exist_ok=True)
        source.write_bytes(synthetic_text())
    elif not source.is_file():
        raise RuntimeError(f"required generated simulator fixture is missing: {source.name}")

    card = output / "sd" / name
    card.mkdir(parents=True, exist_ok=False)
    book = card / filename
    shutil.copyfile(source, book)

    screenshots = output / "screenshots"
    screenshots.mkdir(parents=True, exist_ok=True)
    first_page = screenshots / f"{name}-first-page.bmp"
    next_page = screenshots / f"{name}-after-page-turn.bmp"
    reopened = screenshots / f"{name}-after-reopen.bmp"
    log_path = output / "logs" / f"{name}.log"
    log_path.parent.mkdir(parents=True, exist_ok=True)

    touch_page = screenshots / f"{name}-after-touch-turn.bmp"
    if picco:
        input_script = (
            "6500:TAP:0.16,0.04,150;7900:ENTER;15000:DOWN;"
            "20000:TAP:0.80,0.50,150;31000:TAP:0.80,0.50,150;"
            "39000:SWIPE:0.50,0.98,0.50,0.55;45000:TAP:0.80,0.50,150;"
            "57000:SWIPE:0.50,0.98,0.50,0.55;62000:QUIT"
        )
        screenshot_script = f"32500:{first_page};35000:{next_page};37500:{touch_page};55000:{reopened}"
    else:
        input_script = "3000:LEFT;4200:ENTER;11500:DOWN;17500:BACK;20500:ENTER;25500:BACK;28500:QUIT"
        screenshot_script = f"9500:{first_page};15000:{next_page};24000:{reopened}"

    environment = os.environ.copy()
    environment.update(
        {
            "CROSSPOINT_SIM_SD": str(card),
            "CROSSPOINT_SIM_INPUT_SCRIPT": input_script,
            "CROSSPOINT_SIM_SCREENSHOTS": screenshot_script,
        }
    )

    timeout = 78 if picco else 36
    try:
        result = subprocess.run(
            [str(program)],
            cwd=ROOT,
            env=environment,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=timeout,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        output_text = error.stdout or ""
        if isinstance(output_text, bytes):
            output_text = output_text.decode("utf-8", errors="replace")
        log_path.write_text(output_text, encoding="utf-8")
        raise RuntimeError(f"{name}: simulator exceeded {timeout} seconds; see {log_path}") from error

    log_path.write_text(result.stdout, encoding="utf-8")
    if result.returncode != 0:
        raise RuntimeError(f"{name}: simulator exited with {result.returncode}; see {log_path}")

    enter_marker = f"Entering activity: {activity}"
    exit_marker = f"Exiting activity: {activity}"
    enters = result.stdout.count(enter_marker)
    exits = result.stdout.count(exit_marker)
    if enters < 2 or exits < 2:
        raise RuntimeError(
            f"{name}: expected Reader entry and exit twice; got entries={enters}, exits={exits}; "
            f"see {log_path}"
        )

    traces = (first_page, next_page, touch_page, reopened) if picco else (first_page, next_page, reopened)
    for screenshot in traces:
        if not screenshot.is_file() or screenshot.stat().st_size < 1024:
            raise RuntimeError(f"{name}: missing or empty screenshot {screenshot.name}; see {log_path}")
    first_hash = sha256(first_page)
    next_hash = sha256(next_page)
    if first_hash == next_hash:
        raise RuntimeError(f"{name}: page-turn screenshots are byte-identical; see {log_path}")

    if picco and sha256(touch_page) == next_hash:
        raise RuntimeError(f"{name}: touch page-turn screenshots are byte-identical; see {log_path}")

    return {
        "format": name,
        "fixture": filename,
        "fixture_sha256": sha256(book),
        "reader_activity": activity,
        "reader_entries": enters,
        "reader_exits": exits,
        "page_turn_screenshots_differ": True,
        "input_script": input_script,
        "screenshots": {screenshot.name: sha256(screenshot) for screenshot in traces},
        "log": log_path.name,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--picco", action="store_true")
    arguments = parser.parse_args()

    output = arguments.output.resolve()
    program = ROOT / ".pio/build/simulator_nooir167_picco/program" if arguments.picco else SIMULATOR
    device = "Picco" if arguments.picco else "Classic"
    label = device.lower() + "-sdl2"
    if not program.is_file() or not os.access(program, os.X_OK):
        parser.error(f"{device} SDL2 simulator executable is missing: {program}")
    output.mkdir(parents=True, exist_ok=False)

    results = []
    for name, filename, activity in FORMATS:
        print(f"[{label}] testing {name}", flush=True)
        results.append(check_fixture(name, filename, activity, output, program, arguments.picco))
        print(f"[{label}] {name}: Reader exit/reopen and page turn passed", flush=True)

    report = {
        "validation_level": f"{device} SDL2 host simulator; not firmware emulation or physical validation",
        "simulator_source_pin": (
            "20ded4de6e6573f03b53f60b88e08b4c1059ce4d" if arguments.picco
            else "4c78f3ff51b5b1e5d2f69f595dba79bc159c4c1f"
        ),
        "results": results,
    }
    report_path = output / "report.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"[{label}] all {len(results)} reading-format lifecycle checks passed", flush=True)
    print(f"[{label}] report: {report_path}", flush=True)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except RuntimeError as error:
        print(f"[s3-sdl2] ERROR: {error}", file=sys.stderr, flush=True)
        raise SystemExit(1)
