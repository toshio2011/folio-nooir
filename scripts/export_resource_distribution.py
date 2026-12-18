#!/usr/bin/env python3
"""Export Nooir resource packs into the Workstream E v1 distribution envelope.

The language YAML and CPHY bytes remain owned by their existing generators.
This script only adds website metadata, immutable content-hash paths, notices,
compatibility data, and an explicitly incomplete offline ZIP. It does not sign
catalogs or enable device downloads.
"""

from __future__ import annotations

import argparse
import hashlib
import json
from datetime import datetime
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import zipfile


ROOT = Path(__file__).resolve().parents[1]
DEVICE_IDS = ["x3", "x4"]
MAX_SITE_ASSET_BYTES = 128 * 1024 * 1024
LANGUAGE_FORMAT = "Nooir LanguageCache UTF-8 YAML"
HYPHENATION_FORMAT = "CPHY v1"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def json_bytes(value: object) -> bytes:
    return (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def source_is_clean(root: Path) -> bool:
    try:
        status = subprocess.check_output(
            ["git", "-C", str(root), "status", "--porcelain"],
            stderr=subprocess.DEVNULL,
            text=True,
        )
    except (OSError, subprocess.CalledProcessError):
        return False
    return not status.strip()


def safe_version(value: str) -> bool:
    return bool(re.fullmatch(r"\d+\.\d+\.\d+(?:[-+][A-Za-z0-9.-]+)?", value))


def immutable_site_path(category: str, package_id: str, version: str, filename: str) -> str:
    return f"{category}/{package_id}/{version}/{filename}"


def add_file(files: dict[str, bytes], path: str, data: bytes) -> None:
    normalized = PurePosixPath(path)
    if normalized.is_absolute() or ".." in normalized.parts or path in files:
        raise ValueError(f"unsafe or duplicate distribution path: {path}")
    files[path] = data


def write_deterministic_zip(path: str, entries: dict[str, bytes]) -> bytes:
    import io

    output = io.BytesIO()
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(entries.items()):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
    return output.getvalue()


def validate_website_catalog(catalog: dict[str, object], firmware_version: str) -> None:
    """Mirror the current website parser's v1 constraints before exporting."""
    if catalog.get("schemaVersion") != 1 or not safe_version(str(catalog.get("catalogVersion", ""))):
        raise ValueError("website catalog version is invalid")
    resources = catalog.get("resources")
    if not isinstance(resources, list) or len(resources) > 200:
        raise ValueError("website catalog resource count is invalid")
    seen: set[str] = set()
    for resource in resources:
        if not isinstance(resource, dict):
            raise ValueError("website catalog entry is invalid")
        category = resource.get("category")
        package_id = resource.get("id")
        version = resource.get("version")
        digest = resource.get("sha256")
        size = resource.get("size")
        asset_path = resource.get("assetPath")
        if category not in {"language", "hyphenation", "font", "offline-bundle"}:
            raise ValueError("website catalog category is invalid")
        if not isinstance(package_id, str) or not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", package_id):
            raise ValueError("website catalog id is invalid")
        if not isinstance(version, str) or not safe_version(version):
            raise ValueError("website catalog resource version is invalid")
        if not isinstance(digest, str) or not re.fullmatch(r"[a-f0-9]{64}", digest):
            raise ValueError("website catalog checksum is invalid")
        if not isinstance(size, int) or size < 1 or size > MAX_SITE_ASSET_BYTES:
            raise ValueError("website catalog size is invalid")
        if not isinstance(asset_path, str):
            raise ValueError("website asset path is invalid")
        parts = asset_path.split("/")
        if len(parts) != 4 or parts[:3] != [category, package_id, version] or not parts[3]:
            raise ValueError("website asset path must match category/id/version/filename")
        if digest not in parts[3]:
            raise ValueError("website asset filename must contain its content SHA-256")
        identity = f"{package_id}@{version}"
        if identity in seen:
            raise ValueError("website catalog repeats an id/version pair")
        seen.add(identity)
        if resource.get("compatibleDeviceIds") != DEVICE_IDS:
            raise ValueError("resource compatibility must identify the C3 devices exactly")
        if resource.get("compatibleFirmware") != [firmware_version]:
            raise ValueError("resource compatibility must name the exact firmware version")


def build_distribution(
    source_root: Path,
    *,
    firmware_version: str,
    source_commit: str,
    source_tree: str,
    catalog_version: str,
    published_at: str,
) -> dict[str, bytes]:
    if not safe_version(firmware_version):
        raise ValueError("firmware version must be a semantic release tag")
    if not safe_version(catalog_version) or "-" in catalog_version or "+" in catalog_version:
        raise ValueError("catalog version must be stable semantic version text")
    if not re.fullmatch(r"[0-9a-f]{40,64}", source_commit):
        raise ValueError("source commit must be a full lowercase Git object ID")
    if not re.fullmatch(r"[0-9a-f]{40,64}", source_tree):
        raise ValueError("source tree must be a full lowercase Git object ID")
    if not published_at.endswith("Z"):
        raise ValueError("published-at must be a reproducible UTC timestamp ending in Z")
    try:
        datetime.fromisoformat(published_at[:-1] + "+00:00")
    except ValueError as error:
        raise ValueError("published-at must be a valid UTC timestamp") from error

    sys.path.insert(0, str(source_root / "scripts"))
    import package_hyphenation
    import package_languages
    import package_offline_resources

    languages = package_languages.build_artifacts(source_root, firmware_version, source_commit)
    hyphenation = package_hyphenation.build_artifacts(source_root, firmware_version, source_commit)
    offline = package_offline_resources.artifacts(firmware_version, source_commit)
    language_manifest = json.loads(languages["manifest.json"])
    hyphenation_manifest = json.loads(hyphenation["hyphenation-manifest.json"])
    if language_manifest["sourceTreeStatus"] != "clean" or hyphenation_manifest["sourceTreeStatus"] != "clean":
        raise ValueError("resource generator inputs must come from a clean source tree")

    mit_notice = (source_root / "LICENSE").read_bytes()
    hyphenation_notice = (source_root / "licenses/Typst-Hypher-NOTICE.txt").read_bytes()
    compatibility = {
        "schemaVersion": 1,
        "compatibleDeviceIds": DEVICE_IDS,
        "compatibleFirmware": [firmware_version],
        "resourceFormats": {
            "language": LANGUAGE_FORMAT,
            "hyphenation": HYPHENATION_FORMAT,
        },
        "canonicalSdPaths": {
            "language": "/.crossink/languages/<lowercase-code>.yaml",
            "hyphenation": "/.crossink/hyphenation/hyph-<code>.cphyph",
        },
        "builtInFallbacks": {"interface": "EN", "hyphenation": "en"},
    }
    compatibility_data = json_bytes(compatibility)
    license_notices = [
        {"file": "licenses/MIT-LICENSE.txt", "sha256": sha256(mit_notice), "license": "MIT"},
        {
            "file": "licenses/Typst-Hypher-NOTICE.txt",
            "sha256": sha256(hyphenation_notice),
            "license": "Per-pattern upstream terms",
        },
    ]

    offline_manifest = json.loads(offline["manifest.json"])
    offline["licenses/MIT-LICENSE.txt"] = mit_notice
    offline["compatibility.json"] = compatibility_data
    offline_manifest["compatibility"] = {
        "file": "compatibility.json",
        "sha256": sha256(compatibility_data),
    }
    offline_manifest["licenseNotices"] = license_notices
    offline_manifest["distributionStatus"] = "unsigned-development-candidate"
    offline_manifest["complete"] = False
    offline_manifest["pendingKinds"] = ["compatible-font"]
    offline["manifest.json"] = json_bytes(offline_manifest)
    offline_zip = write_deterministic_zip("offline-resource-bundle.zip", offline)
    exporter_bytes = Path(__file__).resolve().read_bytes()
    exporter_sha256 = sha256(exporter_bytes)

    files: dict[str, bytes] = {}
    catalog_entries: list[dict[str, object]] = []
    inventory_resources: list[dict[str, object]] = []

    def add_site_resource(
        *, category: str, package_id: str, title: str, filename: str, payload: bytes,
        license_text: str, instructions: list[str], install_path: str | None = None,
    ) -> None:
        if len(payload) > MAX_SITE_ASSET_BYTES:
            raise ValueError(f"resource exceeds website download limit: {package_id}")
        digest = sha256(payload)
        asset_path = immutable_site_path(category, package_id, firmware_version, filename)
        add_file(files, f"public/resources/packs/{asset_path}", payload)
        entry = {
            "id": package_id,
            "title": title,
            "category": category,
            "version": firmware_version,
            "compatibleDeviceIds": DEVICE_IDS,
            "compatibleFirmware": [firmware_version],
            "size": len(payload),
            "sha256": digest,
            "assetPath": asset_path,
            "license": license_text,
            "instructions": instructions,
        }
        catalog_entries.append(entry)
        inventory_resources.append({
            "id": package_id,
            "category": category,
            "version": firmware_version,
            "assetPath": asset_path,
            "bytes": len(payload),
            "sha256": digest,
            **({"installationPath": install_path} if install_path else {}),
        })

    for resource in language_manifest["languages"]:
        source_path = resource["path"]
        payload = languages[source_path]
        code = resource["code"].lower()
        canonical_path = f"/.crossink/languages/{code}.yaml"
        add_site_resource(
            category="language",
            package_id=f"ui-{code}",
            title=f"{resource['name']} UI language",
            filename=f"{code}-{resource['sha256']}.yaml",
            payload=payload,
            license_text="MIT; see notices/MIT-LICENSE.txt",
            instructions=[
                f"Copy the downloaded file to {canonical_path} on the device SD card, using the canonical filename {code}.yaml.",
                "Keep the existing English interface fallback; missing translated keys continue to use English.",
            ],
            install_path=canonical_path,
        )

    for resource in hyphenation_manifest["packs"]:
        source_path = resource["path"]
        payload = hyphenation[source_path]
        code = resource["code"]
        canonical_path = f"/.crossink/hyphenation/hyph-{code}.cphyph"
        add_site_resource(
            category="hyphenation",
            package_id=f"hyph-{code}",
            title=f"{code.upper()} hyphenation",
            filename=f"hyph-{code}-{resource['sha256']}.cphyph",
            payload=payload,
            license_text="Per-pattern upstream terms; see notices/Typst-Hypher-NOTICE.txt",
            instructions=[
                f"Copy the downloaded file to {canonical_path}, using the canonical filename hyph-{code}.cphyph.",
                "The built-in English hyphenation fallback remains available if this pack is missing.",
            ],
            install_path=canonical_path,
        )

    # The Website draft and the schema-2 device catalogs describe the same
    # generator bytes. Stage release assets under the names firmware derives.
    if len(source_commit) != 40:
        raise ValueError("firmware resource release tags require a 40-character Git revision")
    pack_specs = (
        ("language", language_manifest["languages"], languages, "yaml-v1", ".yaml", "MIT", mit_notice),
        ("hyphenation", hyphenation_manifest["packs"], hyphenation, "cphyph-v1", ".cphyph",
         "SEE-NOTICE", hyphenation_notice),
    )
    for kind, records, packs, asset_format, extension, license_id, notice in pack_specs:
        entries = []
        base = f"firmware-provisioning/{kind}"
        for record in records:
            payload = packs[record["path"]]
            digest = sha256(payload)
            entries.append({
                "code": record["code"].lower(), "name": record["code"].upper(),
                "version": catalog_version, "assetFormat": asset_format, "license": license_id,
                "devices": 3, "bytes": len(payload), "sha256": digest,
            })
            add_file(files, f"{base}/assets/{digest}{extension}", payload)
        catalog = {
            "schema": 2, "kind": kind, "channel": "stable", "revision": source_commit,
            "format": 1, "requires": 0, "notices": "notices.json", "sources": "sources.json",
            "firmware": firmware_version,
        }
        metadata = language_manifest if kind == "language" else hyphenation_manifest
        if kind == "language":
            catalog.update(source=metadata["sourceSha256"], keyset=metadata["keysetSha256"])
        catalog["entries"] = entries
        wire = json.dumps(catalog, ensure_ascii=False, separators=(",", ":")).encode() + b"\n"
        if len(wire) > 8192:
            raise ValueError(f"{kind} catalog exceeds the firmware parser's 8 KiB wire limit")
        add_file(files, f"{base}/{kind}.json", wire)
        add_file(files, f"{base}/assets/sources.json", json_bytes(metadata))
        add_file(files, f"{base}/assets/notices.json", json_bytes({
            "license": license_id, "path": "LICENSE.txt", "sha256": sha256(notice),
        }))
        add_file(files, f"{base}/assets/LICENSE.txt", notice)

    # This exact 8 pt CPFONT passed the authenticated X3 installer in #90.
    # Keep its upstream and fallback font notices alongside the converted bytes.
    font_dir = source_root / "resources/fonts/bitmap/LexendDeca"
    font_name = "LexendDeca_8.cpfont"
    font = (font_dir / font_name).read_bytes()
    font_sources = (font_dir / "candidate-manifest.json").read_bytes()
    font_digest = sha256(font)
    font_record = json.loads(font_sources)["files"][font_name]
    if font_record["bytes"] != len(font) or font_record["sha256"] != font_digest:
        raise ValueError("Lexend Deca package differs from the pinned review manifest")
    font_base = "firmware-provisioning/bitmap-font"
    font_catalog = {
        "schema": 2, "kind": "bitmap-font", "channel": "stable", "revision": source_commit,
        "format": 1, "requires": 0, "notices": "notices.json", "sources": "sources.json",
        "firmware": firmware_version, "entries": [{
            "code": "LexendDeca", "name": "Lexend Deca", "version": catalog_version, "assetFormat": "cpfont-v4",
            "license": "OFL-1.1", "devices": 3, "bytes": len(font), "sha256": font_digest,
            "pointSize": 8, "styleMask": 3,
        }],
    }
    add_file(files, f"{font_base}/bitmap-font.json", json_bytes(font_catalog))
    add_file(files, f"{font_base}/assets/{font_digest}.cpfont", font)
    add_file(files, f"{font_base}/assets/sources.json", font_sources)
    font_notices = {}
    for name, path in {
        "LexendDeca-OFL.txt": font_dir / "OFL.txt",
        "NotoSans-OFL.txt": source_root / "lib/EpdFont/builtinFonts/source/NotoSans/OFL.txt",
    }.items():
        data = path.read_bytes()
        add_file(files, f"{font_base}/assets/{name}", data)
        font_notices[name] = sha256(data)
    add_file(files, f"{font_base}/assets/notices.json", json_bytes(font_notices))

    offline_sha = sha256(offline_zip)
    add_site_resource(
        category="offline-bundle",
        package_id="offline-resources",
        title="Nooir offline language and hyphenation resources",
        filename=f"resources-{offline_sha}.zip",
        payload=offline_zip,
        license_text="MIT and per-pattern upstream terms; see the notices inside the ZIP",
        instructions=[
            "Extract at the SD card root and preserve the included /.crossink/ paths.",
            "This bundle is intentionally incomplete until compatible font packs are ready.",
            "The ZIP contains no signature; its SHA-256 detects transfer corruption, not publisher authenticity.",
        ],
    )

    catalog = {
        "schemaVersion": 1,
        "catalogVersion": catalog_version,
        "publishedAt": published_at,
        "resources": catalog_entries,
    }
    validate_website_catalog(catalog, firmware_version)
    add_file(files, "public/resources/catalog.v1.json.draft", json_bytes(catalog))
    add_file(files, "public/resources/notices/MIT-LICENSE.txt", mit_notice)
    add_file(files, "public/resources/notices/Typst-Hypher-NOTICE.txt", hyphenation_notice)
    add_file(files, "public/resources/compatibility.json.draft", compatibility_data)

    inventory = {
        "schemaVersion": 1,
        "kind": "org.nooir.resource-distribution-candidate",
        "source": {
            "repository": "toshio2011/folio-nooir",
            "commit": source_commit,
            "tree": source_tree,
            "status": "clean-published-source",
        },
        "distributionTool": {
            "path": "rebuild/export_resource_distribution.py",
            "sha256": exporter_sha256,
        },
        "websiteContractCommit": "280dd96fe07b2c9d2bcf52b1a6e29092b7a5d892",
        "firmwareVersion": firmware_version,
        "compatibleDeviceIds": DEVICE_IDS,
        "compatibleFirmware": [firmware_version],
        "formats": {"language": LANGUAGE_FORMAT, "hyphenation": HYPHENATION_FORMAT},
        "counts": {"language": len(language_manifest["languages"]), "hyphenation": len(hyphenation_manifest["packs"]), "offlineBundle": 1},
        "offlineBundle": {"complete": False, "pendingKinds": ["compatible-font"], "sha256": offline_sha, "bytes": len(offline_zip)},
        "authentication": {"status": "unsigned-development-candidate", "onlineInstallationEnabled": False},
        "licenseNotices": license_notices,
        "resources": inventory_resources,
        "resourceCatalogDraft": "public/resources/catalog.v1.json.draft",
    }
    add_file(files, "package-inventory.json", json_bytes(inventory))
    add_file(files, "rebuild/export_resource_distribution.py", exporter_bytes)

    readme = f"""# Nooir resource distribution candidate

Source: `toshio2011/folio-nooir` commit `{source_commit}` (tree `{source_tree}`).

This is an unsigned development candidate for the C3-compatible X3 and original X4 firmware version `{firmware_version}`. It contains 30 UI language packs, nine CPHY v1 hyphenation packs, and one offline ZIP. The offline ZIP is explicitly incomplete until compatible font packs are ready. English interface strings and English hyphenation remain built in.

The website catalog is a draft that matches the Workstream E v1 distribution envelope at commit `280dd96fe07b2c9d2bcf52b1a6e29092b7a5d892`. Package paths include their SHA-256 in the filename under `category/id/version/`, so each asset is content-addressed and should never be overwritten. The canonical on-device filenames and existing `/.crossink/` paths are in each catalog entry and `public/resources/compatibility.json.draft`. A copy of the exact exporter used is included at `rebuild/export_resource_distribution.py`; its checksum is in `package-inventory.json`.

The website's SHA-256 fields verify downloaded bytes; they do not authenticate the catalog. The resource manifests are unsigned. Keep the official catalog empty and online installation disabled until C3 and Workstream E agree on catalog signatures, key distribution/rotation/revocation, version compatibility, redirect/origin rules, and staged install/rollback behavior. Do not treat this draft as a public release.

The ZIP includes the MIT project license and the complete upstream Typst Hypher notice. Their exact hashes are recorded in `package-inventory.json` and the offline manifest. `SHA256SUMS.txt` covers every other generated distribution file.

## Reproduction

Prepare a clean source snapshot from the exact published tree, then run the same exporter version with these values:

```sh
python3 /path/to/this-candidate/rebuild/export_resource_distribution.py \\
  --source-root /path/to/clean-source-snapshot \\
  --source-commit {source_commit} \\
  --source-tree {source_tree} \\
  --firmware-version {firmware_version} \\
  --catalog-version {catalog_version} \\
  --published-at {published_at} \\
  --output-dir /path/to/new-output-directory
```

The output directory must not already exist. The exporter verifies the source tree is clean and validates the generated catalog against the website v1 path, compatibility, size, and hash constraints before writing files.
"""
    add_file(files, "README.md", readme.encode("utf-8"))

    sums = []
    for path, payload in sorted(files.items()):
        sums.append(f"{sha256(payload)}  {path}")
    add_file(files, "SHA256SUMS.txt", ("\n".join(sums) + "\n").encode("ascii"))
    return files


def write_distribution(output_dir: Path, files: dict[str, bytes]) -> None:
    if output_dir.exists():
        raise FileExistsError(f"refusing to overwrite existing output directory: {output_dir}")
    for relative, payload in sorted(files.items()):
        target = output_dir / PurePosixPath(relative)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(payload)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, default=ROOT, help="clean source snapshot with pack generators and assets")
    parser.add_argument("--source-commit", required=True, help="full published source commit ID")
    parser.add_argument("--source-tree", required=True, help="full published source tree ID")
    parser.add_argument("--firmware-version", default="1.6.8-dev")
    parser.add_argument("--catalog-version", default="0.0.0", help="draft only; Workstream E owns publication version")
    parser.add_argument("--published-at", default="2026-12-04T00:00:00Z", help="fixed UTC timestamp for reproducible metadata")
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    source_root = args.source_root.resolve()
    if not source_is_clean(source_root):
        parser.error("source root must be a clean Git tree")
    files = build_distribution(
        source_root,
        firmware_version=args.firmware_version,
        source_commit=args.source_commit,
        source_tree=args.source_tree,
        catalog_version=args.catalog_version,
        published_at=args.published_at,
    )
    write_distribution(args.output_dir.resolve(), files)
    inventory = json.loads(files["package-inventory.json"])
    print(
        f"Prepared {inventory['counts']['language']} language packs, "
        f"{inventory['counts']['hyphenation']} CPHY packs, and an incomplete offline ZIP "
        f"({inventory['offlineBundle']['bytes']} bytes); online installation remains disabled"
    )


if __name__ == "__main__":
    main()
