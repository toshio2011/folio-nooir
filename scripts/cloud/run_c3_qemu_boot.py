#!/usr/bin/env python3
"""Run the real Original-X4 C3 flash image to the first app hardware marker."""

from __future__ import annotations

import argparse
import hashlib
import os
import selectors
import signal
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path


APP_MARKER = b"Hardware detect: X4"


def terminate(process: subprocess.Popen[bytes]) -> None:
    if process.poll() is not None:
        return
    try:
        os.killpg(process.pid, signal.SIGTERM)
        process.wait(timeout=5)
    except (ProcessLookupError, subprocess.TimeoutExpired):
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        process.wait(timeout=5)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("qemu_binary", type=Path)
    parser.add_argument("flash_image", type=Path)
    parser.add_argument("output_directory", type=Path)
    parser.add_argument("--max-seconds", type=float, default=45.0)
    parser.add_argument("--firmware-profile", default="gh_release_nooir168_qemu_x4")
    parser.add_argument(
        "--disable-emulated-timer-group-watchdogs",
        action="store_true",
        help="disable QEMU's Timer Group watchdog model for a boot-only diagnostic",
    )
    args = parser.parse_args()

    qemu = args.qemu_binary.resolve()
    flash = args.flash_image.resolve()
    output = args.output_directory.resolve()
    if not qemu.is_file() or not os.access(qemu, os.X_OK):
        print("Pinned Espressif QEMU executable is missing or not executable", file=sys.stderr)
        return 2
    if not flash.is_file() or flash.stat().st_size != 16 * 1024 * 1024:
        print("QEMU flash image must be exactly 16 MiB", file=sys.stderr)
        return 2
    if output.exists():
        print("Refusing to overwrite QEMU output directory", file=sys.stderr)
        return 2
    output.mkdir(parents=True)

    input_flash_sha = hashlib.sha256(flash.read_bytes()).hexdigest()
    working_flash_fd, working_flash_name = tempfile.mkstemp(prefix="nooir-qemu-flash-", suffix=".bin")
    os.close(working_flash_fd)
    working_flash = Path(working_flash_name)
    shutil.copyfile(flash, working_flash)

    debug_log = output / "qemu-debug.log"
    command = [
        str(qemu),
        # Follow Espressif's supported headless invocation. QEMU's nographic
        # serial/monitor mux routes UART0 to stdout, which this runner records.
        "-nographic",
        "-icount",
        "3",
        "-d",
        "guest_errors,unimp,cpu_reset",
        "-D",
        str(debug_log),
    ]
    if args.disable_emulated_timer_group_watchdogs:
        command.extend(
            [
                "-global",
                "driver=timer.esp32c3.timg,property=wdt_disable,value=true",
            ]
        )
    command.extend(["-machine", "esp32c3", "-drive", f"file={working_flash},if=mtd,format=raw"])
    start = time.monotonic()
    process = subprocess.Popen(
        command,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        bufsize=0,
        start_new_session=True,
    )
    assert process.stdout is not None
    selector = selectors.DefaultSelector()
    selector.register(process.stdout, selectors.EVENT_READ)
    serial_log = output / "qemu-serial.log"
    log = bytearray()
    matched = False
    timed_out = False
    with serial_log.open("wb") as stream:
        while time.monotonic() - start < args.max_seconds:
            if process.poll() is not None and not selector.select(timeout=0):
                break
            for key, _ in selector.select(timeout=0.2):
                chunk = os.read(key.fileobj.fileno(), 4096)
                if not chunk:
                    selector.unregister(key.fileobj)
                    continue
                log.extend(chunk)
                stream.write(chunk)
                stream.flush()
                if APP_MARKER in log:
                    matched = True
                    break
            if matched:
                break
            if process.poll() is not None:
                break
        else:
            timed_out = True
    terminate(process)
    duration = time.monotonic() - start
    image_sha = hashlib.sha256(working_flash.read_bytes()).hexdigest()
    working_flash.unlink(missing_ok=True)
    report = output / "qemu-report.txt"
    report.write_text(
        "emulator=Espressif QEMU for ESP32-C3\n"
        "target=Original X4 application firmware / ESP32-C3\n"
        "mode=actual firmware boot through app hardware discovery; no e-ink UI emulation\n"
        f"firmware_profile={args.firmware_profile}\n"
        "console=UART0; USB CDC disabled in the QEMU-only build profile\n"
        f"qemu_timer_group_watchdogs={'disabled for boot-only diagnostic; firmware watchdog behavior not validated' if args.disable_emulated_timer_group_watchdogs else 'enabled'}\n"
        f"flash_bytes={flash.stat().st_size}\n"
        f"input_flash_sha256={input_flash_sha}\n"
        f"post_boot_flash_sha256={image_sha}\n"
        f"app_hardware_marker={'reached' if matched else 'not reached'}\n"
        f"stopped_by={'marker' if matched else 'timeout' if timed_out else 'process_exit'}\n"
        f"elapsed_seconds={duration:.3f}\n"
        f"serial_log_bytes={serial_log.stat().st_size}\n"
        f"qemu_debug_log_bytes={debug_log.stat().st_size if debug_log.exists() else 0}\n"
        f"qemu_exit_code={process.returncode}\n",
        encoding="utf-8",
    )
    if not matched:
        print("QEMU did not reach the Original X4 app hardware-discovery marker", file=sys.stderr)
        return 1
    print("QEMU reached the Original X4 app hardware-discovery marker")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
