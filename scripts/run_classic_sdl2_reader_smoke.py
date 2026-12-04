#!/usr/bin/env python3
"""Exercise Classic SDL2 reader entry, page turning, exit, and reopen per format.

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


def check_fixture(name: str, filename: str, activity: str, output: Path) -> dict[str, object]:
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

    environment = os.environ.copy()
    xdg_root = output / "xdg" / name
    xdg_config = xdg_root / "config"
    xdg_data = xdg_root / "data"
    xdg_cache = xdg_root / "cache"
    for state_dir in (xdg_config, xdg_data, xdg_cache / "mesa"):
        state_dir.mkdir(parents=True, exist_ok=True)
    environment.update(
        {
            "XDG_CONFIG_HOME": str(xdg_config),
            "XDG_DATA_HOME": str(xdg_data),
            "XDG_CACHE_HOME": str(xdg_cache),
            "MESA_SHADER_CACHE_DIR": str(xdg_cache / "mesa"),
            "CROSSPOINT_SIM_SD": str(card),
            "CROSSPOINT_SIM_INPUT_SCRIPT": (
                "5000:LEFT;6200:ENTER;13500:DOWN;19500:BACK;"
                "22500:ENTER;27500:BACK;30500:QUIT"
            ),
            "CROSSPOINT_SIM_SCREENSHOTS": (
                f"11500:{first_page};17000:{next_page};26000:{reopened}"
            ),
        }
    )

    try:
        result = subprocess.run(
            [str(SIMULATOR)],
            cwd=ROOT,
            env=environment,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=36,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        output_text = error.stdout or ""
        if isinstance(output_text, bytes):
            output_text = output_text.decode("utf-8", errors="replace")
        log_path.write_text(output_text, encoding="utf-8")
        raise RuntimeError(f"{name}: simulator exceeded 36 seconds; see {log_path}") from error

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

    for screenshot in (first_page, next_page, reopened):
        if not screenshot.is_file() or screenshot.stat().st_size < 1024:
            raise RuntimeError(f"{name}: missing or empty screenshot {screenshot.name}; see {log_path}")
    first_hash = sha256(first_page)
    next_hash = sha256(next_page)
    if first_hash == next_hash:
        raise RuntimeError(f"{name}: page-turn screenshots are byte-identical; see {log_path}")

    return {
        "format": name,
        "fixture": filename,
        "fixture_sha256": sha256(book),
        "reader_activity": activity,
        "reader_entries": enters,
        "reader_exits": exits,
        "page_turn_screenshots_differ": True,
        "screenshots": {
            first_page.name: first_hash,
            next_page.name: next_hash,
            reopened.name: sha256(reopened),
        },
        "log": log_path.name,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    arguments = parser.parse_args()

    output = arguments.output.resolve()
    if not SIMULATOR.is_file() or not os.access(SIMULATOR, os.X_OK):
        parser.error(f"Classic SDL2 simulator executable is missing: {SIMULATOR}")
    output.mkdir(parents=True, exist_ok=False)

    results = []
    for name, filename, activity in FORMATS:
        print(f"[classic-sdl2] testing {name}", flush=True)
        results.append(check_fixture(name, filename, activity, output))
        print(f"[classic-sdl2] {name}: Reader exit/reopen and page turn passed", flush=True)

    report = {
        "validation_level": "Classic SDL2 host simulator; not firmware emulation or physical validation",
        "simulator_source_pin": "4c78f3ff51b5b1e5d2f69f595dba79bc159c4c1f",
        "results": results,
    }
    report_path = output / "report.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"[classic-sdl2] all {len(results)} reading-format lifecycle checks passed", flush=True)
    print(f"[classic-sdl2] report: {report_path}", flush=True)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except RuntimeError as error:
        print(f"[classic-sdl2] ERROR: {error}", file=sys.stderr, flush=True)
        raise SystemExit(1)
