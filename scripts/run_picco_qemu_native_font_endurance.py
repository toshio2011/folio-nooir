#!/usr/bin/env python3
"""Run a 33-entry native-font Reader endurance test on Picco QEMU.

The test uses one exact firmware BIN/ELF pair, a disposable virtual SD image,
and either a TTF or CFF/OTF font. It does not write physical firmware.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import statistics
import sys
import zipfile

from picco_font_settings_fixture import make_settings, require_semantic_settings_load

# Initial open is from FolioLibrary. Reader returns to RecentBooks, where the
# featured cover is visual-only and the 4x2 grid owns book-selection hitboxes.
# In the pinned 480x800 Picco QEMU layout, the first card is x=[6,118), y≈304..520.
FIRST_OPEN_TOUCH = "touch:120,330:500"
RECENT_REOPEN_TOUCH = "touch:60,390:500"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def run(argv: list[str], out: Path, label: str) -> str:
    result = subprocess.run(argv, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, check=False, timeout=1800)
    output_path = out / (label + ".stdout.txt")
    output_path.write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        print(f"[picco-native-font] command failed: {shlex.join(argv)}", file=sys.stderr)
        if result.stdout:
            sys.stderr.write(result.stdout)
            if not result.stdout.endswith("\n"):
                sys.stderr.write("\n")
        raise RuntimeError(
            f"{label} returned {result.returncode}; complete output saved to {output_path}"
        )
    return result.stdout


def write_reader_fixture(path: Path) -> None:
    """Create a deterministic long EPUB for repeated page turns and font-cache pressure."""
    container = """<?xml version="1.0" encoding="UTF-8"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="EPUB/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>
"""
    package = """<?xml version="1.0" encoding="UTF-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="bookid" xml:lang="en">
  <metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="bookid">urn:folio-nooir:picco-native-font-endurance</dc:identifier><dc:title>Picco Native Font Endurance</dc:title><dc:language>en</dc:language></metadata>
  <manifest><item id="chapter" href="chapter.xhtml" media-type="application/xhtml+xml"/></manifest>
  <spine><itemref idref="chapter"/></spine>
</package>
"""
    body = "".join(
        f"<p>Native font endurance page fixture {index}. This paragraph contains enough words to exercise glyph shaping, layout and repeated page rendering on the Picco reader. "
        + ("0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz. " * 6)
        + "</p>"
        for index in range(1200)
    )
    chapter = (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<html xmlns="http://www.w3.org/1999/xhtml"><head><title>Native Font Endurance</title></head>'
        f"<body><h1>Picco Native Font Endurance</h1>{body}</body></html>"
    )
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container)
        archive.writestr("EPUB/content.opf", package)
        archive.writestr("EPUB/chapter.xhtml", chapter)
    with zipfile.ZipFile(path) as archive:
        if archive.read("mimetype") != b"application/epub+zip" or len(archive.read("EPUB/chapter.xhtml")) < 500_000:
            raise RuntimeError("generated native-font EPUB did not pass structural verification")


def build_endurance_steps(family: str) -> list[str]:
    def reopen_session(
        exit_heap: str,
        enter_heap: str,
        turn_heap: str,
        wait_for_section_complete: bool,
    ) -> list[str]:
        steps = [
            "swipe:240,760,240,360:500",
            "wait-log:Exiting activity: EpubReader",
            "expect-log:Entering activity: RecentBooks",
            f"heap:{exit_heap}",
            RECENT_REOPEN_TOUCH,
            "wait-log:Entering activity: EpubReader",
            f"expect-log:Loaded scalable family={family}",
            "wait-log:Page render",
        ]
        if wait_for_section_complete:
            # A reopen may restore a partial section cache and rebuild the
            # remaining pages asynchronously. A rendered page alone does not
            # mean later page-turn input can be handled; wait until that cache
            # build finishes before starting the repeated-session loop.
            steps.extend(["wait-log:section_build_complete", "wait:1"])
        steps.extend([
            f"heap:{enter_heap}",
            "press:down", "wait-log:Page render",
            f"heap:{turn_heap}",
        ])
        return steps

    steps = [
        "heap-on-log:reader-exit=stage=pressure_state_reset",
        "wait-log:Hardware detect: Picco",
        "wait-log:Settings loaded from file publisher_font_family_id=0",
        "expect-no-log:settings_source=defaults",
        "expect-no-log:Settings could not be loaded",
        f"wait-log:Found family: {family}",
        "wait-log:Entering activity: (Home|RecentBooks)",
        "touch:80,32:500", "wait:3",
        FIRST_OPEN_TOUCH, "wait-log:Entering activity: EpubReader",
        # The shared renderer can finish loading the family before the runner
        # observes Reader entry. Assert the already-emitted line instead of
        # waiting for a second load event that will never occur.
        f"expect-log:Loaded scalable family={family}",
        "wait-log:Page render", "heap:first-reader-enter",
        # Section pagination is demand-driven: a partial first page may not
        # finalize until navigation requests pages beyond its watermark. Do not
        # wait for section_build_complete here; require a fresh completed render
        # after the first turn before starting the repeated endurance loop.
        "press:down", "wait-log:Page render",
        "heap:first-reader-turn",
        # The first reopen may resume a partial section cache and rebuild it
        # asynchronously. Finish that build once before starting the repeated
        # loop so every subsequent session restores a complete page cache.
        "repeat:1",
        *reopen_session(
            "reader-warmup-exit",
            "reader-warmup-enter",
            "reader-warmup-turn",
            wait_for_section_complete=True,
        ),
        "end",
        "repeat:31",
        *reopen_session(
            "reader-exit-{i}",
            "reader-enter-{i}",
            "reader-turn-{i}",
            wait_for_section_complete=False,
        ),
        "end",
        "swipe:240,760,240,360:500",
        "wait-log:Exiting activity: EpubReader",
        "expect-log:Entering activity: RecentBooks",
        "heap:final-reader-exit", "wait:2",
        "expect-no-log:Guru Meditation", "expect-no-log:abort()",
    ]
    return steps


def analyze_reader_log(log: str, family: str) -> dict[str, object]:
    """Extract Reader lifecycle and rendering evidence from current Picco logs."""
    return {
        "reader_entries": len(re.findall(r"Entering activity: EpubReader\b", log)),
        "reader_exits": len(re.findall(r"Exiting activity: EpubReader\b", log)),
        "native_family_loads": len(
            re.findall(rf"Loaded scalable family={re.escape(family)}\b", log)
        ),
        "glyph_cache_reports": [
            tuple(map(int, row))
            for row in re.findall(
                r"glyph_cache bytes=(\d+) slots=(\d+) occupied=(\d+) hits=(\d+) "
                r"misses=(\d+) inserts=(\d+) evictions=(\d+)",
                log,
            )
        ],
        "page_render_completions": len(re.findall(r"Page render", log)),
        "page_render_latency_ms": [
            int(value)
            for value in re.findall(r"Page render.*?total=(\d+)ms", log)
        ],
        "reader_exit_internal_heap_samples": [
            {
                "free_internal": int(free),
                "largest_internal_block": int(largest),
            }
            for free, largest in re.findall(
                r"reader_exit stage=pressure_state_reset .*? free=(\d+) largest=(\d+)",
                log,
            )
        ],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--font", type=Path, required=True)
    parser.add_argument("--family", required=True)
    parser.add_argument("--book", type=Path)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    qemu, build, font, out = (p.resolve() for p in (
        args.qemu, args.build_dir, args.font, args.output))
    for path in (qemu, build / "firmware.bin", build / "firmware.elf", font):
        if not path.is_file():
            parser.error(f"missing required input: {path}")
    firmware_bin_sha256 = sha256(build / "firmware.bin")
    firmware_elf_sha256 = sha256(build / "firmware.elf")
    if args.book is not None and not args.book.is_file():
        parser.error(f"missing required input: {args.book}")
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        parser.error("source commit must be a full lowercase Git SHA")
    if out.exists():
        parser.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    book = args.book.resolve() if args.book is not None else out / "native-font-reader-fixture.epub"
    if args.book is None:
        write_reader_fixture(book)
    card = out / "disposable-card.img"
    settings = out / "settings.json"
    settings.write_text(json.dumps(make_settings(
        fontSize=2,
        sdFontFamilyName=args.family,
    )) + "\n", encoding="utf-8")

    run([str(qemu), "sd", "new", "--size", "2050", str(card)], out, "card-create")
    # QEMU's pinned `sd put --to` creates missing destination directories.
    # Avoid a separate nested mkdir that has returned 3 on the disposable card.
    font_destination = f"/.fonts/{args.family}/{font.name}"
    run([str(qemu), "sd", "put", str(card), str(font), "--to",
         f"/.fonts/{args.family}"], out, "font-stage")
    staged_font = out / f"staged-font-roundtrip{font.suffix.lower()}"
    run([str(qemu), "sd", "get", str(card), font_destination, str(staged_font)],
        out, "font-roundtrip")
    if sha256(staged_font) != sha256(font):
        raise RuntimeError(
            f"SD font staging mismatch: expected {sha256(font)}, got {sha256(staged_font)}"
        )
    run([str(qemu), "sd", "put", str(card), str(book)], out, "book-stage")
    run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], out, "settings-directory")
    run([str(qemu), "sd", "put", str(card), str(settings), "--to",
         "/.crosspoint"], out, "settings-stage")
    settings_roundtrip = out / "settings-roundtrip.json"
    run([str(qemu), "sd", "get", str(card), "/.crosspoint/settings.json", str(settings_roundtrip)],
        out, "settings-roundtrip")
    if settings_roundtrip.read_bytes() != settings.read_bytes():
        raise RuntimeError("native font settings did not round-trip from the SD card")
    roundtrip_doc = json.loads(settings_roundtrip.read_text(encoding="utf-8"))
    if roundtrip_doc.get("sdFontFamilyName") != args.family:
        raise RuntimeError("native font settings lost the intended SD family selection")

    steps = build_endurance_steps(args.family)
    script = out / "33-entry-steps.txt"
    script.write_text("\n".join(steps) + "\n", encoding="utf-8")

    qemu_version = run([str(qemu), "--version"], out, "qemu-version")
    runner_hash = sha256(qemu)
    stdout = run([
        str(qemu), "run", str(build), "--machine", "picco",
        "--partitions", "partitions_picco.csv",
        "--sleep", "off", "--timeout", "900", "--sd", str(card),
        "--sd-in-place", "--out", str(out / "guest"), "--script", str(script),
    ], out, "guest")
    records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
    start = next((entry for entry in records if entry.get("type") == "start"), None)
    if not start:
        raise RuntimeError("QEMU start provenance record is missing")
    end = next((entry for entry in reversed(records) if entry.get("type") == "end"), None)
    if not end or not end.get("ok"):
        raise RuntimeError("QEMU script did not report successful completion")

    log_path = out / "guest" / "log.txt"
    log = log_path.read_text(encoding="utf-8", errors="replace")
    require_semantic_settings_load(log)
    if "Settings loaded from file publisher_font_family_id=0" not in log:
        raise RuntimeError("settings did not pass semantic validation")
    if f"Loaded scalable family={args.family}" not in log:
        raise RuntimeError(f"native font was not loaded: {args.family}")
    analysis = analyze_reader_log(log, args.family)
    opens = analysis["reader_entries"]
    exits = analysis["reader_exits"]
    native_loads = analysis["native_family_loads"]
    cache = analysis["glyph_cache_reports"]
    pages = analysis["page_render_completions"]
    render_ms = analysis["page_render_latency_ms"]
    internal_heap = analysis["reader_exit_internal_heap_samples"]
    heap_summary = {}
    internal_heap_summary = {}
    for path in sorted((out / "guest" / "heaps").glob("*.json")):
        snapshot = json.loads(path.read_text(encoding="utf-8"))
        heaps_in_snapshot = snapshot.get("heaps", [])
        psram = next((heap for heap in heaps_in_snapshot if heap.get("name") == "PSRAM"), None)
        if psram:
            heap_summary[path.stem] = {
                "free": psram.get("free"), "minimum_free": psram.get("infoMinFree"),
                "largest_block": psram.get("largest"), "free_blocks": psram.get("nfree"),
            }
        internal_regions = [
            heap for heap in heaps_in_snapshot
            if heap.get("name") == "DRAM"
            and {"INTERNAL", "DEFAULT"} <= set(heap.get("caps", []))
        ]
        if internal_regions:
            internal = max(internal_regions, key=lambda heap: heap.get("free", 0))
            internal_heap_summary[path.stem] = {
                "free": internal.get("free"),
                "minimum_free": internal.get("infoMinFree"),
                "largest_block": internal.get("largest"),
            }
    heaps = list((out / "guest" / "heaps").glob("*.json"))
    if opens != 33 or exits != 33:
        raise RuntimeError(f"expected 33 Reader entries and exits, got {opens}/{exits}")
    if native_loads < 33:
        raise RuntimeError(f"expected native family load on all 33 Reader entries, got {native_loads}")
    if len(cache) < 33 or not any(row[3] + row[4] > 0 for row in cache):
        raise RuntimeError(f"native glyph-cache activity missing: {len(cache)} teardown reports")
    if pages < 66 or len(heaps) < 66:
        raise RuntimeError(f"insufficient rendering/heap evidence: pages={pages}, heaps={len(heaps)}")
    if len(re.findall(r"Page render", log)) < 66:
        raise RuntimeError("Reader pages were not rendered throughout the endurance session")
    if len(render_ms) < 66:
        raise RuntimeError(f"render-latency samples missing: {len(render_ms)}")
    if len(internal_heap) < 33:
        raise RuntimeError(f"Reader-exit internal heap samples missing: {len(internal_heap)}")
    if len(internal_heap_summary) < 33:
        raise RuntimeError(
            f"Reader-exit internal capability snapshots missing: {len(internal_heap_summary)}"
        )
    if not heap_summary:
        raise RuntimeError("QEMU PSRAM heap snapshots missing")
    if "Guru Meditation" in log or "abort()" in log:
        raise RuntimeError("guest reported a crash")
    if sha256(build / "firmware.bin") != firmware_bin_sha256:
        raise RuntimeError("QEMU changed the firmware BIN during endurance validation")
    if sha256(build / "firmware.elf") != firmware_elf_sha256:
        raise RuntimeError("QEMU changed the firmware ELF during endurance validation")

    report = {
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "source_commit": args.source_commit,
        "machine": "Picco",
        "book_fixture_mode": "provided" if args.book else "generated-1200-paragraph-endurance",
        "book_bytes": book.stat().st_size,
        "font_family": args.family,
        "font_sha256": sha256(font),
        "font_format": "TTF" if font.suffix.lower() == ".ttf" else "CFF/OTF",
        "book_sha256": sha256(book),
        "firmware_bin_bytes": (build / "firmware.bin").stat().st_size,
        "firmware_bin_sha256": firmware_bin_sha256,
        "firmware_elf_bytes": (build / "firmware.elf").stat().st_size,
        "firmware_elf_sha256": firmware_elf_sha256,
        "qemu_version": qemu_version.strip(),
        "qemu_runner_sha256": runner_hash,
        "runner_sha256": sha256(Path(__file__).resolve()),
        "qemu_prepared_flash_sha256": start.get("flash", {}).get("sha256"),
        "qemu_app_input_path": start.get("flash", {}).get("app"),
        "reader_entries": opens, "reader_exits": exits,
        "native_family_loads": native_loads,
        "page_render_completions": pages, "heap_snapshots": len(heaps),
        "page_render_latency_ms": {"samples": render_ms, "min": min(render_ms) if render_ms else None,
                                   "median": statistics.median(render_ms) if render_ms else None,
                                   "max": max(render_ms) if render_ms else None},
        "reader_exit_internal_heap_samples": internal_heap,
        "reader_exit_internal_heap_snapshots": internal_heap_summary,
        "heap_fragmentation_samples": [1.0 - sample["largest_internal_block"] / sample["free_internal"]
                                       for sample in internal_heap if sample["free_internal"]],
        "psram_heap_snapshots": heap_summary,
        "native_cache_teardown_reports": len(cache),
        "glyph_cache_bytes": cache[0][0],
        "glyph_cache_hits": sum(row[3] for row in cache),
        "glyph_cache_misses": sum(row[4] for row in cache),
        "glyph_cache_inserts": sum(row[5] for row in cache),
        "glyph_cache_evictions": sum(row[6] for row in cache),
        "firmware_writes": "not performed",
        "hardware_validation": "deferred; QEMU modeled behavior only",
    }
    (out / "evidence.json").write_text(json.dumps(report, indent=2) + "\n")
    (out / "SHA256SUMS").write_text(
        "".join(f"{sha256(path)}  {path.relative_to(out)}\n"
                for path in sorted(out.rglob("*")) if path.is_file()
                and path.name not in {"SHA256SUMS", "disposable-card.img"}))
    print(json.dumps({"passed": True, **report}))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"[picco-native-font] FAILED: {type(exc).__name__}: {exc}", file=sys.stderr)
        raise
