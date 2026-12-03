#!/usr/bin/env python3
"""Compare Classic SDL2 Reader rendering with built-in and static OTF/CFF fonts.

The simulator is host execution only. The CFF profile does not build or write
ESP firmware and does not represent physical Classic display validation.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BOOK = ROOT / "tools/simulator-launchers/seed-books/001-archive.epub"
FONT = ROOT / "lib/EpdFont/builtinFonts/source/OpenDyslexic/OpenDyslexic-Regular.otf"
DEFAULT_SIMULATOR = ROOT / ".pio/build/simulator_nooir167_x4classic_cff/program"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def execute(simulator: Path, card: Path, output: Path, label: str) -> tuple[str, dict[str, str]]:
    shots = output / "screenshots"
    shots.mkdir(parents=True)
    first, turned, reopened = (shots / f"{label}-{suffix}.bmp" for suffix in ("first", "turned", "reopened"))
    env = os.environ.copy()
    env.update({
        "CROSSPOINT_SIM_SD": str(card),
        "CROSSPOINT_SIM_INPUT_SCRIPT": "3000:ENTER;11500:DOWN;17500:BACK;20500:ENTER;25500:BACK;28500:QUIT",
        "CROSSPOINT_SIM_SCREENSHOTS": f"9500:{first};15000:{turned};24000:{reopened}",
    })
    result = subprocess.run([str(simulator)], cwd=ROOT, env=env, text=True,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=40, check=False)
    (output / f"{label}.log").write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{label}: simulator exited {result.returncode}")
    for image in (first, turned, reopened):
        if not image.is_file() or image.stat().st_size < 1024:
            raise RuntimeError(f"{label}: missing screenshot {image.name}")
    reader_entries = result.stdout.count("Entering activity: EpubReader")
    reader_exits = result.stdout.count("Exiting activity: EpubReader")
    if reader_entries < 2 or reader_exits < 2:
        events = [line for line in result.stdout.splitlines()
                  if "activity:" in line or "Progress saved:" in line]
        raise RuntimeError(
            f"{label}: Reader exit/reopen sequence did not complete twice "
            f"(entries={reader_entries}, exits={reader_exits}); events:\n"
            + "\n".join(events[-60:])
        )
    hashes = {p.name: sha256(p) for p in (first, turned, reopened)}
    if hashes[first.name] == hashes[turned.name]:
        raise RuntimeError(f"{label}: page turn did not change rendered pixels")
    return result.stdout, hashes


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--simulator", type=Path, default=DEFAULT_SIMULATOR)
    args = ap.parse_args()
    simulator = args.simulator.resolve()
    if not simulator.is_file() or not os.access(simulator, os.X_OK):
        ap.error(f"Classic CFF SDL2 simulator is missing or not executable: {simulator}")
    if not BOOK.is_file() or not FONT.is_file():
        ap.error("tracked EPUB or OpenDyslexic static OTF fixture is missing")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    runs: dict[str, dict[str, object]] = {}
    logs: dict[str, str] = {}
    for label, family in (("builtin", ""), ("cff", "OpenDyslexic")):
        card = output / "sd" / label
        card.mkdir(parents=True)
        shutil.copy2(BOOK, card / BOOK.name)
        settings_dir = card / ".crosspoint"
        settings_dir.mkdir()
        settings = {"fontFamily": 0, "fontSize": 2, "orientation": 0, "fadingFix": 1,
                    "sleepScreen": 3, "sleepTimeout": 10, "sdFontFamilyName": family}
        (settings_dir / "settings.json").write_text(json.dumps(settings) + "\n")
        (settings_dir / "recent.json").write_text(
            json.dumps({"books": [{"path": f"/{BOOK.name}"}]}) + "\n"
        )
        if label == "cff":
            for root in (".fonts", "fonts"):
                font_dir = card / root / "OpenDyslexic"
                font_dir.mkdir(parents=True)
                shutil.copy2(FONT, font_dir / FONT.name)
        log, hashes = execute(simulator, card, output / label, label)
        logs[label] = log
        runs[label] = {"screenshots_sha256": hashes, "reader_entries": log.count("Entering activity: EpubReader"),
                       "reader_exits": log.count("Exiting activity: EpubReader")}
    if "Found family: OpenDyslexic" not in logs["cff"] or "Loaded scalable family=OpenDyslexic" not in logs["cff"]:
        excerpt = "\n".join(logs["cff"].splitlines()[-80:])
        raise RuntimeError("Classic Reader did not discover and load the selected static OTF/CFF family.\n" + excerpt)
    # The first EPUB page is its cover, so it intentionally contains no body
    # text and can be pixel-identical across font families. Compare the next
    # page, which contains Reader text rendered by the selected font.
    builtin_hash = runs["builtin"]["screenshots_sha256"]["builtin-turned.bmp"]
    cff_hash = runs["cff"]["screenshots_sha256"]["cff-turned.bmp"]
    if builtin_hash == cff_hash:
        raise RuntimeError("CFF-selected Reader rendering is pixel-identical to built-in font output")
    report = {
        "validation_level": "X4 Classic SDL2 host simulator; not firmware QEMU or physical hardware",
        "simulator_sha256": sha256(simulator),
        "fixture_sha256": sha256(BOOK),
        "static_otf_cff_sha256": sha256(FONT),
        "checks": {"reader_loaded_cff_family": True, "render_differs_from_builtin": True,
                   "page_turn_changes_pixels": True, "reader_exit_reopen": True},
        "runs": runs,
        "firmware_writes": "not performed",
    }
    (output / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"passed": True, "output": str(output), "checks": report["checks"]}))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RuntimeError, subprocess.TimeoutExpired) as e:
        print(f"[classic-cff] ERROR: {e}", file=sys.stderr, flush=True)
        raise SystemExit(1)
