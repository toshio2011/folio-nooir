"""Select publishable payloads from Nooir's checked-in resource inventory."""

import hashlib
import json
import struct
import zlib
from pathlib import Path


INVENTORY = "catalogs/review/inventory.json"
EXTRA = "candidate-review/crossink-hyphenation-extra-d53849e1/upstream/assets/hyphenation-extra"


def digest(data):
    return hashlib.sha256(data).hexdigest()


def bitmap_style_mask(payload):
    if payload[:10] != b"CPFONT\0\0\x04\0" or len(payload) < 32:
        raise ValueError("expected CPFONT v4")
    count = payload[12]
    if not 1 <= count <= 4 or len(payload) < 32 + 32 * count:
        raise ValueError("invalid CPFONT style table")
    styles = [payload[32 + 32 * i] for i in range(count)]
    if len(set(styles)) != count or min(styles) != 0 or max(styles) > 3:
        raise ValueError("invalid CPFONT style identities")
    return sum(1 << style for style in styles)


def stage_inventory(source_root: Path, put, version: str):
    """Return signed-catalog entries plus a separate manual distribution index."""
    root = source_root / "resources"
    inventory = json.loads((root / INVENTORY).read_bytes())["entries"]
    extra = root / EXTRA
    pattern_index = json.loads((extra / "packs.json").read_bytes())
    bitmap_entries, bitmap_sources, manual = [], [], []
    notices = {}
    families = {}
    staged_notices = set()

    def copy_notice(source: Path, base: str):
        # Namespace by repository-relative source to preserve colliding OFL filenames.
        name = source.relative_to(source_root).as_posix()
        data = source.read_bytes()
        target = f"{base}/{name}"
        if target not in staged_notices:
            put(target, data)
            staged_notices.add(target)
        return target, digest(data)

    for row in inventory:
        kind = row["kind"]
        code = row.get("code")
        if kind not in {"bitmap-font", "native-font"} and not (
            kind == "hyphenation" and row.get("sourceRevision") == "d53849e1c620b7d600d9fe02b544fdf1534d4f51"
        ):
            continue
        payload = (root / row["path"]).read_bytes()
        if len(payload) != row["bytes"] or digest(payload) != row["sha256"]:
            raise ValueError(f"canonical payload differs from inventory: {row['path']}")
        if kind == "bitmap-font":
            family = row["family"]
            size = row["pointSize"]
            style_mask = bitmap_style_mask(payload)
            key = family, size
            if key in families or not 8 <= size <= 22:
                raise ValueError(f"duplicate or unsupported font size: {key}")
            families[key] = style_mask
            license_paths = [root / "fonts/bitmap/LICENSE"]
            if family == "LexendDeca":
                license_paths = [
                    root / "fonts/bitmap/LexendDeca/OFL.txt",
                    source_root / "lib/EpdFont/builtinFonts/source/NotoSans/OFL.txt",
                ]
            refs = {}
            for path in license_paths:
                name, sha = copy_notice(path, "firmware-provisioning/bitmap-font/assets")
                refs[name.removeprefix("firmware-provisioning/bitmap-font/assets/")] = sha
            notices.update(refs)
            bitmap_sources.append(dict(row, notices=refs))
            bitmap_entries.append({
                "code": family, "name": family, "version": version, "assetFormat": "cpfont-v4",
                "license": "OFL-1.1", "devices": 3, "bytes": len(payload), "sha256": row["sha256"],
                "pointSize": size, "styleMask": style_mask,
            })
            put(f"firmware-provisioning/bitmap-font/assets/{row['sha256']}.cpfont", payload)
            continue

        base = "manual-provisioning"
        if kind == "native-font":
            if payload[:4] not in (b"\x00\x01\x00\x00", b"true"):
                raise ValueError(f"not a TrueType font: {row['path']}")
            sources = [root / Path(row["path"]).parent / "OFL.txt"]
            extension = ".ttf"
        else:
            source = pattern_index["packs"][code]
            for name, sha in source["sha256"].items():
                if digest((extra / name).read_bytes()) != sha:
                    raise ValueError(f"upstream pattern or trie hash mismatch: {name}")
            header = struct.Struct("<4sB2sBBBHIII")
            magic, pack_version, pack_code, left, right, reserved, padding, root_offset, length, crc = header.unpack_from(payload)
            trie = (extra / f"tries/{code}.bin").read_bytes()
            content = payload[header.size:]
            if ((magic, pack_version, pack_code, left, right, reserved, padding) != (b"CPHY", 1, code.encode(), 2, 2, 0, 0)
                    or length != len(content) or len(payload) > 256 * 1024 or root_offset >= length
                    or root_offset != int.from_bytes(trie[:4], "big") - 4 or zlib.crc32(content) != crc
                    or content != trie[4:]):
                raise ValueError(f"invalid or mismatched CPHY wrapper: {row['path']}")
            sources = [extra / source["pattern"], extra / "README.md", extra / "packs.json"]
            sources.extend(sorted((extra / "licenses").glob("*.txt")))
            sources.extend(sorted((extra.parent / "hyphenation").glob("LICENSE-*")))
            extension = ".cphyph"
        refs = dict(copy_notice(path, base) for path in sources)
        asset = f"{base}/assets/{row['sha256']}{extension}"
        put(asset, payload)
        manual.append(dict(row, asset=asset, notices=refs, delivery="manual",
                           **({"variant": "school", "replaces": "fi"} if code == "fi" else {})))

    # Every authenticated bitmap family uses one style mask across its sizes.
    for family in {family for family, _ in families}:
        if len({mask for (name, _), mask in families.items() if name == family}) != 1:
            raise ValueError(f"bitmap style coverage differs across sizes: {family}")
    return bitmap_entries, bitmap_sources, notices, manual
