#!/usr/bin/env python3
"""Build deterministic, Nooir-compatible external UI language packs.

Each pack is flat UTF-8 YAML accepted by the production LanguageCache parser.
Only known translation keys with valid printf contracts are emitted; missing
or unsafe translations use the firmware's English fallback.
"""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import zipfile

import gen_i18n


ROOT = Path(__file__).resolve().parents[1]
SOURCE_DIR = ROOT / "lib/I18n/translations"
SD_DIRECTORY = ".crossink/languages"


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


def modified_inputs(root: Path, paths: list[str]) -> list[str]:
    modified = []
    for path in paths:
        try:
            status = subprocess.check_output(
                ["git", "-C", str(root), "status", "--porcelain", "--", path],
                stderr=subprocess.DEVNULL,
                text=True,
            )
        except (OSError, subprocess.CalledProcessError):
            return paths
        if status.strip():
            modified.append(path)
    return modified


def quoted_yaml(value: str) -> str:
    for char in value:
        if ord(char) < 0x20 and char not in "\n\t":
            raise ValueError(f"translation contains unsupported control U+{ord(char):04X}")
    value = value.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n").replace("\t", "\\t")
    return f'"{value}"'


def canonical_pack(code: str, name: str, source: dict[str, str], english: dict[str, str],
                   english_source_hash: str, keyset_hash: str, revision: str, version: str) -> tuple[bytes, int]:
    rtl = code in {"AR", "HE"}
    lines = [
        f"_language_code: {quoted_yaml(code)}",
        f"_language_name: {quoted_yaml(name)}",
        f"_direction: {quoted_yaml('rtl' if rtl else 'ltr')}",
        f"_keyboard: {quoted_yaml(code)}",
        f"_firmware_version: {quoted_yaml(version)}",
        f"_template_source_commit: {quoted_yaml(revision)}",
        f"_template_source_sha256: {quoted_yaml(english_source_hash)}",
        f"_template_keyset_sha256: {quoted_yaml(keyset_hash)}",
    ]
    omitted = 0
    for key, english_value in english.items():
        if not key.startswith("STR_"):
            continue
        value = source.get(key, "")
        if not value or not value.strip():
            omitted += 1
            continue
        formatted = key.endswith("_FORMAT") or key in gen_i18n.FORMAT_KEYS
        if formatted and gen_i18n.format_signature(value) != gen_i18n.format_signature(english_value):
            omitted += 1
            continue
        lines.append(f"{key}: {quoted_yaml(value)}")
    payload = ("\n".join(lines) + "\n").encode("utf-8")
    return payload, omitted


def build_artifacts(root: Path = ROOT, version: str = "1.6.8-dev", revision: str | None = None) -> dict[str, bytes]:
    if not version or any(ord(char) < 0x20 for char in version):
        raise ValueError("version must be nonempty printable text")
    revision = revision or source_revision(root)
    if revision != "working-tree" and not re.fullmatch(r"[0-9a-f]{40,64}", revision):
        raise ValueError("source revision must be a full lowercase Git object ID")
    translations_dir = root / "lib/I18n/translations"
    english_path = translations_dir / "english.yaml"
    english_raw = english_path.read_bytes()
    english = gen_i18n.parse_yaml_file(str(english_path))
    if english.get("_language_code", "").upper() != "EN":
        raise ValueError("English source does not declare _language_code: EN")
    key_order = [key for key in english if key.startswith("STR_")]
    keyset_hash = sha256(("\n".join(key_order) + "\n").encode("utf-8"))

    source_by_code: dict[str, tuple[Path, dict[str, str]]] = {}
    for path in sorted(translations_dir.glob("*.yaml")):
        if path.name == "english.yaml":
            continue
        source = gen_i18n.parse_yaml_file(str(path))
        code = source.get("_language_code", "").upper()
        if code in source_by_code:
            raise ValueError(f"duplicate language source code {code}")
        source_by_code[code] = (path, source)

    known = gen_i18n.known_languages()
    expected = {code for code, _ in known} - {"EN"}
    if set(source_by_code) != expected:
        missing = sorted(expected - set(source_by_code))
        unknown = sorted(set(source_by_code) - expected)
        raise ValueError(f"language registry/source mismatch; missing={missing}, unknown={unknown}")

    artifacts: dict[str, bytes] = {}
    entries = []
    input_paths = ["lib/I18n/translations/english.yaml", "lib/I18n/languages.json", "scripts/gen_i18n.py",
                   "scripts/package_languages.py"]
    input_paths.extend(source_path.relative_to(root).as_posix() for source_path, _ in source_by_code.values())
    dirty_inputs = modified_inputs(root, input_paths)
    for code, name in known:
        if code == "EN":
            continue
        source_path, source = source_by_code[code]
        source_bytes = source_path.read_bytes()
        pack, omitted = canonical_pack(
            code, name, source, english, sha256(english_raw), keyset_hash, revision, version
        )
        filename = f"{code.lower()}.yaml"
        pack_path = f"{SD_DIRECTORY}/{filename}"
        artifacts[pack_path] = pack
        entries.append(
            {
                "code": code,
                "name": name,
                "filename": filename,
                "path": pack_path,
                "bytes": len(pack),
                "sha256": sha256(pack),
                "source": {
                    "file": source_path.relative_to(root).as_posix(),
                    "sha256": sha256(source_bytes),
                },
                "omittedUnsafeOrEmptyKeys": omitted,
                "direction": "rtl" if code in {"AR", "HE"} else "ltr",
                "keyboard": code,
            }
        )

    manifest = {
        "schemaVersion": 1,
        "kind": "org.nooir.language-resource-catalog",
        "firmwareVersion": version,
        "sourceRevision": revision,
        "sourceTreeStatus": "working-tree-modified" if dirty_inputs else "clean",
        "modifiedInputs": dirty_inputs,
        "sourceSha256": sha256(english_raw),
        "keysetSha256": keyset_hash,
        "sdDirectory": f"/{SD_DIRECTORY}",
        "builtInFallback": {"code": "EN", "resource": "interface"},
        "authentication": {"status": "unsigned-build-output", "signature": None},
        "languages": entries,
    }
    artifacts["manifest.json"] = (json.dumps(manifest, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    return artifacts


def write_zip(path: Path, artifacts: dict[str, bytes]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(artifacts.items()):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o100644 << 16
            archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)


def write_pack_directory(pack_dir: Path, artifacts: dict[str, bytes]) -> None:
    for name, data in sorted(artifacts.items()):
        if not name.startswith(f"{SD_DIRECTORY}/"):
            continue
        target = pack_dir / name.split("/", 2)[2]
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="1.6.8-dev")
    parser.add_argument("--source-commit", default=None)
    parser.add_argument("--output", type=Path, required=True, help="Deterministic offline language pack ZIP")
    parser.add_argument("--pack-dir", type=Path, help="Optional directory of individual YAML packs")
    args = parser.parse_args()
    artifacts = build_artifacts(ROOT, args.version, args.source_commit)
    write_zip(args.output, artifacts)
    if args.pack_dir:
        write_pack_directory(args.pack_dir, artifacts)
    total = sum(len(data) for name, data in artifacts.items() if name.endswith(".yaml"))
    print(f"Generated {len(artifacts) - 1} artifacts for {len(gen_i18n.known_languages()) - 1} external languages ({total} YAML bytes); English remains built in")


if __name__ == "__main__":
    main()
