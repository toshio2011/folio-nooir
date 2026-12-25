#!/usr/bin/env python3
"""Exercise installed native TTF families through the Picco Reader in QEMU."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys
import zipfile

from picco_font_settings_fixture import make_settings, require_semantic_settings_load
from run_picco_qemu_publisher_font_smoke import run, save_fat_mirror_report, stage_reader_resume


ROOT = Path(__file__).resolve().parents[1]
FAMILIES = {
    "lexend-deca": ("LexendDeca", (
        "LexendDeca/lexenddeca_regular.ttf", "LexendDeca/lexenddeca_bold.ttf",
        "LexendDeca/lexenddeca_italic.ttf", "LexendDeca/lexenddeca_bolditalic.ttf")),
    "bitter": ("Bitter", (
        "Bitter/bitter_regular.ttf", "Bitter/bitter_bold.ttf", "Bitter/bitter_italic.ttf",
        "Bitter/bitter_bolditalic.ttf")),
    "noto-serif": ("NotoSerif", (
        "NotoSerif/NotoSerif-Regular.ttf", "NotoSerif/NotoSerif-Bold.ttf",
        "NotoSerif/NotoSerif-Italic.ttf", "NotoSerif/NotoSerif-BoldItalic.ttf")),
}
STYLES = ("regular", "bold", "italic", "bold-italic")
POINT_SIZES = (8, 14, 22)
BOOK_PATH = "/installed-native-font-fixture.epub"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def make_book(path: Path) -> None:
    container = '''<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
  <rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>
'''
    package = '''<?xml version="1.0"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id"
         prefix="dcterms: http://purl.org/dc/terms/">
  <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
    <dc:identifier id="id">urn:folio-nooir:installed-native-font-test</dc:identifier>
    <dc:title>Installed native font acceptance</dc:title><dc:language>en</dc:language>
    <meta property="dcterms:modified">2026-12-25T00:00:00Z</meta>
  </metadata>
  <manifest><item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>
    <item id="chapter1" href="chapter1.xhtml" media-type="application/xhtml+xml"/>
    <item id="chapter2" href="chapter2.xhtml" media-type="application/xhtml+xml"/></manifest>
  <spine><itemref idref="chapter1"/><itemref idref="chapter2"/></spine>
</package>
'''
    mixed_styles = (
        "<p>Regular text 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz. "
        "<b>Bold face</b>; <i>Italic face</i>; <b><i>Bold italic face</i></b>. "
        "Arabic fallback: بِسْمِ اللَّهِ الرَّحْمَٰنِ الرَّحِيمِ.</p>"
    )
    page_content = " ".join(
        "Regular native-font pagination text 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ "
        "abcdefghijklmnopqrstuvwxyz; confirm stable glyph layout, line wrapping, and reflow."
        for _ in range(3)
    )
    chapter_body = mixed_styles + "\n" + "\n".join(
        f"<p>{page_content}</p>" for _ in range(12)
    )
    chapters = [f'''<?xml version="1.0"?>
<html xmlns="http://www.w3.org/1999/xhtml" xml:lang="en"><head><title>Installed font</title></head>
<body><h1>Installed native font {index}</h1>{chapter_body}</body></html>
''' for index in (1, 2)]
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container)
        archive.writestr("OEBPS/content.opf", package)
        archive.writestr("OEBPS/chapter1.xhtml", chapters[0])
        archive.writestr("OEBPS/chapter2.xhtml", chapters[1])
        archive.writestr("OEBPS/nav.xhtml",
                         '<html xmlns="http://www.w3.org/1999/xhtml"><body><nav epub:type="toc" '
                         'xmlns:epub="http://www.idpf.org/2007/ops"><ol><li><a '
                         'href="chapter1.xhtml">Chapter</a></li></ol></nav></body></html>')


def require_session(log_path: Path, family: str | None, directory: str | None, point_size: int,
                    expect_fallback: bool = False) -> None:
    log = log_path.read_text(encoding="utf-8", errors="replace")
    require_semantic_settings_load(log)
    if "Entering activity: EpubReader" not in log or "Page render" not in log:
        raise RuntimeError(f"Reader did not render the installed-font fixture: {log_path}")
    if family and directory:
        expected = f"Loaded native SD family={directory} point={point_size} with UI bitmap fallbacks"
        style_set = f"Loaded static style family point={point_size} resident_faces=1 styles=4"
        if expected not in log or style_set not in log:
            raise RuntimeError(f"four-face native SD family did not load at {point_size} pt: {log_path}")
    if expect_fallback:
        missing = "font family is unavailable: Bitter; preserving selection and using built-in fallback"
        if missing not in log:
            raise RuntimeError("missing native pack was not reported with its saved preference preserved")
        if "Loaded family=LexendDeca point=14" not in log:
            raise RuntimeError("missing native pack did not render with the embedded Lexend fallback")
    if "Guru Meditation" in log or "abort()" in log:
        raise RuntimeError(f"guest crashed during installed-font Reader session: {log_path}")


def card_settings(family_id: str, point_size: int) -> bytes:
    settings = make_settings(
        fontSize=2,
        fontSizePt=point_size,
        readerFontFamilyId=family_id,
        epubPublisherFontFamilyId=0,
        resumeReaderOnWake=1,
    )
    return (json.dumps(settings) + "\n").encode("utf-8")


def run_guest(qemu: Path, build: Path, card: Path, out: Path, label: str, family: str | None,
              directory: str | None, point_size: int, expect_fallback: bool = False) -> dict[str, int]:
    out.mkdir(parents=True, exist_ok=True)
    steps = [
        "wait-log:Picco touch power-on acknowledged",
        "timeout:60",
        "wait-log:Settings loaded from file",
        "expect-no-log:settings_source=defaults",
        "expect-no-log:Settings could not be loaded",
        "wait-log:Entering activity: EpubReader",
    ]
    if family and directory:
        steps += [
            f"expect-log:Loaded native SD family={directory} point={point_size} with UI bitmap fallbacks",
            f"expect-log:Loaded static style family point={point_size} resident_faces=1 styles=4",
        ]
    elif expect_fallback:
        steps += [
            "expect-log:Saved font family is unavailable: Bitter; preserving selection and using built-in fallback",
            "expect-log:Loaded family=LexendDeca point=14",
        ]
    steps += [
        "wait-log:Page render", "wait:1", "shot:installed-native-font-page-1", "heap:installed-font-page-1",
        "press:down", "wait-log:Page render", "wait-log:reader_quiescent reason=render_complete",
        "wait:1", "shot:installed-native-font-page-2", "heap:installed-font-page-2",
        "swipe:240,760,240,360:500", "wait-log:Exiting activity: EpubReader",
        "wait-log:Entering activity: RecentBooks", "heap:installed-font-reader-exit",
        "expect-no-log:Guru Meditation", "expect-no-log:abort()",
    ]
    steps_path = out / "installed-font-steps.txt"
    steps_path.write_text("\n".join(steps) + "\n", encoding="utf-8")
    stdout = run([
        str(qemu), "run", str(build), "--machine", "picco", "--partitions", "partitions_picco.csv",
        "--sleep", "off", "--timeout", "900", "--sd", str(card), "--sd-in-place",
        "--out", str(out / "guest"), "--script", str(steps_path),
    ], out, "qemu")
    records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
    end = next((record for record in reversed(records) if record.get("type") == "end"), None)
    if not end or not end.get("ok"):
        raise RuntimeError(f"QEMU installed-font session did not complete: {label}")
    guest_log = out / "guest" / "log.txt"
    require_session(guest_log, family, directory, point_size, expect_fallback)
    heap_rows = [record for record in records if record.get("step") == "heap"]
    internal_free = [record.get("internal_free", 0) for record in heap_rows]
    internal_largest = [record.get("internal_largest", 0) for record in heap_rows]
    psram_free = [record.get("free", 0) for record in heap_rows]
    psram_largest = [record.get("largest", 0) for record in heap_rows]
    stack = [int(value) for value in re.findall(
        r"render_stack_high_water_bytes=(\d+)", guest_log.read_text(encoding="utf-8", errors="replace"))]
    if (not heap_rows or min(internal_free) < 100_000 or min(internal_largest) < 64_000 or
            min(psram_free) < 4_000_000 or min(psram_largest) < 1_000_000):
        raise RuntimeError(f"native font Reader heap margins were below the acceptance floor: {label}")
    if not stack or min(stack) < 2_048:
        raise RuntimeError(f"native font Reader task stack margin was below 2048 bytes: {label}")
    return {
        "internal_free_min_bytes": min(internal_free),
        "internal_largest_min_bytes": min(internal_largest),
        "psram_free_min_bytes": min(psram_free),
        "psram_largest_min_bytes": min(psram_largest),
        "reader_stack_remaining_min_bytes": min(stack),
        "reader_stack_samples": len(stack),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    qemu, build, out = (path.resolve() for path in (args.qemu, args.build_dir, args.output))
    if not (build / "firmware.bin").is_file() or not (build / "firmware.elf").is_file():
        parser.error("Picco firmware BIN and ELF are required")
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        parser.error("source commit must be a full lowercase Git SHA")
    if out.exists():
        parser.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    book = out / "installed-native-font-fixture.epub"
    make_book(book)
    assets = ROOT / "resources/fonts/native"
    report: dict[str, object] = {
        "source_commit": args.source_commit,
        "profile": "unified_picco_s3",
        "emulator": "eink-qemu 0.9.3 Picco model",
        "point_sizes": list(POINT_SIZES),
        "families": [],
        "missing_pack_fallback": None,
    }

    for family_id, (directory, sources) in FAMILIES.items():
        source_rows = []
        for index, source_name in enumerate(sources):
            source = assets / source_name
            if not source.is_file():
                raise RuntimeError(f"reviewed native font asset is missing: {source}")
            source_rows.append({"style": STYLES[index], "path": source.relative_to(ROOT).as_posix(),
                                "bytes": source.stat().st_size, "sha256": sha256(source)})
        for point_size in POINT_SIZES:
            case = out / f"{family_id}-{point_size}pt"
            case.mkdir()
            card = case / "disposable-installed-font-card.img"
            run([str(qemu), "sd", "new", "--size", "2050", str(card)], case, "card-create")
            run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], case, "settings-directory")
            settings_path = case / "settings.json"
            settings_path.write_bytes(card_settings(family_id, point_size))
            run([str(qemu), "sd", "put", str(card), str(settings_path), "--to", "/.crosspoint"],
                case, "settings-stage")
            run([str(qemu), "sd", "mkdir", str(card), "/.fonts"], case, "font-root")
            run([str(qemu), "sd", "mkdir", str(card), f"/.fonts/{directory}"], case, "family-directory")
            for index, source_name in enumerate(sources):
                source = assets / source_name
                filename = f"{directory}-{STYLES[index]}.ttf"
                staged = case / filename
                shutil.copyfile(source, staged)
                run([str(qemu), "sd", "put", str(card), str(staged), "--to", f"/.fonts/{directory}"],
                    case, f"install-{STYLES[index]}")
            run([str(qemu), "sd", "put", str(card), str(book)], case, "book-stage")
            stage_reader_resume(qemu, card, case, BOOK_PATH, "reader-resume")
            save_fat_mirror_report(card, case, "fat-mirrors-before-reader")
            first_memory = run_guest(qemu, build, card, case / "first-session", "first-session", family_id,
                                     directory, point_size)
            saved_path = case / "saved-settings.json"
            run([str(qemu), "sd", "get", str(card), "/.crosspoint/settings.json", str(saved_path)],
                case, "saved-settings-readback")
            saved = json.loads(saved_path.read_text(encoding="utf-8"))
            if saved.get("readerFontFamilyId") != family_id or saved.get("fontSizePt") != point_size:
                raise RuntimeError("Reader font family or point size was not preserved after the first session")
            stage_reader_resume(qemu, card, case, BOOK_PATH, "cold-reader-resume")
            cold_memory = run_guest(qemu, build, card, case, "cold-session", family_id, directory, point_size)
            saved_after_cold_path = case / "saved-settings-after-cold.json"
            run([str(qemu), "sd", "get", str(card), "/.crosspoint/settings.json", str(saved_after_cold_path)],
                case, "saved-settings-after-cold-readback")
            saved_after_cold = json.loads(saved_after_cold_path.read_text(encoding="utf-8"))
            if saved_after_cold.get("readerFontFamilyId") != family_id or saved_after_cold.get("fontSizePt") != point_size:
                raise RuntimeError("cold Reader session changed the saved native family or point size")
            save_fat_mirror_report(card, case, "fat-mirrors-after-cold-reader")
            report["families"].append({"family_id": family_id, "point_size": point_size,
                                       "faces": source_rows, "first_and_cold_sessions": "passed",
                                       "preference_roundtrip": "passed",
                                       "first_session_memory": first_memory,
                                       "cold_session_memory": cold_memory})

    fallback = out / "missing-pack-fallback"
    fallback.mkdir()
    card = fallback / "disposable-fallback-card.img"
    run([str(qemu), "sd", "new", "--size", "2050", str(card)], fallback, "card-create")
    run([str(qemu), "sd", "mkdir", str(card), "/.crosspoint"], fallback, "settings-directory")
    settings_path = fallback / "settings.json"
    settings_path.write_bytes(card_settings("bitter", 14))
    run([str(qemu), "sd", "put", str(card), str(settings_path), "--to", "/.crosspoint"],
        fallback, "settings-stage")
    run([str(qemu), "sd", "put", str(card), str(book)], fallback, "book-stage")
    stage_reader_resume(qemu, card, fallback, BOOK_PATH, "reader-resume")
    fallback_memory = run_guest(qemu, build, card, fallback / "first-session", "offline-fallback", None, None,
                                14, expect_fallback=True)
    saved_path = fallback / "saved-settings.json"
    run([str(qemu), "sd", "get", str(card), "/.crosspoint/settings.json", str(saved_path)],
        fallback, "fallback-settings-readback")
    saved = json.loads(saved_path.read_text(encoding="utf-8"))
    if saved.get("readerFontFamilyId") != "bitter" or saved.get("fontSizePt") != 14:
        raise RuntimeError("missing-pack fallback rewrote the saved native font preference")
    stage_reader_resume(qemu, card, fallback, BOOK_PATH, "fallback-cold-reader-resume")
    fallback_cold_memory = run_guest(qemu, build, card, fallback / "cold-session", "offline-fallback-cold", None,
                                     None, 14, expect_fallback=True)
    report["missing_pack_fallback"] = {
        "result": "Reader rendered with built-in Lexend while preserving Bitter/14 pt across restart",
        "first_session_memory": fallback_memory,
        "cold_session_memory": fallback_cold_memory,
    }
    (out / "installed-font-runtime-report.json").write_text(json.dumps(report, indent=2) + "\n",
                                                            encoding="utf-8")
    print(f"PASS: Picco installed native families, point sizes, cold sessions, and offline fallback: {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
