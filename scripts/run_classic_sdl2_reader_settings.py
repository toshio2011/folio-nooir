#!/usr/bin/env python3
"""Validate Classic button driven Reader font settings and host restart state.

This exercises the native SDL2 simulator only. It does not execute firmware
emulation or represent physical Classic validation.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
SEED = ROOT / "tools" / "simulator-launchers" / "seed-books" / "001-archive.epub"
SIMULATOR = ROOT / ".pio" / "build" / "simulator_nooir167_x4classic" / "program"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def run_simulator(card: Path, output: Path, script: str, captures: dict[int, Path], name: str, timeout: int) -> str:
    environment = os.environ.copy()
    xdg_root = output / "xdg" / name
    xdg_config = xdg_root / "config"
    xdg_data = xdg_root / "data"
    xdg_cache = xdg_root / "cache"
    for state_dir in (xdg_config, xdg_data, xdg_cache / "mesa"):
        state_dir.mkdir(parents=True, exist_ok=True)
    environment.update(
        XDG_CONFIG_HOME=str(xdg_config),
        XDG_DATA_HOME=str(xdg_data),
        XDG_CACHE_HOME=str(xdg_cache),
        MESA_SHADER_CACHE_DIR=str(xdg_cache / "mesa"),
        CROSSPOINT_SIM_SD=str(card),
        CROSSPOINT_SIM_INPUT_SCRIPT=script,
        CROSSPOINT_SIM_SCREENSHOTS=";".join(f"{ms}:{path}" for ms, path in captures.items()),
    )
    result = subprocess.run(
        [str(SIMULATOR)], cwd=ROOT, env=environment, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT, text=True, timeout=timeout, check=False,
    )
    log = output / "logs" / f"{name}.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    log.write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{name}: simulator exited {result.returncode}; see {log}")
    for image in captures.values():
        if not image.is_file() or image.stat().st_size < 1024:
            raise RuntimeError(f"{name}: expected screenshot missing: {image}")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    if not SIMULATOR.is_file() or not os.access(SIMULATOR, os.X_OK):
        parser.error(f"Classic SDL2 simulator executable is missing: {SIMULATOR}")
    if not SEED.is_file():
        parser.error(f"EPUB fixture is missing: {SEED}")
    output.mkdir(parents=True, exist_ok=False)
    screenshots = output / "screenshots"
    screenshots.mkdir()
    card = output / "sd"
    card.mkdir()
    shutil.copyfile(SEED, card / SEED.name)

    before = screenshots / "reader-before-settings.bmp"
    size_initial = screenshots / "font-size-initial.bmp"
    size_changed = screenshots / "font-size-selected-16pt.bmp"
    after = screenshots / "reader-after-reflow.bmp"
    # The Classic keyboard maps LEFT to the page/confirm key. A short Enter
    # release opens Reader Menu; Down selects Reader Options; Enter opens the
    # Size tab. Another Down + Enter chooses 16 pt from the default 14 pt.
    first_log = run_simulator(
        card, output,
        "5000:LEFT;6200:ENTER;11000:DOWN;13500:ENTER;14100:DOWN;14700:ENTER;"
        "16000:DOWN;16600:ENTER;22500:BACK;29000:BACK;33500:QUIT",
        {12000: before, 15300: size_initial, 17300: size_changed, 25500: after},
        "settings-change", 38,
    )
    # Reader typography now belongs to ReaderPersonalizationStore. Inspect the
    # single EPUB's per-book record instead of the profile-wide settings file;
    # the latter intentionally keeps global defaults unchanged.
    reader_settings_dir = card / ".crosspoint" / "reader-books"
    settings_files = sorted(reader_settings_dir.glob("*.json")) if reader_settings_dir.is_dir() else []
    if len(settings_files) != 1:
        raise RuntimeError(
            "Reader Options should persist exactly one per-book settings record "
            f"for the seeded EPUB, found {len(settings_files)} under {reader_settings_dir}"
        )
    settings_path = settings_files[0]
    settings = json.loads(settings_path.read_text(encoding="utf-8"))
    reader_settings = settings.get("reader")
    if not isinstance(reader_settings, dict):
        raise RuntimeError("per-book settings record is missing its reader object")
    font_size = reader_settings.get("fontSize")
    if font_size != 2:
        raise RuntimeError(f"expected persisted fontSize=2 (16 pt), got {font_size!r}")
    if "Entering activity: EpubReaderMenu" not in first_log or "Entering activity: TextSettings" not in first_log:
        raise RuntimeError("button sequence did not reach Reader Menu and TextSettings")
    saved_positions = re.findall(r"Progress saved: spine=(\d+) page=(\d+)", first_log)
    if not saved_positions:
        raise RuntimeError("Reader exit did not log persisted EPUB position")
    if sha256(before) == sha256(after):
        raise RuntimeError("Reader page image did not change across the 14→16 pt reflow")
    if sha256(size_initial) == sha256(size_changed):
        raise RuntimeError("font-size UI did not change after the button selection")

    # Keep the same simulated SD directory but launch a new process. The SDL2
    # simulator restores the last book at boot; reader cache logs expose the
    # spine/page resumed by the second process.
    restarted = screenshots / "reader-after-simulator-restart.bmp"
    size_restarted = screenshots / "font-size-after-simulator-restart.bmp"
    second_log = run_simulator(
        card, output,
        "9000:ENTER;9600:DOWN;10200:ENTER;10800:DOWN;11400:ENTER;"
        "15500:QUIT",
        {9500: restarted, 12500: size_restarted},
        "simulator-restart", 20,
    )
    loads = re.findall(r"Loaded cache: (\d+), (\d+)", second_log)
    if not loads:
        raise RuntimeError("new simulator process did not log EPUB reading-position restoration")
    saved_position = tuple(map(int, saved_positions[-1]))
    restored_position = tuple(map(int, loads[-1]))
    if restored_position != saved_position:
        raise RuntimeError(
            f"reading position changed across simulator restart: saved={saved_position}, restored={restored_position}"
        )
    if "Entering activity: TextSettings" not in second_log:
        raise RuntimeError("button navigation after restart did not reopen Reader Options")
    if "Entering activity: EpubReader" not in second_log:
        raise RuntimeError("new simulator process did not reopen the last EPUB")
    if sha256(size_changed) != sha256(size_restarted):
        raise RuntimeError("Reader Size tab did not restore the selected 16 pt row after restart")

    hashes = {p.name: sha256(p) for p in screenshots.glob("*.bmp")}
    report = {
        "validation_level": "X4 Classic SDL2 host simulator; not firmware emulation or physical validation",
        "source_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "fixture": SEED.name,
        "fixture_sha256": sha256(card / SEED.name),
        "button_navigation": "Reader -> Reader Menu -> Reader Options -> Size tab",
        "font_size_before": "14 pt (default)",
        "font_size_after": "16 pt",
        "persisted_font_size_index": font_size,
        "reflow_screenshot_changed": True,
        "reflow_reading_position_saved": True,
        "restart_reopened_reader": True,
        "saved_position_spine_page": list(saved_position),
        "restored_position_spine_page": list(restored_position),
        "reader_personalization_path": ".crosspoint/reader-books/" + settings_path.name,
        "reader_personalization_schema": settings.get("schema"),
        "reader_personalization_sha256": sha256(settings_path),
        "screenshots_sha256": hashes,
        "logs": ["settings-change.log", "simulator-restart.log"],
    }
    report_path = output / "report.json"
    report_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"[classic-settings] button navigation, 14→16 pt reflow, persistence and restart passed")
    print(f"[classic-settings] report: {report_path}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RuntimeError, subprocess.TimeoutExpired, json.JSONDecodeError) as error:
        print(f"[classic-settings] ERROR: {error}", file=sys.stderr, flush=True)
        raise SystemExit(1)
