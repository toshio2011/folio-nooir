#!/usr/bin/env python3
"""Run all five supported readers on the X4 Pro firmware QEMU machine.

Each format gets its own disposable FAT32 card. The test turns one page, exits,
restarts the guest with the same card, reopens the recent book, and compares the
restored screen with the page reached before the restart. No physical device or
firmware-write command is used.
"""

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
SEEDS = ROOT / "tools/simulator-launchers/seed-books"
FORMATS = (
    ("epub", "001-archive.epub", "EpubReader"),
    ("txt", "synthetic-multipage.txt", "TxtReader"),
    ("xtc", "500-original-manga.xtc", "XtcReader"),
    ("xtch", "501-original-manga-high-quality.xtch", "XtcReader"),
    ("cbz", "502-original-manga.cbz", "CbzReader"),
)
PAGE_MARKERS = {
    "epub": "Page render",
    "txt": None,
    "xtc": "Rendered page",
    # XTCH renders through its bounded grayscale snapshot path, which records
    # page readiness using this format-specific marker.
    "xtch": "XTCH bw_snapshot phase=store page={page}",
    "cbz": r"CBZPAGE.*stage=display result=ok",
}


def wait_for_page(format_name: str, page: int, *, restored: bool = False) -> list[str]:
    marker = PAGE_MARKERS[format_name]
    # TXT's renderer has no success log; allow its bounded page index/render
    # work to finish, then require a stable display before saving a screenshot.
    if format_name == "cbz":
        # On a cold reopen, the first CBZ presentation is restored directly
        # from page 0 to the saved page. Match that exact transition so the
        # screenshot cannot capture the preceding loading/blank frame.
        marker = (
            r"CBZPAGE.*from=0 to=2 stage=display result=ok"
            if restored
            else rf"CBZPAGE.*from={page - 1} to={page} stage=display result=ok"
        )
    marker = marker.format(page=page) if marker else None
    return ([f"wait-log:{marker}"] if marker else ["wait:10"]) + ["wait-quiet:5"]


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def synthetic_text() -> bytes:
    paragraphs = [
        f"Synthetic Pro QEMU TXT fixture paragraph {index:03d}. "
        "This original text is long enough to paginate and verify a persistent page turn."
        for index in range(1, 181)
    ]
    return ("\n\n".join(paragraphs) + "\n").encode("utf-8")


class Qemu:
    def __init__(self, executable: Path, output: Path):
        self.executable = executable
        self.output = output
        self.environment = os.environ.copy()
        self.environment.update(configure_qemu_xdg(ROOT))
        self.commands: list[dict[str, object]] = []

    def call(self, name: str, args: list[str]) -> str:
        try:
            result = subprocess.run(
                [str(self.executable), *args], cwd=ROOT, env=self.environment,
                text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                timeout=240, check=False,
            )
        except subprocess.TimeoutExpired as error:
            (self.output / f"{name}.stdout.txt").write_text(
                (error.stdout or "").decode("utf-8", "replace") if isinstance(error.stdout, bytes) else (error.stdout or ""),
                encoding="utf-8",
            )
            raise RuntimeError(f"{name} exceeded 240 seconds") from error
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
            raise RuntimeError(f"{name} did not finish all QEMU steps successfully")
        return output / "run", records


def shot_hash(run_dir: Path, records: list[dict], name: str, *, reading_area_only: bool = False) -> str:
    matches = [record for record in records if record.get("type") == "step" and record.get("step") == "shot" and record.get("name") == name]
    if len(matches) != 1 or not matches[0].get("pixels_sha256"):
        raise RuntimeError(f"missing QEMU screenshot record: {name}")
    if not reading_area_only:
        return str(matches[0]["pixels_sha256"])
    # CBZ paints a transient prefetch banner over the page and the footer
    # reports runtime/cache details. Compare only the stable rendered page body.
    image_path = run_dir / "shots" / f"{name}.png"
    with Image.open(image_path) as screenshot:
        image = screenshot.convert("L")
        if image.size != (480, 800):
            raise RuntimeError(f"unexpected Pro QEMU screenshot geometry for {name}: {image.size}")
        return hashlib.sha256(image.crop((0, 32, 480, 740)).tobytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--output", type=Path, help="new directory under .cloud/qemu/runs")
    parser.add_argument("--formats", nargs="+", choices=[item[0] for item in FORMATS], help="run a subset, mainly for focused reruns")
    parser.add_argument("--verify-touch-lock", action="store_true",
                        help="persist touchReaderControls=0 and verify touch is inert while physical navigation works")
    parser.add_argument("--firmware-source-commit", default="30fd6f7b34f2aa8b58824ede5247d751c3b668dc")
    args = parser.parse_args()
    qemu_path, build = args.qemu.resolve(), args.build_dir.resolve()
    if not qemu_path.is_file() or not (build / "firmware.bin").is_file() or not (build / "firmware.elf").is_file():
        parser.error("eink-qemu and a matching Pro firmware.bin/firmware.elf build directory are required")
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    output = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-reader-formats-{stamp}").resolve()
    if output.exists():
        parser.error(f"output directory already exists: {output}")
    output.mkdir(parents=True)
    qemu = Qemu(qemu_path, output)
    results: list[dict[str, object]] = []
    try:
        qemu.call("qemu-version", ["--version"])
        selected_formats = [item for item in FORMATS if not args.formats or item[0] in args.formats]
        for format_name, fixture_name, activity in selected_formats:
            source = output / "fixtures" / fixture_name
            source.parent.mkdir(parents=True, exist_ok=True)
            if format_name == "txt":
                source.write_bytes(synthetic_text())
            else:
                seed = SEEDS / fixture_name
                if not seed.is_file():
                    raise RuntimeError(f"missing seed fixture {fixture_name}")
                source.write_bytes(seed.read_bytes())

            card = output / f"{format_name}.img"
            qemu.call(f"{format_name}-card-create", ["sd", "new", "--size", "2050", str(card)])
            qemu.call(f"{format_name}-stage-book", ["sd", "put", str(card), str(source), "--to", "/"])
            if args.verify_touch_lock:
                settings_root = output / "fixtures" / "touch-lock" / ".crosspoint"
                settings_root.mkdir(parents=True, exist_ok=True)
                (settings_root / "settings.json").write_text(
                    json.dumps({
                        "fontFamily": 0,
                        "fontSize": 2,
                        "sleepScreen": 3,
                        "sleepTimeout": 2,
                        "orientation": 0,
                        "fadingFix": 1,
                        "touchReaderControls": 0,
                    }) + "\n",
                    encoding="utf-8",
                )
                qemu.call(f"{format_name}-stage-touch-lock", ["sd", "put", str(card), str(settings_root), "--to", "/"])

            navigation_steps = [
                "press:down",
                *wait_for_page(format_name, page=2),
                "shot:after-page-turn",
            ]
            if args.verify_touch_lock:
                navigation_steps = [
                    "hmp:qom-set /machine/gt911 touch 240,300",
                    "wait:0.15",
                    "hmp:qom-set /machine/gt911 touch 240,600",
                    "wait:0.15",
                    "hmp:qom-set /machine/gt911 touch up",
                    "wait:2",
                    "hmp:qom-set /machine/gt911 tap 240,500",
                    "wait:2",
                    "shot:after-touch-locked",
                    *navigation_steps,
                ]
            first_run, first_records = qemu.guest(f"{format_name}-reader", card, build, [
                "wait:51",
                "expect-log:Hardware detect: X4 Pro",
                "touch:17%,4%",
                "wait-screen:15",
                "touch:20%,40%",
                f"wait-log:Entering activity: {activity}",
                *wait_for_page(format_name, page=1),
                "shot:first-page",
                *navigation_steps,
                "press:home",
                "wait-log:Entering activity: RecentBooks",
            ])
            cropped_cbz = format_name == "cbz"
            first_hash = shot_hash(first_run, first_records, "first-page", reading_area_only=cropped_cbz)
            turned_hash = shot_hash(first_run, first_records, "after-page-turn", reading_area_only=cropped_cbz)
            if first_hash == turned_hash:
                raise RuntimeError(f"{format_name}: page-turn screenshot did not change")
            locked_hash = None
            if args.verify_touch_lock:
                locked_hash = shot_hash(first_run, first_records, "after-touch-locked", reading_area_only=cropped_cbz)
                if first_hash != locked_hash:
                    raise RuntimeError(f"{format_name}: touch changed the page while Reader touch lock was enabled")
            first_log = (first_run / "log.txt").read_text(encoding="utf-8", errors="replace")
            if f"Entering activity: {activity}" not in first_log:
                raise RuntimeError(f"{format_name}: firmware did not enter {activity}")

            restart_run, restart_records = qemu.guest(f"{format_name}-cold-restart", card, build, [
                "wait:51",
                "expect-log:Hardware detect: X4 Pro",
                "touch:20%,40%",
                f"wait-log:Entering activity: {activity}",
                *wait_for_page(format_name, page=2, restored=True),
                "shot:restored-page",
                "press:home",
                "wait-log:Entering activity: RecentBooks",
            ])
            restored_hash = shot_hash(restart_run, restart_records, "restored-page", reading_area_only=cropped_cbz)
            if restored_hash != turned_hash:
                raise RuntimeError(f"{format_name}: cold-restarted Reader page does not match saved page")
            restart_log = (restart_run / "log.txt").read_text(encoding="utf-8", errors="replace")
            if f"Entering activity: {activity}" not in restart_log:
                raise RuntimeError(f"{format_name}: Reader did not reopen after guest restart")

            results.append({
                "format": format_name,
                "fixture": fixture_name,
                "fixture_sha256": sha256(source),
                "activity": activity,
                "page_turn_changed_pixels": True,
                "position_restored_after_guest_cold_restart": True,
                "touch_lock_inert_and_physical_page_turn_available": bool(args.verify_touch_lock),
                "pixel_hash_method": "reading-area crop y=32..739; excludes CBZ prefetch banner and footer" if cropped_cbz else "full screenshot pixels",
                "page_pixels_sha256": {"first": first_hash, "after_turn": turned_hash, "after_restart": restored_hash},
                "touch_locked_page_sha256": locked_hash,
                "first_run": first_run.name,
                "restart_run": restart_run.name,
            })
            print(f"[pro-qemu] {format_name}: page turn and cold-restart position restore passed", flush=True)

        report = {
            "schema": "folio-nooir.s3.pro-qemu-reader-formats.v1",
            "created_utc": datetime.now(timezone.utc).isoformat(),
            "source_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
            "firmware_source_commit": args.firmware_source_commit,
            "firmware_bin_sha256": sha256(build / "firmware.bin"),
            "firmware_elf_sha256": sha256(build / "firmware.elf"),
            "qemu_version": "eink-qemu 0.9.2",
            "device": {"machine": "x4pro", "panel": "uc8279-68"},
            "firmware_writes": "not performed",
            "results": results,
            "limitations": [
                "QEMU firmware execution is not physical-device validation.",
                "Reader menu settings changes are not exercised by this format runner.",
                "The guest restarts on the same disposable virtual SD image; no hardware is connected.",
            ],
            "selected_formats": [item[0] for item in selected_formats],
            "commands": qemu.commands,
        }
        (output / "evidence.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"passed": True, "output": str(output), "formats": [item["format"] for item in results]}))
        return 0
    except Exception as error:
        (output / "failure.txt").write_text(f"{type(error).__name__}: {error}\n", encoding="utf-8")
        print(f"[pro-qemu] FAILED: {error}; evidence: {output}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
