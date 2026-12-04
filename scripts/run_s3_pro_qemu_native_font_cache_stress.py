#!/usr/bin/env python3
"""Run a bounded glyph-cache saturation and fallback probe in Pro firmware QEMU.

Uses the preserved Pro CFF candidate and a generated EPUB fixture. It verifies
candidate identity, creates disposable SD/XDG state and never builds or writes
physical firmware.
"""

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
from generate_s3_native_font_stress_epub import SCRIPT_RANGES, build as build_stress_epub


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
DEFAULT_BUILD = ROOT / ".cloud/build-cff-roadmap/nooir167_x4pro_ble_exp_cffroadmap"
FONT = ROOT / ".cloud/qemu/fixtures/OpenDyslexic/OpenDyslexic-Regular.otf"
SETTINGS = ROOT / ".cloud/qemu/fixtures/settings-OpenDyslexic/settings.json"
BIN_SHA256 = "7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08"
ELF_SHA256 = "7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445"
FIRMWARE_SOURCE = "2756113f2ebd9e8c05cf33e817655f1883fa338f"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def run(argv: list[str], env: dict[str, str], label: str, out: Path, timeout: int = 120) -> str:
    result = subprocess.run(argv, cwd=ROOT, env=env, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, timeout=timeout, check=False)
    (out / f"{label}.stdout.txt").write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{label} exited {result.returncode}; see {label}.stdout.txt")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--firmware-source-commit", default=FIRMWARE_SOURCE)
    parser.add_argument("--firmware-bin-sha256", default=BIN_SHA256)
    parser.add_argument("--firmware-elf-sha256", default=ELF_SHA256)
    parser.add_argument("--script-set", choices=sorted(SCRIPT_RANGES), default="latin1")
    args = parser.parse_args()
    qemu, build = args.qemu.resolve(), args.build_dir.resolve()
    for required in (qemu, build / "firmware.bin", build / "firmware.elf", FONT, SETTINGS):
        if not required.is_file():
            parser.error(f"required input is missing: {required}")
    if not re.fullmatch(r"[0-9a-f]{40}", args.firmware_source_commit):
        parser.error("firmware source commit must be a full lowercase Git SHA")
    if not re.fullmatch(r"[0-9a-f]{64}", args.firmware_bin_sha256):
        parser.error("firmware BIN SHA-256 must be 64 lowercase hex characters")
    if not re.fullmatch(r"[0-9a-f]{64}", args.firmware_elf_sha256):
        parser.error("firmware ELF SHA-256 must be 64 lowercase hex characters")
    if (sha256(build / "firmware.bin") != args.firmware_bin_sha256
            or sha256(build / "firmware.elf") != args.firmware_elf_sha256):
        parser.error("the BIN/ELF pair does not match the requested firmware hashes")

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    out = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-native-font-cache-stress-{stamp}").resolve()
    if out.exists():
        parser.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    env = os.environ.copy()
    env.update(configure_qemu_xdg(ROOT))
    card = out / "disposable-card.img"
    book = out / "glyph-stress-latin1.epub"
    fixture = build_stress_epub(book, chapter_count=12, glyph_repetitions=96, script_set=args.script_set)

    run([str(qemu), "sd", "new", "--size", "2050", str(card)], env, "card-create", out)
    run([str(qemu), "sd", "put", str(card), str(FONT), "--to", "/.fonts/OpenDyslexic"], env,
        "stage-font", out)
    run([str(qemu), "sd", "put", str(card), str(book)], env, "stage-book", out)
    run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], env, "settings-directory", out)
    run([str(qemu), "sd", "put", str(card), str(SETTINGS), "--to", "/.crosspoint"], env,
        "stage-settings", out)

    steps = [
        "heap-on-log:reader-exit=stage=after_activity_destroyed",
        "wait:51", "expect-log:Hardware detect: X4 Pro", "expect-log:Found family: OpenDyslexic",
        "touch:17%,4%", "wait-log:Entering activity: FolioLibrary",
        "touch:20%,40%", "wait-log:Entering activity: EpubReader",
        "expect-log:Loaded scalable family=OpenDyslexic", "wait-log:Page render",
        "heap:stress-first-page", "shot:stress-first-page",
    ]
    page_turns = 6 if args.script_set != "arabic" else 0
    if page_turns:
        steps.extend(["repeat:6", "press:down", "wait-log:Page render", "heap:stress-page-{i}", "end"])
    steps.extend([
        "press:home", "wait-log:Entering activity: RecentBooks", "heap:stress-reader-exit",
        "wait:2", "expect-no-log:Guru Meditation", "expect-no-log:abort()",
    ])
    script = out / "glyph-stress.steps.txt"
    script.write_text("\n".join(steps) + "\n", encoding="utf-8")
    stdout = run([str(qemu), "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
                  "--power-hold", "50000", "--sleep", "off", "--timeout", "180", "--sd", str(card),
                  "--sd-in-place", "--out", str(out / "guest"), "--script", str(script)],
                 env, "guest", out, timeout=300)
    records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
    end = next((record for record in reversed(records) if record.get("type") == "end"), None)
    if not end or not end.get("ok"):
        raise RuntimeError("Pro firmware-QEMU cache stress steps did not pass")

    log = (out / "guest" / "log.txt").read_text(encoding="utf-8", errors="replace")
    cache_rows = re.findall(
        r"\[NATFONT\] glyph_cache bytes=(\d+) slots=(\d+) occupied=(\d+) hits=(\d+) misses=(\d+) inserts=(\d+) evictions=(\d+)",
        log,
    )
    if not cache_rows:
        raise RuntimeError("no native glyph-cache teardown report was emitted")
    cache = [dict(zip(("arena_bytes", "slots", "occupied", "hits", "misses", "inserts", "evictions"),
                      map(int, row))) for row in cache_rows]
    if (args.script_set != "arabic"
            and (max(row["occupied"] for row in cache) != 64 or max(row["evictions"] for row in cache) < 1)):
        raise RuntimeError(f"firmware cache did not saturate and evict: {cache}")
    missing_glyphs = len(re.findall(r"\[GFX\] No glyph for codepoint", log))
    if missing_glyphs:
        raise RuntimeError(f"supported Latin-1 cache fixture produced {missing_glyphs} missing-glyph logs")

    step_records = [record for record in records if record.get("type") == "step" and record.get("step") == "heap"]
    internal_free = [record["internal_free"] for record in step_records if "internal_free" in record]
    internal_largest = [record["internal_largest"] for record in step_records if "internal_largest" in record]
    exit_record = next((record for record in reversed(step_records)
                        if record.get("name") == "stress-reader-exit"), None)
    min_free = re.search(r"stage=after_activity_destroyed .*? free=\d+ largest=\d+ min=(\d+)", log)
    render_ms = [int(value) for value in re.findall(r"Page render:.*?total=(\d+)ms", log)]
    psram = []
    for path in sorted((out / "guest" / "heaps").glob("*.json")):
        snapshot = json.loads(path.read_text(encoding="utf-8"))
        item = next((heap for heap in snapshot.get("heaps", []) if heap.get("name") == "PSRAM"), None)
        if item:
            psram.append(item)
    evidence = {
        "schema": "folio-nooir.s3.pro-qemu-native-font-cache-stress.v1",
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "checkout_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "runner_sha256": sha256(Path(__file__).resolve()),
        "fixture_generator_sha256": sha256(ROOT / "scripts/generate_s3_native_font_stress_epub.py"),
        "firmware_source_commit": args.firmware_source_commit,
        "firmware_bin_sha256": sha256(build / "firmware.bin"),
        "firmware_elf_sha256": sha256(build / "firmware.elf"),
        "font_fixture_sha256": sha256(FONT),
        "book_fixture": fixture,
        "qemu_version": "eink-qemu 0.9.2",
        "machine": "x4pro",
        "panel": "uc8279-68",
        "checks": {
            "single_guest_process": True,
            "reader_entries": len(re.findall(r"Entering activity: EpubReader\b", log)),
            "page_turns": page_turns,
            "page_renders": len(render_ms),
            "page_render_total_ms": render_ms,
            "page_render_median_ms": statistics.median(render_ms) if render_ms else None,
            "native_cache_teardown": cache,
            "missing_glyph_logs_for_fixture": missing_glyphs,
            "internal_free_samples": internal_free,
            "internal_largest_block_samples": internal_largest,
            "reader_exit_internal_free": exit_record.get("internal_free") if exit_record else None,
            "reader_exit_internal_largest_block": exit_record.get("internal_largest") if exit_record else None,
            "reader_min_free_internal": int(min_free.group(1)) if min_free else None,
            "psram_free_range": [min(item["free"] for item in psram), max(item["free"] for item in psram)] if psram else None,
            "psram_largest_block_range": [min(item["largest"] for item in psram), max(item["largest"] for item in psram)] if psram else None,
            "crash_check": True,
        },
        "firmware_writes": "not performed",
        "guest_duration_s": end.get("duration_s"),
        "limitations": [
            "Uses a single external SD font with a generated Unicode fixture; publisher-font discovery is not exercised.",
            "Arabic mode checks missing-glyph recovery on the first rendered page; it does not saturate the Latin glyph cache or measure page-turn performance.",
            "The fixture is external SD font rendering, not publisher-embedded EPUB font discovery.",
            "QEMU memory and timing are emulator observations, not physical PSRAM qualification or latency guarantees.",
            "This does not validate settings save/restart; the preserved older image logs a startup settings migration failure with the minimal test fixture.",
        ],
    }
    (out / "evidence.json").write_text(json.dumps(evidence, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps({"passed": True, "output": str(out), "checks": evidence["checks"]}, indent=2))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"[pro-cache-stress] FAILED: {type(exc).__name__}: {exc}", file=sys.stderr)
        raise
