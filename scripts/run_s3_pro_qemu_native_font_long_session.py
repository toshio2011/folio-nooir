#!/usr/bin/env python3
"""Stress one Pro firmware-QEMU process with native-font Reader lifecycles.

This uses an explicitly hash-pinned Pro firmware pair and disposable virtual
SD image. It never rebuilds or writes physical firmware.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from datetime import datetime, timezone

from qemu_xdg import configure as configure_qemu_xdg


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
DEFAULT_BUILD = ROOT / ".cloud/build-cff-roadmap/nooir167_x4pro_ble_exp_cffroadmap"
FONT = ROOT / ".cloud/qemu/fixtures/OpenDyslexic/OpenDyslexic-Regular.otf"
BOOK = ROOT / ".cloud/qemu/fixtures/books/002-typography.epub"
SECOND_BOOK = ROOT / "tools/simulator-launchers/seed-books/001-archive.epub"
SETTINGS = ROOT / ".cloud/qemu/fixtures/settings-OpenDyslexic/settings.json"
FIRMWARE_SOURCE = "2756113f2ebd9e8c05cf33e817655f1883fa338f"
FIRMWARE_BIN_SHA256 = "7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def run(argv: list[str], env: dict[str, str], label: str, out: Path) -> str:
    result = subprocess.run(argv, cwd=ROOT, env=env, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=900, check=False)
    (out / f"{label}.stdout.txt").write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{label} exited {result.returncode}; see {label}.stdout.txt")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--cycles", type=int, default=3)
    parser.add_argument("--firmware-source-commit", default=FIRMWARE_SOURCE)
    parser.add_argument("--expected-bin-sha256", default=FIRMWARE_BIN_SHA256)
    args = parser.parse_args()
    qemu, build = args.qemu.resolve(), args.build_dir.resolve()
    for required in (qemu, build / "firmware.bin", build / "firmware.elf", FONT, BOOK, SECOND_BOOK, SETTINGS):
        if not required.is_file():
            parser.error(f"required input is missing: {required}")
    if not re.fullmatch(r"[0-9a-f]{40}", args.firmware_source_commit):
        parser.error("firmware source commit must be a full lowercase Git SHA")
    if not re.fullmatch(r"[0-9a-f]{64}", args.expected_bin_sha256):
        parser.error("expected BIN SHA-256 must be 64 lowercase hex characters")
    if sha256(build / "firmware.bin") != args.expected_bin_sha256:
        parser.error("the build BIN does not match --expected-bin-sha256")
    if not 1 <= args.cycles <= 16:
        parser.error("cycles must be between 1 and 16")
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    out = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-native-font-long-session-{stamp}").resolve()
    if out.exists():
        parser.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    env = os.environ.copy()
    env.update(configure_qemu_xdg(ROOT))
    card = out / "disposable-card.img"
    script = out / "long-session.steps.txt"

    run([str(qemu), "sd", "new", "--size", "2050", str(card)], env, "card-create", out)
    run([str(qemu), "sd", "put", str(card), str(FONT), "--to", "/.fonts/OpenDyslexic"], env, "stage-font", out)
    run([str(qemu), "sd", "put", str(card), str(BOOK)], env, "stage-book", out)
    run([str(qemu), "sd", "put", str(card), str(SECOND_BOOK)], env, "stage-second-book", out)
    run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], env, "settings-directory", out)
    run([str(qemu), "sd", "put", str(card), str(SETTINGS), "--to", "/.crosspoint"], env, "stage-settings", out)

    steps = [
        "heap-on-log:reader-exit=stage=after_activity_destroyed",
        "wait:51", "expect-log:Hardware detect: X4 Pro",
        "expect-log:Found family: OpenDyslexic",
        "touch:17%,4%", "wait-screen:15", "touch:20%,40%",
        "wait-log:Loaded scalable family=OpenDyslexic", "wait-log:Page render",
        "heap:session-open", "shot:session-open",
        "repeat:2", "press:down", "wait-log:Page render", "heap:page-turn-{i}", "end",
        # Use timed GT911 contact frames (rather than the CLI pointer swipe) to
        # follow the already-validated Reader menu contract.
        "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
        "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
        "hmp:qom-set /machine/gt911 touch up",
        "wait-log:Entering activity: EpubReaderMenu", "wait:3",
        "hmp:qom-set /machine/gt911 tap 240,205",
        "wait-log:Entering activity: TextSettings", "wait:2",
        # From the established 16 pt fixture, select 18 pt.
        "hmp:qom-set /machine/gt911 tap 240,505", "wait:2",
        "hmp:qom-set /machine/gt911 touch 240,780", "wait:0.15",
        "hmp:qom-set /machine/gt911 touch 240,600", "wait:0.15",
        "hmp:qom-set /machine/gt911 touch up", "wait-log:Page render", "wait:4",
        "heap:after-font-reflow", "shot:after-font-reflow",
        f"repeat:{args.cycles}",
        "press:down", "wait-log:Page render", "heap:cycle-first-book-page-{i}",
        "press:home", "wait-log:Entering activity: RecentBooks", "heap:cycle-first-book-exit-{i}",
        "touch:17%,4%", "wait-log:Entering activity: FolioLibrary",
        "touch:20%,46%", "wait-log:Entering activity: EpubReader",
        # The font may already be resident from the previous Reader in this
        # same process, so require its presence without requiring a fresh load.
        "expect-log:Loaded scalable family=OpenDyslexic", "wait-log:Page render",
        "shot:second-book-open",
        "heap:cycle-second-book-open-{i}", "press:down", "wait-log:Page render",
        "heap:cycle-second-book-page-{i}", "press:home",
        "wait-log:Entering activity: RecentBooks", "heap:cycle-second-book-exit-{i}",
        "touch:17%,4%", "wait-log:Entering activity: FolioLibrary",
        "touch:20%,40%", "wait-log:Entering activity: EpubReader",
        "expect-log:Loaded scalable family=OpenDyslexic", "wait-log:Page render",
        "shot:first-book-reopened",
        "heap:cycle-first-book-reopen-{i}",
        "end",
        "press:home", "wait-log:Entering activity: RecentBooks", "heap:final-exit",
        "wait:2", "expect-no-log:Guru Meditation", "expect-no-log:abort()",
    ]
    script.write_text("\n".join(steps) + "\n", encoding="utf-8")
    argv = [str(qemu), "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "120",
            "--sd", str(card), "--sd-in-place", "--out", str(out / "guest"), "--script", str(script)]
    stdout = run(argv, env, "guest", out)
    records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
    end = next((item for item in reversed(records) if item.get("type") == "end"), None)
    if not end or not end.get("ok"):
        raise RuntimeError("single-process QEMU session did not pass all scripted checks")
    log_path = out / "guest" / "log.txt"
    log = log_path.read_text(encoding="utf-8", errors="replace")
    cache = re.findall(r"\[NATFONT\] glyph_cache bytes=(\d+) slots=(\d+) occupied=(\d+) hits=(\d+) misses=(\d+) inserts=(\d+) evictions=(\d+)", log)
    expected_reader_lifecycles = 1 + args.cycles * 2
    if len(cache) < expected_reader_lifecycles:
        raise RuntimeError(f"expected at least {expected_reader_lifecycles} native cache teardown reports; found {len(cache)}")
    opens = len(re.findall(r"Entering activity: EpubReader\b", log))
    exits = len(re.findall(r"stage=after_activity_destroyed\b", log))
    if opens < expected_reader_lifecycles or exits < expected_reader_lifecycles:
        raise RuntimeError(f"insufficient same-process lifecycle cycles: opens={opens}, exits={exits}")
    render_samples = [int(value) for value in re.findall(r"Page render:.*?total=(\d+)ms", log)]
    exit_memory = [
        {"free_internal": int(free), "largest_internal_block": int(largest), "minimum_internal_free": int(minimum)}
        for free, largest, minimum in re.findall(
            r"stage=after_activity_destroyed .*? free=(\d+) largest=(\d+) min=(\d+)", log
        )
    ]
    if len(exit_memory) < expected_reader_lifecycles:
        raise RuntimeError(f"missing activity-exit internal heap samples: {len(exit_memory)}")
    heap_files = sorted((out / "guest" / "heaps").glob("*.json"))
    heap_summary = {}
    for path in heap_files:
        snapshot = json.loads(path.read_text(encoding="utf-8"))
        psram = next((heap for heap in snapshot.get("heaps", []) if heap.get("name") == "PSRAM"), None)
        if psram:
            heap_summary[path.stem] = {
                "psram_free": psram.get("free"), "psram_minimum_free": psram.get("infoMinFree"),
                "psram_largest_block": psram.get("largest"), "psram_free_blocks": psram.get("nfree"),
            }
    step_records = {str(item.get("name")): item for item in records if item.get("type") == "step" and item.get("step") == "shot"}
    screenshot_hashes = {name: value.get("pixels_sha256") for name, value in step_records.items()}
    if screenshot_hashes.get("session-open") == screenshot_hashes.get("after-font-reflow"):
        raise RuntimeError("font-size reflow did not change the rendered page")
    recent_json = out / "recent.json"
    run([str(qemu), "sd", "get", str(card), "/.crosspoint/recent.json", str(recent_json)], env, "extract-recent-books", out)
    recent_data = json.loads(recent_json.read_text(encoding="utf-8"))
    recent_books = recent_data.get("books", []) if isinstance(recent_data, dict) else recent_data
    recent_paths = [str(item.get("path", "")) for item in recent_books if isinstance(item, dict)]
    if not any("001-archive.epub" in path for path in recent_paths) or not any("002-typography.epub" in path for path in recent_paths):
        raise RuntimeError(f"recent-books persistence does not list both switched books: {recent_paths}")
    report = {
        "schema": "folio-nooir.s3.pro-qemu-native-font-long-session.v1",
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "checkout_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "runner_sha256": sha256(Path(__file__).resolve()),
        "firmware_source_commit": args.firmware_source_commit,
        "firmware_bin_sha256": sha256(build / "firmware.bin"),
        "firmware_elf_sha256": sha256(build / "firmware.elf"),
        "font_fixture_sha256": sha256(FONT), "book_fixture_sha256": sha256(BOOK),
        "second_book_fixture_sha256": sha256(SECOND_BOOK),
        "settings_fixture_sha256": sha256(SETTINGS),
        "qemu_version": "eink-qemu 0.9.2", "machine": "x4pro", "panel": "uc8279-68",
        "checks": {
            "single_long_lived_guest_process": True,
            "reader_opens": opens, "reader_activity_destructions": exits,
            "reader_exit_heap_snapshots": len(list((out / "guest" / "heaps").glob("reader-exit*.json"))),
            "page_turns": 2 + args.cycles * 2,
            "distinct_books_opened_and_persisted": sorted(path for path in recent_paths if "001-archive.epub" in path or "002-typography.epub" in path),
            "ui_font_size_change_and_reflow": True,
            "native_cff_cache_teardown_reports": [dict(zip(
                ("arena_bytes", "slots", "occupied", "hits", "misses", "inserts", "evictions"),
                map(int, item))) for item in cache],
            "crash_check": True,
        },
        "render_total_ms": render_samples,
        "reader_exit_internal_heap_samples": exit_memory,
        "qemu_heap_psram_snapshots": heap_summary,
        "screenshot_sha256": screenshot_hashes,
        "firmware_writes": "not performed",
        "limitations": [
            "QEMU execution is not physical hardware validation.",
            "This switches between two EPUB books, but does not switch formats during one session.",
            "PSRAM heap snapshots are allocator state in the emulator, not physical PSRAM qualification.",
            "The fixture does not exercise publisher-embedded fonts, UI fallback, cache saturation, or BLE/USB/Wi-Fi/SDMMC coexistence.",
        ],
    }
    (out / "evidence.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"passed": True, "output": str(out), "checks": report["checks"]}))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"[pro-long-session] FAILED: {type(exc).__name__}: {exc}", file=sys.stderr)
        raise
