#!/usr/bin/env python3
"""Probe Pro firmware native-font rendering with deterministic script fixtures.

The test records missing-glyph outcomes rather than treating an unsupported
codepoint as a runner failure. It never writes physical firmware.
"""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import zipfile

from qemu_xdg import configure as configure_qemu_xdg
from generate_s3_native_font_stress_epub import SCRIPT_RANGES, build as build_stress_epub


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
FONT = ROOT / ".cloud/qemu/fixtures/OpenDyslexic/OpenDyslexic-Regular.otf"
SETTINGS = ROOT / ".cloud/qemu/fixtures/settings-OpenDyslexic/settings.json"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def make_mixed_fixture(path: Path) -> dict[str, object]:
    result = build_stress_epub(path, chapter_count=12, glyph_repetitions=96, script_set="all")
    # Put known covered and uncovered points from four scripts together in the
    # first page so this run measures the firmware's real fallback path.
    text = (
        "Latin ABC Omega=\u03a9 Zhe=\u0416; Greek absent=\u037b\u037c\u037d\u037f; "
        "Cyrillic absent=\u0460; Arabic fallback=\u0633\u0644\u0627\u0645. "
    ) * 24
    temporary = path.with_suffix(".mixed.tmp.epub")
    with zipfile.ZipFile(path, "r") as source, zipfile.ZipFile(temporary, "w") as destination:
        for item in source.infolist():
            data = source.read(item.filename)
            if item.filename == "OEBPS/chapter01.xhtml":
                chapter = data.decode("utf-8")
                start = chapter.index("<p>")
                end = chapter.index("</p>", start) + len("</p>")
                data = (chapter[:start] + "<p>" + text + "</p>" + chapter[end:]).encode("utf-8")
            destination.writestr(item, data)
    temporary.replace(path)
    result.update({
        "path": str(path),
        "sha256": sha256(path),
        "bytes": path.stat().st_size,
        "script_set": "interleaved-latin-greek-cyrillic-arabic",
        "codepoint_ranges": [
            "Latin U+0041..U+007A", "Greek U+037B..U+03A9",
            "Cyrillic U+0416..U+0460", "Arabic U+0633..U+0645",
        ],
        "distinct_unicode_codepoints": len(set(text)),
        "glyph_sequence_repetitions": 24,
    })
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--firmware-source-commit", required=True)
    parser.add_argument("--firmware-bin-sha256", required=True)
    parser.add_argument("--firmware-elf-sha256", required=True)
    parser.add_argument("--script-set", choices=("greek", "cyrillic", "mixed"), required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    qemu, build, output = args.qemu.resolve(), args.build_dir.resolve(), args.output.resolve()
    for required in (qemu, build / "firmware.bin", build / "firmware.elf", FONT, SETTINGS):
        if not required.is_file():
            parser.error(f"required input is missing: {required}")
    if not re.fullmatch(r"[0-9a-f]{40}", args.firmware_source_commit):
        parser.error("firmware source commit must be a full lowercase Git SHA")
    if not re.fullmatch(r"[0-9a-f]{64}", args.firmware_bin_sha256) or not re.fullmatch(
        r"[0-9a-f]{64}", args.firmware_elf_sha256
    ):
        parser.error("firmware BIN/ELF hashes must be 64 lowercase hex characters")
    if sha256(build / "firmware.bin") != args.firmware_bin_sha256 or sha256(
        build / "firmware.elf"
    ) != args.firmware_elf_sha256:
        parser.error("the BIN/ELF pair does not match the requested firmware hashes")
    if output.exists():
        parser.error(f"output already exists: {output}")
    output.mkdir(parents=True)

    env = os.environ.copy()
    env.update(configure_qemu_xdg(ROOT))
    book = output / "glyph-probe.epub"
    fixture = (
        make_mixed_fixture(book) if args.script_set == "mixed"
        else build_stress_epub(book, chapter_count=12, glyph_repetitions=96, script_set=args.script_set)
    )
    card = output / "disposable-card.img"
    invocations: list[dict[str, object]] = []

    def run(label: str, argv: list[str], timeout: int = 300) -> str:
        completed = subprocess.run([str(qemu), *argv], cwd=ROOT, env=env, text=True,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   timeout=timeout, check=False)
        (output / f"{label}.stdout.txt").write_text(completed.stdout, encoding="utf-8")
        invocations.append({"label": label, "returncode": completed.returncode})
        if completed.returncode:
            raise RuntimeError(f"{label} failed with status {completed.returncode}")
        return completed.stdout

    try:
        qemu_version = run("qemu-version", ["--version"]).strip()
        run("card-create", ["sd", "new", "--size", "2050", str(card)])
        run("stage-font", ["sd", "put", str(card), str(FONT), "--to", "/.fonts/OpenDyslexic"])
        run("stage-book", ["sd", "put", str(card), str(book)])
        run("settings-directory", ["sd", "mkdir", str(card), "/.crosspoint"])
        run("stage-settings", ["sd", "put", str(card), str(SETTINGS), "--to", "/.crosspoint"])

        steps = [
            "heap-on-log:reader-exit=stage=after_activity_destroyed",
            "wait:51", "expect-log:Hardware detect: X4 Pro", "expect-log:Found family: OpenDyslexic",
            "touch:17%,4%", "wait-log:Entering activity: FolioLibrary",
            "touch:20%,40%", "wait-log:Entering activity: EpubReader",
            "expect-log:Loaded scalable family=OpenDyslexic", "wait-log:Page render",
            "heap:font-probe-first-page", "shot:font-probe-first-page",
            "press:home", "wait-log:Entering activity: RecentBooks",
            "heap:font-probe-reader-exit", "wait:2",
            "expect-no-log:Guru Meditation", "expect-no-log:abort()",
        ]
        step_file = output / "steps.txt"
        step_file.write_text("\n".join(steps) + "\n", encoding="utf-8")
        stdout = run("guest", [
            "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "180",
            "--sd", str(card), "--sd-in-place", "--out", str(output / "guest"),
            "--script", str(step_file),
        ])
        records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
        end = next((row for row in reversed(records) if row.get("type") == "end"), None)
        if not end or not end.get("ok"):
            raise RuntimeError("bounded single-page Pro firmware-QEMU scenario failed")

        log_path = output / "guest" / "log.txt"
        log = log_path.read_text(encoding="utf-8", errors="replace")
        reader_entries = len(re.findall(r"Entering activity: EpubReader\b", log))
        reader_exit = "Exiting activity: EpubReader" in log
        if reader_entries != 1 or not reader_exit or "Loaded scalable family=OpenDyslexic" not in log:
            raise RuntimeError("expected one native-font Reader lifecycle was not observed")
        missing = sorted({int(value) for value in re.findall(r"\[GFX\] No glyph for codepoint (\d+)", log)})
        missing_events = len(re.findall(r"\[GFX\] No glyph for codepoint (\d+)", log))
        cache = [
            {
                "bytes": int(row[0]), "slots": int(row[1]), "occupied": int(row[2]),
                "hits": int(row[3]), "misses": int(row[4]), "inserts": int(row[5]),
                "evictions": int(row[6]),
            }
            for row in re.findall(
                r"\[NATFONT\] glyph_cache bytes=(\d+) slots=(\d+) occupied=(\d+) hits=(\d+) misses=(\d+) inserts=(\d+) evictions=(\d+)",
                log,
            )
        ]
        reader_heap = re.search(
            r"stage=after_activity_destroyed .*? free=(\d+) largest=(\d+) min=(\d+)", log
        )
        reader_heap_summary = (
            {"free": int(reader_heap.group(1)), "largest_block": int(reader_heap.group(2)),
             "minimum_free": int(reader_heap.group(3))}
            if reader_heap else None
        )
        reader_memory = [
            {"free": int(free), "minimum_free": int(minimum), "largest_block": int(largest)}
            for free, minimum, largest in re.findall(
                r"activity=EpubReader free=(\d+) total=\d+ minFree=(\d+) largest=(\d+)", log
            )
        ]
        psram = []
        for snapshot in sorted((output / "guest" / "heaps").glob("*.json")):
            data = json.loads(snapshot.read_text(encoding="utf-8"))
            psram.extend(item for item in data.get("heaps", []) if item.get("name") == "PSRAM")
        render_times = [int(value) for value in re.findall(r"Page render:.*?total=(\d+)ms", log)]
        evidence = {
            "schema": "folio-nooir.s3.pro-qemu-multiscript-font-probe.v1",
            "created_utc": datetime.now(timezone.utc).isoformat(),
            "checkout_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
            "firmware_source_commit": args.firmware_source_commit,
            "firmware_bin_sha256": sha256(build / "firmware.bin"),
            "firmware_elf_sha256": sha256(build / "firmware.elf"),
            "font_sha256": sha256(FONT),
            "fixture": fixture,
            "qemu_version": qemu_version,
            "machine": "x4pro",
            "script_set": args.script_set,
            "reader_entries": reader_entries,
            "reader_exit_observed": reader_exit,
            "page_render_ms": render_times,
            "native_cache": cache,
            "missing_glyph_event_count": missing_events,
            "missing_glyph_codepoints": [f"U+{cp:04X}" for cp in missing],
            "reader_heap_at_exit": reader_heap_summary,
            "reader_memory_samples": reader_memory,
            "psram_free_range": [min(row["free"] for row in psram), max(row["free"] for row in psram)] if psram else None,
            "psram_largest_block_range": [min(row["largest"] for row in psram), max(row["largest"] for row in psram)] if psram else None,
            "guest_log_sha256": sha256(log_path),
            "guest_log": str(log_path),
            "screenshot": str(output / "guest" / "shots" / "font-probe-first-page.png"),
            "invocations": invocations,
            "firmware_writes": "not performed",
            "limitations": [
                "Pro firmware-QEMU first-page/Reader-exit probe; not physical-device validation.",
                "No page-turn endurance or runtime weight/style chooser interaction is exercised.",
                "Missing-glyph messages are recorded as observations to distinguish unsupported fallback from runner failure.",
            ],
        }
        (output / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"passed": True, "output": str(output), "missingGlyphs": evidence["missing_glyph_codepoints"],
                          "cache": cache, "readerExit": evidence["reader_exit_observed"]}, indent=2))
    except Exception as error:
        (output / "error.txt").write_text(f"{type(error).__name__}: {error}\n", encoding="utf-8")
        raise
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
