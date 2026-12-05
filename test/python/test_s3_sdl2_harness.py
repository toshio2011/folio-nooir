from __future__ import annotations

from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

from run_classic_sdl2_reader_smoke import configured_simulator_pin


class S3Sdl2HarnessTest(unittest.TestCase):
    def test_reported_simulator_pin_matches_each_platformio_profile(self) -> None:
        expected = "20ded4de6e6573f03b53f60b88e08b4c1059ce4d"
        for picco in (False, True):
            with self.subTest(picco=picco):
                self.assertEqual(configured_simulator_pin(picco), expected)


if __name__ == "__main__":
    unittest.main()
