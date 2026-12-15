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


def inspect_fat_mirrors(card: Path) -> dict[str, object]:
    """Read FAT geometry and compare mirrored FAT bytes without modifying the card."""
    with card.open("rb") as image:
        mbr = image.read(512)
        partition_offset = 0
        partition_sectors = 0
        if mbr[510:512] == b"\x55\xaa":
            partitions = []
            for index in range(4):
                entry = mbr[446 + index * 16:462 + index * 16]
                if entry[4] in {0x0B, 0x0C}:
                    start = int.from_bytes(entry[8:12], "little")
                    sectors = int.from_bytes(entry[12:16], "little")
                    if start and sectors:
                        partitions.append((start, sectors))
            if len(partitions) != 1:
                raise RuntimeError("disposable SD image must have exactly one FAT32 partition")
            partition_offset = partitions[0][0] * 512
            partition_sectors = partitions[0][1]
            image.seek(partition_offset)
        else:
            image.seek(0)
        boot = image.read(512)
        bytes_per_sector = int.from_bytes(boot[11:13], "little")
        reserved_sectors = int.from_bytes(boot[14:16], "little")
        fat_count = boot[16]
        fat16_sectors = int.from_bytes(boot[22:24], "little")
        fat_sectors = fat16_sectors or int.from_bytes(boot[36:40], "little")
        if (bytes_per_sector not in {512, 1024, 2048, 4096} or reserved_sectors == 0 or
                fat_count < 2 or fat_sectors == 0):
            raise RuntimeError("disposable SD card has unsupported FAT geometry")
        fat_bytes = fat_sectors * bytes_per_sector
        fat_start = partition_offset + reserved_sectors * bytes_per_sector
        fat_end = fat_start + fat_bytes * fat_count
        if (fat_end > card.stat().st_size or
                partition_sectors and fat_end > partition_offset + partition_sectors * 512):
            raise RuntimeError("FAT geometry extends beyond the disposable SD image")
        image.seek(fat_start)
        reference = image.read(fat_bytes)
        if len(reference) != fat_bytes:
            raise RuntimeError("could not read the first FAT copy")
        first = hashlib.sha256(reference).hexdigest()
        results = []
        for copy_index in range(1, fat_count):
            image.seek(fat_start + copy_index * fat_bytes)
            candidate_hash = hashlib.sha256()
            mismatches = 0
            first_differences = []
            compared = 0
            while compared < fat_bytes:
                size = min(1024 * 1024, fat_bytes - compared)
                candidate = image.read(size)
                baseline = reference[compared:compared + size]
                if len(candidate) != size:
                    raise RuntimeError(f"could not read FAT copy {copy_index + 1}")
                candidate_hash.update(candidate)
                for offset, (left, right) in enumerate(zip(baseline, candidate)):
                    if left != right:
                        mismatches += 1
                        if len(first_differences) < 8:
                            first_differences.append({
                                "offset": compared + offset,
                                "fat0": left,
                                f"fat{copy_index}": right,
                            })
                compared += size
            results.append({
                "copy": copy_index,
                "sha256": candidate_hash.hexdigest(),
                "matches_fat0": mismatches == 0,
                "mismatched_bytes": mismatches,
                "first_differences": first_differences,
            })
    return {
        "bytes_per_sector": bytes_per_sector,
        "fat_count": fat_count,
        "fat_bytes": fat_bytes,
        "partition_offset_bytes": partition_offset,
        "partition_sectors": partition_sectors,
        "fat0_sha256": first,
        "mirrors": results,
        "matches": all(result["matches_fat0"] for result in results),
    }


def save_fat_mirror_report(card: Path, output: Path, label: str) -> dict[str, object]:
    report = inspect_fat_mirrors(card)
    path = output / f"{label}.json"
    path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if not report["matches"]:
        print(f"[picco-publisher-font] FAT mirror mismatch report: {path}", file=sys.stderr)
    return report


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


def fixture_face_id(family: int, font: Path, weight: int = 400, style: int = 1,
                    filename: str = "fixture") -> int:
    """Match Catalog::stableFaceId for one generated CSS face."""
    path = f"OEBPS/fonts/{filename}{font.suffix.lower()}"
    font_format = 0 if font.suffix.lower() == ".ttf" else 1
    result = 14695981039346656037
    identity = (
        [((family >> shift) & 0xFF) for shift in range(0, 64, 8)]
        + [weight & 0xFF, weight & 0xFF, style, font_format]
        + list(path.encode("utf-8"))
    )
    for byte in identity:
        result = ((result ^ byte) * 1099511628211) & _MASK64
    return result or 1


def native_face_activation_marker(face_id: int, point_size: int) -> str:
    return f"Activated shared publisher face={face_id} point={point_size}"


def book_settings_path(book_path: str) -> str:
    """Match ReaderPersonalizationStore's case-sensitive FNV-1a path key."""
    result = 14695981039346656037
    for byte in book_path.encode("utf-8"):
        result = ((result ^ byte) * 1099511628211) & _MASK64
    return f"/.crosspoint/reader-books/{result:016x}.json"


def require_publisher_font_loaded(log: str, selected_face_id: int, point_size: int) -> None:
    activation = re.search(
        rf"{re.escape(native_face_activation_marker(selected_face_id, point_size))} "
        r"bytes=([1-9][0-9]*) id=([1-9][0-9]*)",
        log,
    )
    if not activation:
        raise RuntimeError("selected native publisher face was not activated by the shared CSS renderer")
    loaded = activation.start()
    disabled = log.find("Reader publisher font selection is disabled")
    if disabled > loaded:
        raise RuntimeError("native publisher-font selection became disabled after chooser confirmation")
    unavailable = log.find("Reader publisher selection unavailable")
    if unavailable > loaded:
        raise RuntimeError("native publisher-font selection became unavailable after chooser confirmation")


def require_style_faces_loaded(log: str, face_ids: dict[str, int], point_size: int) -> None:
    missing = [name for name, face_id in face_ids.items()
               if not re.search(
                   rf"{re.escape(native_face_activation_marker(face_id, point_size))} "
                   r"bytes=([1-9][0-9]*) id=([1-9][0-9]*)", log)]
    if missing:
        raise RuntimeError(f"native publisher CSS face activation missing for: {', '.join(missing)}")


def require_cold_cached_page_activation(log: str, family_id: int, face_id: int, point_size: int) -> None:
    """Require the restored CSS plan to activate before the first cold page paint."""
    if "Parameters do not match" in log or "section_deserialize_fail" in log:
        raise RuntimeError("cold Reader rejected the saved section cache instead of restoring cached pagination")
    restore = re.search(r"publisher_css_cache_restore elements=\d+ spans=([1-9][0-9]*)", log)
    plan = re.search(
        r"publisher_css_plan source_spans=([1-9][0-9]*) plan_spans=([1-9][0-9]*) resolved=([1-9][0-9]*) "
        rf"family={family_id} pt={point_size} gens=([1-9][0-9]*)/([1-9][0-9]*)/([1-9][0-9]*)",
        log,
    )
    binding = re.search(
        rf"publisher_font_bind family={family_id} pt={point_size} bitmap=(-?[1-9][0-9]*) css=1 "
        r"pub=([1-9][0-9]*) cat=([1-9][0-9]*) provider=([1-9][0-9]*)",
        log,
    )
    activation = re.search(
        rf"{re.escape(native_face_activation_marker(face_id, point_size))} bytes=[1-9][0-9]* id=-?[1-9][0-9]*",
        log,
    )
    first_render = re.search(r"\[ERS\] Page render", log)
    if not restore or not plan or not binding or not activation or not first_render:
        raise RuntimeError("cold cached page did not restore spans, resolve its CSS plan, bind identity, and activate")
    generations = tuple(int(plan.group(index)) for index in (4, 5, 6))
    bound_generations = tuple(int(binding.group(index)) for index in (2, 3, 4))
    if generations != bound_generations:
        raise RuntimeError("restored CSS plan generations do not match the current Reader/provider binding")
    if not (restore.start() < plan.start() < activation.start() < first_render.start()):
        raise RuntimeError("native publisher face activated after, not during, cached first-page rendering")


def make_epub(path: Path, fonts: dict[str, Path], family: str, repeated_paragraphs: int) -> None:
    specs = {
        "regular": (400, "normal", 1, "fixture"),
        "bold": (700, "normal", 1, "fixture-bold"),
        "italic": (400, "italic", 2, "fixture-italic"),
        "bold_italic": (700, "italic", 2, "fixture-bold-italic"),
    }
    if "regular" not in fonts:
        raise ValueError("publisher font fixture requires a regular face")
    for name, font in fonts.items():
        if name not in specs or font.suffix.lower() not in {".ttf", ".otf"}:
            raise ValueError(f"unsupported publisher font fixture face: {name} ({font})")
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
    {''.join(f'<item id="font-{name}" href="fonts/{specs[name][3]}{font.suffix.lower()}" media-type="font/{"ttf" if font.suffix.lower() == ".ttf" else "otf"}"/>' for name, font in fonts.items())}
    <item id="chapter" href="chapter.xhtml" media-type="application/xhtml+xml"/>
  </manifest>
  <spine><itemref idref="chapter"/></spine>
</package>
"""
    css_rules = []
    for name, font in fonts.items():
        weight, style_name, _, basename = specs[name]
        ext = font.suffix.lower()
        fmt = "truetype" if ext == ".ttf" else "opentype"
        css_rules.append(
            f'@font-face {{ font-family: "{safe_family}"; '
            f'src: url("fonts/{basename}{ext}") format("{fmt}"); '
            f'font-weight: {weight}; font-style: {style_name}; }}'
        )
    stylesheet = "\n".join(css_rules) + f'\nbody {{ font-family: "{safe_family}"; }}\n'
    repeated = "".join(
        "<p>Embedded face bytes are read from the EPUB, staged to SD, reopened by FreeInk, then released. "
        "0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz.</p>\\n"
        for _ in range(repeated_paragraphs)
    )
    chapter = f"""<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml" xml:lang="en">
<head><title>Staging check</title><link rel="stylesheet" type="text/css" href="styles.css"/></head>
<body><h1>Picco publisher-font staging</h1>
<p><span>Regular publisher text</span> <b>Bold publisher text</b> <i>Italic publisher text</i> <b><i>Bold italic publisher text</i></b></p>
<p xml:lang="ar" dir="rtl">بِسْمِ اللَّهِ الرَّحْمَٰنِ الرَّحِيمِ ۞ إِنَّ مَعَ الْعُسْرِ يُسْرًا</p>
{repeated}</body></html>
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
        for name, font in fonts.items():
            archive.write(font, f"OEBPS/fonts/{specs[name][3]}{font.suffix.lower()}",
                          compress_type=zipfile.ZIP_DEFLATED)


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
    parser.add_argument("--font-bold", type=Path)
    parser.add_argument("--font-italic", type=Path)
    parser.add_argument("--font-bold-italic", type=Path)
    parser.add_argument("--family", default=FAMILY)
    parser.add_argument("--point-size", type=int, choices=range(8, 23), default=14)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    qemu, build, font, out = (path.resolve() for path in (args.qemu, args.build_dir, args.font, args.output))
    for path in (qemu, build / "firmware.bin", build / "firmware.elf", font):
        if not path.is_file():
            parser.error(f"missing required input: {path}")
    firmware_bin_sha256 = sha256(build / "firmware.bin")
    firmware_elf_sha256 = sha256(build / "firmware.elf")
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        parser.error("source commit must be a full lowercase Git SHA")
    if out.exists():
        parser.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    fixture = out / "000-publisher-font-fixture.epub"
    style_inputs = {
        name: path.resolve()
        for name, path in {
            "bold": args.font_bold,
            "italic": args.font_italic,
            "bold_italic": args.font_bold_italic,
        }.items() if path is not None
    }
    if style_inputs and len(style_inputs) != 3:
        parser.error("provide all three additional faces to validate all four CSS styles")
    fonts = {"regular": font, **style_inputs}
    for style_name, style_font in fonts.items():
        if not style_font.is_file():
            parser.error(f"missing {style_name} font input: {style_font}")
    if len({sha256(path) for path in fonts.values()}) != len(fonts):
        parser.error("each CSS style must use a distinct font file")
    # Mixed-face activation causes bounded one-face residency to reopen each
    # selected CSS face as styles alternate. Keep enough content to force page
    # turning, while avoiding forty redundant paragraphs making a QEMU smoke
    # exercise full-chapter reflow rather than face selection and rendering.
    make_epub(fixture, fonts, args.family, repeated_paragraphs=12 if len(fonts) > 1 else 40)
    selected_id = family_id(args.family)
    style_identity = {
        "regular": (400, 1, "fixture"),
        "bold": (700, 1, "fixture-bold"),
        "italic": (400, 2, "fixture-italic"),
        "bold_italic": (700, 2, "fixture-bold-italic"),
    }
    face_ids = {
        name: fixture_face_id(selected_id, source, *style_identity[name])
        for name, source in fonts.items()
    }
    selected_face_id = face_ids["regular"]
    reader_book_path = "/000-publisher-font-fixture.epub"
    per_book_path = book_settings_path(reader_book_path)
    settings = out / "settings.json"
    settings.write_text(json.dumps(make_settings(
        fontSize=2,
        fontSizePt=args.point_size,
        epubPublisherFontFamilyId=0,
    )) + "\n", encoding="utf-8")
    settings_doc = json.loads(settings.read_text(encoding="utf-8"))
    if settings_doc.get("epubPublisherFontFamilyId") != 0:
        raise RuntimeError("publisher-font chooser fixture must start with the Reader default")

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
    save_fat_mirror_report(card, out, "fat-mirrors-before-guest")

    steps = [
        "heap-on-log:publisher-reader-exit=stage=pressure_state_reset",
        "wait-log:Picco touch power-on acknowledged",
        "timeout:60",
        "wait-log:Settings loaded from file",
        "expect-no-log:settings_source=defaults",
        "expect-no-log:Settings could not be loaded",
        "timeout:60",
        "wait-log:Entering activity: (Home|RecentBooks)",
        "touch:80,32:500",
        "wait:3",
        "touch:120,330:500",
        "timeout:60",
        "wait-log:Entering activity: EpubReader",
        "wait-log:Page render",
        "timeout:60",
        # Picco has no Confirm key in the QEMU model. Open the existing
        # top-edge menu gesture and activate the third menu row by touch.
        "swipe:270,32,270,330:500",
        "timeout:60",
        "wait-log:Entering activity: EpubReaderMenu",
        "touch:150,645:300",
        "timeout:60",
        "wait-log:Entering activity: EpubPublisherFontChooser",
        # The chooser is a centered two-row popup for the default and the
        # fixture's single embedded family on this disposable book.
        "touch:240,450:300",
        f"wait-log:{native_face_activation_marker(selected_face_id, args.point_size)}",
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
            "--sd", str(card), "--sd-in-place", "--out", str(out / "guest-select"),
            "--script", str(steps_path),
        ], out, "guest-select")
    except RuntimeError:
        guest_log = out / "guest-select" / "log.txt"
        if guest_log.is_file():
            lines = guest_log.read_text(encoding="utf-8", errors="replace").splitlines()
            print("[picco-publisher-font] guest log tail:", file=sys.stderr)
            sys.stderr.write("\n".join(lines[-200:]) + "\n")
        raise
    records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
    start = next((record for record in records if record.get("type") == "start"), None)
    end = next((record for record in reversed(records) if record.get("type") == "end"), None)
    if not start or not end or not end.get("ok"):
        raise RuntimeError("publisher chooser QEMU session did not report successful start/end")

    guest_dir = out / "guest-select"
    guest_log = guest_dir / "log.txt"
    log = guest_log.read_text(encoding="utf-8", errors="replace")
    require_semantic_settings_load(log)
    if "Settings loaded from file" not in log:
        raise RuntimeError("Reader settings were not loaded from the validated settings file")
    require_publisher_font_loaded(log, selected_face_id, args.point_size)
    if style_inputs:
        require_style_faces_loaded(log, face_ids, args.point_size)
    if len(re.findall(r"Page render", log)) < 3:
        raise RuntimeError("expected default, selected-family, and turned-page render evidence")
    if "Could not remove staged face" in log or "Guru Meditation" in log or "abort()" in log:
        raise RuntimeError("publisher font session reported cleanup failure or a guest crash")
    save_fat_mirror_report(card, out, "fat-mirrors-after-selection")

    # Preserve the exact section cache produced by selected-family pagination
    # so cold restoration can be compared with profile and CSS-plan diagnostics.
    cache_match = re.search(r"Failed to open file for reading: (/.crosspoint/epub_[0-9]+/sections/0\.bin)", log)
    if not cache_match:
        raise RuntimeError("could not determine the EPUB section-cache path from the first guest log")
    section_cache_path = cache_match.group(1)
    section_cache = out / "section-0-before-cold-restart.bin"
    run([str(qemu), "sd", "get", str(card), section_cache_path, str(section_cache)],
        out, "section-cache-before-cold-restart")
    section_bytes = section_cache.read_bytes()
    family_id_bytes = selected_id.to_bytes(8, "little")
    (out / "section-cache-before-cold-restart.json").write_text(
        json.dumps({
            "path": section_cache_path,
            "size_bytes": len(section_bytes),
            "sha256": sha256(section_cache),
            "persisted_family_id": selected_id,
            "family_id_little_endian_occurrences": section_bytes.count(family_id_bytes),
        }, indent=2) + "\n",
        encoding="utf-8",
    )
    if section_bytes.count(family_id_bytes) == 0:
        raise RuntimeError("selected stable FamilyId is absent from the persisted section cache")

    # Capture the shared per-book preference before reboot. If the next guest
    # fails to activate the face, this distinguishes persistence failure from
    # a cold-cache/Reader activation failure without relying on a post-failure
    # action that the QEMU runner will never reach.
    profile_path = out / "reader-book-settings-before-cold-restart.json"
    run([str(qemu), "sd", "get", str(card), per_book_path, str(profile_path)],
        out, "reader-book-settings-before-cold-restart")
    profile = json.loads(profile_path.read_text(encoding="utf-8"))
    if profile.get("schema") != 1 or profile.get("bookPath") != reader_book_path:
        raise RuntimeError("shared Reader personalization profile has the wrong schema or book identity")
    if profile.get("reader", {}).get("epubPublisherFontFamilyId") != selected_id:
        raise RuntimeError("confirmed publisher family was not committed to the per-book settings file")

    cold_steps = [
        "heap-on-log:publisher-reader-exit=stage=pressure_state_reset",
        "wait-log:Picco touch power-on acknowledged",
        "wait-log:Settings loaded from file",
        "expect-no-log:settings_source=defaults",
        "expect-no-log:Settings could not be loaded",
        "wait-log:Entering activity: (Home|RecentBooks)",
        "touch:80,32:500", "wait:3",
        "touch:120,330:500",
        "wait-log:Entering activity: EpubReader",
        "timeout:60",
        f"wait-log:{native_face_activation_marker(selected_face_id, args.point_size)}",
        # `reportReaderQuiescent` deliberately suppresses this marker while
        # Bluetooth resources are still sensitive. A completed Page render
        # followed by the same settle interval used by the first guest proves
        # the cold-restart view is ready without waiting on BLE admission.
        "wait-log:Page render", "wait:2", "heap:publisher-font-cold-restart-page",
        "swipe:240,760,240,360:500",
        "wait-log:Exiting activity: EpubReader",
        "expect-no-log:Could not remove staged face",
        "expect-no-log:Guru Meditation", "expect-no-log:abort()",
    ]
    cold_steps_path = out / "publisher-font-cold-restart-steps.txt"
    cold_steps_path.write_text("\n".join(cold_steps) + "\n", encoding="utf-8")
    try:
        cold_stdout = run([
            str(qemu), "run", str(build), "--machine", "picco",
            "--partitions", "partitions_picco.csv", "--sleep", "off", "--timeout", "900",
            "--sd", str(card), "--sd-in-place", "--out", str(out / "guest-cold-restart"),
            "--script", str(cold_steps_path),
        ], out, "guest-cold-restart")
    except RuntimeError:
        cold_guest_log = out / "guest-cold-restart" / "log.txt"
        if cold_guest_log.is_file():
            lines = cold_guest_log.read_text(encoding="utf-8", errors="replace").splitlines()
            print("[picco-publisher-font] cold-restart guest log tail:", file=sys.stderr)
            sys.stderr.write("\n".join(lines[-200:]) + "\n")
        raise
    cold_records = [json.loads(line) for line in cold_stdout.splitlines() if line.startswith("{")]
    cold_start = next((record for record in cold_records if record.get("type") == "start"), None)
    cold_end = next((record for record in reversed(cold_records) if record.get("type") == "end"), None)
    if not cold_start or not cold_end or not cold_end.get("ok"):
        raise RuntimeError("cold-restart QEMU session did not report successful start/end")
    cold_log = (out / "guest-cold-restart" / "log.txt").read_text(encoding="utf-8", errors="replace")
    require_semantic_settings_load(cold_log)
    require_publisher_font_loaded(cold_log, selected_face_id, args.point_size)
    if style_inputs:
        require_style_faces_loaded(cold_log, face_ids, args.point_size)
    require_cold_cached_page_activation(cold_log, selected_id, selected_face_id, args.point_size)
    save_fat_mirror_report(card, out, "fat-mirrors-after-cold-restart")

    # eink-qemu 0.9.3 writes `shot:` captures as PNGs under each guest's shots.
    # Keep this tied to the pinned runner's output contract so a successful
    # render is not misreported because of a stale BMP path from an older runner.
    screenshots = rendered_page_captures(guest_dir)
    if len(screenshots) != 2:
        raise RuntimeError(f"expected two rendered captures, found {len(screenshots)}")
    heaps = sorted(
        path
        for guest in (guest_dir, out / "guest-cold-restart")
        for path in (guest / "heaps").glob("*.json")
    )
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
    combined_log = log + "\n" + cold_log
    reader_entries = len(re.findall(r"Entering activity: EpubReader\b", combined_log))
    reader_exits = len(re.findall(r"Exiting activity: EpubReader\b", combined_log))
    if reader_entries != 2 or reader_exits != 2:
        raise RuntimeError(f"expected two Reader entry/exit cycles, got {reader_entries}/{reader_exits}")
    if len(psram) < 4:
        raise RuntimeError(f"expected at least four combined PSRAM heap snapshots, found {len(psram)}")
    if sha256(build / "firmware.bin") != firmware_bin_sha256:
        raise RuntimeError("QEMU changed the firmware BIN during publisher-font validation")
    if sha256(build / "firmware.elf") != firmware_elf_sha256:
        raise RuntimeError("QEMU changed the firmware ELF during publisher-font validation")
    capture_hashes = {path.name: sha256(path) for path in screenshots}
    if len(set(capture_hashes.values())) != 2:
        raise RuntimeError("the two publisher-font page captures are identical")
    report = {
        "source_commit": args.source_commit,
        "qemu_version": qemu_version.strip(),
        "qemu_sha256": sha256(qemu),
        "firmware_bin_sha256": firmware_bin_sha256,
        "firmware_elf_sha256": firmware_elf_sha256,
        "fixture_font_sha256": sha256(font),
        "fixture_epub_sha256": sha256(fixture),
        "family": args.family,
        "family_id": selected_id,
        "selected_face_id": selected_face_id,
        "css_style_face_ids": face_ids,
        "style_font_sha256": {name: sha256(path) for name, path in fonts.items()},
        "reader_point_size": args.point_size,
        "fixture_styles": list(face_ids),
        "fixture_mixed_script": "Latin + Arabic Quran text without Arabic glyphs in selected Liberation Serif face",
        "reader_entries": reader_entries,
        "reader_exits": reader_exits,
        "page_render_records": len(re.findall(r"Page render", combined_log)),
        "capture_sha256": capture_hashes,
        "psram_snapshots": psram,
        "per_book_profile_path": per_book_path,
        "per_book_profile_sha256": sha256(profile_path),
        "selection_session": {"start": start, "end": end},
        "cold_restart_session": {"start": cold_start, "end": cold_end},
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
