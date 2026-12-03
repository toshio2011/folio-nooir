#!/usr/bin/env python3
"""Build and verify the sanitized Folio Nooir C3 archive checkpoint bundle."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
import zipfile
from datetime import datetime, timezone
from pathlib import Path, PurePosixPath

SOURCE_REPOSITORY = "toshio2011/folio-nooir"
SOURCE_BRANCH = "codex/folio-nooir-1.6.8-development"
SOURCE_COMMIT = "45a9f2cb44059e44e075a058a75ed2241d22b3bc"
CONTINUATION_BRANCH = "codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02"
WORKFLOW_RUN_ID = "46844624822"
FIRMWARE_ARTIFACT_ID = "15587382938"
HOST_ARTIFACT_ID = "15587372335"
FIRMWARE_ARTIFACT_SIZE = 45991886
FIRMWARE_ARTIFACT_SHA256 = "ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1"
HOST_ARTIFACT_SIZE = 28782
HOST_ARTIFACT_SHA256 = "f3a078dfe0853f272c39a35d126f661d16def402cde843f833a34466e60bd501"
NOOIR_PATCH = "patches/freeink-sdk/nooir-1.6.7_20261120_04.patch"
EXPECTED_PATCH_SHA256 = "3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f"
CHECKPOINT_RELATIVE = Path("folio-nooir/c3/checkpoints/2026-12-02-45a9f2cb")
RUNNER_PATH = re.compile(r"/home/runner(?:/[A-Za-z0-9_.-]+)*")
WINDOWS_USER_PATH = re.compile(r"[A-Za-z]:\\(?:Users|home)\\[^\s\"']+")
PRIVATE_TOKEN = re.compile(r"(?:gh[pousr]_[A-Za-z0-9_]{20,}|github_pat_[A-Za-z0-9_]{20,})")
PRIVATE_KEY = re.compile(r"-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----")


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def find_one(root: Path, suffix: str) -> Path:
    matches = [path for path in root.rglob("*") if path.is_file() and path.as_posix().endswith(suffix)]
    if len(matches) != 1:
        raise ValueError(f"Expected exactly one {suffix}; found {len(matches)}")
    return matches[0]


def check_text_is_safe(data: bytes, name: str) -> str:
    text = data.decode("utf-8", errors="replace")
    text = RUNNER_PATH.sub("<BUILD_PATH_REDACTED>", text)
    text = WINDOWS_USER_PATH.sub("<BUILD_PATH_REDACTED>", text)
    if PRIVATE_TOKEN.search(text) or PRIVATE_KEY.search(text):
        raise ValueError(f"Refusing to archive credential or key material in {name}")
    if re.search(r"(?<![A-Za-z0-9._/-])/(?:home|Users)/(?!(?:runner|runner-admin)(?:/|\b))[A-Za-z0-9._-]+", text):
        raise ValueError(f"Refusing to archive an unredacted personal home path in {name}")
    return text


def manifest_images(manifest: str, require_memory_summary: bool = True) -> dict[str, dict[str, object]]:
    lines = manifest.splitlines()
    result: dict[str, dict[str, object]] = {}
    for index, line in enumerate(lines):
        match = re.fullmatch(r"(firmware\.bin|firmware\.elf) bytes:\s*([0-9]+)", line.strip())
        if not match:
            continue
        name, size_text = match.groups()
        if index + 1 >= len(lines):
            raise ValueError(f"Manifest has no SHA-256 row for {name}")
        hash_match = re.match(r"^([0-9a-fA-F]{64})\s+", lines[index + 1].strip())
        if not hash_match or name in result:
            raise ValueError(f"Manifest has an invalid or duplicate SHA-256 row for {name}")
        result[name] = {"bytes": int(size_text), "sha256": hash_match.group(1).lower()}
    if set(result) != {"firmware.bin", "firmware.elf"}:
        raise ValueError("Firmware manifest must contain matching BIN and ELF sizes and hashes")
    if require_memory_summary:
        summary_index = manifest.rfind("Final PlatformIO memory summary:")
        if summary_index < 0:
            raise ValueError("Firmware manifest is missing the final memory summary")
        summary = manifest[summary_index:]
        if not re.search(r"^\s*RAM:", summary, re.MULTILINE) or not re.search(r"^\s*Flash:\s*\[", summary, re.MULTILINE):
            raise ValueError("Final memory summary must include both the RAM and linker Flash rows")
    return result


def final_memory_summary(log: str) -> list[str]:
    ansi = re.compile(r"\x1b\[[0-9;]*m")
    ram_rows: list[str] = []
    flash_rows: list[str] = []
    for raw_line in log.splitlines():
        line = ansi.sub("", raw_line).strip()
        if re.match(r"^RAM:", line):
            ram_rows.append(line)
        if re.match(r"^Flash:\s*\[", line):
            flash_rows.append(line)
    if not ram_rows or not flash_rows:
        raise ValueError("Firmware log is missing PlatformIO RAM or linker Flash measurements")
    return [ram_rows[-1], flash_rows[-1]]


def file_record(path: Path, relative_path: str) -> dict[str, object]:
    return {"path": relative_path, "bytes": path.stat().st_size, "sha256": sha256_file(path)}


def write_checksums(root: Path) -> None:
    files = sorted(path for path in root.rglob("*") if path.is_file() and path.name != "SHA256SUMS")
    lines = [f"{sha256_file(path)}  {path.relative_to(root).as_posix()}" for path in files]
    (root / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8")


def source_revision(source_root: Path, tree_path: str | None = None) -> str:
    revision = "HEAD" if tree_path is None else f"HEAD:{tree_path}"
    result = subprocess.run(
        ["git", "-C", str(source_root), "rev-parse", revision],
        check=True,
        capture_output=True,
        text=True,
    )
    return result.stdout.strip()


def upsert_index(index_path: Path, row: str) -> None:
    content = index_path.read_text(encoding="utf-8")
    pattern = re.compile(r"^\| Folio Nooir C3 \|.*$", re.MULTILINE)
    if not pattern.search(content):
        raise ValueError("Central ARTIFACT_INDEX.md has no Folio Nooir C3 row to update")
    index_path.write_text(pattern.sub(row, content, count=1), encoding="utf-8")


def stage(args: argparse.Namespace) -> None:
    source_root = args.source_root.resolve()
    firmware_root = args.firmware_artifact.resolve()
    host_root = args.host_artifact.resolve()
    archive_root = args.archive_root.resolve()
    if source_revision(source_root) != SOURCE_COMMIT:
        raise ValueError("Source checkout does not match the pinned firmware candidate")
    if source_revision(source_root, "freeink-sdk") != "958720659ea289ae325e83db20049d0ea844800d":
        raise ValueError("FreeInk SDK gitlink does not match the pinned candidate")
    patch = source_root / NOOIR_PATCH
    if sha256_file(patch) != EXPECTED_PATCH_SHA256:
        raise ValueError("Nooir FreeInk patch hash does not match the pinned candidate")

    manifest_source = find_one(firmware_root, "cloud-firmware-manifest.txt")
    firmware_log_source = find_one(firmware_root, "cloud-firmware.log")
    toolchain_log_source = find_one(firmware_root, "cloud-toolchain.log")
    production_bin = find_one(firmware_root, ".pio/build/gh_release_nooir168_dev_x4/firmware.bin")
    elf = find_one(firmware_root, ".pio/build/gh_release_nooir168_dev_x4/firmware.elf")
    host_log_source = find_one(host_root, "ctest.log")

    original_manifest = check_text_is_safe(manifest_source.read_bytes(), manifest_source.name)
    if f"Source commit: {SOURCE_COMMIT}" not in original_manifest:
        raise ValueError("Firmware manifest refers to a different source commit")
    if "Profile: gh_release_nooir168_dev_x4" not in original_manifest:
        raise ValueError("Firmware manifest refers to an unexpected profile")
    for pin in (
        "Platform: pioarduino Espressif32 55.03.37",
        "Arduino: 3.3.7; ESP-IDF: 5.5.2",
        "C3 toolchain: riscv32-esp-elf 14.2.0+20251107",
        "SCons: 4.8.1 (platform package 4.40801.0)",
    ):
        if pin not in original_manifest:
            raise ValueError(f"Firmware manifest is missing provenance pin: {pin}")
    images = manifest_images(original_manifest, require_memory_summary=False)
    for name, path in (("firmware.bin", production_bin), ("firmware.elf", elf)):
        record = images[name]
        if path.stat().st_size != record["bytes"] or sha256_file(path) != record["sha256"]:
            raise ValueError(f"{name} does not match the successful build manifest")

    copy_bin = firmware_root / "cloud-output" / f"firmware-{SOURCE_COMMIT}.bin"
    if not copy_bin.is_file() or sha256_file(copy_bin) != sha256_file(production_bin):
        raise ValueError("The commit-specific firmware copy is missing or differs from the production BIN")

    firmware_log = check_text_is_safe(firmware_log_source.read_bytes(), firmware_log_source.name)
    host_log = check_text_is_safe(host_log_source.read_bytes(), host_log_source.name)
    host_match = re.search(r"100% tests passed, 0 tests failed out of 859", host_log)
    if not host_match:
        raise ValueError("Host log does not confirm the 859-test successful regression")

    memory_rows = final_memory_summary(firmware_log)
    if not re.search(r"used\s+69252\s+bytes from 327680 bytes", memory_rows[0]):
        raise ValueError("Final RAM measurement does not match the verified 69,252-byte candidate report")
    if not re.search(r"used\s+6068661\s+bytes from 6553600 bytes", memory_rows[1]):
        raise ValueError("Final linker Flash measurement does not match the verified 6,068,661-byte candidate report")
    retained_manifest_lines = [
        line for line in original_manifest.splitlines()
        if not re.match(r"^\s*(?:RAM:|Flash:)", line)
    ]
    final_manifest = "\n".join(retained_manifest_lines).rstrip()
    final_manifest += "\n\nFinal PlatformIO memory summary:\n"
    final_manifest += "\n".join(memory_rows)
    final_manifest += "\nMeasurement source: final matching rows from the original cloud-firmware.log; no rebuild performed.\n"
    manifest_images(final_manifest)
    runner_logs = {
        "cloud-firmware.log": firmware_log,
        "cloud-toolchain.log": check_text_is_safe(toolchain_log_source.read_bytes(), toolchain_log_source.name),
        "ctest.log": host_log,
    }

    checkpoint = archive_root / CHECKPOINT_RELATIVE
    if checkpoint.exists():
        raise ValueError(f"Checkpoint already exists; refusing to overwrite or duplicate it: {CHECKPOINT_RELATIVE}")
    payload_root = args.work_dir.resolve() / "candidate"
    if payload_root.exists():
        raise ValueError("Candidate staging directory already exists; refusing to overwrite it")
    payload_root.mkdir(parents=True)
    for name, path in (("firmware.bin", production_bin), ("firmware.elf", elf)):
        (payload_root / name).write_bytes(path.read_bytes())
    (payload_root / "cloud-firmware-manifest-original.txt").write_text(original_manifest, encoding="utf-8")
    (payload_root / "cloud-firmware-manifest.txt").write_text(final_manifest, encoding="utf-8")
    for name, content in runner_logs.items():
        (payload_root / name).write_text(content, encoding="utf-8")

    # These pinned inputs make the build reproducible without copying the full source tree.
    for relative in ("platformio.ini", "dependencies.lock", ".gitmodules", NOOIR_PATCH):
        source_file = source_root / relative
        if not source_file.is_file():
            raise ValueError(f"Required source provenance file is missing: {relative}")
        (payload_root / relative).parent.mkdir(parents=True, exist_ok=True)
        safe_content = check_text_is_safe(source_file.read_bytes(), relative)
        (payload_root / relative).write_text(safe_content, encoding="utf-8")

    provenance = {
        "sourceRepository": SOURCE_REPOSITORY,
        "sourceBranch": SOURCE_BRANCH,
        "sourceCommit": SOURCE_COMMIT,
        "freeinkSdkGitlink": source_revision(source_root, "freeink-sdk"),
        "nooirPatch": NOOIR_PATCH,
        "nooirPatchSha256": EXPECTED_PATCH_SHA256,
        "workflowRunId": WORKFLOW_RUN_ID,
        "firmwareArtifactId": FIRMWARE_ARTIFACT_ID,
        "firmwareArtifactBytes": FIRMWARE_ARTIFACT_SIZE,
        "firmwareArtifactZipSha256ReportedByGitHub": FIRMWARE_ARTIFACT_SHA256,
        "hostArtifactId": HOST_ARTIFACT_ID,
        "hostArtifactBytes": HOST_ARTIFACT_SIZE,
        "hostArtifactZipSha256ReportedByGitHub": HOST_ARTIFACT_SHA256,
        "duplicateCommitSpecificBin": "verified byte-identical to firmware.bin; not duplicated in bundle",
        "validation": [
            {"type": "host-regression", "result": "859/859 passed", "artifactId": HOST_ARTIFACT_ID},
            {"type": "original-x4-c3-firmware-compile", "result": "passed", "profile": "gh_release_nooir168_dev_x4"},
            {"type": "memory-report-correction", "result": "reselected final RAM/linker Flash rows from original build log; no rebuild"},
        ],
        "flashPerformed": False,
        "isForFlashing": False,
        "physicalValidation": False,
    }
    (payload_root / "provenance.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf-8")
    write_checksums(payload_root)

    profiles_dir = checkpoint / "profiles"
    profiles_dir.mkdir(parents=True)
    memory_summary = final_manifest[final_manifest.rfind("Final PlatformIO memory summary:"):]
    profile = {
        "profile": "gh_release_nooir168_dev_x4",
        "device": "Original X4",
        "mcu": "ESP32-C3",
        "sourceCommit": SOURCE_COMMIT,
        "firmware": {name: images[name] for name in ("firmware.bin", "firmware.elf")},
        "memorySummary": memory_summary.strip().splitlines(),
        "flashPerformed": False,
        "isForFlashing": False,
        "physicalValidation": False,
    }
    (profiles_dir / "original-x4.json").write_text(json.dumps(profile, indent=2) + "\n", encoding="utf-8")

    bundle = checkpoint / "bundle.zip"
    with zipfile.ZipFile(bundle, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for path in sorted(payload_root.rglob("*")):
            if path.is_file():
                archive.write(path, PurePosixPath("candidate") / path.relative_to(payload_root).as_posix())
    bundle_hash = sha256_file(bundle)
    (checkpoint / "bundle.sha256").write_text(f"{bundle_hash}  bundle.zip\n", encoding="utf-8")
    (checkpoint / "README.md").write_text(
        "\n".join([
            "# Folio Nooir C3 development candidate — 2026-12-02",
            "",
            f"- Source: `{SOURCE_REPOSITORY}` / `{SOURCE_BRANCH}` at `{SOURCE_COMMIT}`.",
            f"- GitHub Actions run: `{WORKFLOW_RUN_ID}`; firmware artifact `{FIRMWARE_ARTIFACT_ID}`; host log artifact `{HOST_ARTIFACT_ID}`.",
            f"- Outer bundle: `bundle.zip`, {bundle.stat().st_size} bytes, SHA-256 / LFS OID `{bundle_hash}`.",
            "- Profile manifests under `profiles/` contain exact BIN/ELF sizes and SHA-256 values.",
            "- `bundle.zip` contains the matching firmware pair, both original and corrected final-measurement manifests, sanitized firmware/toolchain/CTest logs, pinned source inputs and full `SHA256SUMS`.",
            "- The commit-specific copied BIN was checked byte-for-byte and is represented once.",
            "- Evidence: clean host regression 859/859 and Original X4 C3 production compile passed.",
            "- No QEMU run or physical validation is included for this source candidate. `flashPerformed=false`; `isForFlashing=false`.",
            "- LFS recovery: PENDING fresh-clone retrieval and checksum validation.",
            "",
            "Recovery: clone the private archive, run `git lfs pull`, verify `bundle.sha256`, run `unzip -t bundle.zip`, then extract and run `sha256sum -c candidate/SHA256SUMS`.",
            "",
        ]),
        encoding="utf-8",
    )
    index_row = (
        f"| Folio Nooir C3 | 2026-12-02 / `{SOURCE_COMMIT}` | Original X4, ESP32-C3 | "
        f"[C3 candidate](folio-nooir/c3/checkpoints/2026-12-02-45a9f2cb/README.md) | LFS staged; fresh-checkout verification pending |"
    )
    upsert_index(archive_root / "ARTIFACT_INDEX.md", index_row)
    print(json.dumps({"checkpoint": CHECKPOINT_RELATIVE.as_posix(), "bundleBytes": bundle.stat().st_size,
                      "bundleSha256": bundle_hash, "firmware": profile["firmware"],
                      "hostRegression": "859/859 passed"}, indent=2))


def verify(args: argparse.Namespace) -> None:
    checkpoint = args.checkpoint.resolve()
    bundle = checkpoint / "bundle.zip"
    if not bundle.is_file():
        raise ValueError("bundle.zip is missing; this may be a pointer-only checkout")
    with bundle.open("rb") as source:
        prefix = source.read(128)
    if prefix.startswith(b"version https://git-lfs.github.com/spec/v1"):
        raise ValueError("bundle.zip is an LFS pointer; actual payload was not retrieved")
    hash_line = (checkpoint / "bundle.sha256").read_text(encoding="utf-8").strip().split()
    if len(hash_line) != 2 or hash_line[1] != "bundle.zip" or sha256_file(bundle) != hash_line[0]:
        raise ValueError("Outer bundle SHA-256 does not match bundle.sha256")
    with zipfile.ZipFile(bundle) as archive:
        bad_member = archive.testzip()
        if bad_member:
            raise ValueError(f"ZIP integrity failed at {bad_member}")
        names = set(archive.namelist())
        checksum_name = "candidate/SHA256SUMS"
        if checksum_name not in names:
            raise ValueError("Embedded SHA256SUMS is missing")
        checksum_text = archive.read(checksum_name).decode("utf-8")
        checks = []
        for line in checksum_text.splitlines():
            digest, relative = line.split("  ", 1)
            member = PurePosixPath("candidate") / PurePosixPath(relative)
            if member.is_absolute() or ".." in member.parts or member.as_posix() not in names:
                raise ValueError(f"Invalid or missing bundle path in SHA256SUMS: {relative}")
            actual = hashlib.sha256()
            with archive.open(member.as_posix()) as source:
                for block in iter(lambda: source.read(1024 * 1024), b""):
                    actual.update(block)
            if actual.hexdigest() != digest:
                raise ValueError(f"SHA-256 mismatch for {relative}")
            checks.append(relative)
        if "candidate/firmware.bin" not in names or "candidate/firmware.elf" not in names:
            raise ValueError("Matching firmware BIN/ELF pair is missing")
        if "candidate/ctest.log" not in names or "candidate/cloud-firmware.log" not in names:
            raise ValueError("Regression or final build log is missing")
        print(json.dumps({"checkpoint": checkpoint.as_posix(), "bundleSha256": hash_line[0],
                          "verifiedFiles": len(checks), "lfsPayloadMaterialized": True}, indent=2))


def mark_verified(args: argparse.Namespace) -> None:
    checkpoint = args.checkpoint.resolve()
    readme = checkpoint / "README.md"
    text = readme.read_text(encoding="utf-8")
    if "LFS recovery: PENDING fresh-clone retrieval and checksum validation." not in text:
        raise ValueError("Checkpoint does not have the pending recovery marker")
    bundle_hash = sha256_file(checkpoint / "bundle.zip")
    text = text.replace(
        "LFS recovery: PENDING fresh-clone retrieval and checksum validation.",
        f"LFS recovery: VERIFIED from a fresh checkout at payload commit `{args.payload_commit}` on {args.verified_date}.",
    )
    readme.write_text(text, encoding="utf-8")
    record = "\n".join([
        "# C3 artifact recovery verification",
        "",
        f"- Payload commit: `{args.payload_commit}`.",
        f"- Verified date: {args.verified_date}.",
        f"- Bundle SHA-256 / LFS OID: `{bundle_hash}`.",
        "- A fresh checkout completed `git lfs pull`; `bundle.zip` was materialized, `unzip -t` passed, and every entry in `candidate/SHA256SUMS` passed.",
        "- Source Actions artifact remains retained until this verification record is committed.",
        "",
    ])
    (checkpoint / "RECOVERY_VERIFICATION.md").write_text(record, encoding="utf-8")
    index_path = args.archive_root.resolve() / "ARTIFACT_INDEX.md"
    row = (
        f"| Folio Nooir C3 | 2026-12-02 / `{SOURCE_COMMIT}` | Original X4, ESP32-C3 | "
        f"[C3 candidate](folio-nooir/c3/checkpoints/2026-12-02-45a9f2cb/README.md) | Private LFS payload and fresh-checkout retrieval verified on {args.verified_date} |"
    )
    upsert_index(index_path, row)


def main() -> int:
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)
    stage_parser = subparsers.add_parser("stage")
    stage_parser.add_argument("--source-root", type=Path, required=True)
    stage_parser.add_argument("--firmware-artifact", type=Path, required=True)
    stage_parser.add_argument("--host-artifact", type=Path, required=True)
    stage_parser.add_argument("--archive-root", type=Path, required=True)
    stage_parser.add_argument("--work-dir", type=Path, required=True)
    verify_parser = subparsers.add_parser("verify")
    verify_parser.add_argument("--checkpoint", type=Path, required=True)
    mark_parser = subparsers.add_parser("mark-verified")
    mark_parser.add_argument("--checkpoint", type=Path, required=True)
    mark_parser.add_argument("--archive-root", type=Path, required=True)
    mark_parser.add_argument("--payload-commit", required=True)
    mark_parser.add_argument("--verified-date", required=True)
    args = parser.parse_args()
    try:
        {"stage": stage, "verify": verify, "mark-verified": mark_verified}[args.command](args)
        return 0
    except (OSError, ValueError, KeyError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        print(f"archive candidate {args.command} failed: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
