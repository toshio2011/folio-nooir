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
RUNNER_PATH = re.compile(r"/home/runner(?:/[A-Za-z0-9_.-]+)*")
WINDOWS_USER_PATH = re.compile(r"[A-Za-z]:\\(?:Users|home)\\[^\s\"']+")
PRIVATE_TOKEN = re.compile(r"(?:gh[pousr]_[A-Za-z0-9_]{20,}|github_pat_[A-Za-z0-9_]{20,})")
PRIVATE_KEY = re.compile(r"-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----")
ANSI = re.compile(r"\x1b\[[0-9;]*m")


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


def sanitize_log(data: bytes, name: str) -> str:
    text = data.decode("utf-8", errors="replace")
    text = RUNNER_PATH.sub("<BUILD_PATH_REDACTED>", text)
    text = WINDOWS_USER_PATH.sub("<BUILD_PATH_REDACTED>", text)
    if PRIVATE_TOKEN.search(text) or PRIVATE_KEY.search(text):
        raise ValueError(f"Refusing to retain credential or key material in {name}")
    if re.search(r"(?<![A-Za-z0-9._/-])/(?:home|Users)/(?!(?:runner|runner-admin)(?:/|\b))[A-Za-z0-9._-]+", text):
        raise ValueError(f"Refusing to retain an unredacted personal home path in {name}")
    return text


def final_memory_rows(log: str) -> list[str]:
    ram_rows: list[str] = []
    flash_rows: list[str] = []
    for raw_line in log.splitlines():
        line = ANSI.sub("", raw_line).strip()
        if re.match(r"^RAM:", line):
            ram_rows.append(line)
        if re.match(r"^Flash:\s*\[", line):
            flash_rows.append(line)
    if not ram_rows or not flash_rows:
        raise ValueError("Original build log is missing PlatformIO RAM or linker Flash measurements")
    rows = [ram_rows[-1], flash_rows[-1]]
    if not re.search(r"used\s+69252\s+bytes from 327680 bytes", rows[0]):
        raise ValueError("Final RAM measurement does not match the recorded candidate")
    if not re.search(r"used\s+6068661\s+bytes from 6553600 bytes", rows[1]):
        raise ValueError("Final linker Flash measurement does not match the recorded candidate")
    return rows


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

        original_manifest = manifest_path.read_text(encoding="utf-8")
        firmware_log_text = sanitize_log(firmware_log.read_bytes(), firmware_log.name)
        toolchain_log_text = sanitize_log(toolchain_log.read_bytes(), toolchain_log.name)
        if f"Source commit: {args.source_commit}" not in original_manifest:
            raise ValueError("Firmware manifest source commit does not match the requested candidate")
        if "Profile: gh_release_nooir168_dev_x4" not in original_manifest:
            raise ValueError("Unexpected firmware profile")
        for pin in (
            "Platform: pioarduino Espressif32 55.03.37",
            "Arduino: 3.3.7; ESP-IDF: 5.5.2",
            "C3 toolchain: riscv32-esp-elf 14.2.0+20251107",
            "SCons: 4.8.1 (platform package 4.40801.0)",
        ):
            if pin not in original_manifest:
                raise ValueError(f"Firmware manifest is missing expected provenance: {pin}")
        records = manifest_image_records(original_manifest)
        for name, path in (("firmware.bin", production_bin), ("firmware.elf", elf)):
            expected_bytes, expected_hash = records[name]
            if path.stat().st_size != expected_bytes or sha256(path) != expected_hash:
                raise ValueError(f"{name} does not match its firmware manifest")

        copied_bin = args.source / "cloud-output" / f"firmware-{args.source_commit}.bin"
        if not copied_bin.is_file() or copied_bin.stat().st_size != production_bin.stat().st_size:
            raise ValueError("Commit-specific firmware copy is missing or has a different size")
        if sha256(copied_bin) != sha256(production_bin):
            raise ValueError("Commit-specific firmware copy differs from the production BIN")

        memory_rows = final_memory_rows(firmware_log_text)
        retained_lines = [
            line for line in original_manifest.splitlines()
            if not re.match(r"^\s*(?:RAM:|Flash:)", line)
        ]
        corrected_manifest = "\n".join(retained_lines).rstrip()
        corrected_manifest += "\n\nFinal PlatformIO memory summary:\n"
        corrected_manifest += "\n".join(memory_rows)
        corrected_manifest += "\nMeasurement source: final matching rows from the original cloud-firmware.log; no rebuild performed.\n"

        metadata_dir = args.output / "metadata"
        metadata_dir.mkdir()
        (metadata_dir / production_bin.name).write_bytes(production_bin.read_bytes())
        (metadata_dir / "cloud-firmware-manifest-original.txt").write_text(original_manifest, encoding="utf-8")
        (metadata_dir / "cloud-firmware-manifest.txt").write_text(corrected_manifest, encoding="utf-8")
        (metadata_dir / firmware_log.name).write_text(firmware_log_text, encoding="utf-8")
        (metadata_dir / toolchain_log.name).write_text(toolchain_log_text, encoding="utf-8")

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
                "cloud-firmware-manifest-original.txt": {"bytes": len(original_manifest.encode("utf-8")), "sha256": hashlib.sha256(original_manifest.encode("utf-8")).hexdigest()},
                "cloud-firmware-manifest.txt": {"bytes": len(corrected_manifest.encode("utf-8")), "sha256": hashlib.sha256(corrected_manifest.encode("utf-8")).hexdigest()},
                "cloud-firmware.log": {"bytes": len(firmware_log_text.encode("utf-8")), "sha256": hashlib.sha256(firmware_log_text.encode("utf-8")).hexdigest()},
                "cloud-toolchain.log": {"bytes": len(toolchain_log_text.encode("utf-8")), "sha256": hashlib.sha256(toolchain_log_text.encode("utf-8")).hexdigest()},
            },
            "duplicateCloudOutputBin": "verified byte-identical to firmware.bin; not duplicated in recovery payload",
            "memoryReportCorrection": "final RAM/linker Flash rows extracted from the original cloud-firmware.log; original and corrected manifests both retained; no rebuild",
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
