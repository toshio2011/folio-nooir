#!/usr/bin/env python3
"""Validate and safely chunk a retained GitHub Actions firmware artifact."""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
import sys
import zipfile
from pathlib import Path

CHUNK_BYTES = 16 * 1024 * 1024
MAX_ELF_CHUNKS = 6
MAX_METADATA_ZIP_BYTES = 24 * 1024 * 1024


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def unique_file(root: Path, relative_suffix: str) -> Path:
    matches = [path for path in root.rglob("*") if path.is_file() and path.as_posix().endswith(relative_suffix)]
    if len(matches) != 1:
        raise ValueError(f"Expected one {relative_suffix}, found {len(matches)}")
    return matches[0]


def manifest_image_records(manifest: str) -> dict[str, tuple[int, str]]:
    lines = manifest.splitlines()
    records: dict[str, tuple[int, str]] = {}
    for index, line in enumerate(lines):
        match = re.fullmatch(r"(firmware\.bin|firmware\.elf) bytes:\s*([0-9]+)", line.strip())
        if not match:
            continue
        name, byte_count_text = match.groups()
        if index + 1 >= len(lines):
            raise ValueError(f"Missing SHA-256 line after {name} size")
        hash_match = re.match(r"^([0-9a-fA-F]{64})\s+", lines[index + 1].strip())
        if not hash_match:
            raise ValueError(f"Invalid SHA-256 line after {name} size")
        if name in records:
            raise ValueError(f"Duplicate manifest entry for {name}")
        records[name] = (int(byte_count_text), hash_match.group(1).lower())
    if set(records) != {"firmware.bin", "firmware.elf"}:
        raise ValueError("Manifest must contain firmware.bin and firmware.elf sizes and hashes")
    return records


def write_checksums(directory: Path, paths: list[Path]) -> None:
    lines = []
    for path in sorted(paths):
        lines.append(f"{sha256(path)}  {path.relative_to(directory).as_posix()}")
    (directory / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")


def chunk_elf(elf: Path, out_dir: Path) -> list[dict[str, object]]:
    total_chunks = math.ceil(elf.stat().st_size / CHUNK_BYTES)
    if total_chunks < 1 or total_chunks > MAX_ELF_CHUNKS:
        raise ValueError(f"ELF needs {total_chunks} chunks; recovery workflow supports 1..{MAX_ELF_CHUNKS}")
    records = []
    with elf.open("rb") as source:
        for index in range(total_chunks):
            chunk_path = out_dir / f"elf-{index:02d}.part"
            remaining = min(CHUNK_BYTES, elf.stat().st_size - index * CHUNK_BYTES)
            with chunk_path.open("xb") as target:
                while remaining:
                    data = source.read(min(1024 * 1024, remaining))
                    if not data:
                        raise ValueError("Unexpected end of ELF while chunking")
                    target.write(data)
                    remaining -= len(data)
            records.append({
                "path": chunk_path.name,
                "bytes": chunk_path.stat().st_size,
                "sha256": sha256(chunk_path),
            })
    return records


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path, help="Extracted GitHub Actions artifact directory")
    parser.add_argument("output", type=Path, help="New, empty recovery output directory")
    parser.add_argument("--run-id", required=True)
    parser.add_argument("--artifact-id", required=True)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--artifact-size", type=int, required=True)
    parser.add_argument("--artifact-sha256", required=True)
    args = parser.parse_args()

    try:
        if not args.source.is_dir():
            raise ValueError("Source artifact directory does not exist")
        if args.output.exists() and any(args.output.iterdir()):
            raise ValueError("Output directory must be new or empty")
        args.output.mkdir(parents=True, exist_ok=True)

        manifest_path = unique_file(args.source, "cloud-firmware-manifest.txt")
        firmware_log = unique_file(args.source, "cloud-firmware.log")
        toolchain_log = unique_file(args.source, "cloud-toolchain.log")
        production_bin = unique_file(args.source, ".pio/build/gh_release_nooir168_dev_x4/firmware.bin")
        elf = unique_file(args.source, ".pio/build/gh_release_nooir168_dev_x4/firmware.elf")

        manifest = manifest_path.read_text(encoding="utf-8")
        if f"Source commit: {args.source_commit}" not in manifest:
            raise ValueError("Firmware manifest source commit does not match the requested candidate")
        if "Profile: gh_release_nooir168_dev_x4" not in manifest:
            raise ValueError("Unexpected firmware profile")
        for pin in (
            "Platform: pioarduino Espressif32 55.03.37",
            "Arduino: 3.3.7; ESP-IDF: 5.5.2",
            "C3 toolchain: riscv32-esp-elf 14.2.0+20251107",
            "SCons: 4.8.1 (platform package 4.40801.0)",
            "Final PlatformIO memory summary:",
        ):
            if pin not in manifest:
                raise ValueError(f"Firmware manifest is missing expected provenance: {pin}")
        records = manifest_image_records(manifest)
        for name, path in (("firmware.bin", production_bin), ("firmware.elf", elf)):
            expected_bytes, expected_hash = records[name]
            if path.stat().st_size != expected_bytes or sha256(path) != expected_hash:
                raise ValueError(f"{name} does not match its firmware manifest")

        copied_bin = args.source / "cloud-output" / f"firmware-{args.source_commit}.bin"
        if not copied_bin.is_file() or copied_bin.stat().st_size != production_bin.stat().st_size:
            raise ValueError("Commit-specific firmware copy is missing or has a different size")
        if sha256(copied_bin) != sha256(production_bin):
            raise ValueError("Commit-specific firmware copy differs from the production BIN")

        metadata_dir = args.output / "metadata"
        metadata_dir.mkdir()
        for source_path in (production_bin, manifest_path, firmware_log, toolchain_log):
            (metadata_dir / source_path.name).write_bytes(source_path.read_bytes())

        chunks_dir = args.output / "elf-chunks"
        chunks_dir.mkdir()
        chunks = chunk_elf(elf, chunks_dir)
        chunk_manifest = {
            "schemaVersion": 1,
            "sourceRepository": "toshio2011/folio-nooir",
            "sourceBranch": "codex/folio-nooir-1.6.8-development",
            "sourceCommit": args.source_commit,
            "workflowRunId": args.run_id,
            "sourceArtifactId": args.artifact_id,
            "sourceArtifactBytes": args.artifact_size,
            "sourceArtifactSha256ReportedByGitHub": args.artifact_sha256.lower(),
            "files": {
                "firmware.bin": {"bytes": production_bin.stat().st_size, "sha256": sha256(production_bin)},
                "firmware.elf": {"bytes": elf.stat().st_size, "sha256": sha256(elf), "chunks": chunks},
                "cloud-firmware-manifest.txt": {"bytes": manifest_path.stat().st_size, "sha256": sha256(manifest_path)},
                "cloud-firmware.log": {"bytes": firmware_log.stat().st_size, "sha256": sha256(firmware_log)},
                "cloud-toolchain.log": {"bytes": toolchain_log.stat().st_size, "sha256": sha256(toolchain_log)},
            },
            "duplicateCloudOutputBin": "verified byte-identical to firmware.bin; not duplicated in recovery payload",
        }
        split_manifest_path = metadata_dir / "recovery-split-manifest.json"
        split_manifest_path.write_text(json.dumps(chunk_manifest, indent=2) + "\n", encoding="utf-8")
        write_checksums(metadata_dir, [path for path in metadata_dir.iterdir() if path.is_file() and path.name != "SHA256SUMS"])

        metadata_zip = args.output / "metadata.zip"
        with zipfile.ZipFile(metadata_zip, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
            for path in sorted(metadata_dir.iterdir()):
                archive.write(path, path.name)
        if metadata_zip.stat().st_size > MAX_METADATA_ZIP_BYTES:
            raise ValueError("Metadata ZIP exceeds the safe single-artifact recovery limit")

        report = {
            "sourceArtifactId": args.artifact_id,
            "sourceRunId": args.run_id,
            "sourceArtifactSha256ReportedByGitHub": args.artifact_sha256.lower(),
            "metadataZip": {"path": metadata_zip.name, "bytes": metadata_zip.stat().st_size, "sha256": sha256(metadata_zip)},
            "elfChunks": chunks,
            "elfChunkCount": len(chunks),
            "reassembly": "concatenate elf-00.part through the last listed part in numeric order",
        }
        (args.output / "recovery-report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(json.dumps(report, indent=2))
        return 0
    except (OSError, ValueError, zipfile.BadZipFile) as error:
        print(f"artifact recovery failed: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
