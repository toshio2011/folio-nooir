#!/usr/bin/env python3
"""Apply or verify the shared clang-format-21.1.8 changed-line gate.

Local use: BASE_SHA=<integration-base> python3 scripts/check_cpp_format.py --fix
Then rerun without --fix before pushing. CI calls the same script with the PR base.
"""

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

CPP_PATHS = ("*.c", "*.cpp", "*.h", "*.hpp")
EXCLUDED_PREFIXES = (
    "lib/EpdFont/builtinFonts/",
    "lib/Epub/Epub/hyphenation/generated/",
    "lib/uzlib/",
    "lib/miniz/third_party/",
)
FORMATTER_VERSION = "21.1.8"


def run(command, *, capture=False):
    return subprocess.run(
        command,
        check=True,
        text=True,
        capture_output=capture,
    )


def changed_ranges(base):
    diff = run(
        [
            "git",
            "diff",
            "--no-color",
            "--unified=0",
            "--diff-filter=ACMRT",
            base,
            "--",
            *CPP_PATHS,
        ],
        capture=True,
    ).stdout
    ranges = {}
    path = None
    for line in diff.splitlines():
        if line.startswith("+++ b/"):
            path = line[6:]
        elif line.startswith("@@") and path:
            match = re.search(r"\+(\d+)(?:,(\d+))?", line)
            if match:
                first = int(match.group(1))
                count = int(match.group(2) or "1")
                if count:
                    ranges.setdefault(path, []).append((first, first + count - 1))

    untracked = run(
        ["git", "ls-files", "--others", "--exclude-standard"], capture=True
    ).stdout.splitlines()
    for path in untracked:
        if path.endswith((".c", ".cpp", ".h", ".hpp")) and Path(path).is_file():
            ranges.setdefault(path, []).append((1, max(1, len(Path(path).read_text().splitlines()))))
    return ranges


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", default=os.environ.get("BASE_SHA"), help="base commit for the change")
    parser.add_argument("--fix", action="store_true", help="format changed C++ ranges in place")
    args = parser.parse_args()
    if not args.base:
        parser.error("pass --base or set BASE_SHA")

    formatter = os.environ.get("CLANG_FORMAT", "clang-format")
    version = run([formatter, "--version"], capture=True).stdout.strip()
    if f"{FORMATTER_VERSION}" not in version:
        raise RuntimeError(f"Expected clang-format {FORMATTER_VERSION}, got: {version}")

    ranges = changed_ranges(args.base)
    targets = {
        path: changed
        for path, changed in ranges.items()
        if not path.startswith(EXCLUDED_PREFIXES) and Path(path).is_file()
    }

    for path, changed in sorted(targets.items()):
        command = [formatter, "-style=file"]
        if args.fix:
            command.append("-i")
        else:
            command.extend(["--dry-run", "--Werror"])
        for first, last in changed:
            command.extend([f"--lines={first}:{last}"])
        run([*command, path])

    action = "formatted" if args.fix else "checked"
    print(f"clang-format {FORMATTER_VERSION}: {action} {len(targets)} changed C++ files")
    return 0


if __name__ == "__main__":
    sys.exit(main())
