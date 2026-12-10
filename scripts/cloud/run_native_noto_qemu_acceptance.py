#!/usr/bin/env python3
"""Run bounded exact-artifact QEMU Reader and native-font acceptance cases.

The firmware inputs are supplied by GitHub Actions artifacts; this helper never builds,
flashes, or changes product source. It stages only a disposable virtual SD card.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import time
import zipfile

from PIL import Image

EXPECTED_FACE_HASHES = {
    "NotoSerif-Regular.ttf": "a7e8ea1ab7e7d368b001c892d6148325fffc849a46e030e55e1bdc597bbe939d",
    "NotoSerif-Bold.ttf": "1b941681106aae26ead3a24c6f15b51f994b1b26adce8742a37ce96648f0fe0a",
    "NotoSerif-Italic.ttf": "15d5f8050fc1f142545e7a26a50bd07a0434eca535d4d98aad9d5e8f03741e43",
    "NotoSerif-BoldItalic.ttf": "2400339667ad2701320aa671e337d1632731e56b397564afe14e981124b899c6",
}
ARABIC = "بِسْمِ اللَّهِ الرَّحْمَٰنِ الرَّحِيمِ ۝ الرَّحْمَٰنُ عَلَّمَ الْقُرْآنَ"


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def run(argv: list[str], output: Path, timeout: int = 300) -> str:
    result = subprocess.run(argv, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=timeout, check=False)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(result.stdout, encoding="utf-8")
    if result.returncode:
        raise RuntimeError(f"{argv[0]} exited {result.returncode}; full output: {output}")
    return result.stdout


def make_epub(path: Path) -> None:
    container = ('<?xml version="1.0"?><container version="1.0" '
                 'xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles>'
                 '<rootfile full-path="EPUB/content.opf" media-type="application/oebps-package+xml"/>'
                 '</rootfiles></container>')
    package = ('<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" '
               'version="3.0" unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
               '<dc:identifier id="id">urn:folio:nooir:qemu-native-noto-review</dc:identifier>'
               '<dc:title>Native Noto and Arabic Fallback Review</dc:title><dc:language>ar</dc:language>'
               '</metadata><manifest><item id="ch" href="chapter.xhtml" '
               'media-type="application/xhtml+xml"/></manifest><spine><itemref idref="ch"/>'
               '</spine></package>')
    # Keep the page Arabic-only so a nonblank capture depends on Arabic fallback
    # glyphs rather than Latin text from the Noto Serif package.
    lines = "".join(
        f"<p>{ARABIC}</p><p><strong>{ARABIC}</strong></p>"
        f"<p><em>{ARABIC}</em></p><p><strong><em>{ARABIC}</em></strong></p>"
        for _ in range(60)
    )
    body = f"<h1>{ARABIC}</h1>" + lines
    chapter = ('<?xml version="1.0" encoding="UTF-8"?>'
               '<html xmlns="http://www.w3.org/1999/xhtml"><head><title>Noto review</title></head>'
               f"<body>{body}</body></html>")
    with zipfile.ZipFile(path, "w") as archive:
        archive.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", container)
        archive.writestr("EPUB/content.opf", package)
        archive.writestr("EPUB/chapter.xhtml", chapter)
    with zipfile.ZipFile(path) as archive:
        if archive.read("mimetype") != b"application/epub+zip" or len(archive.read("EPUB/chapter.xhtml")) < 10000:
            raise RuntimeError("synthetic mixed-script EPUB failed structural validation")


def verify_package(path: Path, destination: Path) -> list[Path]:
    if sha256(path) != "f92268104950236ccdc1abee6108482eda80ac0e5318c6693b11a7fd8ea24f50":
        raise RuntimeError("Noto Serif archive SHA-256 differs from the approved review package")
    destination.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(path) as archive:
        manifest_path = next((name for name in archive.namelist() if name == "package-manifest.json" or name.endswith("/package-manifest.json")), None)
        if manifest_path is None:
            raise RuntimeError("Noto review archive is missing package-manifest.json")
        manifest = json.loads(archive.read(manifest_path))
        if manifest.get("status") != "review-only-unaccepted" or manifest.get("familyId") != "NotoSerif":
            raise RuntimeError("package metadata is not the expected review-only Noto Serif set")
        files = []
        declared_faces = {face.get("file"): face.get("sha256") for face in manifest.get("faces", [])}
        if declared_faces != EXPECTED_FACE_HASHES:
            raise RuntimeError("Noto manifest face identities differ from the approved review package")
        for name, expected in EXPECTED_FACE_HASHES.items():
            candidate = next((item for item in archive.namelist() if item == name or item.endswith("/" + name)), None)
            if candidate is None:
                raise RuntimeError(f"missing Noto face: {name}")
            data = archive.read(candidate)
            if hashlib.sha256(data).hexdigest() != expected:
                raise RuntimeError(f"Noto face hash mismatch: {name}")
            target = destination / name
            target.write_bytes(data)
            files.append(target)
        license_name = next((item for item in archive.namelist() if item == "OFL.txt" or item.endswith("/OFL.txt")), None)
        if license_name is None or hashlib.sha256(archive.read(license_name)).hexdigest() != manifest["license"]["sha256"]:
            raise RuntimeError("Noto OFL license is missing or mismatched")
        (destination / "OFL.txt").write_bytes(archive.read(license_name))
        (destination / "package-manifest.json").write_bytes(archive.read(manifest_path))
    return files


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--machine", choices=("x4pro", "picco"), required=True)
    parser.add_argument("--source-commit", required=True)
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    qemu, build, package, output = (p.resolve() for p in
                                    (args.qemu, args.build_dir, args.package, args.output))
    for required in (qemu, build / "firmware.bin", build / "firmware.elf",
                     package):
        if not required.is_file():
            parser.error(f"missing validation input: {required}")
    if not re.fullmatch(r"[0-9a-f]{40}", args.source_commit):
        parser.error("source commit must be a full lowercase Git SHA")
    if output.exists():
        parser.error(f"output directory already exists: {output}")
    output.mkdir(parents=True)
    fonts = verify_package(package, output / "verified-noto")
    epub = output / "native-noto-arabic-review.epub"
    make_epub(epub)

    case = output / args.machine
    case.mkdir()
    card = case / "virtual-sd.img"
    # Minimal legacy settings shape accepted by the firmware migration path.
    # fontSize=2 selects the existing 16 pt compatibility point; the external
    # family field remains the persisted SD-font selection contract.
    settings = {
        "fontFamily": 0, "fontSize": 2, "sleepScreen": 0,
        "sleepTimeout": 10, "orientation": 0, "fadingFix": 0,
        "sdFontFamilyName": "NotoSerif",
    }
    settings_path = case / "settings.json"
    settings_path.write_text(json.dumps(settings) + "\n", encoding="utf-8")

    commands = []
    def invoke(name: str, argv: list[str], timeout: int = 300) -> str:
        value = run(argv, case / f"{name}.log", timeout)
        commands.append({"name": name, "argv": argv, "stdout_sha256": sha256(case / f"{name}.log")})
        return value

    invoke("qemu-version", [str(qemu), "--version"])
    invoke("sd-create", [str(qemu), "sd", "new", "--size", "2050", str(card)])
    invoke("settings-directory", [str(qemu), "sd", "mkdir", str(card), "/.crosspoint"])
    invoke("settings-stage", [str(qemu), "sd", "put", str(card), str(settings_path), "--to", "/.crosspoint"])
    for font in fonts:
        invoke(f"font-stage-{font.stem}", [str(qemu), "sd", "put", str(card), str(font), "--to", "/.fonts/NotoSerif"])
    invoke("epub-stage", [str(qemu), "sd", "put", str(card), str(epub)])

    if args.machine == "x4pro":
        open_home = ["wait:51", "expect-log:Hardware detect: X4",
                     "touch:17%,4%:500", "wait:15", "touch:20%,70%:500"]
        command = [str(qemu), "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
                   "--power-hold", "50000", "--sleep", "off", "--timeout", "180"]
    else:
        open_home = ["wait:5", "wait-log:Picco touch power-on acknowledged",
                     "touch:80,32:500", "wait:3", "touch:120,330:500"]
        command = [str(qemu), "run", str(build), "--machine", "picco", "--partitions",
                   "partitions_picco.csv", "--sleep", "off", "--timeout", "180"]
    script = case / "reader-steps.txt"
    reader_exit = ["press:home"] if args.machine == "x4pro" else ["swipe:240,760,240,360:500"]
    script.write_text("\n".join(["repeat:1"] + open_home + [
        "expect-log:settings_candidate=main exists=1 read=1 parse=1 validation=1",
        "wait-log:Entering activity: EpubReader",
        "expect-log:Loaded native SD family=NotoSerif point=16",
        "wait-log:Page render", "heap:noto-arabic-reader-active",
        "wait:2", "shot:noto-arabic-page-1",
        "press:down", "wait-log:Page render", "heap:noto-arabic-page-turn",
        "wait:2", "shot:noto-arabic-page-2",
    ] + reader_exit + [
        "wait-log:Exiting activity: EpubReader",
        "expect-no-log:Guru Meditation", "expect-no-log:abort()", "end",
    ]) + "\n", encoding="utf-8")
    command.extend(["--sd", str(card), "--sd-in-place", "--out", str(case / "guest"),
                    "--script", str(script)])
    stdout = invoke("qemu-reader", command, 900)
    records = [json.loads(line) for line in stdout.splitlines() if line.startswith("{")]
    end = next((item for item in reversed(records) if item.get("type") == "end"), None)
    if not end or not end.get("ok"):
        raise RuntimeError("QEMU Reader scenario failed; inspect preserved command and guest logs")
    guest_log_path = case / "guest" / "log.txt"
    log = guest_log_path.read_text(encoding="utf-8", errors="replace")
    for required in ("Hardware detect: X4", "Picco touch power-on acknowledged",
                     "Picco touch reports up to 1 contacts", "Picco panel DEPG0397",
                     "Loaded native SD family=NotoSerif point=16",
                     "Page render", "Exiting activity: EpubReader"):
        if required not in log:
            raise RuntimeError(f"runtime log missing expected evidence: {required}")
    shots = sorted((case / "guest" / "shots").glob("noto-arabic-page-*.png"))
    if len(shots) != 2:
        raise RuntimeError(f"expected two actual Reader screenshots, found {len(shots)}")
    shot_evidence = []
    for image_path in shots:
        with Image.open(image_path) as image:
            gray = image.convert("L")
            histogram = gray.histogram()
            dark_pixels = sum(histogram[:210])
            if gray.size not in ((480, 800), (540, 960)) or dark_pixels < 80:
                raise RuntimeError(f"screenshot is blank or unexpected size: {image_path} {gray.size}")
            shot_evidence.append({"file": str(image_path.relative_to(output)),
                                  "size": list(gray.size), "dark_pixels": dark_pixels,
                                  "sha256": sha256(image_path)})
    # Keep runtime evidence compact; the multi-gigabyte sparse SD card is disposable.
    card.unlink(missing_ok=True)
    evidence = {
        "schema": "folio-nooir.unified.native-noto-qemu.v1",
        "sourceCommit": args.source_commit,
        "machine": args.machine,
        "qemuVersion": invoke("qemu-version-record", [str(qemu), "--version"]).splitlines()[0],
        "firmwareBinSha256": sha256(build / "firmware.bin"),
        "firmwareElfSha256": sha256(build / "firmware.elf"),
        "reviewPackageSha256": sha256(package),
        "notoFaces": [{"file": path.name, "sha256": sha256(path)} for path in fonts],
        "arabicFallbackFixture": "Synthetic Arabic Quran excerpt; no Arabic fonts are removed or replaced.",
        "readerLogSha256": sha256(guest_log_path),
        "screenshots": shot_evidence,
        "firmwareWrite": "not performed",
        "physicalAcceptance": "pending",
        "commands": commands,
    }
    (case / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
