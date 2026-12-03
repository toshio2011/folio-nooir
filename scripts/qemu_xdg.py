#!/usr/bin/env python3
"""Create and export disposable XDG paths for eink-qemu in Cloud workspaces."""

from __future__ import annotations

import argparse
from pathlib import Path
import shlex


def configure(root: Path) -> dict[str, str]:
    qemu_state = root.resolve() / ".cloud/qemu"
    values = {
        "XDG_DATA_HOME": str(qemu_state / "xdg-data"),
        "XDG_CONFIG_HOME": str(qemu_state / "xdg-config"),
        "XDG_CACHE_HOME": str(qemu_state / "xdg-cache"),
    }
    for value in values.values():
        Path(value).mkdir(parents=True, exist_ok=True)
    return values


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--github-env", type=Path, help="append variables to this GitHub Actions env file")
    parser.add_argument("--print-shell", action="store_true", help="print safely quoted export commands")
    args = parser.parse_args()
    values = configure(Path(__file__).resolve().parents[1])
    if args.github_env:
        with args.github_env.open("a", encoding="utf-8") as handle:
            for name, value in values.items():
                handle.write(f"{name}={value}\n")
    if args.print_shell:
        for name, value in values.items():
            print(f"export {name}={shlex.quote(value)}")
    else:
        for name, value in values.items():
            print(f"{name}={value}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
