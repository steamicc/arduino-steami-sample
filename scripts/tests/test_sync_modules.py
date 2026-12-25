# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/sync-modules.py, and the check of the copies of this repository."""

from __future__ import annotations

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "sync-modules.py"


def run(*args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run([sys.executable, str(SCRIPT), *args], capture_output=True, text=True)


class RepositoryTest(unittest.TestCase):
    def test_the_copies_of_the_sketches_are_identical(self) -> None:
        result = run("--check")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


class SyncModulesTest(unittest.TestCase):
    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def write(self, name: str, text: str) -> Path:
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def test_without_modules_folder_it_passes(self) -> None:
        self.assertEqual(run("--check", str(self.root)).returncode, 0)

    def test_check_lists_a_differing_copy_and_changes_nothing(self) -> None:
        self.write("modules/helper.h", "1\n")
        stale = self.write("examples/a/b/helper.h", "0\n")
        self.write("examples/a/c/helper.h", "1\n")
        result = run("--check", str(self.root))
        self.assertEqual(result.returncode, 1)
        self.assertIn("examples/a/b/helper.h", result.stdout)
        self.assertNotIn("examples/a/c/helper.h", result.stdout)
        self.assertEqual(stale.read_text(encoding="utf-8"), "0\n")

    def test_sync_overwrites_the_copies_only(self) -> None:
        self.write("modules/helper.cpp", "1\n")
        stale = self.write("examples/a/b/helper.cpp", "0\n")
        other = self.write("examples/a/b/other.cpp", "0\n")
        (self.root / "examples/a/c").mkdir()
        self.assertEqual(run(str(self.root)).returncode, 0)
        self.assertEqual(stale.read_text(encoding="utf-8"), "1\n")
        self.assertEqual(other.read_text(encoding="utf-8"), "0\n")
        self.assertEqual(list((self.root / "examples/a/c").iterdir()), [])

    def test_a_sketch_with_half_of_a_module_fails(self) -> None:
        self.write("modules/helper.h", "1\n")
        self.write("modules/helper.cpp", "1\n")
        self.write("examples/a/b/helper.h", "1\n")
        result = run("--check", str(self.root))
        self.assertEqual(result.returncode, 1)
        self.assertIn("examples/a/b/helper.cpp: missing", result.stdout)

    def test_bad_call(self) -> None:
        self.assertEqual(run("a", "b").returncode, 2)


if __name__ == "__main__":
    unittest.main()
