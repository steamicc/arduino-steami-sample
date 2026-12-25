# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/changed-sketches.py."""

from __future__ import annotations

import importlib.util
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "changed-sketches.py"


def load_module():
    spec = importlib.util.spec_from_file_location("changed_sketches", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


select = None


@pytest.fixture(autouse=True)
def _load() -> None:
    global select
    select = load_module().select


@pytest.fixture
def root(tmp_path: Path) -> Path:
    folder = tmp_path / "examples" / "premiers-programmes" / "clignoter-led"
    folder.mkdir(parents=True)
    (folder / "clignoter-led.ino").write_text("void setup() {}\nvoid loop() {}\n")
    return tmp_path


def test_documentation_changes_nothing(root: Path) -> None:
    assert select(["README.md"], root) == {"all": False, "sketches": []}


def test_common_modules_compile_through_their_copies_only(root: Path) -> None:
    changed = ["modules/releve.cpp", "modules/README.md", "scripts/sync-modules.py"]
    assert select(changed, root) == {"all": False, "sketches": []}
    copy = "examples/premiers-programmes/clignoter-led/releve.cpp"
    assert select([*changed, copy], root) == {
        "all": False,
        "sketches": ["premiers-programmes/clignoter-led"],
    }


def test_changed_sketch_is_selected(root: Path) -> None:
    assert select(["examples/premiers-programmes/clignoter-led/clignoter-led.ino"], root) == {
        "all": False,
        "sketches": ["premiers-programmes/clignoter-led"],
    }


def test_sketches_are_sorted_without_duplicates(root: Path) -> None:
    other = root / "examples" / "io" / "melodie"
    other.mkdir(parents=True)
    (other / "melodie.ino").write_text("")
    changed = [
        "examples/premiers-programmes/clignoter-led/clignoter-led.ino",
        "examples/io/melodie/melodie.ino",
        "examples/premiers-programmes/clignoter-led/notes.h",
    ]
    assert select(changed, root) == {
        "all": False,
        "sketches": ["io/melodie", "premiers-programmes/clignoter-led"],
    }


def test_deleted_sketch_is_ignored(root: Path) -> None:
    assert select(["examples/io/melodie/melodie.ino"], root) == {
        "all": False,
        "sketches": [],
    }


def test_folder_without_its_ino_is_still_selected(root: Path) -> None:
    """The release compiles the folder: --only must fail in the PR."""
    folder = root / "examples" / "premiers-programmes" / "x"
    folder.mkdir()
    (folder / "autre.h").write_text("")
    assert select(["examples/premiers-programmes/x/x.ino"], root)["sketches"] == ["premiers-programmes/x"]


def test_markdown_under_examples_changes_nothing(root: Path) -> None:
    changed = [
        "examples/README.md",
        "examples/premiers-programmes/README.md",
        "examples/premiers-programmes/clignoter-led/README.md",
    ]
    assert select(changed, root) == {"all": False, "sketches": []}


def test_sketch_and_page_readme_selects_only_that_sketch(root: Path) -> None:
    changed = [
        "examples/premiers-programmes/README.md",
        "examples/premiers-programmes/clignoter-led/clignoter-led.ino",
    ]
    assert select(changed, root) == {
        "all": False,
        "sketches": ["premiers-programmes/clignoter-led"],
    }


def test_other_path_under_examples_compiles_all(root: Path) -> None:
    assert select(["examples/stray.txt"], root)["all"] is True


@pytest.mark.parametrize(
    "path",
    [
        "versions.json",
        "scripts/compile-examples.sh",
        "scripts/versions.py",
        "scripts/changed-sketches.py",
        ".github/workflows/ci.yml",
    ],
)
def test_shared_file_compiles_all(root: Path, path: str) -> None:
    assert select([path], root)["all"] is True


def test_files_without_effect_change_nothing(root: Path) -> None:
    changed = [
        ".github/workflows/release.yml",
        ".github/workflows/examples-archive.yml",
        "scripts/build-examples-archive.py",
        "scripts/steami-version.py",
        "scripts/bump-branch.sh",
        "scripts/robot-prs.py",
        ".github/workflows/suivre-bibliotheque.yml",
        "scripts/tests/test_x.py",
        "package.json",
        "package-lock.json",
        ".releaserc.json",
        ".github/ISSUE_TEMPLATE/bug.md",
        "docs/x.md",
    ]
    assert select(changed, root) == {"all": False, "sketches": []}


def test_unknown_file_compiles_all(root: Path) -> None:
    assert select(["scripts/nouveau-helper.sh"], root)["all"] is True


def test_cli_on_a_git_repo(tmp_path: Path) -> None:
    def git(*args: str) -> str:
        return subprocess.run(
            [
                "git",
                "-c", "user.name=Test",
                "-c", "user.email=test@example.org",
                "-c", "commit.gpgsign=false",
                *args,
            ],
            cwd=tmp_path,
            capture_output=True,
            text=True,
            check=True,
        ).stdout.strip()

    ino = tmp_path / "examples" / "premiers-programmes" / "clignoter-led" / "clignoter-led.ino"
    ino.parent.mkdir(parents=True)
    ino.write_text("void setup() {}\nvoid loop() {}\n")
    git("init", "-q")
    git("add", "-A")
    git("commit", "-q", "-m", "one")
    first = git("rev-parse", "HEAD")
    ino.write_text("// changed\nvoid setup() {}\nvoid loop() {}\n")
    git("commit", "-q", "-a", "-m", "two")
    second = git("rev-parse", "HEAD")
    result = subprocess.run(
        [sys.executable, str(SCRIPT), "--base", first, "--head", second],
        cwd=tmp_path,
        capture_output=True,
        text=True,
        check=True,
    )
    assert result.stdout.strip() == '{"all": false, "sketches": ["premiers-programmes/clignoter-led"]}'
