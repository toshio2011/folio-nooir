#!/usr/bin/env python3
import hashlib
import json
import subprocess
import sys
import tempfile
import unittest
from io import BytesIO
from pathlib import Path

from fontTools.ttLib import TTFont

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from prepare_signed_resource_catalog import prepare  # noqa: E402


ROOT = Path(__file__).resolve().parents[2]
FAMILIES = {
    "lexend-deca": ("Lexend Deca", "LexendDeca", {
        "regular": "lexenddeca_regular.ttf", "bold": "lexenddeca_bold.ttf",
        "italic": "lexenddeca_italic.ttf", "bold-italic": "lexenddeca_bolditalic.ttf",
    }),
    "bitter": ("Bitter", "Bitter", {
        "regular": "bitter_regular.ttf", "bold": "bitter_bold.ttf",
        "italic": "bitter_italic.ttf", "bold-italic": "bitter_bolditalic.ttf",
    }),
    "noto-serif": ("Noto Serif", "NotoSerif", {
        "regular": "NotoSerif-Regular.ttf", "bold": "NotoSerif-Bold.ttf",
        "italic": "NotoSerif-Italic.ttf", "bold-italic": "NotoSerif-BoldItalic.ttf",
    }),
}
STYLE_MASK = {"regular": 1, "bold": 2, "italic": 4, "bold-italic": 8}


class NativeFontCatalogSignerTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.assets = self.root / "assets"
        self.assets.mkdir()
        self.key = self.root / "disposable-font-test-key.pem"
        subprocess.run([
            "openssl", "genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-out", str(self.key),
        ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        (self.assets / "sources.json").write_text("{}\n", encoding="ascii")
        (self.assets / "notices.json").write_text("{}\n", encoding="ascii")

    def tearDown(self):
        self.temp.cleanup()

    def make_catalog(self, replacements=None):
        replacements = replacements or {}
        entries = []
        for family_id, (display, directory, faces) in FAMILIES.items():
            for style, filename in faces.items():
                code = f"{family_id}-{style}"
                original = ROOT / "resources/fonts/native" / directory / filename
                data = replacements.get(code, original.read_bytes())
                digest = hashlib.sha256(data).hexdigest()
                (self.assets / f"{digest}.ttf").write_bytes(data)
                entries.append({
                    "code": code, "name": display, "version": "1.0.0", "assetFormat": "ttf",
                    "license": "OFL-1.1", "devices": 28, "bytes": len(data), "sha256": digest,
                    "minPointSize": 8, "maxPointSize": 22, "styleMask": STYLE_MASK[style],
                })
        return {
            "schema": 2, "kind": "native-font", "channel": "stable",
            "revision": "d47c2952ae49b0d46b60775ef92dc117881ecba0", "format": 1,
            "requires": 0, "notices": "notices.json", "sources": "sources.json",
            "firmware": "1.6.8-dev", "entries": entries,
        }

    def write_catalog(self, catalog):
        path = self.root / "native-font.json"
        path.write_text(json.dumps(catalog, separators=(",", ":")), encoding="ascii")
        return path

    def test_accepts_reviewed_families_and_all_four_real_face_styles(self):
        catalog = self.write_catalog(self.make_catalog())
        prepare(catalog, self.assets, self.key, 1, self.root / "signed")

    def test_rejects_catalog_family_weight_or_italic_metadata_mismatch(self):
        mutations = {
            "noto-serif-regular": ("family", lambda font: [
                setattr(record, "string", "Wrong Family".encode("utf-16-be"))
                for record in font["name"].names if record.nameID in (1, 16)
            ]),
            "bitter-bold": ("weight", lambda font: setattr(font["OS/2"], "usWeightClass", 400)),
            "lexend-deca-italic": ("italic", lambda font: setattr(font["post"], "italicAngle", 0)),
        }
        for code, (reason, mutate) in mutations.items():
            with self.subTest(reason=reason):
                source = self.make_catalog()
                target_entry = next(row for row in source["entries"] if row["code"] == code)
                original = self.assets / f"{target_entry['sha256']}.ttf"
                font = TTFont(original)
                mutate(font)
                output = BytesIO()
                font.save(output)
                font.close()
                catalog = self.write_catalog(self.make_catalog({code: output.getvalue()}))
                with self.assertRaisesRegex(ValueError, "metadata does not match catalog"):
                    prepare(catalog, self.assets, self.key, 1, self.root / f"signed-{reason}")

    def test_rejects_catalog_family_label_that_disagrees_with_face_code(self):
        catalog_value = self.make_catalog()
        catalog_value["entries"][0]["name"] = "Bitter"
        catalog = self.write_catalog(catalog_value)
        with self.assertRaisesRegex(ValueError, "catalog family label does not match face code"):
            prepare(catalog, self.assets, self.key, 1, self.root / "signed-wrong-catalog-family")


if __name__ == "__main__":
    unittest.main()
