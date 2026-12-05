#!/usr/bin/env python3
"""Exercise the shared publisher-font chooser through the Classic SDL2 Reader.

This validates the host simulator callback and per-book store only. It is not
firmware emulation or physical Classic acceptance.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile


ROOT = Path(__file__).resolve().parents[1]
SEED = ROOT / "tools/simulator-launchers/seed-books/001-archive.epub"
FONT = ROOT / "lib/EpdFont/builtinFonts/source/OpenDyslexic/OpenDyslexic-Regular.otf"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def create_publisher_epub(destination: Path) -> None:
    with zipfile.ZipFile(SEED) as source:
        entries = {name: source.read(name) for name in source.namelist()}
    opf = entries["OEBPS/content.opf"].decode("utf-8")
    opf = opf.replace("</manifest>",
                      '<item id="publisher-font" href="fonts/OpenDyslexic-Regular.otf" '
                      'media-type="font/otf"/></manifest>')
    css = entries["OEBPS/style.css"].decode("utf-8")
    css += ("\n@font-face { font-family: 'Nooir Publisher Test'; "
            "src: url('fonts/OpenDyslexic-Regular.otf'); font-style: normal; font-weight: 400; }\n")
    entries["OEBPS/content.opf"] = opf.encode("utf-8")
    entries["OEBPS/style.css"] = css.encode("utf-8")
    entries["OEBPS/fonts/OpenDyslexic-Regular.otf"] = FONT.read_bytes()
    destination.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(destination, "w") as output:
        output.writestr("mimetype", entries.pop("mimetype"), compress_type=zipfile.ZIP_STORED)
        for name, content in entries.items():
            output.writestr(name, content, compress_type=zipfile.ZIP_DEFLATED)


def run(simulator: Path, card: Path, output: Path, name: str, script: str,
        captures: dict[int, Path], timeout: int) -> str:
    env = os.environ.copy()
    root = output / "xdg" / name
    config, data, cache = root / "config", root / "data", root / "cache"
    for directory in (config, data, cache / "mesa"):
        directory.mkdir(parents=True, exist_ok=True)
    env.update({
        "XDG_CONFIG_HOME": str(config),
        "XDG_DATA_HOME": str(data),
        "XDG_CACHE_HOME": str(cache),
        "MESA_SHADER_CACHE_DIR": str(cache / "mesa"),
        "CROSSPOINT_SIM_SD": str(card),
        "CROSSPOINT_SIM_INPUT_SCRIPT": script,
        "CROSSPOINT_SIM_SCREENSHOTS": ";".join(f"{ms}:{path}" for ms, path in captures.items()),
    })
    result = subprocess.run([str(simulator)], cwd=ROOT, env=env, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, timeout=timeout, check=False)
    (output / "logs").mkdir(parents=True, exist_ok=True)
    (output / "logs" / f"{name}.log").write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{name}: SDL2 simulator exited {result.returncode}")
    for image in captures.values():
        if not image.is_file() or image.stat().st_size < 1024:
            raise RuntimeError(f"{name}: screenshot missing or empty: {image}")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--simulator", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    simulator = args.simulator.resolve()
    if not simulator.is_file() or not os.access(simulator, os.X_OK):
        parser.error(f"Classic CFF SDL2 simulator is missing: {simulator}")
    if not SEED.is_file() or not FONT.is_file():
        parser.error("tracked EPUB seed or OpenDyslexic OTF fixture is missing")

    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    card = output / "sd"
    card.mkdir()
    book = card / "publisher-font.epub"
    create_publisher_epub(book)
    screenshots = output / "screenshots"
    screenshots.mkdir()
    before = screenshots / "reader-before-selection.bmp"
    options = screenshots / "shared-font-chooser.bmp"
    after = screenshots / "reader-after-selection.bmp"
    first_log = run(
        simulator, card, output, "chooser-selection",
        # Match the accepted Classic settings runner timing: the first Down
        # opens Reader Menu after initial layout, and the next Down selects
        # Reader Font Family. Confirm, choose the first publisher family, then
        # exit Reader to exercise staged-resource cleanup.
        "5000:LEFT;6200:ENTER;11000:DOWN;13500:DOWN;14100:ENTER;"
        "17000:DOWN;18000:ENTER;26000:BACK;30000:QUIT",
        {10000: before, 15800: options, 24000: after}, 34,
    )
    if "Entering activity: EpubPublisherFontChooser" not in first_log:
        raise RuntimeError("Classic Reader did not reach the shared publisher-font chooser")
    if "Loaded publisher family=" not in first_log:
        raise RuntimeError("S3 streamed renderer callback did not load the selected publisher font")
    if first_log.count("Removed staged publisher face") != 1:
        raise RuntimeError("Reader exit did not release exactly one staged publisher font")
    profile_dir = card / ".crosspoint" / "reader-books"
    profiles = sorted(profile_dir.glob("*.json")) if profile_dir.is_dir() else []
    if len(profiles) != 1:
        raise RuntimeError(f"expected one per-book profile, found {len(profiles)}")
    profile = json.loads(profiles[0].read_text(encoding="utf-8"))
    reader = profile.get("reader")
    if not isinstance(reader, dict) or not isinstance(reader.get("epubPublisherFontFamilyId"), int):
        raise RuntimeError("shared per-book profile omitted epubPublisherFontFamilyId")
    family_id = reader["epubPublisherFontFamilyId"]
    if family_id == 0:
        raise RuntimeError("publisher-family choice did not persist a stable non-default FamilyId")
    if sha256(before) == sha256(after):
        raise RuntimeError("publisher font selection did not change rendered Reader pixels")

    restarted = screenshots / "reader-after-process-restart.bmp"
    restart_log = run(simulator, card, output, "cold-process-restart",
                      "5000:LEFT;6200:ENTER;18000:BACK;22000:QUIT", {14000: restarted}, 28)
    if "Entering activity: EpubReader" not in restart_log or "Loaded publisher family=" not in restart_log:
        raise RuntimeError("a new simulator process did not restore the per-book publisher font")
    if restart_log.count("Removed staged publisher face") != 1:
        raise RuntimeError("Reader exit after process restart did not release its staged publisher font")

    report = {
        "validation_level": "X4 Classic SDL2 host simulator; not firmware emulation or physical acceptance",
        "source_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "font_fixture": "OpenDyslexic static OTF/CFF embedded using CSS @font-face",
        "font_sha256": sha256(FONT),
        "epub_sha256": sha256(book),
        "shared_chooser_reached": True,
        "s3_streamed_renderer_loaded": True,
        "per_book_family_id": family_id,
        "per_book_profile_sha256": sha256(profiles[0]),
        "cold_process_restart_restored_font": True,
        "screenshots_sha256": {path.name: sha256(path) for path in screenshots.glob("*.bmp")},
        "logs": ["chooser-selection.log", "cold-process-restart.log"],
    }
    (output / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"[classic-publisher-font] shared chooser, staged render and per-book restart passed; FamilyId={family_id}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (RuntimeError, subprocess.TimeoutExpired, json.JSONDecodeError, zipfile.BadZipFile) as error:
        print(f"[classic-publisher-font] ERROR: {error}", file=sys.stderr, flush=True)
        raise SystemExit(1)
