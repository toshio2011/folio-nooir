#!/usr/bin/env python3
"""Generate a deterministic, large EPUB for native glyph-cache stress runs.

The first chapter contains a broad Latin Extended, Greek and Cyrillic glyph
sequence. Later chapters repeat those ranges in varied order to provide many
page turns in one Reader session. The fixture embeds no font; stage the
separately licensed test font under the firmware's SD font directory.
"""

from __future__ import annotations

import argparse
from html import escape
from pathlib import Path
import hashlib
import unicodedata
import zipfile


SCRIPT_RANGES = {
    "latin1": ((0x00A1, 0x0100),),
    "latin": ((0x00A1, 0x0250),),
    "greek": ((0x0370, 0x0400),),
    "cyrillic": ((0x0400, 0x0500),),
    "all": ((0x00A1, 0x0250), (0x0370, 0x0400), (0x0400, 0x0500)),
}


def glyphs(script_set: str) -> list[str]:
    result = []
    ranges = SCRIPT_RANGES[script_set]
    for start, end in ranges:
        for codepoint in range(start, end):
            char = chr(codepoint)
            if unicodedata.category(char)[0] in {"L", "N", "P", "S"}:
                result.append(char)
    return result


def chapter_html(title: str, content: str) -> str:
    return (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<html xmlns="http://www.w3.org/1999/xhtml" xml:lang="en" dir="ltr">'
        f'<head><title>{escape(title)}</title><link rel="stylesheet" type="text/css" href="style.css"/></head>'
        f'<body><h1>{escape(title)}</h1><p>{escape(content)}</p></body></html>'
    )


def build(path: Path, chapter_count: int, glyph_repetitions: int, script_set: str) -> dict[str, object]:
    chars = glyphs(script_set)
    unique = " ".join(chars)
    chapters: dict[str, bytes] = {}
    repeated = []
    for rep in range(glyph_repetitions):
        repeated.append(" ".join(chars[(index + rep * 31) % len(chars)] for index in range(len(chars))))
    # Put every distinct selected codepoint before the long repeated body so
    # the first page naturally fills the cache before page-turn stress begins.
    chapter_titles = [f"Glyph Survey {index + 1}" for index in range(chapter_count)]
    for index, title in enumerate(chapter_titles):
        lead = unique if index == 0 else "The archive records every mark in its original sequence."
        body = lead + " " + " ".join(repeated[index::chapter_count])
        chapters[f"chapter{index + 1:02d}.xhtml"] = chapter_html(title, body).encode("utf-8")

    package_items = [
        '<item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>',
        '<item id="style" href="style.css" media-type="text/css"/>',
    ]
    package_items.extend(
        f'<item id="chapter{index + 1}" href="{name}" media-type="application/xhtml+xml"/>'
        for index, name in enumerate(chapters)
    )
    spine = "".join(f'<itemref idref="chapter{index + 1}"/>' for index in range(chapter_count))
    nav_items = "".join(
        f'<li><a href="{name}">{escape(chapter_titles[index])}</a></li>'
        for index, name in enumerate(chapters)
    )
    container = (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0">'
        '<rootfiles><rootfile full-path="OEBPS/content.opf" '
        'media-type="application/oebps-package+xml"/></rootfiles></container>'
    )
    opf = (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="book-id" xml:lang="en">'
        '<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
        '<dc:identifier id="book-id">urn:nooir:fixture:s3-glyph-stress-v1</dc:identifier>'
        '<dc:title>Glyph Cache Stress Survey</dc:title><dc:creator>Folio Nooir Test Fixture</dc:creator>'
        '<dc:language>mul</dc:language><dc:description>Deterministic private typography stress fixture.</dc:description>'
        '<meta property="dcterms:modified">2026-12-03T00:00:00Z</meta>'
        '</metadata><manifest>' + "".join(package_items) + '</manifest><spine>' + spine + '</spine></package>'
    )
    nav = (
        '<?xml version="1.0" encoding="UTF-8"?>'
        '<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops">'
        '<head><title>Contents</title></head><body><nav epub:type="toc"><h1>Contents</h1><ol>'
        + nav_items + '</ol></nav></body></html>'
    )
    css = "body { font-size: 100%; line-height: 1.35; } p { margin: 0 0 1em; }"
    path.parent.mkdir(parents=True, exist_ok=True)
    def write_entry(epub: zipfile.ZipFile, name: str, data: str | bytes, compression: int) -> None:
        info = zipfile.ZipInfo(name, date_time=(2026, 12, 3, 0, 0, 0))
        info.compress_type = compression
        info.create_system = 3
        info.external_attr = 0o644 << 16
        epub.writestr(info, data)

    with zipfile.ZipFile(path, "w") as epub:
        write_entry(epub, "mimetype", "application/epub+zip", zipfile.ZIP_STORED)
        write_entry(epub, "META-INF/container.xml", container, zipfile.ZIP_DEFLATED)
        write_entry(epub, "OEBPS/content.opf", opf, zipfile.ZIP_DEFLATED)
        write_entry(epub, "OEBPS/nav.xhtml", nav, zipfile.ZIP_DEFLATED)
        write_entry(epub, "OEBPS/style.css", css, zipfile.ZIP_DEFLATED)
        for name, data in chapters.items():
            write_entry(epub, f"OEBPS/{name}", data, zipfile.ZIP_DEFLATED)
    return {
        "path": str(path),
        "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "bytes": path.stat().st_size,
        "chapters": chapter_count,
        "distinct_unicode_codepoints": len(set(chars)),
        "script_set": script_set,
        "codepoint_ranges": [f"U+{start:04X}..U+{end - 1:04X}" for start, end in SCRIPT_RANGES[script_set]],
        "glyph_sequence_repetitions": glyph_repetitions,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--chapters", type=int, default=12)
    parser.add_argument("--glyph-repetitions", type=int, default=96)
    parser.add_argument("--script-set", choices=SCRIPT_RANGES, default="all")
    args = parser.parse_args()
    if not 1 <= args.chapters <= 64:
        parser.error("chapters must be between 1 and 64")
    if not 1 <= args.glyph_repetitions <= 512:
        parser.error("glyph-repetitions must be between 1 and 512")
    import json
    print(json.dumps(build(args.output, args.chapters, args.glyph_repetitions, args.script_set), ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
