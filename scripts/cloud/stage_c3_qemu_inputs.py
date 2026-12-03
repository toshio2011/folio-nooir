#!/usr/bin/env python3
"""Stage the exact PlatformIO flash inputs for an ESP32-C3 QEMU boot check."""

from __future__ import annotations

import hashlib
import os
import re
import shlex
import shutil
import sys
import configparser
import csv
from pathlib import Path


FLASH_OPTIONS = {"--flash_mode", "--flash_freq", "--flash_size"}
ADDRESS = re.compile(r"0[xX][0-9a-fA-F]+\Z")
PARTITION_TABLE_OFFSET = re.compile(
    r"^\s*(?:#define\s+)?CONFIG_PARTITION_TABLE_OFFSET(?:\s+|=)(0[xX][0-9a-fA-F]+|[0-9]+)\s*$",
    re.MULTILINE,
)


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


def configured_value(config: configparser.ConfigParser, section: str, key: str) -> str:
    pending = [section]
    visited: set[str] = set()
    while pending:
        candidate = pending.pop(0)
        if candidate in visited or not config.has_section(candidate):
            continue
        visited.add(candidate)
        if config.has_option(candidate, key):
            return config.get(candidate, key).strip().strip('"')
        if config.has_option(candidate, "extends"):
            parents = [part.strip() for part in config.get(candidate, "extends").split(",") if part.strip()]
            pending[0:0] = parents
    raise ValueError(f"Could not find {key} in PlatformIO [{section}] or [base]")


def configured_option(config: configparser.ConfigParser, section: str, key: str) -> str | None:
    pending = [section]
    visited: set[str] = set()
    while pending:
        candidate = pending.pop(0)
        if candidate in visited or not config.has_section(candidate):
            continue
        visited.add(candidate)
        if config.has_option(candidate, key):
            return config.get(candidate, key).strip().strip('"')
        if config.has_option(candidate, "extends"):
            parents = [part.strip() for part in config.get(candidate, "extends").split(",") if part.strip()]
            pending[0:0] = parents
    return None


def derive_flash_inputs(build_dir: Path) -> tuple[list[str], list[tuple[str, Path]], str]:
    """Derive boot flash inputs when recent PlatformIO no longer emits flash_args."""
    repository = Path(__file__).resolve().parents[2]
    pio_config = configparser.ConfigParser(interpolation=None)
    pio_config.read(repository / "platformio.ini", encoding="utf-8")
    section = "env:gh_release_nooir168_dev_x4"

    partition_csv_name = configured_value(pio_config, section, "board_build.partitions")
    partition_csv = (repository / partition_csv_name).resolve()
    app_address_text = configured_value(pio_config, section, "board_upload.offset_address")
    app_address = int(app_address_text, 0)
    app_partition_address: int | None = None
    first_partition: tuple[str, str, int] | None = None
    with partition_csv.open("r", encoding="utf-8", newline="") as source:
        for row in csv.reader(line for line in source if not line.lstrip().startswith("#")):
            fields = [field.strip() for field in row]
            if len(fields) < 5 or fields[0] != "app0":
                if len(fields) >= 5 and first_partition is None:
                    first_partition = (fields[0], fields[1], int(fields[3], 0))
                continue
            if fields[1] != "app" or fields[2] != "ota_0":
                raise ValueError("Configured app0 partition is not the OTA_0 application partition")
            app_partition_address = int(fields[3], 0)
    if app_partition_address is None or app_partition_address != app_address:
        raise ValueError("PlatformIO upload offset does not match the configured app0 partition offset")

    table_offset_source = "generated sdkconfig"
    partition_table_address: int | None = None
    for relative in ("config/sdkconfig.h", "sdkconfig.h", "config/sdkconfig", "sdkconfig"):
        candidate = build_dir / relative
        if not candidate.is_file():
            continue
        match = PARTITION_TABLE_OFFSET.search(candidate.read_text(encoding="utf-8"))
        if match:
            partition_table_address = int(match.group(1), 0)
            break

    if partition_table_address is None:
        custom_sdkconfig = configured_option(pio_config, section, "custom_sdkconfig") or ""
        custom_match = PARTITION_TABLE_OFFSET.search(custom_sdkconfig)
        explicit_config = configured_option(pio_config, section, "board_build.partitions_offset")
        if custom_match:
            partition_table_address = int(custom_match.group(1), 0)
            table_offset_source = "PlatformIO custom_sdkconfig"
        elif explicit_config is not None:
            partition_table_address = int(explicit_config, 0)
            table_offset_source = "PlatformIO board_build.partitions_offset"
        else:
            # ESP-IDF's default is 0x8000. The checked-in map must keep its
            # first partition at 0x9000 (the next 4 KiB boundary), which
            # rejects an inconsistent table offset before merging any image.
            if first_partition != ("nvs", "data", 0x9000):
                raise ValueError("No generated partition offset; partition map does not match ESP-IDF's 0x8000 default")
            partition_table_address = 0x8000
            table_offset_source = "ESP-IDF default 0x8000 verified by the partition map"

    flash_size = configured_value(pio_config, section, "board_build.flash_size")
    flash_mode = configured_value(pio_config, section, "board_build.flash_mode")
    bootloader = build_dir / "bootloader.bin"
    partitions = build_dir / "partitions.bin"
    firmware = build_dir / "firmware.bin"
    for image in (bootloader, partitions, firmware):
        if not image.is_file():
            raise FileNotFoundError(f"Required generated flash image is missing: {image.name}")
    return ["--flash_mode", flash_mode, "--flash_size", flash_size], [
        ("0x0", bootloader),
        (hex(partition_table_address), partitions),
        (hex(app_partition_address), firmware),
    ], f"verified PlatformIO profile, partition table, and {table_offset_source}"


def stage(build_dir: Path, destination: Path) -> list[tuple[str, int, str]]:
    args_file = build_dir / "flash_args"
    if args_file.is_file():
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
        flash_argument_source = "PlatformIO flash_args"
    else:
        options, images, flash_argument_source = derive_flash_inputs(build_dir)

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
    (destination / "flash-arguments-source.txt").write_text(f"source={flash_argument_source}\n",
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
