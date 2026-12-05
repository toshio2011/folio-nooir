#!/usr/bin/env python3
"""Exercise embedded EPUB font staging through the Picco SD/PSRAM QEMU backend."""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import sys
import zipfile
from xml.sax.saxutils import escape

from picco_font_settings_fixture import make_settings, require_semantic_settings_load


FAMILY = "Nooir Bridge Fixture"
_MASK64 = (1 << 64) - 1


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def rendered_page_captures(guest_dir: Path) -> list[Path]:
    """Return page screenshots emitted by the pinned eink-qemu 0.9.3 runner."""
    return sorted((guest_dir / "shots").glob("publisher-font-page-*.png"))


def family_id(name: str) -> int:
    value = " ".join(name.strip().split())
    result = 14695981039346656037
    for byte in value.encode("utf-8"):
        if 65 <= byte <= 90:
            byte += 32
        result = ((result ^ byte) * 1099511628211) & _MASK64
    return result or 1


def make_epub(path: Path, font: Path, family: str) -> None:
    ext = font.suffix.lower()
    if ext not in {".ttf", ".otf"}:
        raise ValueError("publisher font fixture must be a .ttf or .otf file")
    css_format = "truetype" if ext == ".ttf" else "opentype"
    font_media = "font/ttf" if ext == ".ttf" else "font/otf"
    safe_family = escape(family, {'"': "&quot;", "'": "&apos;"})
    container = """<?xml version="1.0" encoding="UTF-8"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
  <rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>
"""
    package = f"""<?xml version="1.0" encoding="UTF-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="bookid" xml:lang="en" prefix="dcterms: http://purl.org/dc/terms/">
  <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
    <dc:identifier id="bookid">urn:folio-nooir:publisher-font-fixture</dc:identifier>
    <dc:title>Publisher Font Staging Fixture</dc:title>
    <dc:language>en</dc:language>
    <meta property="dcterms:modified">2026-12-04T00:00:00Z</meta>
  </metadata>
  <manifest>
    <item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>
    <item id="css" href="styles.css" media-type="text/css"/>
    <item id="font" href="fonts/fixture{ext}" media-type="{font_media}"/>
    <item id="chapter" href="chapter.xhtml" media-type="application/xhtml+xml"/>
  </manifest>
  <spine><itemref idref="chapter"/></spine>
</package>
"""
    stylesheet = f"""@font-face {{
  font-family: "{safe_family}";
  src: url("fonts/fixture{ext}") format("{css_format}");
  font-weight: 400;
  font-style: normal;
}}
body {{ font-family: "{safe_family}"; }}
"""
    repeated = "".join(
        "<p>Embedded face bytes are read from the EPUB, staged to SD, reopened by FreeInk, then released. "
        "0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz.</p>\\n"
        for _ in range(40)
    )
    chapter = f"""<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml" xml:lang="en">
<head><title>Staging check</title><link rel="stylesheet" type="text/css" href="styles.css"/></head>
<body><h1>Picco publisher-font staging</h1>{repeated}</body></html>
"""
    nav = """<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml"><head><title>Contents</title></head>
<body><nav epub:type="toc" xmlns:epub="http://www.idpf.org/2007/ops"><ol><li><a href="chapter.xhtml">Staging check</a></li></ol></nav></body></html>
"""
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container, compress_type=zipfile.ZIP_DEFLATED)
        archive.writestr("OEBPS/content.opf", package, compress_type=zipfile.ZIP_DEFLATED)
        archive.writestr("OEBPS/styles.css", stylesheet, compress_type=zipfile.ZIP_DEFLATED)
        archive.writestr("OEBPS/chapter.xhtml", chapter, compress_type=zipfile.ZIP_DEFLATED)
        archive.writestr("OEBPS/nav.xhtml", nav, compress_type=zipfile.ZIP_DEFLATED)
        archive.write(font, f"OEBPS/fonts/fixture{ext}", compress_type=zipfile.ZIP_DEFLATED)


def run(argv: list[str], out: Path, label: str) -> str:
    result = subprocess.run(argv, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            check=False, timeout=1800)
    (out / f"{label}.stdout.txt").write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        print(f"[picco-publisher-font] failed: {shlex.join(argv)}", file=sys.stderr)
        if result.stdout:
            sys.stderr.write(result.stdout)
            if not result.stdout.endswith("\n"):
                sys.stderr.write("\n")
        raise RuntimeError(f"{label} returned {result.returncode}")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--font", type=Path, required=True)
    parser.add_argument("--family", default=FAMILY)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    qemu, build, font, out = (path.resolve() for path in (args.qemu, args.build_dir, args.font, args.output))
    for path in (qemu, build / "firmware.bin", build / "firmware.elf", font):
        if not path.is_file():
            parser.error(f"missing required input: {path}")
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        parser.error("source commit must be a full lowercase Git SHA")
    if out.exists():
        parser.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    fixture = out / "000-publisher-font-fixture.epub"
    make_epub(fixture, font, args.family)
    selected_id = family_id(args.family)
    settings = out / "settings.json"
    settings.write_text(json.dumps(make_settings(
        fontSize=2,
        epubPublisherFontFamilyId=selected_id,
    )) + "\n", encoding="utf-8")
    settings_doc = json.loads(settings.read_text(encoding="utf-8"))
    if settings_doc.get("epubPublisherFontFamilyId") != selected_id:
        raise RuntimeError("publisher-font settings fixture lost the intended family selection")

    card = out / "disposable-publisher-font-card.img"
    run([str(qemu), "sd", "new", "--size", "2050", str(card)], out, "card-create")
    run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], out, "settings-directory")
    run([str(qemu), "sd", "put", str(card), str(settings), "--to", "/.crosspoint"],
        out, "settings-stage")
    settings_roundtrip = out / "settings-roundtrip.json"
    run([str(qemu), "sd", "get", str(card), "/.crosspoint/settings.json", str(settings_roundtrip)],
        out, "settings-roundtrip")
    if settings_roundtrip.read_bytes() != settings.read_bytes():
        raise RuntimeError("publisher font settings did not round-trip from the SD card")
    run([str(qemu), "sd", "put", str(card), str(fixture)], out, "book-stage")

    steps = [
        "heap-on-log:publisher-reader-exit=stage=after_activity_destroyed",
        "timeout:60",
        "wait-log:Hardware detect: Picco",
        "timeout:60",
        f"wait-log:Settings loaded from file publisher_font_family_id={selected_id}",
        "expect-no-log:settings_source=defaults",
        "expect-no-log:Settings could not be loaded",
        "timeout:60",
        "wait-log:Entering activity: (Home|RecentBooks)",
        "touch:80,32:500",
        "wait:3",
        "touch:120,330:500",
        "timeout:60",
        "wait-log:Entering activity: EpubReader",
        "timeout:60",
        f"wait-log:Loaded publisher family={selected_id}",
        "timeout:60",
        "wait-log:Page render",
        # Let the first grayscale waveform settle before taking the capture.
        # eink-qemu can still expose a transient panel frame after the render
        # log appears, so the screenshot must follow a short settling interval.
        "wait:2",
        "shot:publisher-font-page-1",
        "heap:publisher-font-page-1",
        "press:down",
        "timeout:60",
        "wait-log:Page render",
        "wait-log:reader_quiescent reason=render_complete",
        "wait:1",
        "shot:publisher-font-page-2",
        "heap:publisher-font-page-2",
        "swipe:240,760,240,360:500",
        "timeout:60",
        "wait-log:Exiting activity: EpubReader",
        "timeout:60",
        "wait-log:Entering activity: RecentBooks",
        "heap:publisher-font-reader-exit",
        "expect-no-log:Could not remove staged face",
        "expect-no-log:Guru Meditation",
        "expect-no-log:abort()",
    ]
    steps_path = out / "publisher-font-steps.txt"
    steps_path.write_text("\n".join(steps) + "\n", encoding="utf-8")
    qemu_version = run([str(qemu), "--version"], out, "qemu-version")
    try:
        stdout = run([
            str(qemu), "run", str(build), "--machine", "picco",
            "--partitions", "partitions_picco.csv", "--sleep", "off", "--timeout", "900",
            "--sd", str(card), "--sd-in-place", "--out", str(out / "guest"),
            "--script", str(steps_path),
        ], out, "guest")
    except RuntimeError:
        guest_log = out / "guest" / "log.txt"
        if guest_log.is_file():
            lines = guest_log.read_text(encoding="utf-8", errors="replace").splitlines()
            print("[picco-publisher-font] guest log tail:", file=sys.stderr)
            sys.stderr.write("\n".join(lines[-200:]) + "\n")
        raise
    records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
    start = next((record for record in records if record.get("type") == "start"), None)
    end = next((record for record in reversed(records) if record.get("type") == "end"), None)
    if not start or not end or not end.get("ok"):
        raise RuntimeError("QEMU publisher-font session did not report successful start/end")

    guest_log = out / "guest" / "log.txt"
    log = guest_log.read_text(encoding="utf-8", errors="replace")
    require_semantic_settings_load(log)
    if f"Settings loaded from file publisher_font_family_id={selected_id}" not in log:
        raise RuntimeError("settings were not semantically loaded with the requested publisher family")
    if "Reader publisher font selection is disabled" in log:
        raise RuntimeError("Reader publisher-font selection remained disabled")
    if f"Loaded publisher family={selected_id}" not in log:
        raise RuntimeError("native publisher family was not loaded from the embedded EPUB face")
    if len(re.findall(r"Page render", log)) < 2:
        raise RuntimeError("expected two publisher-font page renders")
    if "Could not remove staged face" in log or "Guru Meditation" in log or "abort()" in log:
        raise RuntimeError("publisher font session reported cleanup failure or a guest crash")
    # eink-qemu 0.9.3 writes `shot:` captures as PNGs under `guest/shots`.
    # Keep this tied to the pinned runner's actual output contract so a
    # successful render is not misreported as missing because of a stale BMP
    # path from an earlier runner version.
    screenshots = rendered_page_captures(out / "guest")
    if len(screenshots) != 2:
        raise RuntimeError(f"expected two rendered captures, found {len(screenshots)}")
    heaps = sorted((out / "guest" / "heaps").glob("*.json"))
    psram = []
    for snapshot_path in heaps:
        snapshot = json.loads(snapshot_path.read_text(encoding="utf-8"))
        match = next((heap for heap in snapshot.get("heaps", []) if heap.get("name") == "PSRAM"), None)
        if match:
            psram.append({
                "name": snapshot_path.name,
                "free": match.get("free"),
                "minimum_free": match.get("infoMinFree"),
                "largest_block": match.get("largest"),
            })
    reader_entries = len(re.findall(r"Entering activity: EpubReader\b", log))
    reader_exits = len(re.findall(r"Exiting activity: EpubReader\b", log))
    if reader_entries != 1 or reader_exits != 1:
        raise RuntimeError(f"expected one Reader entry/exit, got {reader_entries}/{reader_exits}")
    if len(psram) < 3:
        raise RuntimeError(f"expected at least three PSRAM heap snapshots, found {len(psram)}")
    capture_hashes = {path.name: sha256(path) for path in screenshots}
    if len(set(capture_hashes.values())) != 2:
        raise RuntimeError("the two publisher-font page captures are identical")
    report = {
        "source_commit": args.source_commit,
        "qemu_version": qemu_version.strip(),
        "qemu_sha256": sha256(qemu),
        "firmware_bin_sha256": sha256(build / "firmware.bin"),
        "firmware_elf_sha256": sha256(build / "firmware.elf"),
        "fixture_font_sha256": sha256(font),
        "fixture_epub_sha256": sha256(fixture),
        "family": args.family,
        "family_id": selected_id,
        "reader_entries": reader_entries,
        "reader_exits": reader_exits,
        "page_render_records": len(re.findall(r"Page render", log)),
        "capture_sha256": capture_hashes,
        "psram_snapshots": psram,
        "qemu_start": start,
        "qemu_end": end,
    }
    (out / "publisher-font-evidence.json").write_text(
        json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        print(f"[picco-publisher-font] ERROR: {error}", file=sys.stderr)
        raise
