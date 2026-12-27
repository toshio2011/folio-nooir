#!/usr/bin/env python3
"""Prepare exact-byte schema-2 resource signature sidecars on the signing machine."""

import argparse
import hashlib
import io
import json
import re
import tempfile
from pathlib import Path

from prepare_signed_plugin_inventory import DOMAIN, run, unique_object


EXTENSIONS = {
    "language": ("yaml-v1", ".yaml"),
    "hyphenation": ("cphyph-v1", ".cphyph"),
    "bitmap-font": ("cpfont-v4", ".cpfont"),
    "native-font": ("ttf", ".ttf"),
    "dictionary": ("stardict-zip-v1", ".zip"),
}

NATIVE_FACE_STYLE_MASK = {
    f"{family}-{style}": 1 << index
    for family in ("lexend-deca", "bitter", "noto-serif")
    for index, style in enumerate(("regular", "bold", "italic", "bold-italic"))
}

NATIVE_FAMILIES = {"lexend-deca": "Lexend Deca", "bitter": "Bitter", "noto-serif": "Noto Serif"}
NATIVE_STYLES = ("regular", "bold", "italic", "bold-italic")


def _font_name(font, name_id: int) -> list[str]:
    table = font["name"]
    values = []
    for record in table.names:
        if record.nameID != name_id:
            continue
        try:
            value = record.toUnicode().strip()
        except Exception:
            continue
        if value and value not in values:
            values.append(value)
    return values


def _normalized_name(value: str) -> str:
    return "".join(character.casefold() for character in value if character.isalnum())


def validate_native_face(payload: bytes, code: str) -> None:
    try:
        from fontTools.ttLib import TTFont
    except ImportError as error:
        raise ValueError("native-font signing requires fonttools==4.61.1 for metadata validation") from error
    family_id, style = code.rsplit("-", 1) if code.count("-") in (1, 2) else ("", "")
    if code.endswith("-bold-italic"):
        family_id, style = code[: -len("-bold-italic")], "bold-italic"
    elif code.endswith(("-regular", "-bold", "-italic")):
        style = code.rsplit("-", 1)[1]
        family_id = code[: -(len(style) + 1)]
    expected_family = NATIVE_FAMILIES.get(family_id)
    if not expected_family or style not in NATIVE_STYLES:
        raise ValueError(f"native font code is not a reviewed family/style: {code}")
    try:
        font = TTFont(io.BytesIO(payload), lazy=False, recalcBBoxes=False, recalcTimestamp=False)
    except Exception as error:
        raise ValueError(f"native font is not a readable static TrueType/OpenType face: {code}") from error
    try:
        if "fvar" in font or "name" not in font or "OS/2" not in font or "post" not in font:
            raise ValueError(f"native font lacks required static face metadata: {code}")
        expected_name = _normalized_name(expected_family)
        family_names = _font_name(font, 16) + _font_name(font, 1)
        if not family_names or any(_normalized_name(value) != expected_name for value in family_names):
            raise ValueError(f"native font family metadata does not match catalog code: {code}")

        bold = style in ("bold", "bold-italic")
        italic = style in ("italic", "bold-italic")
        os2 = font["OS/2"]
        weight = int(os2.usWeightClass)
        fs_selection = int(os2.fsSelection)
        angle_italic = abs(float(font["post"].italicAngle)) > 0.01
        if not 1 <= weight <= 1000 or (weight >= 600) != bold:
            raise ValueError(f"native font weight metadata does not match catalog style: {code}")
        if bool(fs_selection & 0x20) != bold or bool(fs_selection & 0x01) != italic or angle_italic != italic:
            raise ValueError(f"native font italic/bold metadata does not match catalog style: {code}")
        subfamilies = _font_name(font, 17) + _font_name(font, 2)
        if not subfamilies:
            raise ValueError(f"native font has no subfamily metadata: {code}")
        for subfamily in subfamilies:
            normalized = _normalized_name(subfamily)
            sub_bold = "bold" in normalized
            sub_italic = "italic" in normalized or "oblique" in normalized
            if sub_bold != bold or sub_italic != italic:
                raise ValueError(f"native font subfamily metadata does not match catalog style: {code}")
    finally:
        font.close()


def prepare(catalog_file: Path, assets: Path, key: Path, sequence: int, output: Path) -> None:
    raw = catalog_file.read_bytes()
    catalog = json.loads(raw, object_pairs_hook=unique_object)
    kind, channel = catalog["kind"], catalog["channel"]
    if (kind not in EXTENSIONS or channel not in ("stable", "rc") or catalog["schema"] != 2
            or not re.fullmatch(r"[0-9a-f]{40}", catalog["revision"]) or len(raw) > 8192
            or not 1 <= sequence < 2**64 or not 1 <= len(catalog["entries"]) <= 48):
        raise ValueError("invalid resource catalog identity, bounds, or sequence")

    asset_format, extension = EXTENSIONS[kind]
    native_faces: dict[str, set[int]] = {}
    for item in catalog["entries"]:
        digest = item["sha256"]
        expected_format = item.get("assetFormat")
        if (not re.fullmatch(r"[0-9a-f]{64}", digest) or
                (expected_format != asset_format and not (kind == "native-font" and expected_format == "otf"))):
            raise ValueError("invalid digest or asset format")
        item_extension = ".otf" if kind == "native-font" and expected_format == "otf" else extension
        payload = assets / (digest + item_extension)
        with payload.open("rb") as stream:
            actual = hashlib.file_digest(stream, "sha256").hexdigest()
        if actual != digest or payload.stat().st_size != item["bytes"]:
            raise ValueError(f"asset does not match catalog: {payload.name}")
        if kind == "native-font":
            code = item.get("code")
            style_mask = item.get("styleMask")
            if (code not in NATIVE_FACE_STYLE_MASK or item.get("minPointSize") != 8 or
                    item.get("maxPointSize") != 22 or type(style_mask) is not int or
                    style_mask != NATIVE_FACE_STYLE_MASK.get(code) or item.get("devices") != 28 or
                    item.get("license") != "OFL-1.1"):
                raise ValueError("native font row must identify one reviewed S3 face, style, size range, and license")
            family = next(family for family in ("lexend-deca", "bitter", "noto-serif")
                          if code.startswith(family + "-"))
            if item.get("name") != NATIVE_FAMILIES[family]:
                raise ValueError(f"native font catalog family label does not match face code: {code}")
            family_faces = native_faces.setdefault(family, set())
            if style_mask in family_faces:
                raise ValueError(f"duplicate native font style for {family}")
            family_faces.add(style_mask)
            with payload.open("rb") as stream:
                signature = stream.read(4)
            expected_signature = b"OTTO" if expected_format == "otf" else b"\x00\x01\x00\x00"
            if signature != expected_signature:
                raise ValueError(f"native font payload has the wrong {expected_format.upper()} signature: {payload.name}")
            validate_native_face(payload.read_bytes(), code)

    if kind == "native-font" and any(styles != {1, 2, 4, 8} for styles in native_faces.values()):
        raise ValueError("each native font family must contain one verified row for all four styles")

    for name in ("sources.json", "notices.json"):
        if catalog[name.removesuffix(".json")] != name or not (assets / name).is_file():
            raise ValueError(f"missing publication metadata: {name}")
    if output.exists():
        raise ValueError("output directory already exists")
    spki = run(["openssl", "pkey", "-in", str(key), "-pubout", "-outform", "DER"])
    details = run(["openssl", "pkey", "-in", str(key), "-pubout", "-text_pub", "-noout"])
    if b"prime256v1" not in details and b"P-256" not in details:
        raise ValueError("signing key must be ECDSA P-256")
    key_id = hashlib.sha256(spki).hexdigest()
    with tempfile.TemporaryDirectory() as work:
        scratch = Path(work)
        body = scratch / "body"
        sig = scratch / "signature"
        public = scratch / "public.pem"
        body.write_bytes(DOMAIN + b"\x01" + sequence.to_bytes(8, "big") + key_id.encode("ascii") + raw)
        run(["openssl", "pkey", "-in", str(key), "-pubout", "-out", str(public)])
        run(["openssl", "dgst", "-sha256", "-sign", str(key), "-out", str(sig), str(body)])
        run(["openssl", "dgst", "-sha256", "-verify", str(public), "-signature", str(sig), str(body)])
        signature = sig.read_bytes()
    if not 1 <= len(signature) <= 80:
        raise ValueError("signature exceeds firmware bounds")

    destination = output / "resources" / "catalogs" / channel
    destination.mkdir(parents=True)
    (destination / f"{kind}.json").write_bytes(raw)
    (destination / f"{kind}.json.sig").write_bytes(signature)
    (destination / f"{kind}.json.sequence").write_bytes(f"{sequence}\n".encode("ascii"))
    (output / "public-key.der").write_bytes(spki)
    (output / "key-id.txt").write_text(key_id + "\n", encoding="ascii")
    print(f"resources-{channel}-{catalog['revision']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", type=Path, required=True)
    parser.add_argument("--assets", type=Path, required=True)
    parser.add_argument("--signing-key", type=Path, required=True)
    parser.add_argument("--sequence", type=int, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    prepare(args.catalog, args.assets, args.signing_key, args.sequence, args.output)
