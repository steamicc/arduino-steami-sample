# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/check-pr-title.sh, the check of the pull request title."""

from __future__ import annotations

import os
import re
import subprocess
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "check-pr-title.sh"
WORKFLOWS = ROOT / ".github" / "workflows"


def check(title: str, author: str | None = None) -> subprocess.CompletedProcess[str]:
    env = {k: v for k, v in os.environ.items() if k != "PR_AUTHOR"}
    if author is not None:
        env["PR_AUTHOR"] = author
    return subprocess.run(
        ["bash", str(SCRIPT), title], capture_output=True, text=True, check=False, env=env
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


# Titles of .github/dependabot.yml (prefix chore(deps)): version updates,
# grouped or not, and security updates.
DEPENDABOT_TITLES = [
    "chore(deps): bump the github-actions group across 1 directory with 3 updates",
    "chore(deps): bump the npm group with 2 updates",
    "chore(deps): bump lodash from 4.17.20 to 4.17.21",
    "chore(deps): bump @semantic-release/release-notes-generator from 14.1.0 to 14.2.0 "
    + "in the npm_and_yarn group across 1 directory",
]


def test_dependabot_prefix_matches_the_script() -> None:
    text = (ROOT / ".github" / "dependabot.yml").read_text(encoding="utf-8")
    prefixes = re.findall(r"^\s*prefix:\s*\"([^\"]*)\"", text, re.MULTILINE)
    assert prefixes, "no commit-message prefix in dependabot.yml"
    assert set(prefixes) == {"chore(deps)"}


def test_workflow_passes_the_author() -> None:
    text = (WORKFLOWS / "pr-title.yml").read_text(encoding="utf-8")
    assert "PR_AUTHOR: ${{ github.event.pull_request.user.login }}" in text


@pytest.mark.parametrize("title", DEPENDABOT_TITLES)
def test_dependabot_titles_pass_for_dependabot(title: str) -> None:
    result = check(title, "dependabot[bot]")
    assert result.returncode == 0, result.stdout + result.stderr
    assert "Dependabot" in result.stdout


@pytest.mark.parametrize("title", DEPENDABOT_TITLES)
@pytest.mark.parametrize("author", [None, "", "nedseb", "dependabot", "github-actions[bot]"])
def test_dependabot_titles_fail_for_anyone_else(title: str, author: str | None) -> None:
    result = check(title, author)
    assert result.returncode == 1
    assert "::error::" in result.stdout


@pytest.mark.parametrize(
    ("title", "reason"),
    [
        # A type that releases, or anything but chore(deps): the usual rules.
        ("fix(deps): bump lodash from 4.17.20 to 4.17.21", "uppercase"),
        ("chore: bump lodash from 4.17.20 to 4.17.21", "uppercase"),
        ("chore(deps):  bump lodash", "uppercase"),
        ("chore(deps): ", "uppercase"),
        ("chore(deps): bump lodash\nfeat: Second line.", "one line"),
    ],
)
def test_other_dependabot_titles_follow_the_rules(title: str, reason: str) -> None:
    result = check(title, "dependabot[bot]")
    assert result.returncode == 1
    assert reason in result.stdout


def test_retitled_dependabot_pull_request_is_checked() -> None:
    assert check("fix(deps): Bump lodash to 4.17.21.", "dependabot[bot]").returncode == 0


def test_bad_call() -> None:
    result = subprocess.run(
        ["bash", str(SCRIPT)], capture_output=True, text=True, check=False
    )
    assert result.returncode == 2
