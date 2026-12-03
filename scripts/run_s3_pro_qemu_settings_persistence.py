#!/usr/bin/env python3
"""Exercise X4 Pro settings migration, recovery, and restart in eink-qemu.

The QEMU SD card and all emulator state are disposable and live in .cloud.
This executes firmware in QEMU only; it does not access physical devices.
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
CARD_SETTINGS = "/.crosspoint/settings.json"
CARD_BACKUP = "/.crosspoint/settings.json.bak"
REQUIRED_LEGACY = {
    "orientation": 0,
    "fadingFix": 1,
    "fontFamily": 0,
    "fontSize": 2,
    "sleepScreen": 3,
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

    def run_guest(self, label: str, card: Path, script: list[str], build: Path) -> Path:
        script_path = self.output / f"{label}.script.txt"
        script_path.write_text("\n".join(script) + "\n", encoding="utf-8")
        run_dir = self.output / label
        args = [
            "run", str(build), "--machine", "x4pro", "--panel", "uc8279-68",
            "--power-hold", "50000", "--sleep", "off", "--timeout", "90",
            "--sd", str(card), "--sd-in-place", "--out", str(run_dir),
            "--script", str(script_path),
        ]
        stdout = self.call(f"{label}.qemu", args)
        endings = [line for line in stdout.splitlines() if line.startswith("{")]
        if not endings:
            raise RuntimeError(f"{label} returned no JSON report")
        result = json.loads(endings[-1])
        if result.get("type") == "end" and not result.get("ok"):
            raise RuntimeError(f"{label} QEMU script failed: {result}")
        if result.get("type") != "end" or not result.get("ok"):
            raise RuntimeError(f"{label} QEMU did not report a successful end: {result}")
        return run_dir


def extract(runner: Runner, card: Path, card_path: str, destination: Path, label: str) -> dict:
    runner.call(label, ["sd", "get", str(card), card_path, str(destination)])
    with destination.open(encoding="utf-8") as handle:
        value = json.load(handle)
    if not isinstance(value, dict):
        raise RuntimeError(f"{card_path} must contain a JSON object")
    return value


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD)
    parser.add_argument("--qemu", type=Path, default=DEFAULT_QEMU)
    parser.add_argument("--fixture", type=Path, default=DEFAULT_FIXTURE)
    parser.add_argument("--firmware-source-commit", default="30fd6f7b34f2aa8b58824ede5247d751c3b668dc")
    parser.add_argument("--output", type=Path, help="new output directory under .cloud/qemu/runs")
    args = parser.parse_args()

    build = args.build_dir.resolve()
    qemu = args.qemu.resolve()
    fixture = args.fixture.resolve()
    if not fixture.exists() and fixture == DEFAULT_FIXTURE:
        fixture.parent.mkdir(parents=True, exist_ok=True)
        fixture.write_text(
            json.dumps({
                "fontFamily": 0,
                "fontSize": 2,
                "sleepScreen": 3,
                "sleepTimeout": 2,
                "orientation": 0,
                "fadingFix": 1,
                "sdFontFamilyName": "DejaVuSans",
            }, separators=(",", ":")) + "\n",
            encoding="utf-8",
        )
    if not (build / "firmware.bin").is_file() or not (build / "firmware.elf").is_file():
        parser.error(f"matching firmware.bin and firmware.elf are required in {build}")
    if not qemu.is_file() or not fixture.is_file():
        parser.error("QEMU CLI and legacy settings fixture must exist; see docs/S3_CLOUD_BUILD.md")

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    output = (args.output or ROOT / ".cloud/qemu/runs" / f"pro-settings-persistence-{stamp}").resolve()
    if output.exists():
        parser.error(f"output directory already exists: {output}")
    output.mkdir(parents=True)
    runner = Runner(qemu, output)
    card = output / "migration-card.img"
    recovery_card = output / "backup-recovery-card.img"
    try:
        runner.call("qemu-version", ["--version"])
        runner.call("card-create", ["sd", "new", "--size", "2050", str(card)])
        runner.call("card-layout", ["sd", "mkdir", str(card), "/.crosspoint"])
        runner.call("fixture-install", ["sd", "put", str(card), str(fixture), "--to", "/.crosspoint"])
        first = runner.run_guest("migration", card, [
            "wait:51",
            "wait-log:settings_candidate=main exists=1 read=1 parse=1 validation=1",
            "wait-log:settings_source=main",
            "wait-log:settings_save_phase=temp_validation read=1 parse=1 validation=1",
            "wait-log:settings_save_phase=primary_promoted_from_validated_temp",
            "wait-log:Entering activity: RecentBooks",
        ], build)

        migrated_path = output / "migrated-settings.json"
        backup_path = output / "migrated-settings.bak.json"
        migrated = extract(runner, card, CARD_SETTINGS, migrated_path, "extract-migrated-main")
        backup = extract(runner, card, CARD_BACKUP, backup_path, "extract-migrated-backup")
        for name, data in (("main", migrated), ("backup", backup)):
            missing = {key: value for key, value in REQUIRED_LEGACY.items() if data.get(key) != value}
            if missing:
                raise RuntimeError(f"legacy fields missing or changed in {name}: {missing}")
        if not {"touchReaderControls", "frontButtonFollowOrientation", "tiltPageTurn"}.issubset(migrated):
            raise RuntimeError("migrated settings do not retain all hidden device settings")

        digest_before_restart = sha256(migrated_path)
        restart = runner.run_guest("cold-restart", card, [
            "wait:51",
            "wait-log:settings_candidate=main exists=1 read=1 parse=1 validation=1",
            "wait-log:settings_source=main",
            "wait-log:settings_candidates main=valid",
            "wait-log:Entering activity: RecentBooks",
        ], build)
        restart_copy = output / "after-restart-settings.json"
        extract(runner, card, CARD_SETTINGS, restart_copy, "extract-after-restart")
        digest_after_restart = sha256(restart_copy)
        if digest_before_restart != digest_after_restart:
            raise RuntimeError("settings bytes changed across a cold restart")

        shutil.copyfile(card, recovery_card)
        runner.call("remove-primary-for-recovery", ["sd", "rm", str(recovery_card), CARD_SETTINGS])
        recovery = runner.run_guest("backup-recovery", recovery_card, [
            "wait:51",
            "wait-log:settings_candidate=bak exists=1 read=1 parse=1 validation=1",
            "wait-log:settings_source=bak",
            "wait-log:settings_candidates main=missing bak=valid tmp=not_checked selected=bak",
            "wait-log:Entering activity: RecentBooks",
        ], build)
        restored_path = output / "restored-settings.json"
        restored = extract(runner, recovery_card, CARD_SETTINGS, restored_path, "extract-restored-main")
        if restored != migrated:
            raise RuntimeError("backup-recovered main settings differ from migrated primary")

        report = {
            "schema": "folio-nooir.s3.pro-qemu-settings-persistence.v1",
            "created_utc": datetime.now(timezone.utc).isoformat(),
            "source_commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
            "firmware_source_commit": args.firmware_source_commit,
            "firmware_bin_sha256": sha256(build / "firmware.bin"),
            "firmware_elf_sha256": sha256(build / "firmware.elf"),
            "fixture_sha256": sha256(fixture),
            "qemu_version": "eink-qemu 0.9.2",
            "secure_configuration": {"tls_relevant": "not applicable to offline guest run", "firmware_writes": "not performed"},
            "case_results": {
                "migration_temp_validation_and_primary_promotion": {"passed": True, "run_dir": first.name},
                "backup_recovery": {"passed": True, "run_dir": recovery.name, "source": "bak"},
                "cold_restart": {"passed": True, "run_dir": restart.name, "settings_sha256_before": digest_before_restart, "settings_sha256_after": digest_after_restart},
            },
            "settings": {
                "migrated_main_sha256": sha256(migrated_path),
                "migrated_backup_sha256": sha256(backup_path),
                "restored_main_sha256": sha256(restored_path),
                "required_legacy_fields": REQUIRED_LEGACY,
                "hidden_device_fields_present": ["touchReaderControls", "frontButtonFollowOrientation", "tiltPageTurn"],
            },
            "commands": runner.commands,
            "limitations": [
                "QEMU firmware execution is emulator evidence, not physical-device validation.",
                "The QEMU CLI stores XDG state in .cloud/qemu to avoid read-only /home state.",
                "SD image is disposable and QEMU-only; never flash it to a device.",
                "This case validates persistence migration/recovery/restart, not all five reader formats.",
            ],
        }
        (output / "evidence.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(json.dumps({"passed": True, "output": str(output), "evidence": "evidence.json", "cases": list(report["case_results"])}))
        return 0
    except Exception as error:  # preserve partial logs to aid recovery
        (output / "failure.txt").write_text(f"{type(error).__name__}: {error}\n", encoding="utf-8")
        print(f"FAILED: {error}\nPartial evidence: {output}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
