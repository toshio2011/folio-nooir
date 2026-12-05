#!/usr/bin/env python3
"""Boot the Pro firmware with real embedded EPUB TTF/CFF family fixtures."""

from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import zipfile

from qemu_xdg import configure as configure_qemu_xdg

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
DEFAULT_BUILD = ROOT / ".pio/build/nooir167_x4pro_ble_exp"
FIXTURE = ROOT / ".cloud/qemu/runs/publisher-embedded-ttf-cff-f8678f7d/publisher-font-fixture.epub"
BOOK_PATH = "/publisher-font-fixture.epub"
FAMILIES = {
    "ttf": (7935617139117933460, "Publisher TTF Fixture"),
    "cff": (5794104103827311999, "Publisher CFF Fixture"),
}
READER_DEFAULTS = {
    "orientation": 0, "fontFamily": 0, "fontSize": 2, "lineSpacingPercent": 100,
    "paragraphAlignment": 0, "extraParagraphSpacing": 0, "forceParagraphIndents": 0,
    "screenMargin": 5, "hyphenationEnabled": 0, "embeddedStyle": 1, "readerDarkMode": 0,
    "textAntiAliasing": 0, "textDarkness": 0, "wordSpacing": 4, "characterSpacing": 5,
    "focusReadingEnabled": 0, "guideDots": 0, "highlightColor": 0, "imageRendering": 0,
    "xtcReadingDirection": 0, "xtcPageFitMode": 0, "xtcStatusBarMode": 0,
    "readerStatusBarTop": 0, "readerStatusBarBottom": 1, "autoPageTurnOption": 0,
    "cbzViewMode": 0, "cbzZoomLevel": 0, "cbzReadingDirection": 0, "sdFontFamilyName": "",
}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def book_settings_path(book_path: str) -> str:
    value = 14695981039346656037
    for byte in book_path.encode():
        value = ((value ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"/.crosspoint/reader-books/{value:016x}.json"


def settings_file(destination: Path, family_id: int, book_path: str = BOOK_PATH) -> None:
    payload = {"schema": 1, "bookPath": book_path, "reader": dict(READER_DEFAULTS)}
    payload["reader"]["epubPublisherFontFamilyId"] = family_id
    destination.write_text(json.dumps(payload, ensure_ascii=False, separators=(",", ":")) + "\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--face", choices=("ttf", "cff"), help="Run one face while debugging a fixture")
    parser.add_argument("--cff-font", type=Path,
                        help="Replace the CFF fixture face bytes with this font before booting")
    parser.add_argument("--isolation-only", action="store_true", help="Exercise two distinct per-book records")
    args = parser.parse_args()
    for path in (args.qemu, args.build_dir / "firmware.bin", args.build_dir / "firmware.elf", FIXTURE):
        if not path.is_file():
            parser.error(f"required input is missing: {path}")
    if args.cff_font and not args.cff_font.is_file():
        parser.error(f"CFF font input is missing: {args.cff_font}")

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    output = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-publisher-fonts-{stamp}").resolve()
    if output.exists():
        parser.error(f"output already exists: {output}")
    output.mkdir(parents=True)
    fixture = FIXTURE
    cff_font_sha256 = None
    if args.cff_font:
        # Preserve BOOK_PATH so the per-book preference seed resolves to this EPUB.
        fixture = output / "publisher-font-fixture.epub"
        with zipfile.ZipFile(FIXTURE) as source, zipfile.ZipFile(
            fixture, "w", compression=zipfile.ZIP_DEFLATED
        ) as destination:
            for item in source.infolist():
                data = args.cff_font.read_bytes() if item.filename == "OEBPS/Fonts/Publisher.otf" else source.read(item)
                destination.writestr(item, data)
        with zipfile.ZipFile(fixture) as check:
            if check.read("OEBPS/Fonts/Publisher.otf") != args.cff_font.read_bytes():
                raise RuntimeError("CFF font override did not match the embedded EPUB resource")
        cff_font_sha256 = sha256(args.cff_font)
    env = os.environ.copy()
    env.update(configure_qemu_xdg(ROOT))
    invocations: list[dict] = []

    def call(label: str, argv: list[str], timeout: int = 300) -> str:
        completed = subprocess.run([str(args.qemu), *argv], cwd=ROOT, env=env, text=True,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
        (output / f"{label}.stdout.txt").write_text(completed.stdout, encoding="utf-8")
        invocations.append({"label": label, "argv": argv, "returncode": completed.returncode})
        if completed.returncode:
            raise RuntimeError(f"{label} failed with status {completed.returncode}")
        return completed.stdout

    def run_face(face: str, family_id: int) -> dict:
        card = output / f"{face}-card.img"
        call(f"{face}-card-create", ["sd", "new", "--size", "2050", str(card)])
        for directory in ("/.crosspoint", "/.crosspoint/reader-books", "/.crosspoint/publisher-font-stage"):
            call(f"{face}-mkdir-{directory.rsplit('/', 1)[-1] or 'root'}",
                 ["sd", "mkdir", str(card), directory])
        per_book = output / book_settings_path(BOOK_PATH).rsplit("/", 1)[-1]
        settings_file(per_book, family_id)
        call(f"{face}-seed-book-settings",
             ["sd", "put", str(card), str(per_book), "--to", book_settings_path(BOOK_PATH).rsplit("/", 1)[0]])
        call(f"{face}-seed-epub", ["sd", "put", str(card), str(fixture), "--to", "/"])

        run_dir = output / face
        run_dir.mkdir()
        steps = run_dir / "steps.txt"
        steps.write_text("\n".join([
            "wait:51", "expect-log:Hardware detect: X4 Pro", "touch:17%,4%", "wait-screen:15",
            "touch:20%,40%", "wait-log:Entering activity: EpubReader", "wait-log:Page render",
            f"expect-log:Loaded publisher family={family_id}",
            "press:down", "wait-log:Page render", "wait:5", "shot:publisher-font",
            "press:home", "wait-log:Removed staged publisher face", "wait:4",
            "expect-no-log:Guru Meditation", "expect-no-log:abort()",
        ]) + "\n")
        output_json = call(f"{face}-qemu", [
            "run", str(args.build_dir), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "100", "--sd", str(card),
            "--sd-in-place", "--out", str(run_dir / "run"), "--script", str(steps),
        ], timeout=300)
        records = [json.loads(line) for line in output_json.splitlines() if line.startswith("{")]
        end = next((record for record in reversed(records) if record.get("type") == "end"), None)
        if not end or not end.get("ok"):
            raise RuntimeError(f"{face} QEMU scenario failed; see {run_dir}")
        log = (run_dir / "run/log.txt").read_text(encoding="utf-8", errors="replace")
        if f"Loaded publisher family={family_id}" not in log:
            raise RuntimeError(f"{face} publisher family was not rendered")
        if f"per-book preference family={family_id}" not in log:
            raise RuntimeError(f"{face} per-book preferences did not load from the hashed record")
        removed = log.count("Removed staged publisher face")
        if removed != 1:
            raise RuntimeError(f"{face} Reader exit should remove one staged font, saw {removed}")
        outside_range_draws = log.count("[ERR] [GFX] !! Outside range")
        restart_dir = output / f"{face}-cold-restart"
        restart_dir.mkdir()
        restart_steps = restart_dir / "steps.txt"
        restart_steps.write_text("\n".join([
            "wait:51", "expect-log:Hardware detect: X4 Pro", "touch:20%,40%",
            "wait-log:Entering activity: EpubReader", "wait-log:Page render",
            f"expect-log:Loaded publisher family={family_id}", "press:down", "wait-log:Page render",
            "wait:4", "press:home",
            "wait-log:Removed staged publisher face", "wait:3",
            "expect-no-log:Guru Meditation", "expect-no-log:abort()",
        ]) + "\n")
        restart_output = call(f"{face}-cold-restart-qemu", [
            "run", str(args.build_dir), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "100", "--sd", str(card),
            "--sd-in-place", "--out", str(restart_dir / "run"), "--script", str(restart_steps),
        ], timeout=300)
        restart_records = [json.loads(line) for line in restart_output.splitlines() if line.startswith("{")]
        restart_end = next((record for record in reversed(restart_records) if record.get("type") == "end"), None)
        if not restart_end or not restart_end.get("ok"):
            raise RuntimeError(f"{face} cold restart failed; see {restart_dir}")
        restart_log = (restart_dir / "run/log.txt").read_text(encoding="utf-8", errors="replace")
        if f"Loaded publisher family={family_id}" not in restart_log:
            raise RuntimeError(f"{face} per-book family did not restore after cold restart")
        if f"per-book preference family={family_id}" not in restart_log:
            raise RuntimeError(f"{face} per-book record was not read after cold restart")
        restart_removed = restart_log.count("Removed staged publisher face")
        if restart_removed != 1:
            raise RuntimeError(f"{face} cold Reader exit should remove one staged font, saw {restart_removed}")
        return {"familyId": family_id, "family": FAMILIES[face][1], "cardSha256": sha256(card),
                "stagedFilesRemoved": removed, "coldRestartStagedFilesRemoved": restart_removed,
                "outsideRangeDrawRecords": outside_range_draws,
                "logSha256": sha256(run_dir / "run/log.txt"), "log": str(run_dir / "run/log.txt"),
                "coldRestartLogSha256": sha256(restart_dir / "run/log.txt"),
                "coldRestartLog": str(restart_dir / "run/log.txt")}

    def run_per_book_isolation() -> dict:
        card = output / "per-book-isolation-card.img"
        call("isolation-card-create", ["sd", "new", "--size", "2050", str(card)])
        for directory in ("/.crosspoint", "/.crosspoint/reader-books", "/.crosspoint/publisher-font-stage"):
            call(f"isolation-mkdir-{directory.rsplit('/', 1)[-1] or 'root'}",
                 ["sd", "mkdir", str(card), directory])
        books = [
            ("a-publisher-font-ttf.epub", FAMILIES["ttf"][0]),
            ("b-publisher-font-cff.epub", FAMILIES["cff"][0]),
        ]
        for filename, family_id in books:
            book_path = "/" + filename
            local_book = output / filename
            shutil.copyfile(fixture, local_book)
            call(f"isolation-seed-{filename}", ["sd", "put", str(card), str(local_book), "--to", "/"])
            local_settings = output / book_settings_path(book_path).rsplit("/", 1)[-1]
            settings_file(local_settings, family_id, book_path)
            call(f"isolation-seed-settings-{filename}", [
                "sd", "put", str(card), str(local_settings), "--to", "/.crosspoint/reader-books",
            ])

        guest_dir = output / "per-book-isolation"
        guest_dir.mkdir()
        steps = guest_dir / "steps.txt"
        steps.write_text("\n".join([
            "wait:51", "expect-log:Hardware detect: X4 Pro", "touch:17%,4%", "wait-screen:15",
            "touch:20%,40%", "wait-log:Entering activity: EpubReader", "wait-log:Page render",
            f"expect-log:Loaded publisher family={FAMILIES['ttf'][0]}", "press:home",
            "wait-log:Removed staged publisher face",
            "wait-log:Entering activity: RecentBooks", "touch:17%,4%",
            "wait-log:Entering activity: FolioLibrary", "touch:20%,46%",
            "wait-log:Entering activity: EpubReader", "wait-log:Page render",
            f"expect-log:Loaded publisher family={FAMILIES['cff'][0]}", "press:home",
            "wait-log:Removed staged publisher face",
            "wait-log:Entering activity: RecentBooks", "touch:17%,4%",
            "wait-log:Entering activity: FolioLibrary", "touch:20%,40%",
            "wait-log:Entering activity: EpubReader", "wait-log:Page render",
            f"expect-log:Loaded publisher family={FAMILIES['ttf'][0]}",
            "expect-no-log:Guru Meditation", "expect-no-log:abort()",
        ]) + "\n")
        result = call("per-book-isolation-qemu", [
            "run", str(args.build_dir), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "120", "--sd", str(card),
            "--sd-in-place", "--out", str(guest_dir / "run"), "--script", str(steps),
        ], timeout=300)
        records = [json.loads(line) for line in result.splitlines() if line.startswith("{")]
        end = next((record for record in reversed(records) if record.get("type") == "end"), None)
        if not end or not end.get("ok"):
            raise RuntimeError(f"per-book isolation QEMU scenario failed; see {guest_dir}")
        log_path = guest_dir / "run/log.txt"
        log = log_path.read_text(encoding="utf-8", errors="replace")
        requests = [int(value) for value in __import__("re").findall(r"per-book preference family=(\d+)", log)]
        expected = [FAMILIES["ttf"][0], FAMILIES["cff"][0], FAMILIES["ttf"][0]]
        if not all(value in requests for value in expected):
            raise RuntimeError(f"per-book family isolation did not restore each book: {requests}")
        removed = log.count("Removed staged publisher face")
        if removed < 2:
            raise RuntimeError(f"per-book switch should release at least two staged fonts, saw {removed}")
        return {"cardSha256": sha256(card), "guestLogSha256": sha256(log_path),
                "guestLog": str(log_path), "observedBookFamilyRequests": requests,
                "stagedFilesRemovedDuringBookSwitches": removed}

    try:
        call("qemu-version", ["--version"])
        with zipfile.ZipFile(fixture) as archive:
            names = set(archive.namelist())
            if not {"OEBPS/Fonts/Publisher.ttf", "OEBPS/Fonts/Publisher.otf"}.issubset(names):
                raise RuntimeError("fixture is missing embedded TTF/CFF resources")
        selected = [] if args.isolation_only else (
            [(args.face, FAMILIES[args.face])] if args.face else list(FAMILIES.items())
        )
        faces = [run_face(name, family_id) for name, (family_id, _) in selected]
        isolation = run_per_book_isolation() if args.face is None else None
        evidence = {
            "schema": "folio-nooir.s3.pro-qemu-publisher-fonts.v1",
            "createdUtc": datetime.now(timezone.utc).isoformat(),
            "firmwareBinSha256": sha256(args.build_dir / "firmware.bin"),
            "firmwareElfSha256": sha256(args.build_dir / "firmware.elf"),
            "fixtureSha256": sha256(fixture),
            "cffFontSha256": cff_font_sha256,
            "bookPath": BOOK_PATH,
            "readerSettingsPath": book_settings_path(BOOK_PATH),
            "faces": faces,
            "perBookIsolation": isolation,
            "invocations": invocations,
            "limitations": [
                "This runner seeds the shared per-book FamilyId directly; it validates production lookup and rendering, not chooser interaction.",
                "The shared chooser path is separately exercised by the Classic SDL2 publisher-font workflow.",
                "Weight/style catalog matching is covered by host catalog tests; the current preference selects family only.",
                "QEMU results are firmware-emulator evidence, not physical hardware validation.",
            ],
        }
        manifest = output / "evidence.json"
        manifest.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"output": str(output), "evidence": str(manifest), "faces": faces}, indent=2))
    except Exception as error:
        (output / "error.txt").write_text(f"{type(error).__name__}: {error}\n", encoding="utf-8")
        raise
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
