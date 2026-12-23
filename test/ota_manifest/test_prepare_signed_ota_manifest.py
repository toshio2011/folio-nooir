#!/usr/bin/env python3
import base64
import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from prepare_signed_ota_manifest import DOMAIN, prepare  # noqa: E402


class SignedOtaManifestTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.assets = self.root / "assets"
        self.assets.mkdir()
        self.key = self.root / "disposable-ota-test-key.pem"
        subprocess.run([
            "openssl", "genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-out", str(self.key),
        ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.image_bytes = {
            "firmware.bin": b"test-only-c3-image",
            "firmware-x4pro.bin": b"test-only-pro-image",
            "firmware-x4c.bin": b"test-only-classic-image",
            "firmware-picco.bin": b"test-only-picco-image",
        }
        for name, data in self.image_bytes.items():
            (self.assets / name).write_bytes(data)
        self.payload_path = self.root / "payload.json"
        self.output = self.root / "signed-envelope"

    def tearDown(self):
        self.temp.cleanup()

    def payload(self):
        devices = [
            ("x3", "xteink_x3", "firmware.bin", "x3-two-slot-v1"),
            ("original-x4", "xteink_x4", "firmware.bin", "x4-two-slot-v1"),
            ("x4-pro", "xteink_x4_pro", "firmware-x4pro.bin", "x4pro-two-slot-v1"),
            ("x4-classic", "xteink_x4_classic", "firmware-x4c.bin", "x4classic-two-slot-v1"),
            ("picco", "picco", "firmware-picco.bin", "picco-two-slot-v1"),
        ]
        entries = []
        for device, board, name, layout in devices:
            data = self.image_bytes[name]
            entries.append({
                "deviceId": device,
                "boardId": board,
                "file": name,
                "size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
                "minBootloader": "boot-1.0.0",
                "partitionLayoutId": hashlib.sha256(layout.encode("ascii")).hexdigest(),
                "minimumAppPartitionBytes": 6_553_600 if device != "picco" else 15_138_816,
            })
        return {
            "schemaVersion": 1,
            "product": "folio-nooir",
            "version": "1.6.8-dev",
            "channel": "rc",
            "sequence": 7,
            "assets": entries,
        }

    def write_payload(self, value):
        self.payload_path.write_text(json.dumps(value, sort_keys=True, separators=(",", ":")) + "\n", encoding="ascii")

    def test_signs_canonical_five_device_payload_with_temporary_p256_key(self):
        self.write_payload(self.payload())
        prepare(self.payload_path, self.assets, self.key, self.output)
        envelope = json.loads((self.output / "manifest-envelope.json").read_text(encoding="ascii"))
        self.assertEqual(envelope["schema"], "nooir.firmware-manifest-signature.v1")
        self.assertEqual(envelope["purpose"], "firmware-update")
        self.assertEqual(envelope["algorithm"], "ecdsa-p256-sha256-der")
        payload = base64.b64decode(envelope["payload"], validate=True)
        key_id = hashlib.sha256((self.output / "public-key.der").read_bytes()).hexdigest()
        self.assertEqual(envelope["keyId"], key_id)
        self.assertEqual((self.output / "key-id.txt").read_text(encoding="ascii"), key_id + "\n")
        message = DOMAIN + b"\x01" + (7).to_bytes(8, "big") + key_id.encode("ascii") + payload
        message_path = self.root / "verify-message.bin"
        message_path.write_bytes(message)
        signature = base64.b64decode(envelope["signature"], validate=True)
        self.assertLessEqual(len(signature), 80)
        signature_path = self.root / "verify-signature.der"
        signature_path.write_bytes(signature)
        public_pem = self.root / "verify-public.pem"
        subprocess.run([
            "openssl", "pkey", "-pubin", "-inform", "DER", "-in", str(self.output / "public-key.der"),
            "-out", str(public_pem),
        ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run([
            "openssl", "dgst", "-sha256", "-verify", str(public_pem), "-signature", str(signature_path),
            str(message_path),
        ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.assertEqual({p.name for p in self.output.iterdir()}, {
            "manifest-envelope.json", "public-key.der", "key-id.txt", "SHA256SUMS.txt",
        })

    def test_rejects_noncanonical_manifest_and_does_not_create_output(self):
        raw = json.dumps(self.payload(), sort_keys=True, indent=2) + "\n"
        self.payload_path.write_text(raw, encoding="ascii")
        with self.assertRaisesRegex(ValueError, "canonical"):
            prepare(self.payload_path, self.assets, self.key, self.output)
        self.assertFalse(self.output.exists())

    def test_rejects_changed_image_digest_before_signing(self):
        payload = self.payload()
        payload["assets"][2]["sha256"] = "0" * 64
        self.write_payload(payload)
        with self.assertRaisesRegex(ValueError, "firmware bytes"):
            prepare(self.payload_path, self.assets, self.key, self.output)
        self.assertFalse(self.output.exists())

    def test_rejects_different_c3_images_for_x3_and_original_x4(self):
        payload = self.payload()
        payload["assets"][1]["sha256"] = "0" * 64
        self.write_payload(payload)
        with self.assertRaisesRegex(ValueError, "firmware bytes"):
            prepare(self.payload_path, self.assets, self.key, self.output)
        self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
