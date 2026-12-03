#!/usr/bin/env python3
"""Exercise Pro Reader touch settings, EPUB reflow, and cold-restart recovery."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from datetime import datetime, timezone

from PIL import Image

from qemu_xdg import configure as configure_qemu_xdg


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
DEFAULT_BUILD = ROOT / ".pio/build/nooir167_x4pro_ble_exp"
EPUB = ROOT / "tools/simulator-launchers/seed-books/001-archive.epub"
EXPECTED_FIRMWARE_COMMIT = "30fd6f7b34f2aa8b58824ede5247d751c3b668dc"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


class Qemu:
    def __init__(self, executable: Path, output: Path):
        self.executable = executable
        self.output = output
        self.environment = os.environ.copy()
        self.environment.update(configure_qemu_xdg(ROOT))
        self.commands: list[dict[str, object]] = []

    def call(self, name: str, args: list[str]) -> str:
        result = subprocess.run(
            [str(self.executable), *args], cwd=ROOT, env=self.environment,
            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            timeout=240, check=False,
        )
        (self.output / f"{name}.stdout.txt").write_text(result.stdout, encoding="utf-8")
        self.commands.append({"name": name, "argv": args, "returncode": result.returncode})
        if result.returncode:
            raise RuntimeError(f"{name} failed with exit code {result.returncode}")
        return result.stdout

    def guest(self, name: str, card: Path, build: Path, steps: list[str]) -> tuple[Path, list[dict]]:
        output = self.output / name
        output.mkdir()
        script = output / "steps.txt"
        script.write_text("\n".join(steps) + "\n", encoding="utf-8")
        stdout = self.call(f"{name}-qemu", [
            "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "90",
            "--sd", str(card), "--sd-in-place", "--out", str(output / "run"),
            "--script", str(script),
        ])
        records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
        ending = next((record for record in reversed(records) if record.get("type") == "end"), None)
        if not ending or not ending.get("ok"):
            raise RuntimeError(f"{name} QEMU steps did not all pass")
        return output / "run", records


def shot_hash(run_dir: Path, records: list[dict], name: str) -> str:
    matches = [r for r in records if r.get("type") == "step" and r.get("step") == "shot" and r.get("name") == name]
    if len(matches) != 1 or not matches[0].get("pixels_sha256"):
        raise RuntimeError(f"missing screenshot record {name}")
    image_path = run_dir / "shots" / f"{name}.png"
    with Image.open(image_path) as image:
        if image.size != (480, 800):
            raise RuntimeError(f"unexpected Pro screenshot geometry: {image.size}")
    return str(matches[0]["pixels_sha256"])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--output", type=Path, help="new directory under .cloud/qemu/runs")
    parser.add_argument("--firmware-source-commit", default=EXPECTED_FIRMWARE_COMMIT)
    args = parser.parse_args()

    qemu_path, build = args.qemu.resolve(), args.build_dir.resolve()
    if not qemu_path.is_file() or not (build / "firmware.bin").is_file() or not (build / "firmware.elf").is_file():
        parser.error("eink-qemu and a matching Pro firmware.bin/firmware.elf are required")
    if not EPUB.is_file():
        parser.error(f"missing EPUB fixture: {EPUB}")
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    output = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-reader-settings-{stamp}").resolve()
    if output.exists():
        parser.error(f"output directory already exists: {output}")
    output.mkdir(parents=True)
    qemu = Qemu(qemu_path, output)

    try:
        qemu.call("qemu-version", ["--version"])
        card = output / "settings-card.img"
        qemu.call("card-create", ["sd", "new", "--size", "2050", str(card)])
        qemu.call("stage-epub", ["sd", "put", str(card), str(EPUB), "--to", "/"])

        first_run, first_records = qemu.guest("first-boot", card, build, [
            "wait:51", "expect-log:Hardware detect: X4 Pro", "touch:17%,4%", "wait-screen:15",
            "touch:20%,40%", "wait-log:Entering activity: EpubReader", "wait-log:Page render",
            "press:down", "wait-log:Page render", "shot:page-before-reflow",
            # QEMU CLI absolute-pointer swipe delivery is unreliable for this path.
            # Use timed GT911 contact frames, which are the guest-visible hardware events.
            "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch up", "wait-log:Entering activity: EpubReaderMenu",
            "wait:3", "shot:reader-menu", "hmp:qom-set /machine/gt911 tap 240,205",
            "wait-log:Entering activity: TextSettings", "wait:2", "shot:size-before",
            # Lyra Text Settings uses 40 px rows beginning at y=364; 16 pt is row 2 (y=464).
            "hmp:qom-set /machine/gt911 tap 240,465", "wait:2", "shot:size-after",
            "hmp:qom-set /machine/gt911 touch 240,780", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch 240,600", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch up", "wait-log:Page render", "wait:4",
            "shot:reader-after-reflow", "press:home", "wait-log:Entering activity: RecentBooks",
        ])
        first_log = (first_run / "log.txt").read_text(encoding="utf-8", errors="replace")
        if "Entering activity: EpubReaderMenu" not in first_log or "Entering activity: TextSettings" not in first_log:
            raise RuntimeError("Reader menu or Text Settings did not open")
        if "settings_save_phase=temp_validation read=1 parse=1 validation=1" not in first_log:
            raise RuntimeError("settings temporary-file validation was not logged")
        if "save_result=written" not in first_log:
            raise RuntimeError("settings save was not confirmed")

        before = shot_hash(first_run, first_records, "page-before-reflow")
        after = shot_hash(first_run, first_records, "reader-after-reflow")
        settings_before = shot_hash(first_run, first_records, "size-before")
        settings_after = shot_hash(first_run, first_records, "size-after")
        if before == after:
            raise RuntimeError("font size UI change did not alter the rendered EPUB page")
        if settings_before == settings_after:
            raise RuntimeError("font size selection did not alter Text Settings UI")

        restart_run, restart_records = qemu.guest("cold-restart", card, build, [
            "wait:51", "expect-log:Hardware detect: X4 Pro", "touch:20%,40%",
            "wait-log:Entering activity: EpubReader", "wait-log:Page render", "shot:page-after-cold-restart",
            "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch up", "wait-log:Entering activity: EpubReaderMenu",
            "wait:3", "hmp:qom-set /machine/gt911 tap 240,205",
            "wait-log:Entering activity: TextSettings", "wait:2", "shot:size-after-cold-restart",
        ])
        page_restored = shot_hash(restart_run, restart_records, "page-after-cold-restart")
        size_restored = shot_hash(restart_run, restart_records, "size-after-cold-restart")
        if page_restored != after:
            raise RuntimeError("reading page after cold restart did not match the post-reflow page")
        if size_restored != settings_after:
            raise RuntimeError("font-size selection after cold restart did not match saved 16 pt UI")

        settings_path = output / "settings.json"
        qemu.call("extract-settings", ["sd", "get", str(card), "/.crosspoint/settings.json", str(settings_path)])
        settings = json.loads(settings_path.read_text(encoding="utf-8"))
        if settings.get("fontSize") != 2:
            raise RuntimeError(f"persisted fontSize is {settings.get('fontSize')}, expected 2 (16 pt)")
        if settings.get("orientation") != 0 or settings.get("touchReaderControls") != 1:
            raise RuntimeError("settings fixture did not retain expected portrait/touch control configuration")

        evidence = {
            "schema": "folio-nooir.s3.pro-qemu-reader-settings.v1",
            "created_utc": datetime.now(timezone.utc).isoformat(),
            "checkout_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
            "firmware_source_commit": args.firmware_source_commit,
            "firmware_bin_sha256": sha256(build / "firmware.bin"),
            "firmware_elf_sha256": sha256(build / "firmware.elf"),
            "fixture": {"path": "tools/simulator-launchers/seed-books/001-archive.epub", "sha256": sha256(EPUB)},
            "qemu_version": "eink-qemu 0.9.2",
            "device": {"machine": "x4pro", "panel": "uc8279-68"},
            "checks": {
                "timed_gt911_top_edge_swipe_opens_reader_menu": True,
                "reader_options_touch_opens_text_settings": True,
                "ui_font_size_14_to_16_pt": True,
                "epub_reflow_changed_page_pixels": True,
                "settings_temp_validation_and_primary_write_logged": True,
                "reading_position_restored_after_cold_restart": True,
                "font_size_selection_restored_after_cold_restart": True,
                "persisted_font_size_index": settings["fontSize"],
                "settings": {k: settings[k] for k in ("orientation", "touchReaderControls", "fontSize")},
                "page_sha256": {"before_reflow": before, "after_reflow": after, "after_restart": page_restored},
                "settings_screen_sha256": {"before": settings_before, "after": settings_after, "after_restart": size_restored},
            },
            "limitations": [
                "QEMU firmware execution is not physical hardware validation.",
                "The guest uses GT911 QOM contact frames; the CLI pointer-swipe path was not used.",
                "The fixture validates an EPUB reflow path; other formats are covered by the separate five-format runner.",
            ],
            "firmware_writes": "not performed",
            "commands": qemu.commands,
        }
        (output / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"passed": True, "output": str(output), "checks": evidence["checks"]}))
        return 0
    except Exception as error:
        (output / "failure.txt").write_text(f"{type(error).__name__}: {error}\n", encoding="utf-8")
        print(f"[pro-qemu-settings] FAILED: {error}; evidence: {output}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
