#!/usr/bin/env python3
"""Exercise the shipped external language pack through production I18n/cache code."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

root = Path(sys.argv[1]).resolve()
binary = Path(sys.argv[2]).resolve()

with tempfile.TemporaryDirectory(prefix="nooir-language-resource-") as temporary:
    base = Path(temporary)
    sd = base / "sd"
    languages = sd / ".crossink/languages"
    languages.mkdir(parents=True)
    env = dict(os.environ, CROSSINK_TEST_SD=str(sd), CROSSINK_LANGUAGE_FLASH=str(base / "factory.bin"))

    def run(*args):
        result = subprocess.run([str(binary), *map(str, args)], env=env, text=True,
                                capture_output=True, check=True)
        return result.stdout.strip()

    assert run("boot", "EN", 0).startswith("EN|English|Settings|")
    archive = base / "languages.zip"
    subprocess.run([sys.executable, str(root / "scripts/package_languages.py"),
                    "--version", "fixture", "--source-commit",
                    "92cc0d294a27fbbdb572409d85e7b7cf8915ee53",
                    "--output", str(archive)], check=True, capture_output=True)
    with zipfile.ZipFile(archive) as package:
        pack = package.read(".crossink/languages/fr.yaml")
    source = languages / "fr.yaml"
    source.write_bytes(pack)

    assert "FR|Français|0|/.crossink/languages/fr.yaml" in run("scan")
    assert run("validate", "FR", 0, "/.crossink/languages/fr.yaml") == ""
    assert run("install", "FR", 0, "/.crossink/languages/fr.yaml").startswith("FR|1")
    # A new process models a cold restart. Strings come from the committed
    # bounded cache even after the removable source pack disappears.
    source.unlink()
    assert run("boot", "FR", 1).startswith("FR|Français|Réglages|")

    # The host adapter models the append-only firmware asset bank with a file;
    # the separate AssetCacheStorageTest covers Pro/Classic SD fallback.
    cache = base / "factory.bin"
    assert cache.is_file()
    cache.write_bytes(b"truncated")
    assert run("boot", "FR", 1).startswith("EN|English|Settings|")

print("External language pack, cache install, cold restart, English fallback, and corrupt-cache recovery passed")
