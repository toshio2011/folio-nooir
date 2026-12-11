#!/usr/bin/env python3
"""Verify staged Git LFS payload pointers against materialized local files.

Run from the source worktree as:
  scripts/verify_git_lfs_staging.py --repo /path/to/nooir-artifact-archive
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path


POINTER_RE = re.compile(
    rb"version https://git-lfs\.github\.com/spec/v1\n"
    rb"oid sha256:([0-9a-f]{64})\n"
    rb"size (0|[1-9][0-9]*)\n\Z"
)
REQUIRED_LFS_SUFFIXES = (".zip", ".bin", ".elf", ".map", ".png", ".pcap", ".tar.zst")
LFS_FILTER_CONFIG = (
    "filter.lfs.clean",
    "filter.lfs.smudge",
    "filter.lfs.process",
    "filter.lfs.required",
)


class VerificationError(RuntimeError):
    pass


def git(repo: Path, args: list[str], *, check: bool = True) -> bytes:
    result = subprocess.run(
        ["git", "-C", str(repo), *args],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    if check and result.returncode != 0:
        detail = result.stderr.decode("utf-8", "replace").strip()
        raise VerificationError(f"git {' '.join(args)} failed: {detail}")
    return result.stdout


def repo_root(repo: Path) -> Path:
    resolved = repo.resolve()
    root_text = git(resolved, ["rev-parse", "--show-toplevel"]).decode().strip()
    return Path(root_text).resolve()


def staged_paths(repo: Path) -> list[bytes]:
    return [
        entry
        for entry in git(
            repo,
            ["diff", "--cached", "--name-only", "--diff-filter=ACMRT", "-z"],
        ).split(b"\0")
        if entry
    ]


def staged_entry(repo: Path, relative: bytes) -> tuple[bytes, bytes]:
    entries = [
        item
        for item in git(repo, ["ls-files", "--stage", "-z", "--", os.fsdecode(relative)]).split(b"\0")
        if item
    ]
    exact = []
    for entry in entries:
        try:
            metadata, path = entry.split(b"\t", 1)
            mode, oid, stage = metadata.split()
        except ValueError as exc:
            raise VerificationError("Could not parse staged index entry") from exc
        if path == relative and stage == b"0":
            exact.append((mode, oid))
    if len(exact) != 1:
        raise VerificationError(f"{os.fsdecode(relative)}: expected one stage-0 index entry")
    return exact[0]


def filter_value(repo: Path, relative: bytes) -> bytes:
    fields = git(repo, ["check-attr", "--cached", "-z", "filter", "--", os.fsdecode(relative)])
    values = fields.split(b"\0")
    if len(values) < 4 or values[1] != b"filter":
        raise VerificationError(f"{os.fsdecode(relative)}: could not read staged filter attribute")
    return values[2]


def requires_lfs(relative: bytes) -> bool:
    name = os.fsdecode(relative).lower()
    return any(name.endswith(suffix) for suffix in REQUIRED_LFS_SUFFIXES)


def require_lfs_installed(repo: Path) -> None:
    installed = subprocess.run(
        ["git", "-C", str(repo), "lfs", "env"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    if installed.returncode != 0:
        raise VerificationError(
            "Git LFS is unavailable; install it and run git lfs install --local before staging payloads"
        )
    for key in LFS_FILTER_CONFIG:
        value = git(repo, ["config", "--local", "--get", key], check=False).strip()
        if not value or (key == "filter.lfs.required" and value.lower() != b"true"):
            raise VerificationError(
                "Git LFS is not configured locally; run git lfs install --local before staging payloads"
            )


def payload_path(root: Path, relative: bytes) -> Path:
    name = Path(os.fsdecode(relative))
    if name.is_absolute() or ".." in name.parts:
        raise VerificationError(f"unsafe staged path: {os.fsdecode(relative)}")
    candidate = root / name
    try:
        resolved = candidate.resolve(strict=True)
    except FileNotFoundError as exc:
        raise VerificationError(f"{os.fsdecode(relative)}: materialized payload is missing") from exc
    if not resolved.is_relative_to(root) or candidate.is_symlink() or not resolved.is_file():
        raise VerificationError(f"{os.fsdecode(relative)}: payload must be a regular file inside the archive")
    return resolved


def hash_file(path: Path) -> tuple[str, int]:
    digest = hashlib.sha256()
    size = 0
    with path.open("rb") as stream:
        while chunk := stream.read(1024 * 1024):
            size += len(chunk)
            digest.update(chunk)
    return digest.hexdigest(), size


def verify(repo: Path) -> list[str]:
    root = repo_root(repo)
    paths = staged_paths(root)
    if not paths:
        return []

    lfs_paths: list[bytes] = []
    for relative in paths:
        value = filter_value(root, relative)
        if value == b"lfs":
            lfs_paths.append(relative)
        elif requires_lfs(relative):
            raise VerificationError(f"{os.fsdecode(relative)}: archive policy requires filter=lfs")
    if not lfs_paths:
        return []

    require_lfs_installed(root)
    verified: list[str] = []
    for relative in lfs_paths:
        name = os.fsdecode(relative)
        mode, oid = staged_entry(root, relative)
        if mode not in (b"100644", b"100755"):
            raise VerificationError(f"{name}: LFS payload must be a regular staged file (mode {mode.decode()})")

        blob_size = int(git(root, ["cat-file", "-s", oid.decode("ascii")]).strip())
        if blob_size > 1024:
            raise VerificationError(f"{name}: staged pointer blob is too large to be canonical")
        pointer = git(root, ["cat-file", "blob", oid.decode("ascii")])
        match = POINTER_RE.fullmatch(pointer)
        if match is None:
            raise VerificationError(f"{name}: staged blob is not a canonical SHA-256 Git LFS pointer")

        expected_sha, expected_size = match.group(1).decode("ascii"), int(match.group(2))
        local_file = payload_path(root, relative)
        actual_sha, actual_size = hash_file(local_file)
        if actual_size != expected_size:
            raise VerificationError(f"{name}: pointer size {expected_size} does not match local size {actual_size}")
        if actual_sha != expected_sha:
            raise VerificationError(f"{name}: pointer SHA-256 does not match materialized payload")

        verified.append(f"{name}: {actual_size} bytes sha256:{actual_sha}")

    return verified


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", required=True, type=Path, help="archive Git working tree")
    args = parser.parse_args(argv)
    try:
        records = verify(args.repo)
    except VerificationError as exc:
        print(f"LFS staging verification failed: {exc}", file=sys.stderr)
        return 1

    if not records:
        print("No staged added/copied/modified/renamed files to verify.")
    else:
        print("Verified staged Git LFS payloads:")
        for record in records:
            print(f"  {record}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
