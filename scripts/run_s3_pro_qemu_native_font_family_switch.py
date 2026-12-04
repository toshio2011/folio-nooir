#!/usr/bin/env python3
"""Validate Pro Reader native TTF/CFF family switching and restart persistence."""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

from PIL import Image

from qemu_xdg import configure as configure_qemu_xdg


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
DEFAULT_BUILD = ROOT / ".pio/build/nooir167_x4pro_ble_exp"
EPUB = ROOT / "tools/simulator-launchers/seed-books/001-archive.epub"
TTF = ROOT / ".cloud/qemu/fixtures/DejaVuSans/DejaVuSans.ttf"
CFF = ROOT / ".cloud/qemu/fixtures/OpenDyslexic/OpenDyslexic-Regular.otf"
SETTINGS = ROOT / ".cloud/qemu/fixtures/settings-OpenDyslexic/settings.json"
EXPECTED_BIN = "305f63a8731654f6c605e2c9a933877b321a0373c91fbffd5107f4e5275ca4eb"
EXPECTED_FIRMWARE_SOURCE = "3faf4da184ea234276bcb5a8136676b8e16daa16"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    ap.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    ap.add_argument("--firmware-source-commit", default=EXPECTED_FIRMWARE_SOURCE)
    ap.add_argument("--firmware-bin-sha256", default=EXPECTED_BIN,
                    help="expected firmware BIN SHA-256 (defaults to the preserved review candidate)")
    ap.add_argument("--repeat-cycles", type=int, default=0,
                    help="additional TTF-to-CFF cycles in the same Reader session (0-8)")
    ap.add_argument("--output", type=Path)
    args = ap.parse_args()
    if not 0 <= args.repeat_cycles <= 8:
        ap.error("repeat-cycles must be between 0 and 8")
    qemu, build = args.qemu.resolve(), args.build_dir.resolve()
    for path in (qemu, build / "firmware.bin", build / "firmware.elf", EPUB, TTF, CFF, SETTINGS):
        if not path.is_file():
            ap.error(f"required input is missing: {path}")
    if sha256(build / "firmware.bin") != args.firmware_bin_sha256:
        ap.error("firmware BIN does not match --firmware-bin-sha256")

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    out = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-native-font-family-switch-{stamp}").resolve()
    if out.exists():
        ap.error(f"output already exists: {out}")
    out.mkdir(parents=True)
    env = os.environ.copy()
    env.update(configure_qemu_xdg(ROOT))
    commands: list[dict] = []

    def call(name: str, argv: list[str]) -> str:
        p = subprocess.run([str(qemu), *argv], cwd=ROOT, env=env, text=True,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        (out / f"{name}.stdout.txt").write_text(p.stdout, encoding="utf-8")
        commands.append({"name": name, "argv": argv, "returncode": p.returncode})
        if p.returncode:
            raise RuntimeError(f"{name} failed with status {p.returncode}")
        return p.stdout

    def guest(name: str, card: Path, steps: list[str]) -> Path:
        sub = out / name
        sub.mkdir()
        script = sub / "steps.txt"
        script.write_text("\n".join(steps) + "\n", encoding="utf-8")
        stdout = call(f"{name}-qemu", [
            "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "100",
            "--sd", str(card), "--sd-in-place", "--out", str(sub / "run"), "--script", str(script),
        ])
        records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
        end = next((r for r in reversed(records) if r.get("type") == "end"), None)
        if not end or not end.get("ok"):
            raise RuntimeError(f"{name} QEMU script failed; see {sub}")
        return sub / "run"

    try:
        call("qemu-version", ["--version"])
        card = out / "font-switch-card.img"
        call("card-create", ["sd", "new", "--size", "2050", str(card)])
        call("card-crosspoint-dir", ["sd", "mkdir", str(card), "/.crosspoint"])
        settings_path = out / "settings-input.json"
        settings_path.write_text(SETTINGS.read_text(encoding="utf-8"), encoding="utf-8")
        call("card-settings", ["sd", "put", str(card), str(settings_path), "--to", "/.crosspoint"])
        call("card-ttf", ["sd", "put", str(card), str(TTF), "--to", "/.fonts/DejaVuSans"])
        call("card-cff", ["sd", "put", str(card), str(CFF), "--to", "/.fonts/OpenDyslexic"])
        call("card-book", ["sd", "put", str(card), str(EPUB), "--to", "/"])

        steps = [
            "wait:51", "expect-log:Hardware detect: X4 Pro",
            "expect-log:Found family: DejaVuSans", "expect-log:Found family: OpenDyslexic",
            "touch:17%,4%", "wait-screen:15", "touch:20%,40%",
            "wait-log:Entering activity: EpubReader", "wait-log:Page render",
            # XDG state is disposable, so establish the starting face in this
            # guest instead of relying on a settings file from an older run.
            "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch up", "wait-log:Entering activity: EpubReaderMenu",
            "wait:2", "hmp:qom-set /machine/gt911 tap 240,205",
            "wait-log:Entering activity: TextSettings", "wait:2",
            "hmp:qom-set /machine/gt911 tap 50,325", "wait:2",
            "hmp:qom-set /machine/gt911 tap 240,465", "wait-log:Loaded scalable family=OpenDyslexic",
            "wait:2", "hmp:qom-set /machine/gt911 tap 110,325", "wait:2",
            "hmp:qom-set /machine/gt911 tap 240,470", "wait:2",
            "wait:2", "press:home", "wait:8", "shot:cff-before-switch",
            "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch up", "wait-log:Entering activity: EpubReaderMenu",
            "wait:2", "hmp:qom-set /machine/gt911 tap 240,205",
            "wait-log:Entering activity: TextSettings", "wait:2",
            "hmp:qom-set /machine/gt911 tap 50,325", "wait:2",
            "hmp:qom-set /machine/gt911 tap 240,425", "wait-log:Loaded scalable family=DejaVuSans",
            # One Home returns from TextSettings to the active Reader. A second
            # Home exits the Reader, which previously made later taps target the
            # library and let expect-log accept stale activity messages.
            "wait:2", "press:home", "wait:8",
            # The seeded book begins on an image-only cover. Compare body text
            # after advancing once, so equal cover pixels cannot hide a font
            # selection regression.
            "press:down", "wait:8", "shot:ttf-after-switch",
            "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
            "hmp:qom-set /machine/gt911 touch up", "expect-log:Entering activity: EpubReaderMenu",
            "wait:2", "hmp:qom-set /machine/gt911 tap 240,205",
            "expect-log:Entering activity: TextSettings", "wait:2",
            "hmp:qom-set /machine/gt911 tap 50,325", "wait:2",
            "hmp:qom-set /machine/gt911 tap 240,470", "wait-log:Loaded scalable family=OpenDyslexic",
            "wait:2", "press:home", "wait:8",
            "shot:cff-after-switch",
        ]
        # Repeat the UI-driven family changes in one firmware-QEMU guest. Each
        # cycle selects TTF then CFF and returns to the Reader between changes,
        # exercising cache teardown/rebuild, section invalidation and saves.
        for _ in range(args.repeat_cycles):
            steps.extend([
                "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
                "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
                "hmp:qom-set /machine/gt911 touch up", "wait-log:Entering activity: EpubReaderMenu",
                "wait:2", "hmp:qom-set /machine/gt911 tap 240,205",
                "wait-log:Entering activity: TextSettings", "wait:2",
                "hmp:qom-set /machine/gt911 tap 50,325", "wait:2",
                "hmp:qom-set /machine/gt911 tap 240,425", "wait-log:Loaded scalable family=DejaVuSans",
                "wait:2", "press:home", "wait:5",
                "hmp:qom-set /machine/gt911 touch 240,20", "wait:0.15",
                "hmp:qom-set /machine/gt911 touch 240,180", "wait:0.15",
                "hmp:qom-set /machine/gt911 touch up", "wait-log:Entering activity: EpubReaderMenu",
                "wait:2", "hmp:qom-set /machine/gt911 tap 240,205",
                "wait-log:Entering activity: TextSettings", "wait:2",
                "hmp:qom-set /machine/gt911 tap 50,325", "wait:2",
                "hmp:qom-set /machine/gt911 tap 240,470", "wait-log:Loaded scalable family=OpenDyslexic",
                "wait:2", "press:home", "wait:5",
            ])
        steps.extend([
            "press:down", "wait:8", "shot:page-before-close",
            "press:home", "wait:2",
            "expect-no-log:Guru Meditation", "expect-no-log:abort()",
        ])
        run = guest("family-cycle", card, steps)
        log = (run / "log.txt").read_text(encoding="utf-8", errors="replace")
        expected_saves = 2 + 2 * args.repeat_cycles
        if log.count("settings_save_phase=temp_validation read=1 parse=1 validation=1") < expected_saves:
            raise RuntimeError(f"expected {expected_saves} validated settings saves")
        if log.count("save_result=written") < expected_saves:
            raise RuntimeError(f"expected {expected_saves} durable settings promotions")
        restart = guest("cold-restart", card, [
            "wait:51", "expect-log:Hardware detect: X4 Pro",
            "expect-log:Found family: DejaVuSans", "expect-log:Found family: OpenDyslexic",
            "touch:20%,40%", "wait-log:Entering activity: EpubReader",
            "expect-log:Loaded scalable family=OpenDyslexic", "wait:12",
            "expect-log:Page render",
            "shot:page-after-restart", "expect-no-log:Guru Meditation", "expect-no-log:abort()",
        ])
        restart_log = (restart / "log.txt").read_text(encoding="utf-8", errors="replace")
        if "settings_candidate=main exists=1 read=1 parse=1 validation=1" not in restart_log:
            raise RuntimeError("cold restart did not select the valid primary settings")

        settings_path = out / "settings-after-restart.json"
        call("extract-settings", ["sd", "get", str(card), "/.crosspoint/settings.json", str(settings_path)])
        settings = json.loads(settings_path.read_text(encoding="utf-8"))
        if settings.get("sdFontFamilyName") != "OpenDyslexic" or settings.get("fontSize") != 2:
            raise RuntimeError(f"selected family/size did not persist: {settings}")

        def pixel_hash(run_dir: Path, name: str) -> str:
            image_path = run_dir / "shots" / f"{name}.png"
            with Image.open(image_path) as im:
                if im.size != (480, 800):
                    raise RuntimeError(f"unexpected frame geometry: {im.size}")
                return hashlib.sha256(im.convert("L").tobytes()).hexdigest()

        hashes = {
            "cff_before": pixel_hash(run, "cff-before-switch"),
            "ttf": pixel_hash(run, "ttf-after-switch"),
            "cff_after": pixel_hash(run, "cff-after-switch"),
            "page_before_close": pixel_hash(run, "page-before-close"),
            "page_after_restart": pixel_hash(restart, "page-after-restart"),
        }
        if hashes["cff_before"] == hashes["ttf"] or hashes["ttf"] == hashes["cff_after"]:
            raise RuntimeError("TTF and CFF selections did not produce distinct page pixels")
        progress_saved = "Progress saved: spine=1 page=1" in log
        progress_restored = (
            "Loaded cache: 1, 1" in restart_log
            and "Progress saved: spine=1 page=1" in restart_log
        )
        if not progress_saved or not progress_restored:
            raise RuntimeError("reading spine/page position did not restore after cold restart")
        # The footer progress decoration varies slightly while the emulator
        # panel settles; compare the page body separately, retaining full-frame
        # hashes as evidence.
        body_hashes = {}
        for label, path in (
            ("before_close", run / "shots" / "page-before-close.png"),
            ("after_restart", restart / "shots" / "page-after-restart.png"),
        ):
            with Image.open(path) as im:
                body_hashes[label] = hashlib.sha256(
                    im.convert("L").crop((0, 0, 480, 775)).tobytes()
                ).hexdigest()
        if body_hashes["before_close"] != body_hashes["after_restart"]:
            raise RuntimeError("page-body pixels did not restore at the saved reading position")
        stale = log.count("section_cache_invalidated") + restart_log.count("section_cache_invalidated")

        evidence = {
            "schema": "folio-nooir.s3.pro-qemu-native-font-family-switch.v1",
            "created_utc": datetime.now(timezone.utc).isoformat(),
            "checkout_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
            "firmware_source_commit": args.firmware_source_commit,
            "firmware_bin_sha256": sha256(build / "firmware.bin"),
            "firmware_elf_sha256": sha256(build / "firmware.elf"),
            "font_fixtures": {"ttf_sha256": sha256(TTF), "cff_sha256": sha256(CFF)},
            "epub_sha256": sha256(EPUB),
            "qemu_version": "eink-qemu 0.9.2",
            "checks": {
                "cff_to_ttf_to_cff_switch_rendered": True,
                "additional_same_session_ttf_cff_cycles": args.repeat_cycles,
                "validated_family_change_saves": expected_saves,
                "page_pixels_distinguish_selected_faces": True,
                "settings_temp_validation_and_atomic_promotion": True,
                "selected_cff_family_and_16pt_size_persisted": True,
                "reading_position_restored_after_cold_restart": {
                    "saved": progress_saved,
                    "restored": progress_restored,
                    "page_body_sha256": body_hashes,
                },
                "settings": {"sdFontFamilyName": settings["sdFontFamilyName"], "fontSize": settings["fontSize"]},
                "page_pixel_sha256": hashes,
                "stale_section_cache_invalidations": stale,
                "section_cache_rebuilt_after_font_change": "section_build_complete spine=1" in log,
            },
            "firmware_writes": "not performed",
            "limitations": [
                "Firmware QEMU only; no physical display, PSRAM or storage claim.",
                "This fixture exercises an external SD font, not a publisher-embedded EPUB font.",
                "This run validates selected-font persistence and page position, not C3 cpfont behavior.",
            ],
            "commands": commands,
        }
        (out / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"passed": True, "output": str(out), "checks": evidence["checks"]}))
        return 0
    except Exception as e:
        (out / "failure.txt").write_text(f"{type(e).__name__}: {e}\n", encoding="utf-8")
        print(f"FAILED: {e}; evidence: {out}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
