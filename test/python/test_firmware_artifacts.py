"""Host regression tests for experimental artifact isolation and upload guards."""

import hashlib
import importlib.util
import json
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


exporter = load_module("nooir_experimental_exporter", ROOT / "scripts" / "export_experimental_firmware.py")
upload_guard = load_module("nooir_upload_guard", ROOT / "scripts" / "guard_nooir_upload.py")
firmware_output = load_module("nooir_firmware_output", ROOT / "scripts" / "firmware_output.py")


class FirmwareArtifactTests(unittest.TestCase):
    def test_firmware_output_preserves_legacy_path_and_exact_override(self):
        self.assertEqual(
            firmware_output.firmware_destination(ROOT, "default"),
            ROOT / "artifacts" / "firmware.bin",
        )
        self.assertEqual(
            firmware_output.firmware_destination(ROOT, "default", exact_output="~/firmware.bin"),
            Path("~/firmware.bin").expanduser(),
        )

    def test_firmware_output_dir_isolated_by_profile_and_rejects_path_traversal(self):
        output_dir = "/tmp/nooir-artifacts"
        self.assertEqual(
            firmware_output.firmware_destination(ROOT, "default", output_dir=output_dir),
            Path(output_dir) / "default" / "firmware.bin",
        )
        self.assertEqual(
            firmware_output.firmware_destination(ROOT, "sticky", output_dir=output_dir),
            Path(output_dir) / "sticky" / "firmware.bin",
        )
        for profile in ("../default", "..", ""):
            with self.subTest(profile=profile), self.assertRaisesRegex(ValueError, "Unsafe PlatformIO"):
                firmware_output.firmware_destination(ROOT, profile, output_dir=output_dir)

    def test_copy_hook_isolates_c3_s3_and_picco_profiles_and_refuses_overwrite(self):
        profiles = {
            "C3": "default",
            "Pro": "nooir167_x4pro",
            "Classic": "nooir167_x4classic",
            "Picco": "nooir167_picco_exp",
        }
        with tempfile.TemporaryDirectory() as temporary:
            build_root = Path(temporary)
            output_root = build_root / "profile-artifacts"

            class SConsEnv:
                def __init__(self, profile):
                    self.profile = profile
                    self.copy_hook = None

                def subst(self, value):
                    if value == "$PROJECT_DIR":
                        return str(ROOT)
                    if value == "$PIOENV":
                        return self.profile
                    if value == "$BUILD_DIR/firmware.bin":
                        return str(build_root / ".pio" / "build" / self.profile / "firmware.bin")
                    raise AssertionError(f"Unexpected SCons substitution: {value}")

                def AddPostAction(self, _target, callback):
                    self.copy_hook = callback

            destinations = set()
            with patch.dict("os.environ", {"NOOIR_FIRMWARE_OUTPUT_DIR": str(output_root)}, clear=False):
                with patch.dict("os.environ", {"NOOIR_FIRMWARE_OUTPUT": ""}):
                    for device, profile in profiles.items():
                        with self.subTest(device=device):
                            env = SConsEnv(profile)
                            runpy.run_path(
                                str(ROOT / "scripts" / "copy_firmware.py"),
                                init_globals={"Import": lambda _name: None, "env": env},
                            )
                            self.assertIsNotNone(env.copy_hook)
                            source = Path(env.subst("$BUILD_DIR/firmware.bin"))
                            source.parent.mkdir(parents=True, exist_ok=True)
                            source.write_bytes(f"{device} firmware".encode())

                            env.copy_hook([], [], env)

                            destination = output_root / profile / "firmware.bin"
                            self.assertEqual(destination.read_bytes(), source.read_bytes())
                            self.assertNotIn(destination, destinations)
                            destinations.add(destination)
                            # PlatformIO may invoke this profile's post-action
                            # twice. A byte-identical retry is a no-op, not an
                            # overwrite.
                            env.copy_hook([], [], env)
                            self.assertEqual(destination.read_bytes(), source.read_bytes())
                            source.write_bytes(f"changed {device} firmware".encode())
                            with self.assertRaisesRegex(RuntimeError, "Refusing to overwrite"):
                                env.copy_hook([], [], env)
                            self.assertEqual(destination.read_bytes(), f"{device} firmware".encode())

            self.assertEqual(len(destinations), len(profiles))

    def test_copy_hook_keeps_exact_override_overwrite_guard_strict(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            profile = "nooir167_picco_exp"
            source = root / ".pio" / "build" / profile / "firmware.bin"
            destination = root / "exact.bin"
            source.parent.mkdir(parents=True)
            source.write_bytes(b"same Picco image")
            destination.write_bytes(source.read_bytes())

            class SConsEnv:
                def __init__(self):
                    self.copy_hook = None

                def subst(self, value):
                    if value == "$PROJECT_DIR":
                        return str(ROOT)
                    if value == "$PIOENV":
                        return profile
                    if value == "$BUILD_DIR/firmware.bin":
                        return str(source)
                    raise AssertionError(f"Unexpected SCons substitution: {value}")

                def AddPostAction(self, _target, callback):
                    self.copy_hook = callback

            env = SConsEnv()
            with patch.dict(
                "os.environ",
                {"NOOIR_FIRMWARE_OUTPUT": str(destination), "NOOIR_FIRMWARE_OUTPUT_DIR": str(root / "profiles")},
            ):
                runpy.run_path(
                    str(ROOT / "scripts" / "copy_firmware.py"),
                    init_globals={"Import": lambda _name: None, "env": env},
                )
                with self.assertRaisesRegex(RuntimeError, "Refusing to overwrite"):
                    env.copy_hook([], [], env)

            self.assertEqual(destination.read_bytes(), b"same Picco image")

    def test_both_targets_use_original_unchanged_app_slot_bound(self):
        before = (ROOT / "partitions.csv").read_bytes()
        for device in ("X4PRO", "X4CLASSIC"):
            metadata = exporter.partition_metadata(ROOT, device)
            self.assertEqual(metadata["build_partition_table"], "partitions.csv")
            self.assertEqual(metadata["build_app_slot_size_bytes"], 0x640000)
            self.assertEqual(metadata["partition_table_sha256"], hashlib.sha256(before).hexdigest())
        self.assertEqual((ROOT / "partitions.csv").read_bytes(), before)

    def test_picco_export_requires_exact_identity_and_stock_slot(self):
        metadata = exporter.partition_metadata(ROOT, "PICCO")
        self.assertEqual(metadata["build_app_slot_offset_bytes"], 0xE0000)
        self.assertEqual(metadata["build_app_slot_size_bytes"], 0xE70000)
        metadata.update(device="PICCO", experimental=True, flash_performed=False)
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "firmware.bin"
            destination = root / "export.bin"
            for identity in (b"X4PRO", b"PICCO_OTHER"):
                with self.subTest(identity=identity):
                    source.write_bytes(b"image NOOIR_FIRMWARE_TARGET=" + identity + b"\0")
                    with self.assertRaisesRegex(ValueError, "target marker"):
                        exporter.export_experimental_firmware(source, destination, metadata)
            self.assertFalse(destination.exists())
            source.write_bytes(b"image NOOIR_FIRMWARE_TARGET=PICCO\0")
            with self.assertRaisesRegex(ValueError, "standalone ESP32-S3"):
                exporter.export_experimental_firmware(source, destination, metadata)
            app_header = bytearray(36)
            app_header[0] = 0xE9
            app_header[12:14] = b"\x09\x00"
            app_header[32:36] = b"\x32\x54\xcd\xab"
            source.write_bytes(app_header + b"NOOIR_FIRMWARE_TARGET=PICCO\0")
            output, _ = exporter.export_experimental_firmware(source, destination, metadata)
            self.assertEqual(output.read_bytes(), source.read_bytes())

    def test_export_is_target_marked_app_only_and_never_overwrites(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "firmware.bin"
            source.write_bytes(b"image NOOIR_FIRMWARE_TARGET=X4PRO\0 payload")
            requested = root / "output" / "folio-nooir-x4pro.bin"
            requested.parent.mkdir()
            requested.write_bytes(b"previous artifact")
            metadata = {
                "device": "X4PRO",
                "experimental": True,
                "flash_performed": False,
                "build_partition_table": "partitions.csv",
                "build_app_slot_size_bytes": 1024,
            }

            output, digest = exporter.export_experimental_firmware(source, requested, metadata)

            self.assertEqual(requested.read_bytes(), b"previous artifact")
            self.assertEqual(output.name, "folio-nooir-x4pro-2.bin")
            self.assertEqual(output.read_bytes(), source.read_bytes())
            self.assertEqual(digest, hashlib.sha256(source.read_bytes()).hexdigest())
            manifest = json.loads(output.with_suffix(".bin.manifest.json").read_text())
            self.assertEqual(manifest["sha256"], digest)
            self.assertEqual(manifest["image_role"], "ESP32-S3 application image only")
            self.assertEqual(manifest["release_version"], "1.6.7")
            self.assertEqual(manifest["physical_validation"], "pending")
            self.assertTrue(manifest["experimental"])
            self.assertFalse(manifest["flash_performed"])
            self.assertFalse(manifest["is_for_flashing"])

    def test_wrong_target_or_unsafe_artifact_metadata_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / "firmware.bin"
            source.write_bytes(b"image NOOIR_FIRMWARE_TARGET=X4PRO\0")
            destination = root / "out.bin"
            valid = {"device": "X4PRO", "experimental": True, "flash_performed": False,
                     "build_app_slot_size_bytes": 1024}
            with self.assertRaisesRegex(ValueError, "target marker"):
                exporter.export_experimental_firmware(source, destination, {**valid, "device": "X4CLASSIC"})
            with self.assertRaisesRegex(ValueError, "flash_performed=false"):
                exporter.export_experimental_firmware(source, destination, {**valid, "flash_performed": True})
            with self.assertRaisesRegex(ValueError, "app-slot size"):
                exporter.export_experimental_firmware(source, destination, {**valid, "build_app_slot_size_bytes": 4})
            with self.assertRaisesRegex(ValueError, "bounded app-slot"):
                exporter.export_experimental_firmware(source, destination, {key: value for key, value in valid.items()
                                                                           if key != "build_app_slot_size_bytes"})
            self.assertFalse(destination.exists())

    def test_upload_guard_blocks_hardware_writes_for_experimental_targets(self):
        for device in ("X4PRO", "X4CLASSIC", "PICCO"):
            for target in ("upload", "uploadfs", "uploadbootloader", "uploadota", "erase", "erase_flash"):
                with self.subTest(device=device, target=target):
                    with self.assertRaises(RuntimeError):
                        upload_guard.validate_targets(device, [target])

    def test_upload_guard_allows_builds_and_preserves_c3_behavior(self):
        upload_guard.validate_targets("X4PRO", ["build"])
        upload_guard.validate_targets("X4CLASSIC", ["build"])
        upload_guard.validate_targets("X3X4", ["upload"])


if __name__ == "__main__":
    unittest.main()
