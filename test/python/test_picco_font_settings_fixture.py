from __future__ import annotations

import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

from picco_font_settings_fixture import make_settings, require_semantic_settings_load
from run_picco_qemu_native_font_endurance import (
    FIRST_OPEN_TOUCH,
    RECENT_REOPEN_TOUCH,
    analyze_reader_log,
    build_endurance_steps,
    write_reader_fixture,
)
from run_picco_qemu_publisher_font_staging import (
    book_settings_path,
    inspect_fat_mirrors,
    require_publisher_font_loaded,
)


class PiccoFontSettingsFixtureTest(unittest.TestCase):
    def test_reader_metrics_use_current_exit_and_tiled_render_diagnostics(self) -> None:
        log = "\n".join([
            "[1] [DBG] [ACT] Entering activity: EpubReader",
            "[2] [INF] [NATFONT] Loaded scalable family=DejaVuSans",
            "[3] [DBG] [ERS] Page render (tiled): total=1492ms",
            "[4] [INF] [MEM] reader_exit stage=pressure_state_reset scan_capacity=17 free=220000 largest=163000",
            "[5] [DBG] [ACT] Exiting activity: EpubReader",
            "[6] [INF] [NATFONT] glyph_cache bytes=65536 slots=64 occupied=2 hits=8 misses=2 inserts=2 evictions=0",
        ])
        metrics = analyze_reader_log(log, "DejaVuSans")
        self.assertEqual(metrics["reader_entries"], 1)
        self.assertEqual(metrics["reader_exits"], 1)
        self.assertEqual(metrics["native_family_loads"], 1)
        self.assertEqual(metrics["page_render_completions"], 1)
        self.assertEqual(metrics["page_render_latency_ms"], [1492])
        self.assertEqual(metrics["reader_exit_internal_heap_samples"], [
            {"free_internal": 220000, "largest_internal_block": 163000}
        ])
        self.assertEqual(len(metrics["glyph_cache_reports"]), 1)

    def test_seed_matches_settings_persistence_valid_legacy_shape(self) -> None:
        fixture_path = ROOT / "test/settings_persistence/fixtures/semantic-valid-reader-settings.json"
        fixture = json.loads(fixture_path.read_text(encoding="utf-8"))
        accepted = (ROOT / "test/settings_persistence/SettingsPersistenceTest.cpp").read_text(encoding="utf-8")
        serialized = json.dumps(fixture, separators=(",", ":")).replace('"', r'\"')
        self.assertIn(serialized, accepted)
        self.assertEqual(
            fixture,
            {
                "fontFamily": 1,
                "fontSize": 2,
                "sleepScreen": 3,
                "sleepTimeout": 2,
                "orientation": 0,
                "fadingFix": 1,
            },
        )

    def test_publisher_settings_keep_semantic_identities_and_target_family(self) -> None:
        settings = make_settings(fontSize=2, epubPublisherFontFamilyId=6035161470292067592)
        self.assertEqual(settings["epubPublisherFontFamilyId"], 6035161470292067592)
        self.assertEqual(settings["fontSize"], 2)
        for key in ("fontFamily", "sleepScreen", "sleepTimeout", "orientation", "fadingFix"):
            self.assertIn(key, settings)

    def test_sd_font_settings_keep_semantic_identities_and_selected_family(self) -> None:
        settings = make_settings(fontSize=2, sdFontFamilyName="DejaVuSans")
        self.assertEqual(settings["sdFontFamilyName"], "DejaVuSans")
        self.assertEqual(settings["fontSize"], 2)
        for key in ("fontFamily", "sleepScreen", "sleepTimeout", "orientation", "fadingFix"):
            self.assertIn(key, settings)

    def test_settings_log_must_report_successful_semantic_validation(self) -> None:
        require_semantic_settings_load(
            "settings_candidate=main exists=1 read=1 parse=1 validation=1\n"
            "Settings loaded from file publisher_font_family_id=123"
        )

    def test_settings_log_rejects_missing_validation_or_default_fallback(self) -> None:
        with self.assertRaisesRegex(RuntimeError, "semantic validation"):
            require_semantic_settings_load("Settings loaded from file publisher_font_family_id=123")
        with self.assertRaisesRegex(RuntimeError, "fell back"):
            require_semantic_settings_load(
                "settings_candidate=main exists=0 read=0 parse=0 validation=0\n"
                "settings_source=defaults"
            )

    def test_publisher_font_selection_allows_expected_default_before_choice(self) -> None:
        require_publisher_font_loaded(
            "Reader publisher font selection is disabled\nLoaded publisher family=123", 123
        )

    def test_publisher_font_selection_requires_successful_load_after_choice(self) -> None:
        with self.assertRaisesRegex(RuntimeError, "was not loaded"):
            require_publisher_font_loaded("Reader publisher font selection is disabled", 123)
        with self.assertRaisesRegex(RuntimeError, "became disabled"):
            require_publisher_font_loaded(
                "Loaded publisher family=123\nReader publisher font selection is disabled", 123
            )
        with self.assertRaisesRegex(RuntimeError, "became unavailable"):
            require_publisher_font_loaded(
                "Loaded publisher family=123\nReader publisher selection unavailable id=123", 123
            )

    def test_native_reader_fixture_is_a_multipage_epub(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            path = Path(temp_dir) / "reader.epub"
            write_reader_fixture(path)
            with zipfile.ZipFile(path) as archive:
                self.assertEqual(archive.read("mimetype"), b"application/epub+zip")
                chapter = archive.read("EPUB/chapter.xhtml")
                self.assertGreaterEqual(chapter.count(b"<p>"), 1200)
                self.assertGreaterEqual(path.stat().st_size, 500_000)

    def test_endurance_advances_partial_pages_before_long_session(self) -> None:
        steps = build_endurance_steps("DejaVuSans")
        self.assertEqual(steps[0], "heap-on-log:reader-exit=stage=pressure_state_reset")
        first_render = steps.index("wait-log:Page render")
        first_turn = steps.index("press:down")
        self.assertLess(first_render, first_turn)
        self.assertEqual(steps[first_turn + 1], "wait-log:Page render")
        self.assertEqual([step for step in steps if step.startswith("repeat:")], ["repeat:1", "repeat:31"])
        self.assertEqual(sum(int(step.partition(":")[2]) for step in steps if step.startswith("repeat:")), 32)
        warmup = steps.index("repeat:1")
        warmup_end = steps.index("end", warmup)
        warmup_steps = steps[warmup:warmup_end]
        section_ready = warmup_steps.index("wait-log:section_build_complete")
        warmup_turn = warmup_steps.index("press:down")
        warmup_render = warmup_steps.index("wait-log:Page render", warmup_turn)
        self.assertLess(section_ready, warmup_turn)
        self.assertLess(warmup_turn, warmup_render)
        self.assertEqual(warmup_steps[warmup_turn + 1], warmup_steps[warmup_render])
        repeat = steps.index("repeat:31")
        repeat_end = steps.index("end", repeat)
        repeated_steps = steps[repeat:repeat_end]
        self.assertNotIn("wait-log:section_build_complete", repeated_steps)
        repeat_page_turn = repeated_steps.index("press:down")
        repeat_page_render = repeated_steps.index("wait-log:Page render", repeat_page_turn)
        self.assertLess(repeat_page_turn, repeat_page_render)
        self.assertEqual(repeated_steps[repeat_page_turn + 1], repeated_steps[repeat_page_render])
        self.assertEqual(steps.count("expect-log:Entering activity: RecentBooks"), 3)
        self.assertNotIn("SHELF stage=onEnter_ready", steps)
        # Initial open is from FolioLibrary. On return, RecentBooks exposes a
        # featured-cover panel and a separate grid; only the grid card is a
        # book-selection hitbox in this default 4x2 layout.
        first_open = steps.index("touch:120,330:500")
        repeat_reopen = repeated_steps.index(RECENT_REOPEN_TOUCH)
        repeat_reader_entry = repeated_steps.index("wait-log:Entering activity: EpubReader", repeat_reopen)
        self.assertLess(repeat_reopen, repeat_page_turn)
        self.assertLess(repeat_reopen, repeat_reader_entry)
        self.assertEqual(steps[first_open], FIRST_OPEN_TOUCH)
        self.assertNotEqual(FIRST_OPEN_TOUCH, RECENT_REOPEN_TOUCH)
        self.assertNotIn("wait-log:SHELF render_ready .*reason=selection", steps)
        self.assertNotIn("wait-log:Entering activity: RecentBooks", steps)

    def test_publisher_chooser_smoke_uses_shared_profile_and_cold_restart(self) -> None:
        source = (ROOT / "scripts/run_picco_qemu_publisher_font_staging.py").read_text(encoding="utf-8")
        self.assertEqual(source.count("heap-on-log:publisher-reader-exit=stage=pressure_state_reset"), 2)
        chooser_open = source.index('"wait-log:Entering activity: EpubPublisherFontChooser"')
        chooser_selection = source.index('"touch:240,450:300"', chooser_open)
        selected_family = source.index('f"wait-log:Loaded publisher family={selected_id}"', chooser_selection)
        cold_steps_start = source.index("cold_steps = [", selected_family)
        cold_restart = source.index('"guest-cold-restart"', cold_steps_start)
        profile_readback = source.index('"reader-book-settings-roundtrip.json"', cold_restart)
        cold_steps_end = source.index("cold_steps_path", cold_steps_start)
        cold_steps = source[cold_steps_start:cold_steps_end]
        self.assertLess(chooser_open, chooser_selection)
        self.assertLess(chooser_selection, selected_family)
        self.assertIn('"swipe:270,32,270,330:500"', source)
        self.assertIn('"touch:270,245:300"', source)
        self.assertNotIn('"press:confirm"', source)
        self.assertLess(selected_family, cold_steps_start)
        self.assertLess(cold_restart, profile_readback)
        self.assertIn('"wait-log:Page render"', cold_steps)
        self.assertNotIn("reader_quiescent", cold_steps)
        self.assertIn('"schema") != 1', source)
        self.assertIn('"epubPublisherFontFamilyId") != selected_id', source)

    def test_fat_mirror_inspection_is_read_only_and_reports_differences(self) -> None:
        with tempfile.TemporaryDirectory() as temp_dir:
            card = Path(temp_dir) / "card.img"
            boot = bytearray(512)
            boot[11:13] = (512).to_bytes(2, "little")
            boot[14:16] = (2).to_bytes(2, "little")
            boot[16] = 2
            boot[22:24] = (2).to_bytes(2, "little")
            mbr = bytearray(512)
            entry = 446
            mbr[entry + 4] = 0x0C
            mbr[entry + 8:entry + 12] = (1).to_bytes(4, "little")
            mbr[entry + 12:entry + 16] = (7).to_bytes(4, "little")
            mbr[510:512] = b"\x55\xaa"
            card.write_bytes(mbr + boot + bytes(512) + bytes(1024) + bytes(1024) + bytes(512))
            before = card.read_bytes()

            healthy = inspect_fat_mirrors(card)
            self.assertTrue(healthy["matches"])
            self.assertEqual(card.read_bytes(), before)

            with card.open("r+b") as image:
                image.seek(512 + 2 * 512 + 2 * 512 + 3)
                image.write(b"\x01")
            damaged = inspect_fat_mirrors(card)
            self.assertFalse(damaged["matches"])
            mirror = damaged["mirrors"][0]
            self.assertEqual(mirror["mismatched_bytes"], 1)
            self.assertEqual(mirror["first_differences"][0]["offset"], 3)

    def test_cold_restart_waits_for_render_without_ble_quiescent_marker(self) -> None:
        source = (ROOT / "scripts/run_picco_qemu_publisher_font_staging.py").read_text(encoding="utf-8")
        cold_steps = source.split("cold_steps = [", 1)[1].split("]", 1)[0]
        page_render = cold_steps.index('"wait-log:Page render"')
        settle = cold_steps.index('"wait:2"', page_render)
        heap_capture = cold_steps.index('"heap:publisher-font-cold-restart-page"', settle)
        exit_swipe = cold_steps.index('"swipe:240,760,240,360:500"', heap_capture)
        self.assertNotIn("reader_quiescent reason=render_complete", cold_steps)
        self.assertLess(page_render, settle)
        self.assertLess(settle, heap_capture)
        self.assertLess(heap_capture, exit_swipe)

    def test_shared_book_settings_path_matches_fnv1a_contract(self) -> None:
        self.assertEqual(
            book_settings_path("/000-publisher-font-fixture.epub"),
            "/.crosspoint/reader-books/98cd97c7424fe1b5.json",
        )


if __name__ == "__main__":
    unittest.main()
