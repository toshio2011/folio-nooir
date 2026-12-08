#!/usr/bin/env python3
"""Focused Picco QEMU smoke for shared Lexend Deca/Bitter settings and rendering."""

from __future__ import annotations

import argparse
import csv
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import subprocess
import zipfile

from picco_font_settings_fixture import make_settings, require_semantic_settings_load


FAMILIES = {"lexend-deca": "Lexend Deca", "bitter": "Bitter"}
POINT_SIZES = (8, 14, 22)


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def run(argv: list[str], log_path: Path) -> str:
    result = subprocess.run(argv, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            check=False, timeout=900)
    log_path.write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{argv[0]} returned {result.returncode}; full output: {log_path}\n{result.stdout}")
    return result.stdout


def make_book(path: Path) -> None:
    container = ('<?xml version="1.0"?><container version="1.0" '
                 'xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles>'
                 '<rootfile full-path="EPUB/content.opf" media-type="application/oebps-package+xml"/>'
                 '</rootfiles></container>')
    package = ('<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" '
               'version="3.0" unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
               '<dc:identifier id="id">urn:picco:builtin-font-smoke</dc:identifier>'
               '<dc:title>Picco Builtin Font Smoke</dc:title><dc:language>en</dc:language></metadata>'
               '<manifest><item id="ch" href="chapter.xhtml" media-type="application/xhtml+xml"/>'
               '</manifest><spine><itemref idref="ch"/></spine></package>')
    arabic = "بِسْمِ اللَّهِ الرَّحْمَٰنِ الرَّحِيمِ"
    styled_runs = (
        "<p>Regular style probe: A quick reading sample.</p>"
        "<p><strong>Bold style probe: A quick reading sample.</strong></p>"
        "<p><em>Italic style probe: A quick reading sample.</em></p>"
        "<p><strong><em>Bold italic style probe: A quick reading sample.</em></strong></p>"
    )
    body = " ".join(("Picco scalable font rendering and Arabic fallback validation. " * 20) + arabic
                    for _ in range(16))
    chapter = (f'<?xml version="1.0"?><html xmlns="http://www.w3.org/1999/xhtml"><head>'
               '<title>Font smoke</title></head><body><h1>Scalable font smoke</h1>'
               f'{styled_runs}<p>{body}</p></body></html>')
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container)
        archive.writestr("EPUB/content.opf", package)
        archive.writestr("EPUB/chapter.xhtml", chapter)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    qemu, build, out = args.qemu.resolve(), args.build_dir.resolve(), args.output.resolve()
    for path in (qemu, build / "firmware.bin", build / "firmware.elf", build / "firmware.map"):
        if not path.is_file():
            parser.error(f"missing required input: {path}")
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        parser.error("source commit must be a full lowercase Git SHA")
    if out.exists():
        parser.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    book = out / "font-smoke.epub"
    make_book(book)

    cases = []
    for stable_id, display_name in FAMILIES.items():
        for point_size in POINT_SIZES:
            case = f"{stable_id}-{point_size}pt"
            case_dir = out / case
            case_dir.mkdir()
            card = case_dir / "picco-card.img"
            run([str(qemu), "sd", "new", "--size", "2050", str(card)], case_dir / "sd-create.log")
            run([str(qemu), "sd", "put", str(card), str(book)], case_dir / "book-stage.log")
            run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], case_dir / "settings-directory.log")
            legacy_index = min(range(4), key=lambda index: abs((12 + index * 2) - point_size))
            settings = make_settings(fontFamily=0, fontSize=legacy_index,
                                     readerFontFamilyId=stable_id, fontSizePt=point_size)
            settings_path = case_dir / "settings.json"
            settings_path.write_text(json.dumps(settings) + "\n", encoding="utf-8")
            run([str(qemu), "sd", "put", str(card), str(settings_path), "--to", "/.crosspoint"],
                case_dir / "settings-stage.log")
            steps = case_dir / "steps.txt"
            steps.write_text("\n".join([
                "repeat:1",
                "wait-log:Hardware detect: Picco",
                "wait-log:Settings loaded from file",
                "expect-no-log:settings_source=defaults",
                "touch:80,32:500", "wait:3", "touch:120,330:500",
                "wait-log:Entering activity: EpubReader",
                f"expect-log:Loaded shared built-in family={display_name} point={point_size}",
                "wait-log:Page render", "wait:2", "shot:reader-page-1", "heap:font-active",
                "press:down", "wait-log:Page render", "wait-log:reader_quiescent reason=render_complete",
                "wait:1", "shot:reader-page-2", "heap:after-page-turn", "end",
            ]) + "\n", encoding="utf-8")
            qemu_run = run([str(qemu), "run", str(build), "--machine", "picco", "--partitions",
                 "partitions_picco.csv", "--sleep", "off", "--timeout", "180",
                 "--sd", str(card), "--sd-in-place", "--out", str(case_dir / "guest"),
                 "--script", str(steps)], case_dir / "qemu.stdout.txt")
            records = [json.loads(line) for line in qemu_run.splitlines() if line.startswith("{")]
            end = next((record for record in reversed(records) if record.get("type") == "end"), None)
            if not end or not end.get("ok"):
                raise RuntimeError(f"{case}: QEMU script did not report successful completion")
            log = (case_dir / "guest" / "log.txt").read_text(encoding="utf-8", errors="replace")
            require_semantic_settings_load(log)
            load_line = f"Loaded shared built-in family={display_name}"
            if load_line not in log or f"point={point_size}" not in log:
                raise RuntimeError(f"{case}: expected active scalable family and size in guest log")
            render_samples = [int(value) for value in re.findall(r"Page render[^\n]*?total=(\d+)ms", log)]
            if len(render_samples) < 2:
                raise RuntimeError(f"{case}: expected two rendered pages with timing samples")
            screenshots = sorted((case_dir / "guest" / "shots").glob("reader-page-*.png"))
            if len(screenshots) != 2:
                raise RuntimeError(f"{case}: expected two Reader screenshots, found {len(screenshots)}")
            heaps = list((case_dir / "guest" / "heaps").glob("*.json"))
            if not heaps:
                raise RuntimeError(f"{case}: QEMU did not capture active-font heap state")
            heap_samples = []
            for heap_path in heaps:
                heap_doc = json.loads(heap_path.read_text(encoding="utf-8"))
                for heap in heap_doc.get("heaps", []):
                    if heap.get("name") == "PSRAM" or (heap.get("name") == "DRAM" and
                                                          {"INTERNAL", "DEFAULT"} <= set(heap.get("caps", []))):
                        heap_samples.append({"name": heap.get("name"), "free": heap.get("free"),
                                             "largest_block": heap.get("largest"),
                                             "minimum_free": heap.get("infoMinFree")})
            cases.append({
                "family_id": stable_id, "family": display_name, "point_size": point_size,
                "reader_page_renders": len(render_samples), "render_latency_ms": render_samples,
                "heap_snapshot_count": len(heaps), "runtime_heap_samples": heap_samples,
                "screenshots": [str(path.relative_to(out)) for path in screenshots],
                "guest_log": str((case_dir / "guest" / "log.txt").relative_to(out)),
            })

    app_slot_bytes = None
    with Path("partitions_picco.csv").open(encoding="utf-8") as partitions:
        for row in csv.reader(line for line in partitions if line.strip() and not line.lstrip().startswith("#")):
            if len(row) >= 5 and row[0].strip() == "app":
                app_slot_bytes = int(row[4].strip(), 0)
                break
    if app_slot_bytes is None:
        raise RuntimeError("Picco app partition size could not be read")
    bin_bytes = (build / "firmware.bin").stat().st_size
    report = {
        "created_utc": datetime.now(timezone.utc).isoformat(), "source_commit": args.source_commit,
        "machine": "Picco QEMU", "settings_semantic_validation": "passed",
        "families_and_point_sizes": cases,
        "firmware_bin_bytes": bin_bytes, "app_slot_bytes": app_slot_bytes,
        "firmware_bin_percent_of_app_slot": round(100 * bin_bytes / app_slot_bytes, 2),
        "firmware_bin_sha256": sha256(build / "firmware.bin"),
        "firmware_elf_bytes": (build / "firmware.elf").stat().st_size,
        "firmware_elf_sha256": sha256(build / "firmware.elf"),
        "firmware_map_sha256": sha256(build / "firmware.map"),
        "firmware_write": "not performed", "hardware_acceptance": "deferred",
    }
    (out / "evidence.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"passed": True, **report}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
