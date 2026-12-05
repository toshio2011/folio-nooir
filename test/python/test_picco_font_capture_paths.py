from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

from run_picco_qemu_publisher_font_staging import rendered_page_captures


class PiccoPublisherFontCapturePathTest(unittest.TestCase):
    def test_uses_pinned_qemu_png_shot_directory(self):
        with tempfile.TemporaryDirectory() as temporary:
            guest = Path(temporary)
            shots = guest / "shots"
            shots.mkdir()
            (shots / "publisher-font-page-1.png").write_bytes(b"page one")
            (shots / "publisher-font-page-2.png").write_bytes(b"page two")
            stale = guest / "screenshots"
            stale.mkdir()
            (stale / "publisher-font-page-1.bmp").write_bytes(b"obsolete path")

            captures = rendered_page_captures(guest)

            self.assertEqual(
                [capture.name for capture in captures],
                ["publisher-font-page-1.png", "publisher-font-page-2.png"],
            )


if __name__ == "__main__":
    unittest.main()
