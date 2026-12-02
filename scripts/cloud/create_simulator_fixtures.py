#!/usr/bin/env python3
"""Create small synthetic, redistributable books for the SDL2 smoke run."""

from __future__ import annotations

import binascii
import struct
import sys
import zipfile
import zlib
from pathlib import Path


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(">I", binascii.crc32(kind + payload) & 0xFFFFFFFF)
    )


def make_png(width: int, height: int, rgb: tuple[int, int, int]) -> bytes:
    row = b"\x00" + bytes(rgb) * width
    pixels = row * height
    header = struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(pixels, level=9))
        + png_chunk(b"IEND", b"")
    )


def create_epub(path: Path) -> None:
    container = """<?xml version='1.0' encoding='UTF-8'?>
<container version='1.0' xmlns='urn:oasis:names:tc:opendocument:xmlns:container'>
  <rootfiles><rootfile full-path='OEBPS/content.opf' media-type='application/oebps-package+xml'/></rootfiles>
</container>
"""
    package = """<?xml version='1.0' encoding='UTF-8'?>
<package xmlns='http://www.idpf.org/2007/opf' version='3.0' unique-identifier='book-id'>
  <metadata xmlns:dc='http://purl.org/dc/elements/1.1/'>
    <dc:identifier id='book-id'>nooir-cloud-smoke-epub</dc:identifier>
    <dc:title>Nooir Cloud Smoke EPUB</dc:title><dc:language>en</dc:language>
  </metadata>
  <manifest><item id='chapter' href='chapter.xhtml' media-type='application/xhtml+xml'/></manifest>
  <spine><itemref idref='chapter'/></spine>
</package>
"""
    paragraphs = "".join(
        f"<p>Cloud simulator synthetic EPUB page {index}. A short paragraph provides "
        "repeatable text for the native X4 and X3 SDL2 readers.</p>"
        for index in range(1, 25)
    )
    chapter = (
        "<?xml version='1.0' encoding='UTF-8'?>"
        "<html xmlns='http://www.w3.org/1999/xhtml'><head><title>Cloud smoke</title></head>"
        f"<body><h1>Nooir Cloud Smoke EPUB</h1>{paragraphs}</body></html>"
    )
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container)
        archive.writestr("OEBPS/content.opf", package)
        archive.writestr("OEBPS/chapter.xhtml", chapter)


def create_cbz(path: Path) -> None:
    colors = [(30, 30, 30), (120, 120, 120), (220, 220, 220)]
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_STORED) as archive:
        for index, color in enumerate(colors, start=1):
            archive.writestr(f"page-{index:03}.png", make_png(160, 240, color))


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: create_simulator_fixtures.py SD_ROOT", file=sys.stderr)
        return 2
    sd_root = Path(sys.argv[1]).resolve()
    books = sd_root / "books"
    books.mkdir(parents=True, exist_ok=True)
    epub = books / "Nooir Cloud Smoke.epub"
    txt = books / "Nooir Cloud Smoke.txt"
    cbz = books / "Nooir Cloud Smoke.cbz"
    for path in (epub, txt, cbz):
        if path.exists():
            raise FileExistsError(f"Refusing to overwrite simulator fixture: {path}")
    create_epub(epub)
    txt.write_text(
        "Nooir Cloud Smoke TXT\n\n"
        + "\n\n".join(
            f"Cloud simulator synthetic TXT section {index}. "
            "This text is generated for repeatable host-only navigation."
            for index in range(1, 80)
        ),
        encoding="utf-8",
    )
    create_cbz(cbz)
    print(f"Created synthetic EPUB, TXT, and CBZ fixtures in {books}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
