"""Release profiles retain their single configured version macro."""

from contextlib import redirect_stderr, redirect_stdout
import importlib.util
import io
from pathlib import Path
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/git_branch.py"


def load_version_script():
    spec = importlib.util.spec_from_file_location("nooir_git_branch", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    with redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
        spec.loader.exec_module(module)
    return module


class FakeEnvironment(dict):
    def __init__(self, *args, options=None, **kwargs):
        super().__init__(*args, **kwargs)
        self.options = options or {}

    def Append(self, **values):
        for key, appended in values.items():
            self[key] = list(self.get(key, [])) + list(appended)

    def GetProjectOption(self, name):
        return self.options.get(name)


def crosspoint_definitions(env):
    values = (list(env.get("BUILD_FLAGS", [])) + list(env.get("CPPDEFINES", [])) +
              list(env.get("CCFLAGS", [])))
    return [item for item in values if
            (isinstance(item, (tuple, list)) and item and item[0] == "CROSSPOINT_VERSION") or
            (isinstance(item, str) and item.lstrip().startswith("-DCROSSPOINT_VERSION="))]


class ReleaseVersionContract(unittest.TestCase):
    def test_release_descriptor_does_not_append_a_second_crosspoint_macro(self):
        script = load_version_script()
        configured = ("CROSSPOINT_VERSION", '\\"1.6.7\\"')
        env = FakeEnvironment(
            PIOENV="gh_release_nooir167_official_x4_20261120",
            PROJECT_DIR=str(ROOT),
            BUILD_FLAGS=[
                r'-DCROSSPOINT_VERSION=\"1.6.8-dev\"',
                r'-DCROSSPOINT_VERSION=\"1.6.7\"',
            ],
            CPPDEFINES=[("CROSSPOINT_VERSION", "stale"), configured],
            options={"nooir_version": "1.6.7"},
        )
        with patch.object(script, "run_git_value", return_value="a1b2c3d4"), \
             patch.object(script, "get_base_version", return_value="1.6.7"), \
             redirect_stdout(io.StringIO()):
            script.inject_version(env)

        versions = crosspoint_definitions(env)
        self.assertEqual(versions, [r'-DCROSSPOINT_VERSION=\"1.6.7\"'])
        self.assertFalse(any("CROSSPOINT_VERSION" in str(item)
                             for item in env["BUILD_FLAGS"] + env["CPPDEFINES"]))
        self.assertIn(("NOOIR_APP_VERSION", '\\"1.6.7+a1b2c3d4\\"'), env["CPPDEFINES"])

    def test_default_replaces_inherited_macro_with_branch_and_sha_version(self):
        script = load_version_script()
        env = FakeEnvironment(
            PIOENV="default",
            PROJECT_DIR=str(ROOT),
            BUILD_FLAGS=["-DCROSSPOINT_VERSION=1.6.8-dev"],
            CPPDEFINES=[("CROSSPOINT_VERSION", "stale")],
        )
        with patch.object(script, "run_git_value", return_value="a1b2c3d4"), \
             patch.object(script, "get_base_version", return_value="1.6.8-dev"), \
             patch.object(script, "get_git_branch", return_value="dev"), \
             patch.object(script, "get_git_short_sha", return_value="a1b2c3d4"), \
             redirect_stdout(io.StringIO()):
            script.inject_version(env)

        versions = crosspoint_definitions(env)
        self.assertEqual(len(versions), 1)
        self.assertIn("1.6.8-dev-dev-dev-a1b2c3d4", str(versions[0]))


if __name__ == "__main__":
    unittest.main()
