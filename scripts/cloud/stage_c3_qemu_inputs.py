#!/usr/bin/env python3
"""Stage the exact PlatformIO flash inputs for an ESP32-C3 QEMU boot check."""

from __future__ import annotations

import hashlib
import os
import re
import shlex
import shutil
import sys
from pathlib import Path


FLASH_OPTIONS = {"--flash_mode", "--flash_freq", "--flash_size"}
ADDRESS = re.compile(r"0[xX][0-9a-fA-F]+\Z")


def resolve_input(build_dir: Path, name: str) -> Path:
    source = Path(name)
    candidates = [source] if source.is_absolute() else [build_dir / source, build_dir.parent / source]
    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()
    matches = sorted(path.resolve() for path in build_dir.rglob(source.name) if path.is_file())
    if len(matches) == 1:
        return matches[0]
    raise FileNotFoundError(f"Could not resolve one flash input for {name!r}")


def stage(build_dir: Path, destination: Path) -> list[tuple[str, int, str]]:
    args_file = build_dir / "flash_args"
    if not args_file.is_file():
        raise FileNotFoundError(f"PlatformIO did not generate {args_file.name}")
    tokens = shlex.split(args_file.read_text(encoding="utf-8"))
    options: list[str] = []
    images: list[tuple[str, Path]] = []
    index = 0
    while index < len(tokens):
        token = tokens[index]
        if token in FLASH_OPTIONS:
            if index + 1 >= len(tokens):
                raise ValueError(f"Flash option {token} has no value")
            options.extend((token, tokens[index + 1]))
            index += 2
            continue
        if ADDRESS.fullmatch(token):
            if index + 1 >= len(tokens):
                raise ValueError(f"Flash address {token} has no input file")
            images.append((token, resolve_input(build_dir, tokens[index + 1])))
            index += 2
            continue
        raise ValueError(f"Unrecognized PlatformIO flash argument: {token!r}")

    if not images or not any(path.name == "firmware.bin" for _, path in images):
        raise ValueError("PlatformIO flash arguments do not include firmware.bin")
    destination.mkdir(parents=True, exist_ok=False)
    normalized = list(options)
    manifest: list[tuple[str, int, str]] = []
    for address, source in images:
        try:
            relative = source.relative_to(build_dir.resolve())
        except ValueError:
            relative = Path("images") / source.name
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        digest = hashlib.sha256(target.read_bytes()).hexdigest()
        manifest.append((relative.as_posix(), target.stat().st_size, digest))
        normalized.extend((address, relative.as_posix()))
    (destination / "flash_args").write_text(" ".join(shlex.quote(value) for value in normalized) + "\n",
                                           encoding="utf-8")
    return manifest


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: stage_c3_qemu_inputs.py PLATFORMIO_BUILD_DIR OUTPUT_DIR", file=sys.stderr)
        return 2
    build_dir = Path(sys.argv[1]).resolve()
    destination = Path(sys.argv[2]).resolve()
    if not build_dir.is_dir():
        print(f"PlatformIO build directory does not exist: {build_dir}", file=sys.stderr)
        return 2
    if destination.exists():
        print(f"Refusing to overwrite QEMU input directory: {destination}", file=sys.stderr)
        return 2
    try:
        manifest = stage(build_dir, destination)
    except (OSError, ValueError) as error:
        print(f"Could not stage ESP32-C3 QEMU inputs: {error}", file=sys.stderr)
        return 1
    with (destination / "input-manifest.txt").open("w", encoding="utf-8") as output:
        output.write(f"source_commit={os.environ.get('GITHUB_SHA', 'unrecorded')}\n")
        output.write("target=ESP32-C3 Original X4 build profile\n")
        output.write("flash_size=16MB\n")
        for name, size, digest in manifest:
            output.write(f"file={name} bytes={size} sha256={digest}\n")
    print(f"Staged {len(manifest)} verified flash inputs in {destination.name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
