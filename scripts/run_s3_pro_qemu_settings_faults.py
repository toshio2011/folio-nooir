#!/usr/bin/env python3
"""Exercise malformed and interrupted settings-file recovery in Pro firmware QEMU.

The test first creates a fully migrated, valid settings primary/backup in a
disposable virtual SD card. It then boots two isolated copies: one with a
truncated .tmp left by an interrupted save, and one with malformed primary
JSON plus the verified backup. No physical device or firmware-write command
is used.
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
from datetime import datetime, timezone

from qemu_xdg import configure as configure_qemu_xdg


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_QEMU = ROOT / ".cloud/tools/eink-qemu-0.9.2/qemu/bin/eink-qemu"
DEFAULT_BUILD = ROOT / ".pio/build/nooir167_x4pro_ble_exp"
DEFAULT_FIXTURE = ROOT / ".cloud/qemu/fixtures/settings-DejaVuSans/settings.json"
SETTINGS = "/.crosspoint/settings.json"
BACKUP = "/.crosspoint/settings.json.bak"
TEMP = "/.crosspoint/settings.json.tmp"
LEGACY_SETTINGS = {
    "fontFamily": 0,
    "fontSize": 2,
    "sleepScreen": 3,
    "sleepTimeout": 2,
    "orientation": 0,
    "fadingFix": 1,
    "sdFontFamilyName": "DejaVuSans",
}


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for block in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


class Runner:
    def __init__(self, qemu: Path, output: Path):
        self.qemu = qemu
        self.output = output
        self.env = os.environ.copy()
        self.env.update(configure_qemu_xdg(ROOT))
        self.commands: list[dict[str, object]] = []

    def call(self, label: str, args: list[str]) -> str:
        completed = subprocess.run(
            [str(self.qemu), *args], cwd=ROOT, env=self.env,
            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            timeout=240, check=False,
        )
        (self.output / f"{label}.stdout.txt").write_text(completed.stdout, encoding="utf-8")
        normalized = [
            str(Path(value).resolve().relative_to(ROOT)) if value.startswith(str(ROOT) + os.sep) else value
            for value in args
        ]
        self.commands.append({"label": label, "argv": normalized, "returncode": completed.returncode})
        if completed.returncode:
            raise RuntimeError(f"{label} failed ({completed.returncode}); see {label}.stdout.txt")
        return completed.stdout

    def guest(self, label: str, card: Path, script: list[str], build: Path) -> Path:
        script_path = self.output / f"{label}.script.txt"
        script_path.write_text("\n".join(script) + "\n", encoding="utf-8")
        run_dir = self.output / label
        output = self.call(f"{label}.qemu", [
            "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "90",
            "--sd", str(card), "--sd-in-place", "--out", str(run_dir),
            "--script", str(script_path),
        ])
        records = [json.loads(line) for line in output.splitlines() if line.startswith("{")]
        ending = next((record for record in reversed(records) if record.get("type") == "end"), None)
        if not ending or not ending.get("ok"):
            raise RuntimeError(f"{label} QEMU script did not pass")
        return run_dir


def extract(runner: Runner, card: Path, path: str, out: Path, label: str) -> dict:
    runner.call(label, ["sd", "get", str(card), path, str(out)])
    value = json.loads(out.read_text(encoding="utf-8"))
    if not isinstance(value, dict):
        raise RuntimeError(f"{path} did not contain a settings object")
    return value


def payload_as(source: Path, output: Path, name: str) -> Path:
    destination = output / "card-payload" / name
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, destination)
    return destination


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--fixture", type=Path, default=DEFAULT_FIXTURE)
    parser.add_argument("--firmware-source-commit", default="30fd6f7b34f2aa8b58824ede5247d751c3b668dc")
    parser.add_argument("--output", type=Path, help="new output directory under .cloud/qemu/runs")
    args = parser.parse_args()
    qemu, build, fixture = args.qemu.resolve(), args.build_dir.resolve(), args.fixture.resolve()
    if not qemu.is_file() or not (build / "firmware.bin").is_file() or not (build / "firmware.elf").is_file():
        parser.error("eink-qemu and matching Pro firmware.bin/firmware.elf are required")
    if not fixture.exists() and fixture == DEFAULT_FIXTURE:
        fixture.parent.mkdir(parents=True, exist_ok=True)
        fixture.write_text(json.dumps(LEGACY_SETTINGS, separators=(",", ":")) + "\n", encoding="utf-8")
    if not fixture.is_file():
        parser.error(f"legacy settings fixture is missing: {fixture}")

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    output = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-settings-faults-{stamp}").resolve()
    if output.exists():
        parser.error(f"output directory already exists: {output}")
    output.mkdir(parents=True)
    runner = Runner(qemu, output)
    base_card = output / "valid-base-card.img"
    interrupted_card = output / "interrupted-temp-card.img"
    malformed_card = output / "malformed-primary-card.img"
    try:
        runner.call("qemu-version", ["--version"])
        runner.call("base-card-create", ["sd", "new", "--size", "2050", str(base_card)])
        runner.call("base-card-mkdir", ["sd", "mkdir", str(base_card), "/.crosspoint"])
        runner.call("base-fixture-install", ["sd", "put", str(base_card), str(fixture), "--to", "/.crosspoint"])
        runner.guest("make-valid-settings", base_card, [
            "wait:51",
            "wait-log:settings_save_phase=temp_validation read=1 parse=1 validation=1",
            "wait-log:settings_save_phase=primary_promoted_from_validated_temp",
            "wait-log:Entering activity: RecentBooks",
        ], build)
        valid_main = output / "valid-settings-main.json"
        valid_backup = output / "valid-settings-backup.json"
        base_main = extract(runner, base_card, SETTINGS, valid_main, "extract-valid-main")
        base_backup = extract(runner, base_card, BACKUP, valid_backup, "extract-valid-backup")
        if base_main.get("fadingFix") != 1 or base_backup.get("fadingFix") != 1:
            raise RuntimeError("migrated primary and backup do not contain valid required settings")
        valid_digest = sha256(valid_main)
        backup_digest = sha256(valid_backup)

        runner.call("interrupted-card-create", ["sd", "new", "--size", "2050", str(interrupted_card)])
        runner.call("interrupted-card-mkdir", ["sd", "mkdir", str(interrupted_card), "/.crosspoint"])
        runner.call("install-interrupted-main", ["sd", "put", str(interrupted_card), str(payload_as(valid_main, output, "settings.json")), "--to", "/.crosspoint"])
        runner.call("install-interrupted-backup", ["sd", "put", str(interrupted_card), str(payload_as(valid_backup, output, "settings.json.bak")), "--to", "/.crosspoint"])
        truncated_temp = output / "interrupted-settings.tmp"
        truncated_temp.write_bytes(valid_main.read_bytes()[:97])
        runner.call("install-interrupted-temp", ["sd", "put", str(interrupted_card), str(payload_as(truncated_temp, output, "settings.json.tmp")), "--to", "/.crosspoint"])
        interrupted_run = runner.guest("interrupted-temp-rejection", interrupted_card, [
            "wait:51",
            "wait-log:settings_candidate=main exists=1 read=1 parse=1 validation=1",
            "wait-log:settings_candidates main=valid bak=not_checked tmp=not_checked selected=main",
            "wait-log:Entering activity: RecentBooks",
        ], build)
        after_interrupted = output / "after-interrupted-temp-main.json"
        extract(runner, interrupted_card, SETTINGS, after_interrupted, "extract-after-interrupted-temp")
        if sha256(after_interrupted) != valid_digest:
            raise RuntimeError("truncated temporary document changed the valid primary")

        runner.call("malformed-card-create", ["sd", "new", "--size", "2050", str(malformed_card)])
        runner.call("malformed-card-mkdir", ["sd", "mkdir", str(malformed_card), "/.crosspoint"])
        runner.call("install-malformed-backup", ["sd", "put", str(malformed_card), str(payload_as(valid_backup, output, "settings.json.bak")), "--to", "/.crosspoint"])
        malformed_primary = output / "card-payload" / "settings.json"
        malformed_primary.write_text('{"orientation":0,"fontSize":', encoding="utf-8")
        runner.call("install-malformed-primary", ["sd", "put", str(malformed_card), str(malformed_primary), "--to", "/.crosspoint"])
        malformed_run = runner.guest("malformed-primary-backup-recovery", malformed_card, [
            "wait:51",
            "wait-log:settings_candidate=main exists=1 read=1 parse=0 validation=0",
            "wait-log:settings_candidate=bak exists=1 read=1 parse=1 validation=1",
            "wait-log:settings_source=bak",
            "wait-log:settings_candidates main=malformed bak=valid tmp=not_checked selected=bak",
            "wait-log:Entering activity: RecentBooks",
        ], build)
        restored_main = output / "malformed-primary-restored-main.json"
        restored = extract(runner, malformed_card, SETTINGS, restored_main, "extract-malformed-recovery")
        if restored != base_main:
            raise RuntimeError("malformed primary was not recovered and rewritten to the canonical migrated settings")

        evidence = {
            "schema": "folio-nooir.s3.pro-qemu-settings-faults.v1",
            "created_utc": datetime.now(timezone.utc).isoformat(),
            "source_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
            "firmware_source_commit": args.firmware_source_commit,
            "firmware_bin_sha256": sha256(build / "firmware.bin"),
            "firmware_elf_sha256": sha256(build / "firmware.elf"),
            "fixture_sha256": sha256(fixture),
            "qemu_version": "eink-qemu 0.9.2",
            "firmware_writes": "not performed",
            "case_results": {
                "interrupted_truncated_temp_rejected_primary_preserved": {
                    "passed": True, "run_dir": interrupted_run.name,
                    "settings_sha256_before": valid_digest,
                    "settings_sha256_after": sha256(after_interrupted),
                },
                "malformed_primary_fell_back_to_valid_backup": {
                    "passed": True, "run_dir": malformed_run.name,
                    "backup_settings_sha256": backup_digest,
                    "restored_settings_sha256": sha256(restored_main),
                },
            },
            "commands": runner.commands,
            "limitations": [
                "Tests boot recovery from filesystem states left by interrupted writes; they do not cut power during an active write operation.",
                "QEMU firmware execution is not physical SD-card validation.",
                "Virtual SD images are disposable and must never be passed to physical flashing tools.",
            ],
        }
        (output / "evidence.json").write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"passed": True, "output": str(output), "cases": list(evidence["case_results"])}))
        return 0
    except Exception as error:
        (output / "failure.txt").write_text(f"{type(error).__name__}: {error}\n", encoding="utf-8")
        print(f"FAILED: {error}\nPartial evidence: {output}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
