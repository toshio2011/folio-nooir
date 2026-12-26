#!/usr/bin/env python3
"""Matched, disposable SDL2 runtime comparison for the official 1.6.7/1.6.8 X4 profiles.

The runner measures host-observed input-to-visible-screen response. Book-open
response ends when the synthetic CLOUDSMOKE page marker is OCR-visible; other UI
operations end at the first changed screen. The same binary, fixture bytes,
settings, Xvfb size, polling interval, and harness are used for both sources.
These values are SDL2 host-simulator measurements, never hardware timings.
"""

from __future__ import annotations

import argparse
import csv
import hashlib
import os
import re
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path

POLL_SECONDS = 0.05
MIN_CHANGED_PIXELS = 500
FORMATS = ("EPUB", "TXT", "CBZ", "XTC", "XTCH")


def run(args: list[str], *, check: bool = True, capture: bool = False):
    return subprocess.run(args, check=check, text=True, capture_output=capture)


def image(path: Path, window: str) -> None:
    raw = path.with_suffix(".xwd")
    run(["xwd", "-silent", "-id", window, "-out", str(raw)])
    run(["convert", str(raw), str(path)])
    raw.unlink(missing_ok=True)


def pixel_delta(before: Path, after: Path) -> int:
    result = run(["compare", "-metric", "AE", str(before), str(after), "null:"], check=False, capture=True)
    text = (result.stderr or result.stdout).strip().split()[0] if (result.stderr or result.stdout).strip() else "0"
    try:
        return int(float(text))
    except ValueError:
        return 0


def rss_kib(pid: int) -> int:
    result = run(["ps", "-o", "rss=", "-p", str(pid)], check=False, capture=True)
    try:
        return int(result.stdout.strip())
    except ValueError:
        return 0


def ocr(path: Path) -> str:
    return run(["tesseract", str(path), "stdout", "--psm", "6"], check=False, capture=True).stdout


class Session:
    def __init__(self, label: str, root: Path, fixtures: Path, result_root: Path):
        self.label = label
        self.root = root
        self.fixtures = fixtures
        self.out = result_root / label
        if self.out.exists():
            raise RuntimeError(f"refusing to overwrite {self.out}")
        self.out.mkdir(parents=True)
        self.sd = self.out / "sd-root"
        shutil.copytree(fixtures, self.sd)
        cp = self.sd / "books/.crosspoint"
        cp.mkdir(parents=True, exist_ok=True)
        # Shared compatibility settings: 14 pt bitmap/default family and all
        # presentation options held constant. 168 acknowledges What's New on
        # both baseline (older than 168) and candidate.
        (cp / "settings.json").write_text(
            '{"fontFamily":0,"fontSize":1,"sleepScreen":0,"sleepTimeoutMinutes":10,'
            '"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,'
            '"uiTheme":4,"recentBookLayout":4,"finishedBookLayout":4,'
            '"spineDecorationStyle":3,"readerDarkMode":0,"readerStatusBarTop":0,'
            '"readerStatusBarBottom":1,"sdFontFamilyName":"NotoSerif"}\n', encoding="utf-8")
        (cp / "state.json").write_text('{"whatsNewVersion":168}\n', encoding="utf-8")
        program = root / ".pio/build/simulator_x4/program"
        if not program.is_file():
            raise RuntimeError(f"missing built simulator: {program}")
        self.log = (self.out / "simulator.log").open("w", encoding="utf-8")
        env = os.environ.copy()
        env["CROSSPOINT_SIM_SD"] = str(self.sd / "books")
        env["CROSSINK_LANGUAGE_FLASH"] = str(self.out / "asset-flash.bin")
        started = time.monotonic_ns()
        self.proc = subprocess.Popen([str(program)], cwd=root, env=env, stdout=self.log, stderr=subprocess.STDOUT)
        deadline = time.monotonic() + 15
        window = ""
        while time.monotonic() < deadline:
            if self.proc.poll() is not None:
                raise RuntimeError(f"{label} simulator exited during startup; see {self.out/'simulator.log'}")
            found = run(["xdotool", "search", "--onlyvisible", "--pid", str(self.proc.pid)], check=False, capture=True).stdout.strip()
            if not found:
                found = run(["xdotool", "search", "--onlyvisible", "--name", "^Simulator - XTEINK X4$"], check=False, capture=True).stdout.strip()
            if found:
                window = found.splitlines()[0]
                break
            time.sleep(0.05)
        if not window:
            raise RuntimeError(f"{label} simulator did not create its SDL window")
        self.window = window
        self.metrics: list[dict[str, object]] = []
        self.peak_rss = rss_kib(self.proc.pid)
        self.post_workload_rss = self.peak_rss
        self.startup_ms = (time.monotonic_ns() - started) / 1_000_000
        self.current = self.out / "screen-home.png"
        time.sleep(2.0)
        image(self.current, self.window)
        self.sample_memory()

    def sample_memory(self) -> int:
        value = rss_kib(self.proc.pid)
        self.peak_rss = max(self.peak_rss, value)
        return value

    def action(self, category: str, label: str, key: str, *, expected_text: str = "") -> float:
        before = self.out / f"before-{len(self.metrics):03d}.png"
        shutil.copyfile(self.current, before)
        self.sample_memory()
        start = time.monotonic_ns()
        run(["xdotool", "windowfocus", "--sync", self.window])
        run(["xdotool", "key", "--clearmodifiers", "--delay", "8", key])
        deadline = time.monotonic() + 45
        frame = self.out / f"screen-{len(self.metrics):03d}.png"
        delta = 0
        marker = ""
        expected = re.sub(r"[^A-Z0-9]", "", expected_text.upper())
        while time.monotonic() < deadline:
            image(frame, self.window)
            self.sample_memory()
            delta = pixel_delta(before, frame)
            if delta >= MIN_CHANGED_PIXELS:
                if expected_text:
                    marker = ocr(frame)
                    if expected not in re.sub(r"[^A-Z0-9]", "", marker.upper()):
                        time.sleep(POLL_SECONDS)
                        continue
                break
            time.sleep(POLL_SECONDS)
        if delta < MIN_CHANGED_PIXELS or (expected_text and expected not in re.sub(r"[^A-Z0-9]", "", marker.upper())):
            raise RuntimeError(f"{label}: no accepted visual transition; simulator trace: {self.out/'simulator.log'}")
        elapsed_ms = (time.monotonic_ns() - start) / 1_000_000
        self.metrics.append({"category": category, "operation": label, "input_to_visible_ms": f"{elapsed_ms:.2f}",
                             "pixels_changed": delta, "process_rss_kib": self.sample_memory()})
        self.current = frame
        return elapsed_ms

    def selected_row(self) -> int:
        helper = self.root / "scripts/cloud/detect_simulator_library_selection.py"
        return int(run([sys.executable, str(helper), str(self.current)], capture=True).stdout.strip())

    def select_row(self, target: int, round_no: int) -> None:
        for _ in range(10):
            row = self.selected_row()
            if row == target:
                return
            self.action("library-navigation", f"round{round_no}-select-row-{target}-from-{row}", "Down" if row < target else "Up")
        raise RuntimeError(f"could not select Library row {target}")

    def write_report(self, source_sha: str, simulator_sha: str) -> None:
        self.post_workload_rss = self.sample_memory()
        with (self.out / "performance.csv").open("w", newline="", encoding="utf-8") as stream:
            writer = csv.DictWriter(stream, fieldnames=("category", "operation", "input_to_visible_ms", "pixels_changed", "process_rss_kib"))
            writer.writeheader()
            writer.writerows(self.metrics)
        (self.out / "report.txt").write_text(
            f"source={source_sha}\nsimulator={simulator_sha}\nprofile=simulator_x4\n"
            f"measurement=SDL2 host simulator, same Xvfb/fixtures/settings/harness; not device timing\n"
            "cold_open=first open for each format after a fresh simulator process; host page cache is not purged\n"
            "warm_open=second open of the same five fixtures in the same simulator process\n"
            f"startup_to_window_ms={self.startup_ms:.2f}\npeak_process_rss_kib={self.peak_rss}\n"
            f"rss_metric=Linux host process RSS, not ESP internal heap or PSRAM\n"
            f"poll_interval_ms={POLL_SECONDS*1000:.0f}\nminimum_pixel_delta={MIN_CHANGED_PIXELS}\n"
            "book_open_completion=first OCR-visible CLOUDSMOKE marker (observer upper bound)\n"
            "page_turn_completion=first changed screen; original simulator regression separately checks page markers\n"
            f"operations={len(self.metrics)}\n", encoding="utf-8")

    def close(self) -> None:
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=5)
        self.log.close()


def tree_hash(root: Path) -> str:
    h = hashlib.sha256()
    for p in sorted(root.rglob("*")):
        if p.is_file():
            h.update(p.relative_to(root).as_posix().encode() + b"\0")
            h.update(hashlib.sha256(p.read_bytes()).digest())
    return h.hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--candidate", type=Path, required=True)
    parser.add_argument("--baseline-sha", required=True)
    parser.add_argument("--candidate-sha", required=True)
    parser.add_argument("--simulator-sha", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output
    if output.exists():
        raise RuntimeError(f"refusing to overwrite {output}")
    output.mkdir(parents=True)
    fixture_source = args.candidate / "scripts/cloud/create_simulator_fixtures.py"
    fixture_root = output / "shared-fixtures"
    fixture_root.mkdir()
    run([sys.executable, str(fixture_source), str(fixture_root)])
    # Use the same authentic 14 pt Noto Serif CPFONT pack on both releases.
    # This controls for the compact 1.6.8 built-in fallback after font
    # externalization without changing either binary or installation flow.
    font_source = args.candidate / "resources/fonts/bitmap/NotoSerif/NotoSerif_14.cpfont"
    if not font_source.is_file():
        raise RuntimeError(f"missing reviewed common font fixture: {font_source}")
    font_target = fixture_root / "books/.fonts/NotoSerif/NotoSerif_14.cpfont"
    font_target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(font_source, font_target)
    fixture_hash = tree_hash(fixture_root)
    sessions: list[Session] = []
    try:
        for label, root, source_sha in (("baseline", args.baseline, args.baseline_sha), ("candidate", args.candidate, args.candidate_sha)):
            session = Session(label, root, fixture_root, output)
            sessions.append(session)
            session.metrics.append({"category": "startup", "operation": "process-to-window", "input_to_visible_ms": f"{session.startup_ms:.2f}", "pixels_changed": "", "process_rss_kib": session.sample_memory()})
            session.action("library-navigation", "home-to-library", "Left")
            for round_no in range(1, 3):
                if round_no > 1:
                    session.action("library-navigation", f"round{round_no}-home-to-library", "Left")
                for index, fmt in enumerate(FORMATS, start=1):
                    session.select_row(index, round_no)
                    session.action("cold-book-open" if round_no == 1 else "warm-book-open",
                                   f"round{round_no}-{fmt}-open", "Return", expected_text="CLOUDSMOKE")
                    next_marker = {"EPUB": "PAGE5", "TXT": "SECTION5", "CBZ": "PAGE", "XTC": "PAGE", "XTCH": "PAGE"}[fmt]
                    previous_marker = {"EPUB": "PAGE1", "TXT": "SECTION1", "CBZ": "CLOUDSMOKE", "XTC": "CLOUDSMOKE", "XTCH": "CLOUDSMOKE"}[fmt]
                    session.action("page-turn", f"round{round_no}-{fmt}-next", "Down", expected_text=next_marker)
                    session.action("page-turn", f"round{round_no}-{fmt}-previous", "Up", expected_text=previous_marker)
                    session.action("reader-exit", f"round{round_no}-{fmt}-exit", "Escape")
                    if fmt != FORMATS[-1] or round_no != 2:
                        session.action("library-navigation", f"round{round_no}-to-library-after-{fmt}", "Left")
            session.write_report(source_sha, args.simulator_sha)
            session.close()
        (output / "source-fixture-metadata.txt").write_text(
            f"baseline_source={args.baseline_sha}\ncandidate_source={args.candidate_sha}\n"
            f"simulator_source={args.simulator_sha}\n"
            f"fixture_generator_source={args.candidate_sha}\nfixture_tree_sha256={fixture_hash}\n"
            f"shared_noto_serif_cpfont_sha256={hashlib.sha256(font_target.read_bytes()).hexdigest()}\n"
            "candidate and baseline used the same fixture tree, same font bytes, same copied harness, and identical settings\n",
            encoding="utf-8")
        baseline = sessions[0]
        candidate = sessions[1]
        summary = [
            "category,samples,baseline_median_ms,candidate_median_ms,change_percent",
        ]
        categories = sorted({str(row["category"]) for row in baseline.metrics} |
                            {str(row["category"]) for row in candidate.metrics})
        for category in categories:
            left = [float(row["input_to_visible_ms"]) for row in baseline.metrics if row["category"] == category]
            right = [float(row["input_to_visible_ms"]) for row in candidate.metrics if row["category"] == category]
            if not left or not right:
                raise RuntimeError(f"missing matched measurements for category {category}")
            left_median, right_median = statistics.median(left), statistics.median(right)
            change = ((right_median - left_median) / left_median * 100.0) if left_median else 0.0
            summary.append(f"{category},{min(len(left), len(right))},{left_median:.2f},{right_median:.2f},{change:.2f}")
        (output / "comparison.csv").write_text("\n".join(summary) + "\n", encoding="utf-8")
        (output / "memory-comparison.txt").write_text(
            "metric,baseline,candidate,units\n"
            f"peak_process_rss,{baseline.peak_rss},{candidate.peak_rss},KiB\n"
            f"post_workload_process_rss,{baseline.post_workload_rss},{candidate.post_workload_rss},KiB\n"
            "These are Linux SDL2 simulator process measurements; they are not firmware internal heap or PSRAM.\n",
            encoding="utf-8")
        return 0
    finally:
        for session in sessions:
            session.close()


if __name__ == "__main__":
    raise SystemExit(main())
