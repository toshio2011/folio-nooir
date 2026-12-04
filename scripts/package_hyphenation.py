#!/usr/bin/env python3
"""Build Nooir CPHY v1 packs from the checked-in Liang trie snapshots.

The generated headers are the authoritative inputs. This keeps the release
assets byte-identical to the tries evaluated by the firmware while allowing
them to live in the bounded external resource cache instead of app flash.
"""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import zlib
import zipfile


ROOT = Path(__file__).resolve().parents[1]
HEADER_DIR = ROOT / "lib/Epub/Epub/hyphenation/generated"
NOTICE_PATH = ROOT / "licenses/Typst-Hypher-NOTICE.txt"
CODES = ("de", "es", "fi", "fr", "it", "pl", "ru", "sv", "uk")
MAX_SOURCE_SIZE = 256 * 1024
PACK_HEADER = struct.Struct("<4sB2sBBBHIII")
SD_DIRECTORY = ".crossink/hyphenation"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def source_revision(root: Path = ROOT) -> str:
    try:
        value = subprocess.check_output(
            ["git", "-C", str(root), "rev-parse", "HEAD"],
            stderr=subprocess.DEVNULL,
            text=True,
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "working-tree"
    return value if re.fullmatch(r"[0-9a-f]{40,64}", value) else "working-tree"


def modified_inputs(root: Path, paths: list[str]) -> list[str]:
    modified = []
    for path in paths:
        try:
            status = subprocess.check_output(
                ["git", "-C", str(root), "status", "--porcelain", "--", path],
                stderr=subprocess.DEVNULL,
                text=True,
            )
        except (OSError, subprocess.CalledProcessError):
            return paths
        if status.strip():
            modified.append(path)
    return modified


def read_trie_header(path: Path, code: str) -> tuple[bytes, int]:
    text = path.read_text(encoding="utf-8")
    array_name = f"{code}_trie_data"
    array = re.search(
        rf"constexpr\s+uint8_t\s+{re.escape(array_name)}\[\]\s*=\s*\{{(.*?)\}};",
        text,
        re.DOTALL,
    )
    root = re.search(
        rf"constexpr\s+SerializedHyphenationPatterns\s+{re.escape(code)}_patterns\s*=\s*\{{\s*(0x[0-9a-fA-F]+|[0-9]+)u?\s*,",
        text,
    )
    if array is None or root is None:
        raise ValueError(f"{path}: expected generated {code} trie declarations")
    literals = re.findall(r"0x([0-9a-fA-F]{2})", array.group(1))
    remainder = re.sub(r"0x[0-9a-fA-F]{2}|[\s,]", "", array.group(1))
    if not literals or remainder:
        raise ValueError(f"{path}: malformed trie byte array")
    payload = bytes(int(value, 16) for value in literals)
    root_offset = int(root.group(1), 0)
    if root_offset >= len(payload):
        raise ValueError(f"{path}: root offset {root_offset} exceeds {len(payload)} bytes")
    if len(payload) + PACK_HEADER.size > MAX_SOURCE_SIZE:
        raise ValueError(f"{path}: pack exceeds the on-device source size limit")
    return payload, root_offset


def wrap_trie(code: str, payload: bytes, root_offset: int) -> bytes:
    if code not in CODES or len(code) != 2:
        raise ValueError(f"unsupported hyphenation code: {code}")
    if not payload or root_offset < 0 or root_offset >= len(payload):
        raise ValueError(f"invalid {code} trie bounds")
    if len(payload) + PACK_HEADER.size > MAX_SOURCE_SIZE:
        raise ValueError(f"{code} trie exceeds the on-device source size limit")
    header = PACK_HEADER.pack(
        b"CPHY", 1, code.encode("ascii"), 2, 2, 0, 0, root_offset, len(payload), zlib.crc32(payload)
    )
    return header + payload


def build_artifacts(root: Path = ROOT, version: str = "1.6.8-dev", revision: str | None = None) -> dict[str, bytes]:
    revision = revision or source_revision(root)
    generator_path = root / "scripts/package_hyphenation.py"
    notice_path = root / "licenses/Typst-Hypher-NOTICE.txt"
    packs: dict[str, bytes] = {}
    entries = []
    source_paths = [f"lib/Epub/Epub/hyphenation/generated/hyph-{code}.trie.h" for code in CODES]
    source_paths.extend([generator_path.relative_to(root).as_posix(), notice_path.relative_to(root).as_posix()])
    dirty_inputs = modified_inputs(root, source_paths)
    for code in CODES:
        header_path = root / f"lib/Epub/Epub/hyphenation/generated/hyph-{code}.trie.h"
        header_bytes = header_path.read_bytes()
        payload, root_offset = read_trie_header(header_path, code)
        pack = wrap_trie(code, payload, root_offset)
        filename = f"hyph-{code}.cphyph"
        archive_path = f"{SD_DIRECTORY}/{filename}"
        packs[archive_path] = pack
        entries.append(
            {
                "code": code,
                "filename": filename,
                "path": archive_path,
                "bytes": len(pack),
                "sha256": sha256(pack),
                "payloadBytes": len(payload),
                "payloadSha256": sha256(payload),
                "crc32": f"{zlib.crc32(payload):08x}",
                "rootOffset": root_offset,
                "source": {
                    "repository": "toshio2011/folio-nooir",
                    "commit": revision,
                    "header": header_path.relative_to(root).as_posix(),
                    "headerSha256": sha256(header_bytes),
                    "generator": generator_path.relative_to(root).as_posix(),
                    "generatorSha256": sha256(generator_path.read_bytes()),
                },
            }
        )
    notice = notice_path.read_bytes()
    manifest = {
        "schemaVersion": 1,
        "kind": "org.nooir.hyphenation-resource-catalog",
        "firmwareVersion": version,
        "resourceFormat": "CPHY v1",
        "sdDirectory": f"/{SD_DIRECTORY}",
        "sourceRevision": revision,
        "sourceTreeStatus": "working-tree-modified" if dirty_inputs else "clean",
        "modifiedInputs": dirty_inputs,
        "builtInFallback": {"code": "en", "resource": "hyphenation"},
        "authentication": {"status": "unsigned-build-output", "signature": None},
        "packs": entries,
        "notices": {
            "file": "licenses/Typst-Hypher-NOTICE.txt",
            "sha256": sha256(notice),
            "source": "https://github.com/typst/hypher/blob/181f0a97bdb938b42f5557cf48cd57a38d24ae77/NOTICE",
        },
    }
    packs["hyphenation-manifest.json"] = (json.dumps(manifest, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    packs["licenses/Typst-Hypher-NOTICE.txt"] = notice
    return packs


def write_artifacts(output_dir: Path, artifacts: dict[str, bytes]) -> None:
    output_dir.mkdir(parents=True, exist_ok=True)
    for name, data in sorted(artifacts.items()):
        target = output_dir / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def write_zip(path: Path, artifacts: dict[str, bytes]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(artifacts.items()):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="1.6.8-dev")
    parser.add_argument("--source-revision", default=None)
    parser.add_argument("--output-dir", type=Path, required=True, help="Directory for manifest, license and pack files")
    parser.add_argument("--zip-output", type=Path, help="Optional deterministic offline hyphenation ZIP")
    args = parser.parse_args()
    artifacts = build_artifacts(ROOT, args.version, args.source_revision)
    write_artifacts(args.output_dir, artifacts)
    if args.zip_output:
        write_zip(args.zip_output, artifacts)
    total = sum(len(value) for name, value in artifacts.items() if name.endswith(".cphyph"))
    print(f"Generated {len(CODES)} CPHY v1 packs ({total} bytes), English remains built in")


if __name__ == "__main__":
    main()
