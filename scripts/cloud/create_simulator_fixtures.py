#!/usr/bin/env python3
"""Create small synthetic, redistributable books for the SDL2 smoke run."""

from __future__ import annotations

import binascii
import struct
import sys
import zipfile
import zlib
from pathlib import Path

DISPLAY_WIDTH = 480
DISPLAY_HEIGHT = 800

# Small, deterministic 5x7 glyphs let raster formats carry visible text without
# relying on a host font or a third-party image library.
FONT_5X7 = {
    "A": (14, 17, 17, 31, 17, 17, 17), "B": (30, 17, 17, 30, 17, 17, 30),
    "C": (14, 17, 16, 16, 16, 17, 14), "D": (30, 17, 17, 17, 17, 17, 30),
    "E": (31, 16, 16, 30, 16, 16, 31), "F": (31, 16, 16, 30, 16, 16, 16),
    "G": (14, 17, 16, 23, 17, 17, 15), "H": (17, 17, 17, 31, 17, 17, 17),
    "I": (14, 4, 4, 4, 4, 4, 14), "J": (7, 2, 2, 2, 18, 18, 12),
    "K": (17, 18, 20, 24, 20, 18, 17), "L": (16, 16, 16, 16, 16, 16, 31),
    "M": (17, 27, 21, 21, 17, 17, 17), "N": (17, 25, 21, 19, 17, 17, 17),
    "O": (14, 17, 17, 17, 17, 17, 14), "P": (30, 17, 17, 30, 16, 16, 16),
    "Q": (14, 17, 17, 17, 21, 18, 13), "R": (30, 17, 17, 30, 20, 18, 17),
    "S": (15, 16, 16, 14, 1, 1, 30), "T": (31, 4, 4, 4, 4, 4, 4),
    "U": (17, 17, 17, 17, 17, 17, 14), "V": (17, 17, 17, 17, 17, 10, 4),
    "W": (17, 17, 17, 21, 21, 21, 10), "X": (17, 17, 10, 4, 10, 17, 17),
    "Y": (17, 17, 10, 4, 4, 4, 4), "Z": (31, 1, 2, 4, 8, 16, 31),
}


def png_chunk(kind: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + kind
        + payload
        + struct.pack(">I", binascii.crc32(kind + payload) & 0xFFFFFFFF)
    )


def make_png(width: int, height: int, rgb: tuple[int, int, int]) -> bytes:
    pixels = bytes(rgb) * width * height
    return encode_png(width, height, pixels)


def encode_png(width: int, height: int, pixels: bytes) -> bytes:
    stride = width * 3
    rows = b"".join(b"\x00" + pixels[y * stride : (y + 1) * stride] for y in range(height))
    header = struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(rows, level=9))
        + png_chunk(b"IEND", b"")
    )


def text_pixels(lines: tuple[str, str], width: int, height: int, scale: int) -> bytearray:
    pixels = bytearray(b"\xff" * (width * height * 3))
    line_height = 7 * scale
    top = (height - (line_height * 2 + scale * 3)) // 2
    for line_number, text in enumerate(lines):
        text_width = max(0, (len(text) * 6 - 1) * scale)
        left = max(0, (width - text_width) // 2)
        line_top = top + line_number * (line_height + scale * 3)
        for character_index, character in enumerate(text):
            glyph = FONT_5X7.get(character)
            if glyph is None:
                continue
            origin_x = left + character_index * 6 * scale
            for row_index, bits in enumerate(glyph):
                for column in range(5):
                    if bits & (1 << (4 - column)):
                        for dy in range(scale):
                            for dx in range(scale):
                                x = origin_x + column * scale + dx
                                y = line_top + row_index * scale + dy
                                offset = (y * width + x) * 3
                                pixels[offset : offset + 3] = b"\x00\x00\x00"
    return pixels


def make_xtg_bitmap(lines: tuple[str, str]) -> bytes:
    # XTG stores white pixels as 1, black as 0, row-major, MSB first.
    pixels = text_pixels(lines, DISPLAY_WIDTH, DISPLAY_HEIGHT, scale=6)
    bitmap = bytearray([0xFF]) * (((DISPLAY_WIDTH + 7) // 8) * DISPLAY_HEIGHT)
    for y in range(DISPLAY_HEIGHT):
        for x in range(DISPLAY_WIDTH):
            offset = (y * DISPLAY_WIDTH + x) * 3
            if pixels[offset] == 0:
                bitmap[y * ((DISPLAY_WIDTH + 7) // 8) + x // 8] &= ~(1 << (7 - x % 8))
    return bytes(bitmap)


def make_xth_bitmap(lines: tuple[str, str]) -> bytes:
    # XTH stores each bit plane column-major, right-to-left, eight rows/byte.
    pixels = text_pixels(lines, DISPLAY_WIDTH, DISPLAY_HEIGHT, scale=6)
    plane_size = (DISPLAY_WIDTH * DISPLAY_HEIGHT + 7) // 8
    first = bytearray(plane_size)
    second = bytearray(plane_size)
    index = 0
    for x in range(DISPLAY_WIDTH - 1, -1, -1):
        for y_group in range(0, DISPLAY_HEIGHT, 8):
            byte_offset = index // 8
            for bit in range(8):
                y = y_group + bit
                pixel_offset = (y * DISPLAY_WIDTH + x) * 3
                if pixels[pixel_offset] == 0:
                    first[byte_offset] |= 1 << (7 - bit)
                    second[byte_offset] |= 1 << (7 - bit)
            index += 8
    return bytes(first + second)


def create_page_container(path: Path, *, xtch: bool) -> None:
    magic = 0x48435458 if xtch else 0x00435458
    page_magic = 0x00485458 if xtch else 0x00475458
    extension = "XTCH" if xtch else "XTC"
    labels = (("NOOIR CLOUD", f"SMOKE {extension}"), ("NOOIR CLOUD", "SECOND PAGE"))
    pages = [make_xth_bitmap(label) if xtch else make_xtg_bitmap(label) for label in labels]
    page_header_size = 22
    table_offset = 56
    data_offset = table_offset + len(pages) * 16
    page_blobs = []
    for bitmap in pages:
        page_header = struct.pack(
            "<IHHBBI8s", page_magic, DISPLAY_WIDTH, DISPLAY_HEIGHT, 0, 0, len(bitmap), b"\0" * 8
        )
        page_blobs.append(page_header + bitmap)
    page_offsets = []
    next_offset = data_offset
    for page_blob in page_blobs:
        page_offsets.append(next_offset)
        next_offset += len(page_blob)
    header = struct.pack(
        "<IBBHBBBBIQQQQII",
        magic, 1, 0, len(page_blobs), 0, 0, 0, 0, 1,
        0, table_offset, data_offset, 0, 0, 0,
    )
    table = b"".join(
        struct.pack("<QIHH", offset, len(blob), DISPLAY_WIDTH, DISPLAY_HEIGHT)
        for offset, blob in zip(page_offsets, page_blobs)
    )
    if len(header) != table_offset or page_header_size != 22:
        raise AssertionError("XTC fixture structure constants do not match the format")
    path.write_bytes(header + table + b"".join(page_blobs))
    validate_page_container(path, xtch=xtch)


def validate_page_container(path: Path, *, xtch: bool) -> None:
    content = path.read_bytes()
    expected_magic = 0x48435458 if xtch else 0x00435458
    expected_page_magic = 0x00485458 if xtch else 0x00475458
    header = struct.unpack_from("<IBBHBBBBIQQQQII", content)
    if header[0] != expected_magic or header[1:3] != (1, 0) or header[3] != 2:
        raise AssertionError(f"Invalid synthetic {path.suffix} header")
    table_offset = header[10]
    data_offset = header[11]
    if table_offset != 56 or data_offset != 88 or len(content) <= data_offset:
        raise AssertionError(f"Invalid synthetic {path.suffix} table offsets")
    bitmap_size = (DISPLAY_WIDTH * DISPLAY_HEIGHT + 7) // 8 * (2 if xtch else 1)
    for index in range(header[3]):
        offset, size, width, height = struct.unpack_from("<QIHH", content, table_offset + index * 16)
        if width != DISPLAY_WIDTH or height != DISPLAY_HEIGHT or size != 22 + bitmap_size:
            raise AssertionError(f"Invalid synthetic {path.suffix} page table entry {index}")
        page_magic, page_width, page_height, _mode, compression, data_size = struct.unpack_from(
            "<IHHBBI", content, offset
        )
        if (page_magic, page_width, page_height, compression, data_size) != (
            expected_page_magic, DISPLAY_WIDTH, DISPLAY_HEIGHT, 0, bitmap_size
        ):
            raise AssertionError(f"Invalid synthetic {path.suffix} page header {index}")
        if offset + size > len(content):
            raise AssertionError(f"Synthetic {path.suffix} page {index} exceeds file size")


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
        f"<p>Cloud simulator synthetic EPUB page {index}. "
        "This repeatable text is used by native X4 and X3 SDL2 reader checks.</p>"
        for index in range(1, 81)
    )
    chapter = (
        "<?xml version='1.0' encoding='UTF-8'?>"
        "<html xmlns='http://www.w3.org/1999/xhtml'><head><title>Cloud smoke</title></head>"
        f"<body><h1>APPLE NOOIR CLOUD SMOKE EPUB</h1>{paragraphs}</body></html>"
    )
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container)
        archive.writestr("OEBPS/content.opf", package)
        archive.writestr("OEBPS/chapter.xhtml", chapter)


def create_cbz(path: Path) -> None:
    labels = (("NOOIR CLOUD", "SMOKE CBZ"), ("NOOIR CLOUD", "SECOND PAGE"))
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_STORED) as archive:
        for index, label in enumerate(labels, start=1):
            pixels = text_pixels(label, DISPLAY_WIDTH, DISPLAY_HEIGHT, scale=6)
            archive.writestr(
                f"page-{index:03}.png", encode_png(DISPLAY_WIDTH, DISPLAY_HEIGHT, bytes(pixels))
            )


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: create_simulator_fixtures.py SD_ROOT", file=sys.stderr)
        return 2
    sd_root = Path(sys.argv[1]).resolve()
    books = sd_root / "books"
    books.mkdir(parents=True, exist_ok=True)
    paths = {
        "epub": books / "01 Nooir Cloud Smoke EPUB.epub",
        "txt": books / "02 Nooir Cloud Smoke TXT.txt",
        "cbz": books / "03 Nooir Cloud Smoke CBZ.cbz",
        "xtc": books / "04 Nooir Cloud Smoke XTC.xtc",
        "xtch": books / "05 Nooir Cloud Smoke XTCH.xtch",
    }
    for path in paths.values():
        if path.exists():
            raise FileExistsError(f"Refusing to overwrite simulator fixture: {path}")
    create_epub(paths["epub"])
    paths["txt"].write_text(
        "NOOIR CLOUD SMOKE TXT\n\n"
        + "\n\n".join(
            f"Cloud simulator synthetic TXT section {index}. "
            "This text is generated for repeatable host-only navigation."
            for index in range(1, 160)
        ),
        encoding="utf-8",
    )
    create_cbz(paths["cbz"])
    create_page_container(paths["xtc"], xtch=False)
    create_page_container(paths["xtch"], xtch=True)
    print(f"Created synthetic EPUB, TXT, CBZ, XTC, and XTCH fixtures in {books}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
