#!/usr/bin/env python3
"""Verify Nooir language and hyphenation resource bundles are reproducible."""

import hashlib
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib

root = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(root / "scripts"))
import gen_i18n
import export_resource_distribution
import package_hyphenation
import package_offline_resources


with tempfile.TemporaryDirectory(prefix="nooir-resource-packs-") as temporary:
    output = Path(temporary)
    hyph = package_hyphenation.build_artifacts(root, "resource-test")
    assert len([name for name in hyph if name.endswith(".cphyph")]) == 9
    assert ".crosspoint/" not in "\n".join(hyph)
    assert ".crossink/hyphenation/hyph-en.cphyph" not in hyph
    manifest = json.loads(hyph["hyphenation-manifest.json"])
    assert manifest["builtInFallback"]["code"] == "en"
    assert manifest["authentication"]["status"] == "unsigned-build-output"
    total_payload = 0
    for entry in manifest["packs"]:
        name = entry["path"]
        data = hyph[name]
        assert hashlib.sha256(data).hexdigest() == entry["sha256"]
        magic, version, code, left, right, flags, reserved, root_offset, size, crc = struct.unpack(
            "<4sB2sBBBHIII", data[:24]
        )
        payload = data[24:]
        assert (magic, version, code.decode(), left, right, flags, reserved) == (
            b"CPHY", 1, entry["code"], 2, 2, 0, 0
        )
        assert size == len(payload) and root_offset == entry["rootOffset"] < size
        assert crc == zlib.crc32(payload)
        assert hashlib.sha256(payload).hexdigest() == entry["payloadSha256"]
        header_path = root / entry["source"]["header"]
        source_payload, source_root = package_hyphenation.read_trie_header(header_path, entry["code"])
        assert payload == source_payload and root_offset == source_root
        assert hashlib.sha256(header_path.read_bytes()).hexdigest() == entry["source"]["headerSha256"]
        total_payload += len(payload)
    assert total_payload == 323454
    assert manifest["notices"]["sha256"] == hashlib.sha256(
        (root / "licenses/Typst-Hypher-NOTICE.txt").read_bytes()
    ).hexdigest()
    package_hyphenation.write_zip(output / "hyph-one.zip", hyph)
    package_hyphenation.write_zip(output / "hyph-two.zip", hyph)
    assert (output / "hyph-one.zip").read_bytes() == (output / "hyph-two.zip").read_bytes()
    with zipfile.ZipFile(output / "hyph-one.zip") as archive:
        assert set(archive.namelist()) == set(hyph)
        for name, data in hyph.items():
            assert archive.read(name) == data

    source_commit = subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD"], text=True).strip()
    language_one = output / "languages-one.zip"
    language_two = output / "languages-two.zip"
    language_packs = output / "language-packs"
    for archive in (language_one, language_two):
        subprocess.run(
            [sys.executable, root / "scripts/package_languages.py", "--version", "resource-test",
             "--source-commit", source_commit, "--output", archive,
             "--pack-dir", language_packs],
            check=True,
            capture_output=True,
            text=True,
        )
    assert language_one.read_bytes() == language_two.read_bytes()
    with zipfile.ZipFile(language_one) as archive:
        names = set(archive.namelist())
        manifest = json.loads(archive.read("manifest.json"))
        language_entries = manifest["languages"]
        assert len(language_entries) == len(gen_i18n.known_languages()) - 1
        assert manifest["builtInFallback"]["code"] == "EN"
        assert manifest["sourceRevision"] == source_commit
        assert manifest["authentication"]["status"] == "unsigned-build-output"
        assert "en.yaml" not in names
        assert all(entry["path"] in names for entry in language_entries)
        for entry in language_entries:
            data = archive.read(entry["path"])
            assert hashlib.sha256(data).hexdigest() == entry["sha256"]
            assert len(data) <= 256 * 1024
            assert max(map(len, data.splitlines())) <= 2047
            decoded = gen_i18n.parse_yaml_file(str(language_packs / entry["filename"]))
            assert decoded["_language_code"] == entry["code"]
            assert decoded["_language_name"] == entry["name"]
            assert decoded["_template_source_sha256"] == manifest["sourceSha256"]
            assert decoded["_template_keyset_sha256"] == manifest["keysetSha256"]
            assert decoded["_template_source_commit"] == source_commit
            assert decoded["_firmware_version"] == "resource-test"
            assert (language_packs / entry["filename"]).read_bytes() == data

    offline_entries = package_offline_resources.artifacts("resource-test", source_commit)
    offline_manifest = json.loads(offline_entries["manifest.json"])
    assert offline_manifest["complete"] is False
    assert offline_manifest["pendingKinds"] == ["compatible-font"]
    assert offline_manifest["authentication"]["status"] == "unsigned-build-output"
    assert len([name for name in offline_entries if name.endswith(".cphyph")]) == 9
    assert len([name for name in offline_entries if name.endswith(".yaml")]) == len(gen_i18n.known_languages()) - 1
    assert offline_manifest["catalogs"]["languages"]["sha256"] == hashlib.sha256(
        offline_entries["language-manifest.json"]
    ).hexdigest()
    assert offline_manifest["catalogs"]["hyphenation"]["sha256"] == hashlib.sha256(
        offline_entries["hyphenation-manifest.json"]
    ).hexdigest()
    package_offline_resources.write_zip(output / "offline-one.zip", offline_entries)
    package_offline_resources.write_zip(output / "offline-two.zip", offline_entries)
    assert (output / "offline-one.zip").read_bytes() == (output / "offline-two.zip").read_bytes()
    print("Verified 9 CPHY packs, 30 external language packs, exact source bytes, CRC/SHA-256, English fallbacks and reproducible ZIPs")

    source_tree = subprocess.check_output(["git", "-C", str(root), "rev-parse", "HEAD^{tree}"], text=True).strip()
    distribution_one = export_resource_distribution.build_distribution(
        root,
        firmware_version="1.6.8-dev",
        source_commit=source_commit,
        source_tree=source_tree,
        catalog_version="0.0.0",
        published_at="2026-12-04T00:00:00Z",
    )
    distribution_two = export_resource_distribution.build_distribution(
        root,
        firmware_version="1.6.8-dev",
        source_commit=source_commit,
        source_tree=source_tree,
        catalog_version="0.0.0",
        published_at="2026-12-04T00:00:00Z",
    )
    assert distribution_one == distribution_two
    catalog = json.loads(distribution_one["public/resources/catalog.v1.json.draft"])
    assert len(catalog["resources"]) == 40
    assert sum(entry["category"] == "language" for entry in catalog["resources"]) == 30
    assert sum(entry["category"] == "hyphenation" for entry in catalog["resources"]) == 9
    assert sum(entry["category"] == "offline-bundle" for entry in catalog["resources"]) == 1
    assert len({f"{entry['id']}@{entry['version']}" for entry in catalog["resources"]}) == 40
    for entry in catalog["resources"]:
        asset_path = "public/resources/packs/" + entry["assetPath"]
        payload = distribution_one[asset_path]
        assert len(payload) == entry["size"]
        assert hashlib.sha256(payload).hexdigest() == entry["sha256"]
        assert entry["compatibleDeviceIds"] == ["x3", "x4"]
        assert entry["compatibleFirmware"] == ["1.6.8-dev"]
        assert entry["sha256"] in entry["assetPath"]

    offline_entry = next(entry for entry in catalog["resources"] if entry["category"] == "offline-bundle")
    offline_payload = distribution_one["public/resources/packs/" + offline_entry["assetPath"]]
    with zipfile.ZipFile(io.BytesIO(offline_payload)) as archive:
        offline_manifest = json.loads(archive.read("manifest.json"))
        assert offline_manifest["complete"] is False
        assert offline_manifest["pendingKinds"] == ["compatible-font"]
        assert "licenses/MIT-LICENSE.txt" in archive.namelist()
        assert "licenses/Typst-Hypher-NOTICE.txt" in archive.namelist()
        assert "compatibility.json" in archive.namelist()
        assert len([name for name in archive.namelist() if name.endswith(".yaml")]) == 30
        assert len([name for name in archive.namelist() if name.endswith(".cphyph")]) == 9
    inventory = json.loads(distribution_one["package-inventory.json"])
    tool = inventory["distributionTool"]
    tool_bytes = distribution_one[tool["path"]]
    assert hashlib.sha256(tool_bytes).hexdigest() == tool["sha256"]
    assert tool_bytes == Path(export_resource_distribution.__file__).read_bytes()
    checksum_rows = distribution_one["SHA256SUMS.txt"].decode("ascii").splitlines()
    assert len(checksum_rows) == len(distribution_one) - 1
    for row in checksum_rows:
        digest, path = row.split("  ", 1)
        assert hashlib.sha256(distribution_one[path]).hexdigest() == digest
    print("Verified the Workstream E draft envelope, 40 content-addressed assets, compatibility, notices, checksums, and incomplete offline ZIP")
