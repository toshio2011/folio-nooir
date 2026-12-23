#!/usr/bin/env python3
"""Prepare, but never publish, an owner-signed firmware manifest envelope.

Run only on the owner-controlled offline signing machine after approval of the
OTA manifest contract. The utility consumes an existing P-256 private key; it
does not generate, copy, or export that key.
"""

import argparse
import base64
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path


DOMAIN = b"FOLIO-NOOIR-FIRMWARE-MANIFEST\0"
DEVICE_FILES = {
    "x3": ("firmware.bin", {"xteink_x3", "xteink_x3_uc8279"}),
    "original-x4": ("firmware.bin", {"xteink_x4"}),
    "x4-pro": ("firmware-x4pro.bin", {"xteink_x4_pro"}),
    "x4-classic": ("firmware-x4c.bin", {"xteink_x4_classic"}),
    "picco": ("firmware-picco.bin", {"picco"}),
}
TOP_KEYS = {"schemaVersion", "product", "version", "channel", "sequence", "assets"}
ASSET_KEYS = {
    "deviceId", "boardId", "file", "size", "sha256", "minBootloader",
    "partitionLayoutId", "minimumAppPartitionBytes",
}
HEX_256 = re.compile(r"[0-9a-f]{64}\Z")
SEMVER = re.compile(
    r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)"
    r"(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?\Z"
)
TOKEN = re.compile(r"[A-Za-z0-9._+-]{1,64}\Z")


def unique_object(pairs):
    value = {}
    for key, item in pairs:
        if key in value:
            raise ValueError(f"duplicate JSON member: {key}")
        value[key] = item
    return value


def run(args):
    result = subprocess.run(args, check=False, capture_output=True)
    if result.returncode:
        raise RuntimeError(result.stderr.decode("utf-8", "replace").strip() or "OpenSSL operation failed")
    return result.stdout


def canonical_payload(path: Path) -> tuple[bytes, dict]:
    raw = path.read_bytes()
    if not raw or len(raw) > 64 * 1024:
        raise ValueError("manifest payload must be 1..65536 bytes")
    payload = json.loads(raw.decode("ascii"), object_pairs_hook=unique_object)
    canonical = (json.dumps(payload, sort_keys=True, separators=(",", ":"), ensure_ascii=True) + "\n").encode("ascii")
    if raw != canonical:
        raise ValueError("manifest payload must be canonical sorted-key JSON with one LF ending")
    if (not isinstance(payload, dict) or set(payload) != TOP_KEYS or type(payload["schemaVersion"]) is not int or
            payload["schemaVersion"] != 1 or payload["product"] != "folio-nooir"):
        raise ValueError("manifest must use the exact supported schema and product")
    if payload["channel"] not in ("stable", "rc") or not isinstance(payload["version"], str) or not SEMVER.fullmatch(payload["version"]):
        raise ValueError("invalid release channel or semantic version")
    sequence = payload["sequence"]
    if type(sequence) is not int or not 1 <= sequence < 2**64:
        raise ValueError("sequence must be a positive uint64")
    entries = payload["assets"]
    if not isinstance(entries, list) or len(entries) != len(DEVICE_FILES):
        raise ValueError("manifest must have exactly one entry for each supported device")
    return raw, payload


def validate_assets(payload: dict, asset_root: Path) -> None:
    seen = set()
    c3_identity = None
    for item in payload["assets"]:
        if not isinstance(item, dict) or set(item) != ASSET_KEYS:
            raise ValueError("each device entry must have the exact approved member set")
        device = item["deviceId"]
        if not isinstance(device, str) or device not in DEVICE_FILES or device in seen:
            raise ValueError("unknown or duplicate device ID")
        seen.add(device)
        expected_file, boards = DEVICE_FILES[device]
        if (item["file"] != expected_file or not isinstance(item["boardId"], str) or
                item["boardId"] not in boards):
            raise ValueError(f"board or filename does not match device {device}")
        if not isinstance(item["minBootloader"], str) or not TOKEN.fullmatch(item["minBootloader"]):
            raise ValueError("invalid minimum bootloader identity")
        if not isinstance(item["partitionLayoutId"], str) or not HEX_256.fullmatch(item["partitionLayoutId"]):
            raise ValueError("partitionLayoutId must be the lowercase SHA-256 of the approved partition-table definition")
        size = item["size"]
        minimum = item["minimumAppPartitionBytes"]
        if type(size) is not int or not 1 <= size <= 16 * 1024 * 1024:
            raise ValueError("firmware size is outside supported bounds")
        if type(minimum) is not int or not size <= minimum <= 16 * 1024 * 1024:
            raise ValueError("minimum app partition size must contain the signed firmware image")
        digest = item["sha256"]
        if not isinstance(digest, str) or not HEX_256.fullmatch(digest):
            raise ValueError("invalid lowercase firmware SHA-256")
        image = asset_root / expected_file
        actual = hashlib.sha256(image.read_bytes()).hexdigest()
        if actual != digest or image.stat().st_size != size:
            raise ValueError(f"firmware bytes do not match manifest: {expected_file}")
        if device in ("x3", "original-x4"):
            identity = (item["size"], digest)
            if c3_identity is not None and c3_identity != identity:
                raise ValueError("X3 and Original X4 must bind byte-identical C3 firmware")
            c3_identity = identity
    if seen != set(DEVICE_FILES):
        raise ValueError("manifest is missing a supported device")


def prepare(payload_file: Path, assets: Path, signing_key: Path, output: Path) -> None:
    raw, payload = canonical_payload(payload_file)
    validate_assets(payload, assets)
    if output.exists():
        raise ValueError("output directory already exists")
    spki = run(["openssl", "pkey", "-in", str(signing_key), "-pubout", "-outform", "DER"])
    details = run(["openssl", "pkey", "-in", str(signing_key), "-pubout", "-text_pub", "-noout"])
    if len(spki) > 160 or (b"prime256v1" not in details and b"P-256" not in details):
        raise ValueError("OTA signing key must be P-256 with bounded SPKI DER")
    key_id = hashlib.sha256(spki).hexdigest()
    sequence = payload["sequence"]
    message = DOMAIN + b"\x01" + sequence.to_bytes(8, "big") + key_id.encode("ascii") + raw
    with tempfile.TemporaryDirectory() as temp:
        temp_dir = Path(temp)
        message_file = temp_dir / "manifest-message.bin"
        signature_file = temp_dir / "manifest-signature.der"
        public_pem = temp_dir / "ota-public.pem"
        message_file.write_bytes(message)
        run(["openssl", "pkey", "-in", str(signing_key), "-pubout", "-out", str(public_pem)])
        run(["openssl", "dgst", "-sha256", "-sign", str(signing_key), "-out", str(signature_file), str(message_file)])
        run(["openssl", "dgst", "-sha256", "-verify", str(public_pem), "-signature", str(signature_file), str(message_file)])
        signature = signature_file.read_bytes()
    if not 1 <= len(signature) <= 80:
        raise ValueError("ECDSA signature exceeds firmware DER bounds")
    envelope = {
        "algorithm": "ecdsa-p256-sha256-der",
        "keyId": key_id,
        "payload": base64.b64encode(raw).decode("ascii"),
        "purpose": "firmware-update",
        "schema": "nooir.firmware-manifest-signature.v1",
        "signature": base64.b64encode(signature).decode("ascii"),
    }
    output.mkdir(parents=True)
    files = {
        "manifest-envelope.json": (json.dumps(envelope, sort_keys=True, separators=(",", ":")) + "\n").encode("ascii"),
        "public-key.der": spki,
        "key-id.txt": (key_id + "\n").encode("ascii"),
    }
    for name, content in files.items():
        (output / name).write_bytes(content)
    sums = "".join(hashlib.sha256(content).hexdigest() + "  " + name + "\n" for name, content in sorted(files.items()))
    (output / "SHA256SUMS.txt").write_text(sums, encoding="ascii")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--payload", type=Path, required=True, help="owner-reviewed canonical manifest payload")
    parser.add_argument("--assets", type=Path, required=True, help="directory containing the five reviewed firmware images")
    parser.add_argument("--signing-key", type=Path, required=True, help="offline OTA-only P-256 PEM key")
    parser.add_argument("--output", type=Path, required=True, help="new output directory for the detached envelope")
    args = parser.parse_args()
    prepare(args.payload, args.assets, args.signing_key, args.output)


if __name__ == "__main__":
    main()
