"""Verify the generated S3 USB MSC patch keeps writes checked and reads untouched."""

from __future__ import annotations

import importlib.util
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
SDK = ROOT / "freeink-sdk-s3"
SOURCE_PATH = "libs/hardware/UsbMassStorage/src/UsbMassStorage.cpp"


def main() -> None:
    pristine = subprocess.run(
        ["git", "-c", f"safe.directory={SDK}", "-C", str(SDK), "show", f"HEAD:{SOURCE_PATH}"],
        check=True,
        capture_output=True,
        text=True,
    ).stdout
    spec = importlib.util.spec_from_file_location(
        "patch_nooir_usb_msc_watchdog", ROOT / "scripts/patch_nooir_usb_msc_watchdog.py"
    )
    if spec is None or spec.loader is None:
        raise RuntimeError("could not load the USB MSC patch helper")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    patched = module.patch_source(pristine)

    read = patched.split("int32_t mscRead(", 1)[1].split("int32_t mscWrite(", 1)[0]
    write = patched.split("int32_t mscWrite(", 1)[1].split("bool mscStartStop(", 1)[0]
    assert "NOOIR_USB_MSC_WDT_CHUNKED_IO" in patched
    assert "kSectorsPerWatchdogYield" in read and "serviceTransferWatchdog()" in read
    assert "syncDevice()" not in read
    assert "kSectorsPerWatchdogYield" in write and "serviceTransferWatchdog()" in write
    assert write.count("if (!dev->syncDevice())") == 1
    assert write.index("if (!dev->syncDevice())") < write.index("owner->markAccessed()")
    print("PASS: pristine source patch chunks reads/writes and preserves checked write sync")


if __name__ == "__main__":
    main()
