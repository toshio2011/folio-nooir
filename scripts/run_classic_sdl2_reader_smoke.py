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
import re
import shutil
import subprocess
import sys
import json
import zipfile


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


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def configured_simulator_pin(picco: bool) -> str:
    """Report the simulator commit inherited by the selected build profile."""
    config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
    section = "env:simulator_nooir167_picco" if picco else "simulator_x4_s3"
    section_match = re.search(
        rf"^\[{re.escape(section)}\](.*?)(?=^\[|\Z)", config, re.MULTILINE | re.DOTALL
    )
    if not section_match:
        raise RuntimeError(f"PlatformIO simulator profile is missing: [{section}]")
    pin_match = re.search(
        r"^\s*simulator=https://github\.com/crosspoint-reader/crosspoint-simulator\.git#([0-9a-f]{40})\s*$",
        section_match.group(1),
        re.MULTILINE,
    )
    if not pin_match:
        raise RuntimeError(f"simulator source pin is missing from [{section}]")
    return pin_match.group(1)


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
    switch_settings = card / ".crosspoint" / "settings.json"
    if picco:
        switch_settings.parent.mkdir(parents=True, exist_ok=True)
        switch_settings.write_text(
            json.dumps({
                "fontFamily": 0,
                "fontSize": 2,
                "sleepScreen": 3,
                "sleepTimeout": 2,
                "orientation": 0,
                "fadingFix": 1,
                "touchReaderControls": 0,
                "readerSwipeDownFrontlight": 1,
                "readerSwipeUpMenu": 1,
                "slideSwitchAction": 3,
            }) + "\n",
            encoding="utf-8",
        )

    screenshots = output / "screenshots"
    screenshots.mkdir(parents=True, exist_ok=True)
    first_page = screenshots / f"{name}-first-page.bmp"
    next_page = screenshots / f"{name}-after-page-turn.bmp"
    reopened = screenshots / f"{name}-after-reopen.bmp"
    log_path = output / "logs" / f"{name}.log"
    log_path.parent.mkdir(parents=True, exist_ok=True)

    touch_page = screenshots / f"{name}-while-touch-locked.bmp"
    unlocked_page = screenshots / f"{name}-after-switch-unlock.bmp"
    frontlight_panel = screenshots / "frontlight-panel.bmp"
    cbz_page_hashes: set[str] | None = None
    cbz_page_count: int | None = None
    if name == "cbz":
        with zipfile.ZipFile(book) as archive:
            page_names = [
                path for path in archive.namelist()
                if path.lower().endswith((".jpg", ".jpeg", ".png", ".webp"))
            ]
            cbz_page_count = len(page_names)
            cbz_page_hashes = {sha256_bytes(archive.read(path)) for path in page_names}
        if cbz_page_count < 2 or len(cbz_page_hashes) < 2:
            raise RuntimeError(f"{name}: fixture must contain at least two distinct page images")

    if picco and name == "cbz":
        input_script = (
            # The first tab touch can arrive during the simulator's idle-wake
            # transition. Repeat this idempotent Library-tab tap before the
            # Confirm so a missed first touch does not strand the case on Home.
            "4500:SWITCH_OFF;6500:TAP:0.16,0.04,150;8500:TAP:0.16,0.04,150;10000:ENTER;15000:DOWN;"
            "20000:TAP:0.80,0.50,150;27000:SWITCH_ON;31000:TAP:0.80,0.50,150;"
            "35000:SWIPE:0.50,0.55,0.50,0.98;37000:SWIPE:0.05,0.50,0.50,0.50;"
            # Picco's SDL2 board model has no dedicated Back key; use the
            # existing Reader edge gesture for scripted close/reopen coverage.
            "39000:SWIPE:0.50,0.98,0.50,0.55;45000:ENTER;"
            "51000:TAP:0.80,0.50,150;63000:SWIPE:0.50,0.98,0.50,0.55;70000:QUIT"
        )
        screenshot_script = f"14000:{first_page};18000:{next_page};23000:{touch_page};34000:{unlocked_page};36000:{frontlight_panel};56000:{reopened}"
    elif picco:
        input_script = (
            # The first tab touch can arrive during the simulator's idle-wake
            # transition. Repeat this idempotent Library-tab tap before the
            # Confirm so a missed first touch does not strand the case on Home.
            "4500:SWITCH_OFF;6500:TAP:0.16,0.04,150;8500:TAP:0.16,0.04,150;10000:ENTER;15000:DOWN;"
            "20000:TAP:0.80,0.50,150;27000:SWITCH_ON;31000:TAP:0.80,0.50,150;"
            "35000:SWIPE:0.50,0.55,0.50,0.98;37000:SWIPE:0.05,0.50,0.50,0.50;"
            "39000:SWIPE:0.50,0.98,0.50,0.55;45000:ENTER;"
            "51000:TAP:0.80,0.50,150;63000:SWIPE:0.50,0.98,0.50,0.55;70000:QUIT"
        )
        screenshot_script = f"14000:{first_page};18000:{next_page};23000:{touch_page};34000:{unlocked_page};36000:{frontlight_panel};56000:{reopened}"
    else:
        render_ready = {
            "epub": "Page render",
            "txt": "Restored and freed BW buffer chunks",
            "xtc": "Rendered page",
            # XTCH's SDL2 path restores its temporary BW frame but does not
            # emit the later XTR completion line observed for 1-bit XTC.
            "xtch": "Restored and freed BW buffer chunks",
            "cbz": "page_ready page=",
        }[name]
        page_turn_ready = "page_ready page=2" if name == "cbz" else render_ready
        # Synchronize every action and capture to observed activity/render logs.
        # Boot is an input-gated splash on these simulator profiles: send the
        # baseline LEFT transition after observing Boot, then wait for the
        # library before opening a book.
        input_script = (
            "0:WAIT:Entering activity: Boot;300:LEFT;0:WAIT:Entering activity: (Home|RecentBooks);300:ENTER;"
            f"0:WAIT:Entering activity: {activity};0:WAIT:{render_ready};"
            f"0:SHOT:{first_page};300:DOWN;500:WAIT:{page_turn_ready};0:SHOT:{next_page};"
            "300:BACK;0:WAIT:Entering activity: RecentBooks;300:ENTER;"
            f"0:WAIT:Entering activity: {activity};0:WAIT:{render_ready};0:SHOT:{reopened};"
            f"300:BACK;0:WAIT:Exiting activity: {activity};300:QUIT"
        )
        screenshot_script = ""

    environment = os.environ.copy()
    xdg_root = output / "xdg" / name
    runtime_dir = xdg_root / "runtime"
    xdg_config = xdg_root / "config"
    xdg_data = xdg_root / "data"
    xdg_cache = xdg_root / "cache"
    xdg_state = xdg_root / "state"
    for state_dir in (xdg_config, xdg_data, xdg_cache / "mesa", xdg_state, runtime_dir):
        state_dir.mkdir(parents=True, exist_ok=True)
    runtime_dir.chmod(0o700)
    environment["MESA_SHADER_CACHE_DIR"] = str(xdg_cache / "mesa")
    environment.update(
        {
            "CROSSPOINT_SIM_SD": str(card),
            "CROSSPOINT_SIM_INPUT_SCRIPT": input_script,
            "CROSSPOINT_SIM_SCREENSHOTS": screenshot_script,
            "CROSSPOINT_SIM_WAIT_TIMEOUT_MS": "20000",
            "XDG_CONFIG_HOME": str(xdg_root / "config"),
            "XDG_DATA_HOME": str(xdg_root / "data"),
            "XDG_CACHE_HOME": str(xdg_root / "cache"),
            "XDG_STATE_HOME": str(xdg_root / "state"),
            "XDG_RUNTIME_DIR": str(runtime_dir),
        }
    )

    timeout = 78 if picco else 180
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

    traces = (first_page, next_page, touch_page, unlocked_page, frontlight_panel, reopened) if picco else (first_page, next_page, reopened)
    for screenshot in traces:
        if not screenshot.is_file() or screenshot.stat().st_size < 1024:
            raise RuntimeError(f"{name}: missing or empty screenshot {screenshot.name}; see {log_path}")
    first_hash = sha256(first_page)
    next_hash = sha256(next_page)
    if first_hash == next_hash:
        raise RuntimeError(f"{name}: page-turn screenshots are byte-identical; see {log_path}")
    touch_hash = sha256(touch_page) if picco else None
    unlocked_hash = sha256(unlocked_page) if picco else None
    switch_state = None
    if picco:
        persisted = json.loads(switch_settings.read_text(encoding="utf-8"))
        if persisted.get("slideSwitchAction") != 3 or persisted.get("touchReaderControls") != 1:
            raise RuntimeError(f"{name}: GPIO6 touchscreen unlock was not persisted; see {log_path}")
        if touch_hash != next_hash:
            raise RuntimeError(f"{name}: touchscreen changed the page while locked; see {log_path}")
        if unlocked_hash == touch_hash:
            raise RuntimeError(f"{name}: GPIO6 switch did not unlock touch page turning; see {log_path}")
        switch_state = {"slideSwitchAction": persisted["slideSwitchAction"], "touchReaderControls": persisted["touchReaderControls"]}
        if "Entering activity: FrontlightPanel" not in result.stdout:
            raise RuntimeError(f"{name}: swipe-down did not open the shared frontlight panel; see {log_path}")
        panel_source = (ROOT / "src/activities/reader/FrontlightPanelActivity.cpp").read_text(encoding="utf-8")
        if "renderer.displayBuffer(HalDisplay::FAST_REFRESH)" not in panel_source:
            raise RuntimeError("frontlight panel no longer dispatches the fast refresh path")
    if picco and name == "cbz":
        required_diagnostics = (
            "input_accepted button=Next",
            "input_accepted source=touch button=Next",
            "page_ready page=2",
            "page_ready page=3",
        )
        missing = [marker for marker in required_diagnostics if marker not in result.stdout]
        if missing:
            raise RuntimeError(f"{name}: missing input/page-ready diagnostics {missing}; see {log_path}")
        if unlocked_hash == touch_hash:
            raise RuntimeError(f"{name}: unlocked touch turn did not change the page capture; see {log_path}")
        physical_ready = result.stdout.find("page_ready page=2")
        physical_capture = result.stdout.find(f"Saved screenshot: {next_page}")
        touch_ready = result.stdout.find("page_ready page=3")
        touch_capture = result.stdout.find(f"Saved screenshot: {unlocked_page}")
        if min(physical_ready, physical_capture, touch_ready, touch_capture) < 0 or not (
            physical_ready < physical_capture and touch_ready < touch_capture
        ):
            raise RuntimeError(f"{name}: captures did not follow matching CBZ page-ready signals; see {log_path}")

    return {
        "format": name,
        "fixture": filename,
        "fixture_sha256": sha256(book),
        "fixture_page_image_count": cbz_page_count,
        "fixture_unique_page_image_count": len(cbz_page_hashes) if cbz_page_hashes is not None else None,
        "reader_activity": activity,
        "reader_entries": enters,
        "reader_exits": exits,
        "page_turn_screenshots_differ": True,
        "input_script": input_script,
        "touch_event_injected": picco,
        "touch_locked_no_page_turn": (touch_hash == next_hash if picco else None),
        "switch_unlocked_touch_page_change": (unlocked_hash != touch_hash if picco else None),
        "switch_settings_after_run": switch_state,
        "frontlight_panel_opened_by_swipe_down": picco,
        "frontlight_panel_uses_fast_refresh": picco,
        "touch_input_diagnostic": "CBZUI input_accepted source=touch button=Next" if picco and name == "cbz" else None,
        "page_ready_signals": (
            ["CBZUI page_ready page=1", "CBZUI page_ready page=2", "CBZUI page_ready page=3"]
            if picco and name == "cbz" else None
        ),
        "screenshots": {screenshot.name: sha256(screenshot) for screenshot in traces},
        "log": log_path.name,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--picco", action="store_true")
    parser.add_argument("--pro", action="store_true")
    parser.add_argument("--only-format", choices=[item[0] for item in FORMATS])
    arguments = parser.parse_args()

    output = arguments.output.resolve()
    if arguments.picco and arguments.pro:
        parser.error("--picco and --pro cannot be combined")
    if arguments.picco:
        program = ROOT / ".pio/build/simulator_nooir167_picco/program"
        device = "Picco"
    elif arguments.pro:
        program = ROOT / ".pio/build/simulator_nooir167_x4pro/program"
        device = "Pro"
    else:
        program = SIMULATOR
        device = "Classic"
    label = "picco-sdl2" if arguments.picco else device.lower() + "-sdl2"
    if not program.is_file() or not os.access(program, os.X_OK):
        parser.error(f"{device} SDL2 simulator executable is missing: {program}")
    output.mkdir(parents=True, exist_ok=False)

    results = []
    formats = [item for item in FORMATS if arguments.only_format is None or item[0] == arguments.only_format]
    for name, filename, activity in formats:
        print(f"[{label}] testing {name}", flush=True)
        results.append(check_fixture(name, filename, activity, output, program, arguments.picco))
        print(f"[{label}] {name}: Reader exit/reopen and page turn passed", flush=True)

    report = {
        "validation_level": f"{device} SDL2 host simulator; not firmware emulation or physical validation",
        "simulator_source_pin": configured_simulator_pin(arguments.picco),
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
