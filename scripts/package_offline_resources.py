#!/usr/bin/env python3
"""Build a reproducible offline Nooir language and hyphenation bundle.

Font assets are deliberately not included until the C3 font capability and
resource licensing contracts are complete. The bundle manifest says so.
"""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import zipfile

import package_hyphenation
import package_languages


ROOT = Path(__file__).resolve().parents[1]


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def source_revision(root: Path = ROOT) -> str:
    try:
        value = subprocess.check_output(
            ["git", "-C", str(root), "rev-parse", "HEAD"], stderr=subprocess.DEVNULL, text=True
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "working-tree"
    return value if re.fullmatch(r"[0-9a-f]{40,64}", value) else "working-tree"


def artifacts(version: str, revision: str) -> dict[str, bytes]:
    languages = package_languages.build_artifacts(ROOT, version, revision)
    hyphenation = package_hyphenation.build_artifacts(ROOT, version, revision)
    language_manifest = json.loads(languages["manifest.json"])
    hyphenation_manifest = json.loads(hyphenation["hyphenation-manifest.json"])
    combined: dict[str, bytes] = {}
    for name, data in languages.items():
        target = "language-manifest.json" if name == "manifest.json" else name
        if target in combined:
            raise ValueError(f"duplicate offline resource path: {target}")
        combined[target] = data
    for name, data in hyphenation.items():
        target = "hyphenation-manifest.json" if name == "hyphenation-manifest.json" else name
        if target in combined and combined[target] != data:
            raise ValueError(f"conflicting offline resource path: {target}")
        combined[target] = data
    pack_entries = []
    for name, data in sorted(combined.items()):
        if name.endswith(".yaml"):
            pack_entries.append({"kind": "translation", "path": name, "bytes": len(data), "sha256": sha256(data)})
        elif name.endswith(".cphyph"):
            pack_entries.append({"kind": "hyphenation", "path": name, "bytes": len(data), "sha256": sha256(data)})
    notice = combined.get("licenses/Typst-Hypher-NOTICE.txt")
    manifest = {
        "schemaVersion": 1,
        "kind": "org.nooir.offline-resource-bundle",
        "firmwareVersion": version,
        "sourceRevision": revision,
        "sourceTreeStatus": "clean" if language_manifest["sourceTreeStatus"] == hyphenation_manifest["sourceTreeStatus"] == "clean" else "working-tree-modified",
        "modifiedInputs": sorted(set(language_manifest["modifiedInputs"] + hyphenation_manifest["modifiedInputs"])),
        "complete": False,
        "includedKinds": ["translation", "hyphenation"],
        "pendingKinds": ["compatible-font"],
        "builtInFallbacks": {"interface": "EN", "hyphenation": "en"},
        "authentication": {"status": "unsigned-build-output", "signature": None},
        "catalogs": {
            "languages": {"file": "language-manifest.json", "sha256": sha256(languages["manifest.json"])},
            "hyphenation": {"file": "hyphenation-manifest.json", "sha256": sha256(hyphenation["hyphenation-manifest.json"])},
        },
        "packs": pack_entries,
        "notice": {"file": "licenses/Typst-Hypher-NOTICE.txt", "sha256": sha256(notice)} if notice else None,
    }
    combined["manifest.json"] = (json.dumps(manifest, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    return combined


def write_zip(path: Path, entries: dict[str, bytes]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(entries.items()):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="1.6.8-dev")
    parser.add_argument("--source-commit", default=None)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    revision = args.source_commit or source_revision()
    if revision != "working-tree" and not re.fullmatch(r"[0-9a-f]{40,64}", revision):
        parser.error("source commit must be a full lowercase Git object ID")
    result = artifacts(args.version, revision)
    write_zip(args.output, result)
    print(f"Generated {len([name for name in result if name.endswith(('.yaml', '.cphyph'))])} resource packs; compatible-font packs remain pending")


if __name__ == "__main__":
    main()
