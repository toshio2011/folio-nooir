#!/usr/bin/env python3
"""Run Picco SD pack install and a separate-process cold restart."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

binary = sys.argv[1]
with tempfile.TemporaryDirectory(prefix="picco-resource-adapter-") as temp:
    root = Path(temp)
    flash = root / "factory.bin"
    flash.write_bytes(b"\xff" * 0x80000)  # Picco SPIFFS-sized stock partition.
    env = dict(os.environ, CROSSINK_TEST_SD=temp, CROSSINK_LANGUAGE_FLASH=str(flash))
    subprocess.run([binary, "validate-corrupt"], env=env, check=True)
    subprocess.run([binary, "install"], env=env, check=True)
    failed_update = dict(env, CROSSINK_TEST_FAIL_SYNC="1")
    subprocess.run([binary, "update-fail"], env=failed_update, check=True)
    (root / ".crossink/hyphenation/hyph-cs.cphyph").unlink()  # installed pack must work offline
    subprocess.run([binary, "boot"], env=env, check=True)
print("Picco SD install, interrupted-update recovery, offline cold restart and handle-ownership checks passed")
