#!/usr/bin/env python3
"""Render stable-ID built-in native fonts on Pro firmware in eink-qemu."""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys

from qemu_xdg import configure as configure_qemu_xdg


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
DEFAULT_BOOK = ROOT / "tools/simulator-launchers/seed-books/001-archive.epub"
SUPPORTED = {"lexend-deca": "Lexend Deca", "bitter": "Bitter"}
LEGACY_POINTS = (12, 14, 16, 18)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def run(command: list[str], *, cwd: Path, env: dict[str, str], log: Path) -> str:
    result = subprocess.run(command, cwd=cwd, env=env, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=300)
    log.write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"command failed ({result.returncode}); see {log}")
    return result.stdout


def nearest_legacy_index(point_size: int) -> int:
    return min(range(len(LEGACY_POINTS)), key=lambda index: (abs(LEGACY_POINTS[index] - point_size), index))


def book_settings_path(book_path: str) -> str:
    value = 14695981039346656037
    for byte in book_path.encode("utf-8"):
        value = ((value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"/.crosspoint/reader-books/{value:016x}.json"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--firmware-source-commit", required=True)
    parser.add_argument("--firmware-bin-sha256", required=True)
    parser.add_argument("--book", type=Path, default=DEFAULT_BOOK)
    parser.add_argument("--case", action="append", default=[], metavar="FAMILY:POINTS",
                        help="repeat for cases; defaults to both families at 14 and 22 pt")
    parser.add_argument("--page-turns", type=int, default=2)
    parser.add_argument("--per-book-profile", action="store_true",
                        help="seed the shared per-book store against different global defaults and verify a cold restart")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()

    qemu, build, book = args.qemu.resolve(), args.build_dir.resolve(), args.book.resolve()
    for path in (qemu, build / "firmware.bin", build / "firmware.elf", book):
        if not path.is_file():
            parser.error(f"required input is missing: {path}")
    if sha256(build / "firmware.bin") != args.firmware_bin_sha256:
        parser.error("firmware BIN does not match --firmware-bin-sha256")
    if args.page_turns < 1 or args.page_turns > 12:
        parser.error("page-turns must be between 1 and 12")

    raw_cases = args.case or ["lexend-deca:14", "bitter:14", "lexend-deca:22", "bitter:22"]
    cases: list[tuple[str, int]] = []
    for value in raw_cases:
        try:
            family, size_text = value.split(":", 1)
            point_size = int(size_text)
        except (ValueError, TypeError):
            parser.error(f"invalid case {value!r}; expected FAMILY:POINTS")
        if family not in SUPPORTED or not 8 <= point_size <= 22:
            parser.error(f"unsupported case {value!r}; use Lexend/Bitter and 8–22 pt")
        cases.append((family, point_size))
    if args.per_book_profile and len(cases) != 1:
        parser.error("--per-book-profile requires exactly one --case")

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    output = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-builtin-fonts-{stamp}").resolve()
    if output.exists():
        parser.error(f"output already exists: {output}")
    output.mkdir(parents=True)
    env = os.environ.copy()
    env.update(configure_qemu_xdg(ROOT))
    run([str(qemu), "--version"], cwd=ROOT, env=env, log=output / "qemu-version.txt")

    results: list[dict] = []
    for family, point_size in cases:
        label = f"{family}-{point_size}pt"
        case_dir = output / label
        case_dir.mkdir()
        card = case_dir / "reader-card.img"
        run([str(qemu), "sd", "new", "--size", "2050", str(card)], cwd=ROOT, env=env,
            log=case_dir / "card-create.log")
        run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], cwd=ROOT, env=env,
            log=case_dir / "card-settings-dir.log")

        global_family, global_size = family, point_size
        if args.per_book_profile:
            global_family, global_size = ("bitter", 14) if family == "lexend-deca" else ("lexend-deca", 14)
        settings = {
            "fontFamily": 0,
            "fontSize": nearest_legacy_index(global_size),
            "sleepScreen": 3,
            "sleepTimeout": 2,
            "readerFontFamilyId": global_family,
            "fontSizePt": global_size,
            "orientation": 0,
            "fadingFix": 1,
            "sdFontFamilyName": "",
        }
        settings_path = case_dir / "settings.json"
        settings_path.write_text(json.dumps(settings, separators=(",", ":")) + "\n", encoding="utf-8")
        run([str(qemu), "sd", "put", str(card), str(settings_path), "--to", "/.crosspoint"], cwd=ROOT, env=env,
            log=case_dir / "card-settings.log")
        run([str(qemu), "sd", "put", str(card), str(book), "--to", "/"], cwd=ROOT, env=env,
            log=case_dir / "card-book.log")
        if args.per_book_profile:
            book_path = "/" + book.name
            profile_path = book_settings_path(book_path)
            # `eink-qemu sd put` copies by basename into a destination folder;
            # name the fixture exactly as ReaderPersonalizationStore expects.
            profile_file = case_dir / Path(profile_path).name
            profile_file.write_text(json.dumps({
                "schema": 1,
                "bookPath": book_path,
                "reader": {"readerFontFamilyId": family, "fontSizePt": point_size},
            }, separators=(",", ":")) + "\n", encoding="utf-8")
            run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint/reader-books"], cwd=ROOT, env=env,
                log=case_dir / "card-reader-profiles-dir.log")
            run([str(qemu), "sd", "put", str(card), str(profile_file), "--to", "/.crosspoint/reader-books"],
                cwd=ROOT, env=env, log=case_dir / "card-per-book-profile.log")
            (case_dir / "per-book-profile-path.txt").write_text(profile_path + "\n", encoding="utf-8")

        steps = [
            "heap-on-log:reader-exit=stage=after_activity_destroyed",
            "wait:51",
            "expect-log:Hardware detect: X4 Pro",
            "touch:17%,4%", "wait-screen:15", "touch:20%,40%",
            f"wait-log:Loaded native built-in family={SUPPORTED[family]} point={point_size}",
            "wait-log:Page render", "heap:reader-open", "shot:first-page",
            f"repeat:{args.page_turns}", "press:down", "wait-log:Page render", "heap:page-{i}", "end",
            "shot:page-after-turns",
            "press:home", "wait-log:Entering activity: RecentBooks", "heap:reader-exit",
        ]
        steps_path = case_dir / "steps.txt"
        steps_path.write_text("\n".join(steps) + "\n", encoding="utf-8")
        run_dir = case_dir / "run"
        stdout = run([
            str(qemu), "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "45",
            "--sd", str(card), "--sd-in-place", "--out", str(run_dir), "--script", str(steps_path),
        ], cwd=ROOT, env=env, log=case_dir / "qemu-run.log")
        records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
        end = next((record for record in reversed(records) if record.get("type") == "end"), None)
        if not end or not end.get("ok"):
            raise RuntimeError(f"QEMU scenario {label} did not complete; see {case_dir}")

        guest_log_path = run_dir / "log.txt"
        guest_log = guest_log_path.read_text(encoding="utf-8", errors="replace")
        if "settings_candidate=main exists=1 read=1 parse=1 validation=1" not in guest_log:
            raise RuntimeError(f"seeded settings were not accepted for {label}")
        expected_log = f"Loaded native built-in family={SUPPORTED[family]} point={point_size}"
        if expected_log not in guest_log:
            raise RuntimeError(f"native face activation was not confirmed for {label}")
        render_ms = [int(value) for value in re.findall(r"Page render:.*?total=(\d+)ms", guest_log)]
        heap_steps = [record for record in records if record.get("type") == "step" and record.get("step") == "heap"]
        psram = []
        for snapshot_path in sorted((run_dir / "heaps").glob("*.json")):
            snapshot = json.loads(snapshot_path.read_text(encoding="utf-8"))
            item = next((heap for heap in snapshot.get("heaps", []) if heap.get("name") == "PSRAM"), None)
            if item:
                psram.append(item)
        screenshot = run_dir / "shots" / "first-page.png"
        if not screenshot.is_file() or screenshot.stat().st_size == 0:
            raise RuntimeError(f"missing Reader screenshot for {label}")
        text_screenshot = run_dir / "shots" / "page-after-turns.png"
        if not text_screenshot.is_file() or text_screenshot.stat().st_size == 0:
            raise RuntimeError(f"missing post-turn Reader screenshot for {label}")
        results.append({
            "family_id": family,
            "point_size_pt": point_size,
            "activated": True,
            "page_render_total_ms": render_ms,
            "page_render_median_ms": statistics.median(render_ms) if render_ms else None,
            "heap_steps": heap_steps,
            "internal_free_range": [
                min(sample["internal_free"] for sample in heap_steps if "internal_free" in sample),
                max(sample["internal_free"] for sample in heap_steps if "internal_free" in sample),
            ] if any("internal_free" in sample for sample in heap_steps) else None,
            "internal_largest_block_range": [
                min(sample["internal_largest"] for sample in heap_steps if "internal_largest" in sample),
                max(sample["internal_largest"] for sample in heap_steps if "internal_largest" in sample),
            ] if any("internal_largest" in sample for sample in heap_steps) else None,
            "reader_exit_internal_free": next((sample.get("internal_free") for sample in reversed(heap_steps)
                                                if sample.get("name") == "reader-exit"), None),
            "psram_free_range": [min(item["free"] for item in psram), max(item["free"] for item in psram)] if psram else None,
            "psram_largest_block_range": [min(item["largest"] for item in psram), max(item["largest"] for item in psram)] if psram else None,
            "screenshot": str(screenshot.relative_to(output)),
            "screenshot_sha256": sha256(screenshot),
            "post_turn_screenshot": str(text_screenshot.relative_to(output)),
            "post_turn_screenshot_sha256": sha256(text_screenshot),
            "guest_duration_s": end.get("duration_s"),
        })

    screenshots = {(result["family_id"], result["point_size_pt"]): result["post_turn_screenshot_sha256"]
                   for result in results}
    if ("lexend-deca", 14) in screenshots and ("bitter", 14) in screenshots and \
            screenshots[("lexend-deca", 14)] == screenshots[("bitter", 14)]:
        raise RuntimeError("Lexend and Bitter produced identical post-turn Reader screenshots at 14 pt")
    if ("lexend-deca", 14) in screenshots and ("lexend-deca", 22) in screenshots and \
            screenshots[("lexend-deca", 14)] == screenshots[("lexend-deca", 22)]:
        raise RuntimeError("Lexend 14 pt and 22 pt produced identical post-turn Reader screenshots")

    if args.per_book_profile:
        family, point_size = cases[0]
        label = f"{family}-{point_size}pt"
        case_dir = output / label
        restart_dir = case_dir / "cold-restart"
        restart_dir.mkdir()
        restart_steps = [
            "heap-on-log:reader-exit=stage=after_activity_destroyed",
            "wait:51", "expect-log:Hardware detect: X4 Pro",
            "touch:17%,4%", "wait-screen:15", "touch:20%,40%",
            f"wait-log:Loaded native built-in family={SUPPORTED[family]} point={point_size}",
            "wait-log:Page render", "heap:per-book-open", "shot:per-book-first-page",
            "press:down", "wait-log:Page render", "heap:per-book-page-turn", "shot:per-book-text-page",
            "press:home", "wait-log:Entering activity: RecentBooks", "heap:per-book-reader-exit",
        ]
        restart_script = restart_dir / "steps.txt"
        restart_script.write_text("\n".join(restart_steps) + "\n", encoding="utf-8")
        restart_run_dir = restart_dir / "run"
        restart_stdout = run([
            str(qemu), "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "45",
            "--sd", str(case_dir / "reader-card.img"), "--sd-in-place", "--out", str(restart_run_dir),
            "--script", str(restart_script),
        ], cwd=ROOT, env=env, log=restart_dir / "qemu-run.log")
        restart_records = [json.loads(line) for line in restart_stdout.splitlines() if line.startswith("{")]
        restart_end = next((record for record in reversed(restart_records) if record.get("type") == "end"), None)
        if not restart_end or not restart_end.get("ok"):
            raise RuntimeError(f"per-book cold-restart scenario failed; see {restart_dir}")
        restart_log = (restart_run_dir / "log.txt").read_text(encoding="utf-8", errors="replace")
        expected_log = f"Loaded native built-in family={SUPPORTED[family]} point={point_size}"
        if expected_log not in restart_log:
            raise RuntimeError("cold restart did not restore the shared per-book family/point-size selection")
        if "Ignoring invalid reader settings" in restart_log:
            raise RuntimeError("shared per-book profile was rejected on cold restart")
        restart_shot = restart_run_dir / "shots" / "per-book-text-page.png"
        if not restart_shot.is_file() or restart_shot.stat().st_size == 0:
            raise RuntimeError("cold restart did not capture a per-book text page")
        results[0]["per_book_cold_restart"] = {
            "global_default_family_id": global_family,
            "global_default_point_size_pt": global_size,
            "restored_family_id": family,
            "restored_point_size_pt": point_size,
            "activated_after_restart": True,
            "settings_file_accepted": "settings_candidate=main exists=1 read=1 parse=1 validation=1" in restart_log,
            "text_page_screenshot": str(restart_shot.relative_to(output)),
            "text_page_screenshot_sha256": sha256(restart_shot),
        }

    evidence = {
        "schema": "folio-nooir.s3.pro-qemu-builtin-fonts.v1",
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "checkout_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "firmware_source_commit": args.firmware_source_commit,
        "firmware_bin_sha256": sha256(build / "firmware.bin"),
        "firmware_elf_sha256": sha256(build / "firmware.elf"),
        "book_sha256": sha256(book),
        "qemu_version": "eink-qemu 0.9.2",
        "machine": "x4pro",
        "panel": "uc8279-68",
        "cases": results,
        "firmware_writes": "not performed",
        "limitations": [
            "QEMU results validate the Pro firmware model, not physical display, heap, or PSRAM behavior.",
            "Publisher CSS face activation is not exercised by this built-in family test.",
            "Classic has no firmware Reader QEMU model; its SDL2 and firmware-build results are reported separately.",
        ],
    }
    (output / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"passed": True, "output": str(output), "cases": results}, indent=2))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        print(f"[pro-builtin-fonts] FAILED: {type(error).__name__}: {error}", file=sys.stderr)
        raise
