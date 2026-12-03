#!/usr/bin/env python3
"""Regression checks for exact-source C3 evidence archive validation."""

from __future__ import annotations

import hashlib
import importlib.util
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/cloud/archive_folio_c3_candidate.py"
SPEC = importlib.util.spec_from_file_location("archive_folio_c3_candidate", SCRIPT)
assert SPEC and SPEC.loader
ARCHIVER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ARCHIVER)

SOURCE_COMMIT = "17bc01b2855987d81bf96f304e2faef5424afd50"


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


class ArchiveEvidenceTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory(prefix="nooir-archive-test-")
        self.root = Path(self.temp.name)

    def tearDown(self) -> None:
        self.temp.cleanup()

    def write_zip(self, name: str, members: dict[str, bytes]) -> Path:
        path = self.root / name
        with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            for member, content in members.items():
                archive.writestr(member, content)
        return path

    def test_qemu_input_requires_exact_source_and_merged_image_hash(self) -> None:
        image = b"synthetic-qemu-flash-image"
        manifest = (
            f"source_commit={SOURCE_COMMIT}\n"
            "target=ESP32-C3 Original X4 build profile\n"
            "flash_size=16MB\n"
            "flash_image_bytes=16777216\n"
            f"{digest(image)}  flash_image.bin\n"
        ).encode()
        path = self.write_zip("qemu-input.zip", {"input-manifest.txt": manifest, "flash_image.bin": image})
        ARCHIVER.validate_qemu_inputs(path, SOURCE_COMMIT)
        with self.assertRaises(ValueError):
            ARCHIVER.validate_qemu_inputs(path, "0" * 40)

        bad = self.write_zip("qemu-input-bad.zip", {"input-manifest.txt": manifest, "flash_image.bin": b"changed"})
        with self.assertRaises(ValueError):
            ARCHIVER.validate_qemu_inputs(bad, SOURCE_COMMIT)

    def test_qemu_boot_requires_success_and_hardware_marker(self) -> None:
        report = (
            "emulator=Espressif QEMU for ESP32-C3\n"
            "target=Original X4 application firmware / ESP32-C3\n"
            "app_hardware_marker=reached\n"
            "stopped_by=marker\n"
            "qemu_exit_code=0\n"
        ).encode()
        good = self.write_zip("qemu-boot.zip", {"qemu-report.txt": report})
        ARCHIVER.validate_qemu_boot(good)
        failed_report = report.replace(b"qemu_exit_code=0", b"qemu_exit_code=1")
        bad = self.write_zip("qemu-boot-bad.zip", {"qemu-report.txt": failed_report})
        with self.assertRaises(ValueError):
            ARCHIVER.validate_qemu_boot(bad)

    def test_simulator_requires_both_profiles_and_each_screenshot_hash(self) -> None:
        members: dict[str, bytes] = {}
        for profile in ("simulator_x3", "simulator_x4"):
            screenshot = f"{profile}-home.png"
            screenshot_data = b"synthetic-png-content-" + profile.encode()
            members[f"{profile}/{screenshot}"] = screenshot_data
            members[f"{profile}/screenshots.sha256"] = f"{digest(screenshot_data)}  ./{screenshot}\n".encode()
            members[f"{profile}/report.txt"] = (
                f"profile={profile}\n"
                "simulation=native SDL2 host HAL; not ESP32-C3 firmware emulation\n"
                "fixture_formats=EPUB,TXT,CBZ,XTC,XTCH\n"
                "screenshots=1\n"
                "assertions=2\n"
            ).encode()
        good = self.write_zip("simulator.zip", members)
        ARCHIVER.validate_simulator_artifact(good)

        members["simulator_x4/simulator_x4-home.png"] = b"tampered"
        bad = self.write_zip("simulator-bad.zip", members)
        with self.assertRaises(ValueError):
            ARCHIVER.validate_simulator_artifact(bad)

    def test_outer_artifact_identity_checks_bytes_digest_and_zip(self) -> None:
        path = self.write_zip("artifact.zip", {"report.txt": b"ok"})
        ARCHIVER.validate_artifact_zip(path, path.stat().st_size, ARCHIVER.sha256_file(path), "test")
        with self.assertRaises(ValueError):
            ARCHIVER.validate_artifact_zip(path, path.stat().st_size + 1, ARCHIVER.sha256_file(path), "test")
        with self.assertRaises(ValueError):
            ARCHIVER.validate_artifact_zip(path, path.stat().st_size, "0" * 64, "test")


if __name__ == "__main__":
    unittest.main()
