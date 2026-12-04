#!/usr/bin/env python3
"""Validate opt-in scalable native UI font loading in Classic SDL2.

This runs the host simulator only; it is not firmware QEMU or physical
validation.  The run compares otherwise identical home screens with and
without an installed native UI family.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FONT = ROOT / "lib/EpdFont/builtinFonts/source/OpenDyslexic/OpenDyslexic-Regular.otf"
DEFAULT_SIMULATOR = ROOT / ".pio/build/simulator_nooir167_x4classic_cff/program"


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def run_case(simulator: Path, output: Path, use_native: bool, language: str = "EN") -> tuple[str, str]:
    label = "arabic-native" if use_native and language == "AR" else "native" if use_native else "builtin"
    sd = output / "sd" / label
    state = sd / ".crosspoint"
    state.mkdir(parents=True)
    settings = {
        "fontFamily": 0,
        "fontSize": 1,
        "language": language,
        "orientation": 0,
        "fadingFix": 1,
        "sleepScreen": 3,
        "sleepTimeout": 10,
    }
    if use_native:
        settings["uiFontFamilyName"] = "OpenDyslexic"
        font_dir = sd / ".fonts" / "OpenDyslexic"
        font_dir.mkdir(parents=True)
        shutil.copy2(FONT, font_dir / FONT.name)
    (state / "settings.json").write_text(json.dumps(settings) + "\n", encoding="utf-8")

    screenshot = output / "screenshots" / f"{label}-home.bmp"
    screenshot.parent.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.update({
        "CROSSPOINT_SIM_SD": str(sd),
        "CROSSPOINT_SIM_INPUT_SCRIPT": "18000:QUIT",
        "CROSSPOINT_SIM_SCREENSHOTS": f"14000:{screenshot}",
    })
    result = subprocess.run([str(simulator)], cwd=ROOT, env=env, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=30, check=False)
    log = output / "logs" / f"{label}.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    log.write_text(result.stdout, encoding="utf-8")
    if result.returncode != 0 or not screenshot.is_file() or screenshot.stat().st_size < 1024:
        raise RuntimeError(f"{label}: simulator failed or screenshot missing; see {log}")
    if use_native:
        for required in ("select family=OpenDyslexic", "Loaded scalable family=OpenDyslexic",
                         "source=custom"):
            if required not in result.stdout:
                raise RuntimeError(f"native UI selection did not log {required!r}; see {log}")
        if "glyph_cache disabled reason=low_frequency_ui_role" not in result.stdout:
            raise RuntimeError("native UI roles allocated an unintended glyph bitmap cache")
    return log.read_text(encoding="utf-8"), sha256(screenshot)


def run_malformed_case(simulator: Path, output: Path) -> tuple[str, str]:
    sd = output / "sd" / "malformed"
    state = sd / ".crosspoint"
    state.mkdir(parents=True)
    settings = {
        "fontFamily": 0,
        "fontSize": 1,
        "language": "EN",
        "orientation": 0,
        "fadingFix": 1,
        "sleepScreen": 3,
        "sleepTimeout": 10,
        "uiFontFamilyName": "BrokenFace",
    }
    (state / "settings.json").write_text(json.dumps(settings) + "\n", encoding="utf-8")
    bad_font_dir = sd / ".fonts" / "BrokenFace"
    bad_font_dir.mkdir(parents=True)
    (bad_font_dir / "BrokenFace.otf").write_bytes(b"not a valid sfnt font\n")

    screenshot = output / "screenshots" / "malformed-home.bmp"
    screenshot.parent.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.update({
        "CROSSPOINT_SIM_SD": str(sd),
        "CROSSPOINT_SIM_INPUT_SCRIPT": "18000:QUIT",
        "CROSSPOINT_SIM_SCREENSHOTS": f"14000:{screenshot}",
    })
    result = subprocess.run([str(simulator)], cwd=ROOT, env=env, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=30, check=False)
    log = output / "logs" / "malformed.log"
    log.parent.mkdir(parents=True, exist_ok=True)
    log.write_text(result.stdout, encoding="utf-8")
    if result.returncode != 0 or not screenshot.is_file() or screenshot.stat().st_size < 1024:
        raise RuntimeError(f"malformed: simulator failed or screenshot missing; see {log}")
    required = ("Unsupported or unreadable native font", "source=built_in_fallback reason=size load failed")
    for value in required:
        if value not in result.stdout:
            raise RuntimeError(f"malformed font recovery did not log {value!r}; see {log}")
    saved = json.loads((state / "settings.json").read_text(encoding="utf-8"))
    if saved.get("uiFontFamilyName", ""):
        raise RuntimeError("rejected native UI family remained persisted")
    return result.stdout, sha256(screenshot)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--simulator", type=Path, default=DEFAULT_SIMULATOR)
    args = ap.parse_args()
    simulator = args.simulator.resolve()
    if not simulator.is_file() or not os.access(simulator, os.X_OK):
        ap.error(f"Classic native-font SDL2 simulator is missing: {simulator}")
    if not FONT.is_file():
        ap.error(f"tracked static OTF/CFF fixture is missing: {FONT}")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    builtin_log, builtin_hash = run_case(simulator, output, False)
    native_log, native_hash = run_case(simulator, output, True)
    arabic_log, arabic_hash = run_case(simulator, output, True, "AR")
    malformed_log, malformed_hash = run_malformed_case(simulator, output)
    if builtin_hash == native_hash:
        raise RuntimeError("native UI family produced pixels identical to the built-in UI")
    if "source=custom" not in arabic_log or "[GFX] No glyph for codepoint" in arabic_log:
        raise RuntimeError("Arabic localized UI did not retain custom font plus existing glyph fallback")
    if malformed_hash != builtin_hash:
        raise RuntimeError("malformed native font did not recover to the built-in UI render")
    report = {
        "validation_level": "X4 Classic SDL2 host simulator; not firmware QEMU or physical hardware",
        "simulator_sha256": sha256(simulator),
        "font_family": "OpenDyslexic",
        "static_otf_cff_sha256": sha256(FONT),
        "builtin_home_screenshot_sha256": builtin_hash,
        "native_home_screenshot_sha256": native_hash,
        "arabic_native_home_screenshot_sha256": arabic_hash,
        "malformed_home_screenshot_sha256": malformed_hash,
        "checks": {
            "native_ui_family_discovered_and_loaded": True,
            "custom_ui_roles_activated": True,
            "native_ui_glyph_bitmap_cache_disabled": True,
            "render_differs_from_builtin": True,
            "arabic_localization_rendered_without_missing_glyphs": True,
            "malformed_font_rejected_and_builtin_restored": True,
        },
        "built_in_log_bytes": len(builtin_log.encode()),
        "native_log_bytes": len(native_log.encode()),
        "arabic_log_bytes": len(arabic_log.encode()),
        "malformed_log_bytes": len(malformed_log.encode()),
        "firmware_writes": "not performed",
    }
    (output / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({"passed": True, "output": str(output), "checks": report["checks"]}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
