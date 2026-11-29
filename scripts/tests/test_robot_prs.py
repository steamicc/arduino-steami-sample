# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/robot-prs.py."""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "robot-prs.py"
WORKFLOW = ROOT / ".github" / "workflows" / "suivre-bibliotheque.yml"


def run_raw(tmp_path: Path, version: str, prs: object) -> subprocess.CompletedProcess:
    path = tmp_path / "prs.json"
    path.write_text(json.dumps(prs), encoding="utf-8")
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--version", version, "--prs", str(path)],
        capture_output=True,
        text=True,
        check=False,
    )


def run(tmp_path: Path, version: str, prs: object) -> dict[str, str]:
    result = run_raw(tmp_path, version, prs)
    assert result.returncode == 0, result.stderr
    lines = result.stdout.splitlines()
    assert [line.split("=", 1)[0] for line in lines] == ["newer", "same", "older"]
    return dict(line.split("=", 1) for line in lines)


def pr(number: int, version: str) -> dict:
    return {"number": number, "headRefName": f"fix/steami-{version}"}


def test_no_pull_request(tmp_path: Path) -> None:
    assert run(tmp_path, "0.48.0", []) == {"newer": "", "same": "", "older": ""}


def test_stale_index_keeps_the_newer_pull_request(tmp_path: Path) -> None:
    # PR of 0.48.1 open, the index of this run lists only 0.48.0: nothing is
    # opened (no same, the caller stops) and nothing is closed.
    prs = [pr(60, "0.48.1"), pr(58, "0.47.2")]
    assert run(tmp_path, "0.48.0", prs) == {"newer": "60", "same": "", "older": ""}


def test_stale_index_keeps_the_newer_one_even_with_a_pull_request_on_the_branch(
    tmp_path: Path,
) -> None:
    prs = [pr(59, "0.48.0"), pr(60, "0.48.1")]
    assert run(tmp_path, "0.48.0", prs) == {"newer": "60", "same": "", "older": ""}


def test_newest_of_the_newer_pull_requests(tmp_path: Path) -> None:
    prs = [pr(61, "0.48.2"), pr(62, "0.49.0"), pr(60, "0.48.1")]
    assert run(tmp_path, "0.48.0", prs)["newer"] == "62"


def test_only_older_pull_requests_are_superseded(tmp_path: Path) -> None:
    prs = [pr(57, "0.47.2"), pr(59, "0.48.1"), pr(55, "0.46.0")]
    assert run(tmp_path, "0.48.1", prs) == {"newer": "", "same": "59", "older": "55 57"}


def test_new_version_supersedes_the_older_ones(tmp_path: Path) -> None:
    prs = [pr(57, "0.47.2"), pr(58, "0.48.0")]
    assert run(tmp_path, "0.48.1", prs) == {"newer": "", "same": "", "older": "57 58"}


def test_numeric_comparison(tmp_path: Path) -> None:
    # 0.10.0 > 0.9.0 (a comparison as text would say the opposite).
    assert run(tmp_path, "0.10.0", [pr(70, "0.9.0")])["older"] == "70"
    assert run(tmp_path, "0.9.0", [pr(71, "0.10.0")])["newer"] == "71"


def test_other_branches_are_left_alone(tmp_path: Path) -> None:
    prs = [
        {"number": 80, "headRefName": "fix/steami-0.49.0-rc.1"},
        {"number": 81, "headRefName": "fix/steami-next"},
        {"number": 82, "headRefName": "ci/something"},
        {"number": 83, "headRefName": "fix/steami-0.47.0/extra"},
        pr(84, "0.47.0"),
    ]
    assert run(tmp_path, "0.48.0", prs) == {"newer": "", "same": "", "older": "84"}


def test_extra_fields_are_ignored(tmp_path: Path) -> None:
    prs = [dict(pr(90, "0.47.0"), author={"login": "app/x"}, isCrossRepository=False)]
    assert run(tmp_path, "0.48.0", prs)["older"] == "90"


def test_invalid_version_fails(tmp_path: Path) -> None:
    result = run_raw(tmp_path, "v0.48.0", [])
    assert result.returncode == 2
    assert "not a version" in result.stderr
    assert result.stdout == ""


def test_invalid_list_fails(tmp_path: Path) -> None:
    for prs in (
        {"number": 1},
        [{"headRefName": "fix/steami-0.1.0"}],
        [{"number": "1", "headRefName": "fix/steami-0.1.0"}],
    ):
        result = run_raw(tmp_path, "0.48.0", prs)
        assert result.returncode == 2, prs
        assert result.stdout == ""


def test_workflow_closes_only_what_the_script_lists() -> None:
    # The choice is made by the script, not by inline shell in the workflow.
    text = WORKFLOW.read_text(encoding="utf-8")
    assert "scripts/robot-prs.py" in text
    assert 'startswith("fix/steami-")' not in text
    assert "s/^newer=//p" in text
    assert "s/^same=//p" in text
    assert "s/^older=//p" in text
    # The newer pull request is checked before anything is pushed.
    assert text.index("s/^newer=//p") < text.index("scripts/bump-branch.sh >")
