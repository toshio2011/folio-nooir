#!/usr/bin/env python3
"""Verify staged artifact payloads are canonical Git LFS pointers.

Run after `git add` and before every archive commit. The staged index blob is
checked (not just the working-tree file), then its LFS oid/size is compared to
the local payload so a missing or stale object cannot pass unnoticed.
"""

from __future__ import annotations

import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import sys


ARTIFACT_SUFFIXES = {".zip", ".7z", ".tar", ".gz", ".bin", ".elf", ".uf2", ".img"}
POINTER_OID = re.compile(rb"^oid sha256:([0-9a-f]{64})$", re.MULTILINE)
POINTER_SIZE = re.compile(rb"^size ([0-9]+)$", re.MULTILINE)


def git(repo: Path, *args: str, check: bool = True) -> subprocess.CompletedProcess[bytes]:
    result = subprocess.run(["git", *args], cwd=repo, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if check and result.returncode:
        raise RuntimeError(result.stderr.decode("utf-8", "replace").strip() or f"git {' '.join(args)} failed")
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, default=Path.cwd(), help="archive Git worktree (default: current directory)")
    parser.add_argument("--min-bytes", type=int, default=1024 * 1024, help="also require LFS for files this large")
    args = parser.parse_args()
    repo = args.repo.resolve()
    try:
        staged = git(repo, "diff", "--cached", "--name-only", "--diff-filter=ACMR", "-z").stdout
        paths = [Path(item.decode("utf-8", "surrogateescape")) for item in staged.split(b"\0") if item]
        targets: list[Path] = []
        for rel in paths:
            file_path = repo / rel
            attrs = git(repo, "check-attr", "filter", "--", rel.as_posix()).stdout.decode("utf-8", "replace").strip()
            if attrs.endswith(": filter: lfs") or rel.suffix.lower() in ARTIFACT_SUFFIXES or (file_path.is_file() and file_path.stat().st_size >= args.min_bytes):
                targets.append(rel)
        if not targets:
            print("No staged artifact payloads require LFS pointer checks.")
            return 0

        failures: list[str] = []
        verified = 0
        for rel in targets:
            label = rel.as_posix()
            attrs = git(repo, "check-attr", "filter", "--", label).stdout.decode("utf-8", "replace").strip()
            if not attrs.endswith(": filter: lfs"):
                failures.append(f"{label}: .gitattributes does not select filter=lfs")
                continue
            file_path = repo / rel
            if not file_path.is_file():
                failures.append(f"{label}: staged artifact has no local payload for oid/size validation")
                continue
            staged_blob = git(repo, "show", f":{label}").stdout
            check = subprocess.run(["git", "lfs", "pointer", "--strict", "--check", "--stdin"], cwd=repo, input=staged_blob, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            if check.returncode:
                failures.append(f"{label}: staged index content is not a canonical LFS pointer")
                continue
            oid_match, size_match = POINTER_OID.search(staged_blob), POINTER_SIZE.search(staged_blob)
            if not oid_match or not size_match:
                failures.append(f"{label}: pointer is missing oid or size")
                continue
            payload_hash = hashlib.sha256()
            payload_size = 0
            with file_path.open("rb") as handle:
                for block in iter(lambda: handle.read(1024 * 1024), b""):
                    payload_hash.update(block)
                    payload_size += len(block)
            if oid_match.group(1).decode() != payload_hash.hexdigest() or int(size_match.group(1)) != payload_size:
                failures.append(f"{label}: staged pointer oid/size does not match local payload")
                continue
            verified += 1
            print(f"PASS {label}: canonical LFS pointer, oid and size match payload ({payload_size} bytes)")

        if failures:
            print("\n".join(f"FAIL {failure}" for failure in failures), file=sys.stderr)
            return 1
        print(f"Verified {verified} staged Git LFS artifact pointer(s).")
        return 0
    except Exception as error:
        print(f"LFS staging verification failed: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
