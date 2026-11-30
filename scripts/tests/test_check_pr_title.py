# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/check-pr-title.sh, the check of the pull request title."""

from __future__ import annotations

import re
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "check-pr-title.sh"
WORKFLOWS = ROOT / ".github" / "workflows"


def check(title: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["bash", str(SCRIPT), title], capture_output=True, text=True, check=False
    )


def robot_bump_title() -> str:
    """The title of the pull requests of suivre-bibliotheque.yml, for 1.2.3."""
    text = (WORKFLOWS / "suivre-bibliotheque.yml").read_text(encoding="utf-8")
    match = re.search(r'TITLE="([^"]*\$VERSION[^"]*)"', text)
    assert match, "TITLE=... not found in suivre-bibliotheque.yml"
    return match.group(1).replace("$VERSION", "1.2.3")


@pytest.mark.parametrize(
    "title",
    [
        robot_bump_title(),
        # croquis-vers-sample.yml of wiki_steami opens the wiki/croquis pull
        # request with this title.
        "feat(examples): Add the wiki sketches.",
        "fix(deps): Compile the sketches with STeaMi 0.50.2.",
        "feat: Host and compile the Arduino sketches of the STeaMi wiki.",
        "feat(boutons): Add the CompteurDeTapes sketch that counts every tap.",
        "fix(examples): Wiki sketch headers and V1c text after the Capteurs/Écran split.",
        "ci: Pin the newest STeaMi version the Library Manager lists, without waiting in the run.",
        "test: Look for the versions.json values in code only, as whole versions.",
        "docs: Explain the release.",
        "chore: " + "A" * 92 + ".",
    ],
)
def test_valid_titles(title: str) -> None:
    result = check(title)
    assert result.returncode == 0, result.stdout + result.stderr


@pytest.mark.parametrize(
    ("title", "reason"),
    [
        ("Add the wiki sketches.", "type"),
        ("feature: Add a sketch.", "type"),
        ("feat(Button): Add a sketch.", "type"),
        ("feat (examples): Add a sketch.", "type"),
        ("feat:Add a sketch.", "type"),
        ("feat!: Add a sketch.", "!"),
        ("feat(examples)!: Add a sketch.", "!"),
        ("feat(examples): add a sketch.", "uppercase"),
        ("feat(examples): Add a sketch", "period"),
        ("feat(examples): Add a sketch .", "space"),
        ("feat(examples): ", "uppercase"),
        ("chore: " + "A" * 93 + ".", "at most 100"),
        ("feat: Add a sketch.\nSecond line.", "one line"),
    ],
)
def test_invalid_titles(title: str, reason: str) -> None:
    result = check(title)
    assert result.returncode == 1
    assert "::error::" in result.stdout
    assert reason in result.stdout


def test_bad_call() -> None:
    result = subprocess.run(
        ["bash", str(SCRIPT)], capture_output=True, text=True, check=False
    )
    assert result.returncode == 2
