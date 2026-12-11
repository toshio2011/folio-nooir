from __future__ import annotations

import hashlib
import subprocess
import tempfile
import unittest
from pathlib import Path

from verify_git_lfs_staging import VerificationError, verify


class VerifyGitLfsStagingTest(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.repo = Path(self.temp.name) / "archive"
        self.repo.mkdir()
        self.git("init", "-q")
        self.git("config", "user.name", "Archive verifier test")
        self.git("config", "user.email", "verifier-test@example.invalid")
        (self.repo / ".gitattributes").write_text(
            "*.bin filter=lfs diff=lfs merge=lfs -text\n"
            "*.zip filter=lfs diff=lfs merge=lfs -text\n",
            encoding="utf-8",
        )
        self.git("add", ".gitattributes")
        self.git("commit", "-qm", "initialize test archive")
        self.install_lfs_config()

    def tearDown(self) -> None:
        self.temp.cleanup()

    def git(self, *args: str, input: bytes | None = None) -> bytes:
        return subprocess.run(
            ["git", "-C", str(self.repo), *args],
            input=input,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=True,
        ).stdout

    def install_lfs_config(self) -> None:
        self.git("config", "--local", "filter.lfs.clean", "git-lfs clean -- %f")
        self.git("config", "--local", "filter.lfs.smudge", "git-lfs smudge -- %f")
        self.git("config", "--local", "filter.lfs.process", "git-lfs filter-process")
        self.git("config", "--local", "filter.lfs.required", "true")

    def stage_pointer(
        self,
        name: str = "candidate.bin",
        payload: bytes = b"verified firmware payload",
        *,
        pointer_sha: str | None = None,
        pointer_size: int | None = None,
        mode: str = "100644",
    ) -> Path:
        path = self.repo / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(payload)
        sha = pointer_sha or hashlib.sha256(payload).hexdigest()
        size = len(payload) if pointer_size is None else pointer_size
        pointer = (
            "version https://git-lfs.github.com/spec/v1\n"
            f"oid sha256:{sha}\n"
            f"size {size}\n"
        ).encode("ascii")
        oid = self.git("hash-object", "-w", "--stdin", input=pointer).decode().strip()
        self.git("update-index", "--add", "--cacheinfo", f"{mode},{oid},{name}")
        return path

    def test_accepts_canonical_pointer_matching_materialized_payload(self) -> None:
        self.stage_pointer("images/device.bin")
        self.assertEqual(len(verify(self.repo)), 1)

    def test_ignores_staged_text_files_without_lfs_filter(self) -> None:
        (self.repo / "README.md").write_text("text metadata\n", encoding="utf-8")
        self.git("add", "README.md")
        self.assertEqual(verify(self.repo), [])

    def test_rejects_policy_payload_without_lfs_attribute(self) -> None:
        (self.repo / ".gitattributes").write_text("*.zip filter=lfs diff=lfs merge=lfs -text\n")
        self.git("add", ".gitattributes")
        self.stage_pointer("firmware.bin")
        with self.assertRaisesRegex(VerificationError, "requires filter=lfs"):
            verify(self.repo)

    def test_rejects_missing_local_git_lfs_configuration(self) -> None:
        self.stage_pointer()
        self.git("config", "--local", "--unset-all", "filter.lfs.process")
        with self.assertRaisesRegex(VerificationError, "git lfs install --local"):
            verify(self.repo)

    def test_rejects_noncanonical_staged_pointer(self) -> None:
        self.stage_pointer()
        oid = self.git("hash-object", "-w", "--stdin", input=b"version https://git-lfs.github.com/spec/v1\n").decode().strip()
        self.git("update-index", "--add", "--cacheinfo", f"100644,{oid},candidate.bin")
        with self.assertRaisesRegex(VerificationError, "canonical"):
            verify(self.repo)

    def test_rejects_oversized_index_blob(self) -> None:
        self.stage_pointer()
        oid = self.git("hash-object", "-w", "--stdin", input=b"x" * 2048).decode().strip()
        self.git("update-index", "--add", "--cacheinfo", f"100644,{oid},candidate.bin")
        with self.assertRaisesRegex(VerificationError, "too large"):
            verify(self.repo)

    def test_rejects_hash_mismatch(self) -> None:
        self.stage_pointer(pointer_sha="0" * 64)
        with self.assertRaisesRegex(VerificationError, "SHA-256"):
            verify(self.repo)

    def test_rejects_size_mismatch(self) -> None:
        self.stage_pointer(pointer_size=1)
        with self.assertRaisesRegex(VerificationError, "pointer size"):
            verify(self.repo)

    def test_rejects_missing_materialized_payload(self) -> None:
        self.stage_pointer()
        (self.repo / "candidate.bin").unlink()
        with self.assertRaisesRegex(VerificationError, "payload is missing"):
            verify(self.repo)

    def test_rejects_symlink_staging_mode(self) -> None:
        self.stage_pointer(mode="120000")
        with self.assertRaisesRegex(VerificationError, "regular staged file"):
            verify(self.repo)

    def test_rejects_lfs_filter_marked_optional(self) -> None:
        self.stage_pointer()
        self.git("config", "--local", "filter.lfs.required", "false")
        with self.assertRaisesRegex(VerificationError, "git lfs install --local"):
            verify(self.repo)

    def test_rejects_regular_to_symlink_type_change(self) -> None:
        (self.repo / "candidate.bin").write_bytes(b"initial")
        self.git("add", "candidate.bin")
        self.git("commit", "-qm", "initial binary")
        self.stage_pointer(mode="120000")
        with self.assertRaisesRegex(VerificationError, "regular staged file"):
            verify(self.repo)

    def test_empty_stage_is_a_noop(self) -> None:
        self.assertEqual(verify(self.repo), [])


if __name__ == "__main__":
    unittest.main()
