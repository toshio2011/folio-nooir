import hashlib
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]


class FreeInkPatchContract(unittest.TestCase):
    def test_pinned_patch_digest_and_hook(self):
        expected = "e30fbecc7b58f8ab250375839d06741abb3d4a4cc10fc39f2690918c11cb6fa5"
        patch = ROOT / "patches/freeink-sdk/nooir-1.6.7_20261120_04.patch"
        hook = (ROOT / "scripts/apply_nooir_freeink_patch.py").read_text(encoding="utf-8")
        setup = (ROOT / "scripts/cloud/setup_folio_nooir_cloud.sh").read_text(encoding="utf-8")
        archive = (ROOT / "scripts/cloud/archive_folio_c3_candidate.py").read_text(encoding="utf-8")
        digest = hashlib.sha256(patch.read_bytes()).hexdigest()
        self.assertEqual(digest, expected)
        self.assertIn("958720659ea289ae325e83db20049d0ea844800d", hook)
        self.assertIn(expected, hook)
        self.assertIn(expected, setup)
        self.assertIn(expected, archive)

    def test_hook_is_registered_before_compilation_scripts(self):
        config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        self.assertIn("pre:scripts/apply_nooir_freeink_patch.py", config)
        self.assertLess(config.index("pre:scripts/apply_nooir_freeink_patch.py"),
                        config.index("pre:scripts/patch_sdfat_alloc_hint.py"))
