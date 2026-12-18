import base64
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "prepare_signed_plugin_inventory.py"
sys.path.insert(0, str(SCRIPT.parent))
from prepare_signed_plugin_inventory import validate_inventory  # noqa: E402

CATALOG = {
    "schema": "nooir.plugin.inventory.v1",
    "channel": "stable",
    "plugins": [{
        "id": "sample",
        "version": "1.0.0",
        "source": "nooir",
        "devices": ["x3"],
        "firmware": ["1.6.8"],
        "files": [{
            "name": "plugin.js",
            "path": "plugins/sample/1.0.0/plugin.js",
            "bytes": 4,
            "sha256": hashlib.sha256(b"code").hexdigest(),
        }],
    }],
}


class SignedPluginInventoryTest(unittest.TestCase):
    def test_rejects_traversal_and_duplicate_members(self):
        bad = json.loads(json.dumps(CATALOG))
        bad["plugins"][0]["files"][0]["path"] = "plugins/../outside"
        with self.assertRaises(ValueError):
            validate_inventory(json.dumps(bad).encode())
        with self.assertRaises(ValueError):
            validate_inventory(b'{"schema":"nooir.plugin.inventory.v1","schema":"x","channel":"stable","plugins":[]}')

    def test_rejects_fat_aliases_url_escapes_and_oversized_bundles(self):
        for name, path, size in (
            ("PLUGIN.JS", "other.js", 4),
            ("other.js", "assets/%2e%2e/other.js", 4),
            ("other.js", "assets/other.js", 4 * 1024 * 1024),
        ):
            with self.subTest(name=name, path=path, size=size):
                bad = json.loads(json.dumps(CATALOG))
                files = bad["plugins"][0]["files"]
                files.append(dict(files[0], name=name, path=path, bytes=size))
                with self.assertRaises(ValueError):
                    validate_inventory(json.dumps(bad).encode())

    def test_generates_verifiable_candidate_and_rejects_tampering(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            key = root / "dev-key.pem"
            catalog = root / "inventory.json"
            out = root / "bundle"
            subprocess.run(["openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", str(key)],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            raw = json.dumps(CATALOG, separators=(",", ":")).encode()
            catalog.write_bytes(raw)
            assets = root / "assets"
            asset = assets / "plugins/sample/1.0.0/plugin.js"
            asset.parent.mkdir(parents=True)
            asset.write_bytes(b"code")
            subprocess.run([sys.executable, str(SCRIPT), "--catalog", str(catalog), "--assets-root", str(assets), "--signing-key", str(key),
                            "--sequence", "5", "--output", str(out)], check=True, capture_output=True, text=True)
            envelope = json.loads((out / "inventory.envelope.json").read_text())
            signature = base64.b64decode(envelope["signatureDerBase64"], validate=True)
            self.assertEqual(hashlib.sha256(raw).hexdigest(), envelope["catalogSha256"])
            self.assertEqual(64, len(envelope["keyId"]))
            self.assertEqual("disabled-until-owner-approved", envelope["activation"])
            self.assertTrue((out / "public-key.spki.der").is_file())
            public = root / "public.pem"
            subprocess.run(["openssl", "pkey", "-in", str(key), "-pubout", "-out", str(public)],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            message = (b"FOLIO-NOOIR-RESOURCE-CATALOG\0" + b"\x01" + (5).to_bytes(8, "big") +
                       envelope["keyId"].encode() + raw)
            msg = root / "message"
            sig = root / "signature.der"
            msg.write_bytes(message)
            sig.write_bytes(signature)
            subprocess.run(["openssl", "dgst", "-sha256", "-verify", str(public), "-signature", str(sig), str(msg)],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            msg.write_bytes(message + b" ")
            invalid = subprocess.run(
                ["openssl", "dgst", "-sha256", "-verify", str(public), "-signature", str(sig), str(msg)],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            self.assertNotEqual(0, invalid.returncode)
            asset.write_bytes(b"evil")
            mismatch = subprocess.run([sys.executable, str(SCRIPT), "--catalog", str(catalog), "--assets-root", str(assets), "--signing-key", str(key), "--sequence", "6", "--output", str(root / "bad")], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            self.assertNotEqual(0, mismatch.returncode)


if __name__ == "__main__":
    unittest.main()
