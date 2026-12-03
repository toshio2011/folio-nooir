#!/usr/bin/env python3
"""Build and verify the sanitized Folio Nooir C3 archive checkpoint bundle."""

from __future__ import annotations

import argparse
import hashlib
import io
import json
import re
import subprocess
import sys
import zipfile
from datetime import datetime, timezone
from pathlib import Path, PurePosixPath

SOURCE_REPOSITORY = "toshio2011/folio-nooir"
NOOIR_PATCH = "patches/freeink-sdk/nooir-1.6.7_20261120_04.patch"
EXPECTED_PATCH_SHA256 = "3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f"
EXPECTED_SDK_COMMIT = "958720659ea289ae325e83db20049d0ea844800d"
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


def validate_artifact_zip(path: Path, expected_bytes: int, expected_sha256: str, label: str) -> None:
    if not path.is_file() or path.stat().st_size != expected_bytes or sha256_file(path) != expected_sha256:
        raise ValueError(f"{label} workflow artifact does not match its recorded size and SHA-256")
    with zipfile.ZipFile(path) as archive:
        bad_member = archive.testzip()
        if bad_member:
            raise ValueError(f"{label} workflow artifact ZIP is corrupt at {bad_member}")


def zip_sha256(archive: zipfile.ZipFile, member: str) -> str:
    digest = hashlib.sha256()
    with archive.open(member) as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def validate_qemu_inputs(path: Path, source_commit: str) -> None:
    with zipfile.ZipFile(path) as archive:
        names = set(archive.namelist())
        if not {"input-manifest.txt", "flash_image.bin"}.issubset(names):
            raise ValueError("QEMU input artifact is missing its manifest or merged flash image")
        manifest = archive.read("input-manifest.txt").decode("utf-8")
        if f"source_commit={source_commit}" not in manifest or "flash_image_bytes=16777216" not in manifest:
            raise ValueError("QEMU input manifest has the wrong source identity or flash size")
        match = re.search(r"^([0-9a-f]{64})\s+flash_image\.bin\s*$", manifest, re.MULTILINE)
        if not match or zip_sha256(archive, "flash_image.bin") != match.group(1):
            raise ValueError("QEMU merged flash image does not match its embedded SHA-256")


def validate_qemu_boot(path: Path) -> None:
    with zipfile.ZipFile(path) as archive:
        reports = [name for name in archive.namelist() if PurePosixPath(name).name == "qemu-report.txt"]
        if len(reports) != 1:
            raise ValueError("QEMU boot artifact must contain exactly one qemu-report.txt")
        report = archive.read(reports[0]).decode("utf-8")
        for required in (
            "emulator=Espressif QEMU for ESP32-C3",
            "target=Original X4 application firmware / ESP32-C3",
            "app_hardware_marker=reached",
            "stopped_by=marker",
            "qemu_exit_code=0",
        ):
            if required not in report.splitlines():
                raise ValueError(f"QEMU boot report does not confirm {required}")


def validate_simulator_artifact(path: Path) -> None:
    with zipfile.ZipFile(path) as archive:
        names = set(archive.namelist())
        for profile in ("simulator_x3", "simulator_x4"):
            report_name = f"{profile}/report.txt"
            checksum_name = f"{profile}/screenshots.sha256"
            if report_name not in names or checksum_name not in names:
                raise ValueError(f"Simulator artifact is missing {profile} report/checksum files")
            report = archive.read(report_name).decode("utf-8")
            if f"profile={profile}" not in report.splitlines():
                raise ValueError(f"Simulator report has an invalid profile identity: {profile}")
            if "simulation=native SDL2 host HAL; not ESP32-C3 firmware emulation" not in report.splitlines():
                raise ValueError("Simulator report does not distinguish native SDL2 from firmware emulation")
            if f"fixture_formats=EPUB,TXT,CBZ,XTC,XTCH" not in report.splitlines():
                raise ValueError(f"Simulator report does not cover all five fixture formats: {profile}")
            checksums = archive.read(checksum_name).decode("utf-8").splitlines()
            screenshot_count = 0
            for line in checksums:
                match = re.fullmatch(r"([0-9a-f]{64})\s+(.+)", line)
                if not match:
                    raise ValueError(f"Invalid simulator screenshot checksum row in {profile}")
                digest, relative = match.groups()
                member_path = PurePosixPath(profile) / relative.removeprefix("./")
                if member_path.is_absolute() or ".." in member_path.parts or member_path.as_posix() not in names:
                    raise ValueError(f"Simulator screenshot path escapes or is missing: {relative}")
                if zip_sha256(archive, member_path.as_posix()) != digest:
                    raise ValueError(f"Simulator screenshot checksum mismatch: {relative}")
                screenshot_count += 1
            if screenshot_count == 0 or f"screenshots={screenshot_count}" not in report.splitlines():
                raise ValueError(f"Simulator screenshot manifest count does not match report for {profile}")
            assertion_match = re.search(r"^assertions=([0-9]+)$", report, re.MULTILINE)
            if not assertion_match or int(assertion_match.group(1)) == 0:
                raise ValueError(f"Simulator report contains no assertions: {profile}")


def stage_evidence_zip(source: Path, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(source.read_bytes())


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
    tooling_root = args.tooling_root.resolve()
    firmware_root = args.firmware_artifact.resolve()
    host_root = args.host_artifact.resolve()
    qemu_input_artifact = args.qemu_input_artifact.resolve()
    qemu_boot_artifact = args.qemu_boot_artifact.resolve()
    simulator_artifact = args.simulator_artifact.resolve()
    archive_root = args.archive_root.resolve()
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        raise ValueError("Source commit must be a full lowercase Git SHA-1")
    for digest in (args.firmware_artifact_sha256, args.host_artifact_sha256):
        if not re.fullmatch(r"[0-9a-f]{64}", digest):
            raise ValueError("Artifact ZIP digest must be a lowercase SHA-256")
    if args.host_test_count <= 0:
        raise ValueError("Host test count must be positive")
    if not re.fullmatch(r"[0-9]+", str(args.workflow_run_id)):
        raise ValueError("Workflow run ID must be numeric")
    evidence_numbers = (
        args.firmware_artifact_id, args.firmware_artifact_bytes, args.host_artifact_id, args.host_artifact_bytes,
        args.qemu_input_artifact_id, args.qemu_input_artifact_bytes,
        args.qemu_boot_artifact_id, args.qemu_boot_artifact_bytes,
        args.simulator_run_id, args.simulator_artifact_id, args.simulator_artifact_bytes,
    )
    if min(evidence_numbers) <= 0:
        raise ValueError("Artifact IDs and sizes must be positive")
    if not re.fullmatch(r"[0-9a-f]{40}", args.tooling_commit):
        raise ValueError("Archival tooling commit must be a full lowercase Git SHA-1")
    if source_revision(source_root) != args.source_commit:
        raise ValueError("Source checkout does not match the requested exact commit")
    if source_revision(tooling_root) != args.tooling_commit:
        raise ValueError("Archival tools checkout does not match the requested exact commit")
    if source_revision(source_root, "freeink-sdk") != EXPECTED_SDK_COMMIT:
        raise ValueError("FreeInk SDK gitlink does not match the pinned candidate")
    patch = source_root / NOOIR_PATCH
    if sha256_file(patch) != EXPECTED_PATCH_SHA256:
        raise ValueError("Nooir FreeInk patch hash does not match the pinned candidate")
    if not re.fullmatch(r"[0-9a-f]{40}", args.simulator_source_commit):
        raise ValueError("Simulator source commit must be a full lowercase Git SHA-1")
    if args.simulator_run_id == args.workflow_run_id:
        raise ValueError("SDL2 simulator evidence must retain its separate source run identity")

    artifact_inputs = (
        (qemu_input_artifact, args.qemu_input_artifact_bytes, args.qemu_input_artifact_sha256, "QEMU input"),
        (qemu_boot_artifact, args.qemu_boot_artifact_bytes, args.qemu_boot_artifact_sha256, "QEMU boot"),
        (simulator_artifact, args.simulator_artifact_bytes, args.simulator_artifact_sha256, "SDL2 simulator"),
    )
    for path, size, digest, label in artifact_inputs:
        if size <= 0 or not re.fullmatch(r"[0-9a-f]{64}", digest):
            raise ValueError(f"{label} artifact identity has an invalid size or SHA-256")
        validate_artifact_zip(path, size, digest, label)
    validate_qemu_inputs(qemu_input_artifact, args.source_commit)
    validate_qemu_boot(qemu_boot_artifact)
    validate_simulator_artifact(simulator_artifact)

    manifest_source = find_one(firmware_root, "cloud-firmware-manifest.txt")
    firmware_log_source = find_one(firmware_root, "cloud-firmware.log")
    toolchain_log_source = find_one(firmware_root, "cloud-toolchain.log")
    production_bin = find_one(firmware_root, ".pio/build/gh_release_nooir168_dev_x4/firmware.bin")
    elf = find_one(firmware_root, ".pio/build/gh_release_nooir168_dev_x4/firmware.elf")
    host_log_source = find_one(host_root, "ctest.log")

    original_manifest = check_text_is_safe(manifest_source.read_bytes(), manifest_source.name)
    if f"Source commit: {args.source_commit}" not in original_manifest:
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

    copy_bin = firmware_root / "cloud-output" / f"firmware-{args.source_commit}.bin"
    if not copy_bin.is_file() or sha256_file(copy_bin) != sha256_file(production_bin):
        raise ValueError("The commit-specific firmware copy is missing or differs from the production BIN")

    firmware_log = check_text_is_safe(firmware_log_source.read_bytes(), firmware_log_source.name)
    host_log = check_text_is_safe(host_log_source.read_bytes(), host_log_source.name)
    host_match = re.search(rf"100% tests passed, 0 tests failed out of {args.host_test_count}(?:\s|$)", host_log)
    if not host_match:
        raise ValueError(f"Host log does not confirm the requested {args.host_test_count}-test regression")

    memory_rows = final_memory_summary(firmware_log)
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

    checkpoint_relative = PurePosixPath(args.checkpoint)
    if checkpoint_relative.is_absolute() or ".." in checkpoint_relative.parts or not checkpoint_relative.parts:
        raise ValueError("Checkpoint must be a safe repository-relative path")
    if checkpoint_relative.parts[:3] != ("folio-nooir", "c3", "checkpoints"):
        raise ValueError("C3 checkpoint must be under folio-nooir/c3/checkpoints")
    if any(not re.fullmatch(r"[A-Za-z0-9._-]+", part) or part in (".", "..") for part in checkpoint_relative.parts):
        raise ValueError("Checkpoint path contains an unsafe component")
    if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", args.checkpoint_date):
        raise ValueError("Checkpoint date must use YYYY-MM-DD")
    checkpoint = archive_root.joinpath(*checkpoint_relative.parts)
    if checkpoint.exists():
        raise ValueError(f"Checkpoint already exists; refusing to overwrite or duplicate it: {args.checkpoint}")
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
        "sourceBranch": args.source_branch,
        "sourceCommit": args.source_commit,
        "freeinkSdkGitlink": source_revision(source_root, "freeink-sdk"),
        "nooirPatch": NOOIR_PATCH,
        "nooirPatchSha256": EXPECTED_PATCH_SHA256,
        "workflowRunId": args.workflow_run_id,
        "archiveToolingCommit": args.tooling_commit,
        "firmwareArtifactId": args.firmware_artifact_id,
        "firmwareArtifactBytes": args.firmware_artifact_bytes,
        "firmwareArtifactZipSha256ReportedByGitHub": args.firmware_artifact_sha256,
        "hostArtifactId": args.host_artifact_id,
        "hostArtifactBytes": args.host_artifact_bytes,
        "hostArtifactZipSha256ReportedByGitHub": args.host_artifact_sha256,
        "qemuInputArtifact": {
            "artifactId": args.qemu_input_artifact_id,
            "bytes": args.qemu_input_artifact_bytes,
            "githubZipSha256": args.qemu_input_artifact_sha256,
            "runId": args.workflow_run_id,
            "sourceCommit": args.source_commit,
        },
        "qemuBootArtifact": {
            "artifactId": args.qemu_boot_artifact_id,
            "bytes": args.qemu_boot_artifact_bytes,
            "githubZipSha256": args.qemu_boot_artifact_sha256,
            "runId": args.workflow_run_id,
            "sourceCommit": args.source_commit,
        },
        "sdl2SimulatorArtifact": {
            "artifactId": args.simulator_artifact_id,
            "bytes": args.simulator_artifact_bytes,
            "githubZipSha256": args.simulator_artifact_sha256,
            "runId": args.simulator_run_id,
            "sourceCommit": args.simulator_source_commit,
            "artifactRunIsSeparateFromFirmwareRun": args.simulator_run_id != args.workflow_run_id,
        },
        "duplicateCommitSpecificBin": "verified byte-identical to firmware.bin; not duplicated in bundle",
        "validation": [
            {"type": "host-regression", "result": f"{args.host_test_count}/{args.host_test_count} passed", "artifactId": args.host_artifact_id},
            {"type": "original-x4-c3-firmware-compile", "result": "passed", "profile": "gh_release_nooir168_dev_x4"},
            {"type": "original-x4-c3-qemu-boot", "result": "passed through X4 discovery marker", "artifactId": args.qemu_boot_artifact_id},
            {"type": "x3-x4-sdl2-simulator", "result": "both native profiles passed; not C3 firmware emulation", "artifactId": args.simulator_artifact_id},
            {"type": "memory-report-correction", "result": "reselected final RAM/linker Flash rows from original build log; no rebuild"},
        ],
        "flashPerformed": False,
        "isForFlashing": False,
        "physicalValidation": False,
    }
    (payload_root / "provenance.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf-8")
    evidence_dir = payload_root / "workflow-artifacts"
    stage_evidence_zip(qemu_input_artifact, evidence_dir / f"qemu-input-{args.qemu_input_artifact_id}.zip")
    stage_evidence_zip(qemu_boot_artifact, evidence_dir / f"qemu-boot-{args.qemu_boot_artifact_id}.zip")
    stage_evidence_zip(simulator_artifact, evidence_dir / f"sdl2-simulator-{args.simulator_artifact_id}.zip")
    write_checksums(payload_root)

    profiles_dir = checkpoint / "profiles"
    profiles_dir.mkdir(parents=True)
    memory_summary = final_manifest[final_manifest.rfind("Final PlatformIO memory summary:"):]
    profile = {
        "profile": "gh_release_nooir168_dev_x4",
        "device": "Original X4",
        "mcu": "ESP32-C3",
        "sourceCommit": args.source_commit,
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
            f"# Folio Nooir C3 development candidate — {args.checkpoint_date}",
            "",
            f"- Source: `{SOURCE_REPOSITORY}` / `{args.source_branch}` at `{args.source_commit}`.",
            f"- GitHub Actions run: `{args.workflow_run_id}`; firmware artifact `{args.firmware_artifact_id}`; host log artifact `{args.host_artifact_id}`.",
            f"- Outer bundle: `bundle.zip`, {bundle.stat().st_size} bytes, SHA-256 / LFS OID `{bundle_hash}`.",
            "- Profile manifests under `profiles/` contain exact BIN/ELF sizes and SHA-256 values.",
            "- `bundle.zip` contains the matching firmware pair, both original and corrected final-measurement manifests, sanitized firmware/toolchain/CTest logs, pinned source inputs and full `SHA256SUMS`.",
            "- The commit-specific copied BIN was checked byte-for-byte and is represented once.",
            f"- Evidence: clean host regression {args.host_test_count}/{args.host_test_count} and Original X4 C3 production compile passed.",
            "- QEMU inputs, QEMU boot report, and SDL2 simulator workflow artifact ZIPs are retained with their exact, separate run/artifact identities and hashes. SDL2 is host simulation, not C3 firmware emulation. No physical validation is claimed. `flashPerformed=false`; `isForFlashing=false`.",
            "- LFS recovery: PENDING fresh-clone retrieval and checksum validation.",
            "",
            "Recovery: clone the private archive, run `git lfs pull`, verify `bundle.sha256`, run `unzip -t bundle.zip`, then extract and run `sha256sum -c candidate/SHA256SUMS`.",
            "",
        ]),
        encoding="utf-8",
    )
    index_row = (
        f"| Folio Nooir C3 | {args.checkpoint_date} / `{args.source_commit}` | Original X4, ESP32-C3 | "
        f"[C3 candidate]({checkpoint_relative.as_posix()}/README.md) | LFS staged; fresh-checkout verification pending |"
    )
    upsert_index(archive_root / "ARTIFACT_INDEX.md", index_row)
    print(json.dumps({"checkpoint": checkpoint_relative.as_posix(), "bundleBytes": bundle.stat().st_size,
                      "bundleSha256": bundle_hash, "firmware": profile["firmware"],
                      "hostRegression": f"{args.host_test_count}/{args.host_test_count} passed"}, indent=2))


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
        firmware_manifest = archive.read("candidate/cloud-firmware-manifest.txt").decode("utf-8")
        firmware_images = manifest_images(firmware_manifest)
        for name, path in (("firmware.bin", "candidate/firmware.bin"), ("firmware.elf", "candidate/firmware.elf")):
            if archive.getinfo(path).file_size != firmware_images[name]["bytes"] or zip_sha256(archive, path) != firmware_images[name]["sha256"]:
                raise ValueError(f"Archived {name} does not match the corrected firmware manifest")
        firmware_log = archive.read("candidate/cloud-firmware.log").decode("utf-8")
        expected_memory = final_memory_summary(firmware_log)
        if not all(row in firmware_manifest.splitlines() for row in expected_memory):
            raise ValueError("Corrected firmware manifest does not match the final log memory measurements")
        provenance = json.loads(archive.read("candidate/provenance.json").decode("utf-8"))
        evidence = (
            ("qemuInputArtifact", "qemu-input"),
            ("qemuBootArtifact", "qemu-boot"),
            ("sdl2SimulatorArtifact", "sdl2-simulator"),
        )
        for key, prefix in evidence:
            record = provenance.get(key)
            if not isinstance(record, dict):
                raise ValueError(f"Provenance is missing {key}")
            artifact_id = record.get("artifactId")
            artifact_name = f"candidate/workflow-artifacts/{prefix}-{artifact_id}.zip"
            if artifact_name not in names:
                raise ValueError(f"Archived workflow artifact is missing: {artifact_name}")
            artifact_bytes = archive.read(artifact_name)
            if len(artifact_bytes) != record.get("bytes") or sha256_bytes(artifact_bytes) != record.get("githubZipSha256"):
                raise ValueError(f"Archived {key} bytes do not match their source artifact identity")
            with zipfile.ZipFile(io.BytesIO(artifact_bytes)) as nested:
                bad_nested = nested.testzip()
                if bad_nested:
                    raise ValueError(f"Archived {key} ZIP integrity failed at {bad_nested}")
                if key == "qemuInputArtifact":
                    nested_names = set(nested.namelist())
                    if not {"input-manifest.txt", "flash_image.bin"}.issubset(nested_names):
                        raise ValueError("Archived QEMU input evidence is missing its manifest or image")
                    input_manifest = nested.read("input-manifest.txt").decode("utf-8")
                    source_commit = provenance.get("sourceCommit")
                    expected = re.search(r"^([0-9a-f]{64})\s+flash_image\.bin\s*$", input_manifest, re.MULTILINE)
                    if f"source_commit={source_commit}" not in input_manifest or not expected or zip_sha256(nested, "flash_image.bin") != expected.group(1):
                        raise ValueError("Archived QEMU input provenance or image checksum is invalid")
                elif key == "qemuBootArtifact":
                    reports = [name for name in nested.namelist() if PurePosixPath(name).name == "qemu-report.txt"]
                    if len(reports) != 1:
                        raise ValueError("Archived QEMU boot evidence must contain one report")
                    report = nested.read(reports[0]).decode("utf-8").splitlines()
                    if "app_hardware_marker=reached" not in report or "qemu_exit_code=0" not in report:
                        raise ValueError("Archived QEMU boot report did not reach the expected marker")
                else:
                    for profile in ("simulator_x3", "simulator_x4"):
                        manifest_name = f"{profile}/screenshots.sha256"
                        if manifest_name not in nested.namelist():
                            raise ValueError(f"Archived simulator evidence is missing {manifest_name}")
                        for checksum_line in nested.read(manifest_name).decode("utf-8").splitlines():
                            checksum_match = re.fullmatch(r"([0-9a-f]{64})\s+(.+)", checksum_line)
                            if not checksum_match:
                                raise ValueError(f"Invalid archived simulator checksum in {manifest_name}")
                            digest, relative = checksum_match.groups()
                            member = (PurePosixPath(profile) / relative.removeprefix("./")).as_posix()
                            if member not in nested.namelist() or zip_sha256(nested, member) != digest:
                                raise ValueError(f"Archived simulator file checksum mismatch: {member}")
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
        f"| Folio Nooir C3 | {args.checkpoint_date} / `{args.source_commit}` | Original X4, ESP32-C3 | "
        f"[C3 candidate]({args.checkpoint_relative}/README.md) | Private LFS payload and fresh-checkout retrieval verified on {args.verified_date} |"
    )
    upsert_index(index_path, row)


def main() -> int:
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)
    stage_parser = subparsers.add_parser("stage")
    stage_parser.add_argument("--source-root", type=Path, required=True)
    stage_parser.add_argument("--tooling-root", type=Path, required=True)
    stage_parser.add_argument("--firmware-artifact", type=Path, required=True)
    stage_parser.add_argument("--host-artifact", type=Path, required=True)
    stage_parser.add_argument("--qemu-input-artifact", type=Path, required=True)
    stage_parser.add_argument("--qemu-input-artifact-id", type=int, required=True)
    stage_parser.add_argument("--qemu-input-artifact-bytes", type=int, required=True)
    stage_parser.add_argument("--qemu-input-artifact-sha256", required=True)
    stage_parser.add_argument("--qemu-boot-artifact", type=Path, required=True)
    stage_parser.add_argument("--qemu-boot-artifact-id", type=int, required=True)
    stage_parser.add_argument("--qemu-boot-artifact-bytes", type=int, required=True)
    stage_parser.add_argument("--qemu-boot-artifact-sha256", required=True)
    stage_parser.add_argument("--simulator-artifact", type=Path, required=True)
    stage_parser.add_argument("--simulator-run-id", type=int, required=True)
    stage_parser.add_argument("--simulator-source-commit", required=True)
    stage_parser.add_argument("--simulator-artifact-id", type=int, required=True)
    stage_parser.add_argument("--simulator-artifact-bytes", type=int, required=True)
    stage_parser.add_argument("--simulator-artifact-sha256", required=True)
    stage_parser.add_argument("--archive-root", type=Path, required=True)
    stage_parser.add_argument("--work-dir", type=Path, required=True)
    stage_parser.add_argument("--source-branch", required=True)
    stage_parser.add_argument("--source-commit", required=True)
    stage_parser.add_argument("--tooling-commit", required=True)
    stage_parser.add_argument("--workflow-run-id", type=int, required=True)
    stage_parser.add_argument("--firmware-artifact-id", type=int, required=True)
    stage_parser.add_argument("--firmware-artifact-bytes", type=int, required=True)
    stage_parser.add_argument("--firmware-artifact-sha256", required=True)
    stage_parser.add_argument("--host-artifact-id", type=int, required=True)
    stage_parser.add_argument("--host-artifact-bytes", type=int, required=True)
    stage_parser.add_argument("--host-artifact-sha256", required=True)
    stage_parser.add_argument("--host-test-count", type=int, required=True)
    stage_parser.add_argument("--checkpoint", required=True)
    stage_parser.add_argument("--checkpoint-date", required=True)
    verify_parser = subparsers.add_parser("verify")
    verify_parser.add_argument("--checkpoint", type=Path, required=True)
    mark_parser = subparsers.add_parser("mark-verified")
    mark_parser.add_argument("--checkpoint", type=Path, required=True)
    mark_parser.add_argument("--archive-root", type=Path, required=True)
    mark_parser.add_argument("--payload-commit", required=True)
    mark_parser.add_argument("--verified-date", required=True)
    mark_parser.add_argument("--source-commit", required=True)
    mark_parser.add_argument("--checkpoint-date", required=True)
    mark_parser.add_argument("--checkpoint-relative", required=True)
    args = parser.parse_args()
    try:
        {"stage": stage, "verify": verify, "mark-verified": mark_verified}[args.command](args)
        return 0
    except (OSError, ValueError, KeyError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        print(f"archive candidate {args.command} failed: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
