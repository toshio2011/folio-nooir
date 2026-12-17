#!/usr/bin/env python3
"""Prepare an immutable, detached-signed Nooir plugin inventory bundle.

This tool only creates a candidate bundle. It cannot publish a GitHub Release,
enroll a firmware trust anchor, or enable installation.
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

DOMAIN = b"FOLIO-NOOIR-RESOURCE-CATALOG\0"
MAX_BYTES = 64 * 1024
MAX_PLUGINS = 128
MAX_FILES = 64


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON member: {key}")
        result[key] = value
    return result


def validate_inventory(raw: bytes, assets_root: Path | None = None) -> None:
    if not raw or len(raw) > MAX_BYTES:
        raise ValueError("inventory must be 1..65536 bytes")
    if b"\\" in raw:
        raise ValueError("inventory uses unescaped ASCII tokens")
    document = json.loads(raw.decode("ascii"), object_pairs_hook=unique_object)
    if not isinstance(document, dict) or set(document) != {"schema", "channel", "plugins"}:
        raise ValueError("inventory requires exactly schema, channel, plugins")
    if document["schema"] != "nooir.plugin.inventory.v1":
        raise ValueError("unsupported plugin inventory schema")
    if document["channel"] not in ("stable", "rc"):
        raise ValueError("channel must be stable or rc")
    plugins = document["plugins"]
    if not isinstance(plugins, list) or len(plugins) > MAX_PLUGINS:
        raise ValueError("plugins must be a bounded array")
    ids = set()
    for plugin in plugins:
        if not isinstance(plugin, dict) or set(plugin) != {
            "id", "version", "source", "devices", "firmware", "files"
        }:
            raise ValueError("each plugin requires the exact v1 member set")
        ident = plugin["id"]
        if not isinstance(ident, str) or not re.fullmatch(r"[a-z0-9][a-z0-9._-]{0,23}", ident):
            raise ValueError("invalid plugin id")
        if ident in ids:
            raise ValueError("duplicate plugin id")
        ids.add(ident)
        if not isinstance(plugin["version"], str) or not re.fullmatch(r"[0-9A-Za-z.+_-]{1,31}", plugin["version"]):
            raise ValueError(f"invalid version for {ident}")
        if plugin["source"] not in ("nooir", "crosspoint"):
            raise ValueError(f"invalid source for {ident}")
        for field in ("devices", "firmware"):
            values = plugin[field]
            if (not isinstance(values, list) or not values or
                    any(not isinstance(v, str) or not re.fullmatch(r"[a-zA-Z0-9._+-]{1,31}", v) for v in values) or
                    len(values) != len(set(values))):
                raise ValueError(f"invalid {field} compatibility for {ident}")
        files = plugin["files"]
        if not isinstance(files, list) or not 1 <= len(files) <= MAX_FILES:
            raise ValueError(f"invalid files for {ident}")
        names = set()
        total_bytes = 0
        for item in files:
            if not isinstance(item, dict) or set(item) != {"name", "path", "bytes", "sha256"}:
                raise ValueError(f"invalid file record for {ident}")
            name, path, size, digest = item["name"], item["path"], item["bytes"], item["sha256"]
            if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9._-]{1,127}", name) or name.startswith(".") or name.endswith(".") or name.lower() in names:
                raise ValueError(f"unsafe or duplicate file name for {ident}")
            names.add(name.lower())
            if (not isinstance(path, str) or len(path) >= 192 or not re.fullmatch(r"[A-Za-z0-9._~/\-]+", path) or
                    any(part in ("", ".", "..") for part in path.split("/"))):
                raise ValueError(f"unsafe immutable repository path for {ident}")
            if type(size) is not int or not 0 < size <= 4 * 1024 * 1024:
                raise ValueError(f"invalid file size for {ident}")
            total_bytes += size
            if total_bytes > 4 * 1024 * 1024:
                raise ValueError(f"package exceeds the firmware byte limit for {ident}")
            if not isinstance(digest, str) or not re.fullmatch(r"[0-9a-f]{64}", digest):
                raise ValueError(f"invalid SHA-256 for {ident}")
            if assets_root is not None:
                root = assets_root.resolve(strict=True)
                asset = (root / path).resolve(strict=True)
                if not asset.is_file() or not asset.is_relative_to(root):
                    raise ValueError(f"inventory path is not a repository asset for {ident}")
                content = asset.read_bytes()
                if len(content) != size or hashlib.sha256(content).hexdigest() != digest:
                    raise ValueError(f"asset bytes/hash do not match inventory for {ident}")


def run(args: list[str], *, input_bytes: bytes | None = None) -> bytes:
    result = subprocess.run(args, input=input_bytes, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    if result.returncode:
        raise RuntimeError(result.stderr.decode("utf-8", "replace").strip() or "OpenSSL operation failed")
    return result.stdout


def prepare(catalog: Path, assets_root: Path, key: Path, sequence: int, output: Path) -> str:
    raw = catalog.read_bytes()
    validate_inventory(raw, assets_root)
    if not 1 <= sequence <= (1 << 64) - 1:
        raise ValueError("sequence must be an unsigned nonzero 64-bit integer")
    output = output.resolve()
    if output.exists():
        raise ValueError("output path must not already exist")
    key = key.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".nooir-plugin-sign-", dir=output.parent) as temporary:
        temp = Path(temporary)
        public_pem = temp / "public.pem"
        message = temp / "signed-message.bin"
        signature = temp / "inventory.sig"
        spki = run(["openssl", "pkey", "-in", str(key), "-pubout", "-outform", "DER"])
        # Reject non-P-256 keys before signing.
        details = run(["openssl", "pkey", "-in", str(key), "-pubout", "-text_pub", "-noout"]).decode()
        if "prime256v1" not in details and "P-256" not in details and "secp256r1" not in details:
            raise ValueError("signing key must be ECDSA P-256")
        key_id = hashlib.sha256(spki).hexdigest()
        message.write_bytes(DOMAIN + b"\x01" + sequence.to_bytes(8, "big") + key_id.encode("ascii") + raw)
        run(["openssl", "pkey", "-in", str(key), "-pubout", "-out", str(public_pem)])
        run(["openssl", "dgst", "-sha256", "-sign", str(key), "-out", str(signature), str(message)])
        signed = signature.read_bytes()
        run(["openssl", "dgst", "-sha256", "-verify", str(public_pem), "-signature", str(signature), str(message)])
        if not signed or len(signed) > 80:
            raise ValueError("signature is not valid bounded DER ECDSA")
        envelope = {
            "schema": "nooir.plugin.inventory.signature.v1",
            "sequence": str(sequence),
            "keyId": key_id,
            "catalogSha256": hashlib.sha256(raw).hexdigest(),
            "signatureDerBase64": base64.b64encode(signed).decode("ascii"),
            "activation": "disabled-until-owner-approved",
        }
        stage = temp / "bundle"
        stage.mkdir()
        (stage / "inventory.json").write_bytes(raw)
        (stage / "public-key.spki.der").write_bytes(spki)
        (stage / "inventory.sig").write_bytes(signed)
        (stage / "inventory.envelope.json").write_text(
            json.dumps(envelope, sort_keys=True, separators=(",", ":")) + "\n", encoding="utf-8"
        )
        os.replace(stage, output)
        return key_id


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", type=Path, required=True, help="exact UTF-8 inventory bytes; never normalized")
    parser.add_argument("--assets-root", type=Path, required=True, help="root of immutable package assets referenced by the inventory")
    parser.add_argument("--signing-key", type=Path, required=True, help="offline P-256 PEM key; not copied")
    parser.add_argument("--sequence", type=int, required=True)
    parser.add_argument("--output", type=Path, required=True, help="new output directory; must not exist")
    args = parser.parse_args()
    try:
        key_id = prepare(args.catalog, args.assets_root, args.signing_key, args.sequence, args.output)
    except (OSError, ValueError, RuntimeError, UnicodeError, json.JSONDecodeError) as error:
        parser.error(str(error))
    print(f"Prepared candidate only; production activation remains disabled. keyId={key_id}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
