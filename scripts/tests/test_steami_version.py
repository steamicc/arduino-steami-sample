# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/steami-version.py."""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts" / "steami-version.py"
PINNED = "1.2.3"


def pinned_at(tmp_path: Path, pinned: str) -> Path:
    data = json.loads((ROOT / "versions.json").read_text(encoding="utf-8"))
    text = json.dumps(data, indent=2) + "\n"
    text = text.replace(f'"STeaMi": "{data["STeaMi"]}"', f'"STeaMi": "{pinned}"')
    path = tmp_path / "versions.json"
    path.write_text(text, encoding="utf-8")
    return path


@pytest.fixture
def versions(tmp_path: Path) -> Path:
    return pinned_at(tmp_path, PINNED)


def search(tmp_path: Path, available: list[str]) -> str:
    path = tmp_path / "search.json"
    path.write_text(
        json.dumps(
            {
                "libraries": [
                    {"name": "STeaMi", "available_versions": available},
                    {"name": "STeaMi-Extra", "available_versions": ["9.9.9"]},
                ],
                "status": "success",
            }
        ),
        encoding="utf-8",
    )
    return str(path)


def run_raw(versions: Path, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--versions", str(versions), *args],
        capture_output=True,
        text=True,
        check=False,
    )


def run(versions: Path, *args: str) -> str:
    result = run_raw(versions, *args)
    assert result.returncode == 0, result.stderr
    return result.stdout


def test_published_equal_or_older_is_up_to_date(versions: Path) -> None:
    assert run(versions, "--released", "v1.2.3") == "state=up-to-date\nversion=1.2.3\n"
    assert run(versions, "--released", "v1.2.2") == "state=up-to-date\nversion=1.2.2\n"


def test_newer_without_search_is_new(versions: Path) -> None:
    assert run(versions, "--released", "v1.3.0") == "state=new\nversion=1.3.0\n"


def test_newer_unknown_to_the_library_manager_waits(versions: Path, tmp_path: Path) -> None:
    out = run(versions, "--released", "v1.3.0", "--search", search(tmp_path, ["1.2.3"]))
    assert out == "state=wait\nversion=1.3.0\n"


def test_other_libraries_are_ignored(versions: Path, tmp_path: Path) -> None:
    out = run(versions, "--released", "v9.9.9", "--search", search(tmp_path, ["1.2.3"]))
    assert out == "state=wait\nversion=9.9.9\n"


def test_numeric_comparison_and_bump(versions: Path, tmp_path: Path) -> None:
    out = run(
        versions, "--released", "v1.10.0", "--search", search(tmp_path, ["1.2.3", "1.10.0"])
    )
    assert out == "state=bump\nversion=1.10.0\n"


def test_write_changes_only_the_steami_value(versions: Path, tmp_path: Path) -> None:
    before = versions.read_text(encoding="utf-8")
    run(
        versions,
        "--released", "v1.10.0",
        "--search", search(tmp_path, ["1.2.3", "1.10.0"]),
        "--write",
    )
    after = versions.read_text(encoding="utf-8")
    assert after == before.replace('"STeaMi": "1.2.3"', '"STeaMi": "1.10.0"')


@pytest.mark.parametrize("released", ["v1.3.0", "v1.2.3"])
def test_write_does_nothing_unless_bump(versions: Path, tmp_path: Path, released: str) -> None:
    before = versions.read_bytes()
    run(versions, "--released", released, "--search", search(tmp_path, ["1.2.3"]), "--write")
    assert versions.read_bytes() == before


def test_bad_tag_is_refused(versions: Path) -> None:
    result = run_raw(versions, "--released", "1.3")
    assert result.returncode == 2
    assert "1.3" in result.stderr


def test_search_without_the_library_is_an_error(versions: Path, tmp_path: Path) -> None:
    path = tmp_path / "search.json"
    path.write_text(json.dumps({"libraries": [], "status": "success"}), encoding="utf-8")
    result = run_raw(versions, "--released", "v1.3.0", "--search", str(path))
    assert result.returncode == 2
    assert "STeaMi" in result.stderr


def test_search_without_available_versions_is_an_error(versions: Path, tmp_path: Path) -> None:
    path = tmp_path / "search.json"
    path.write_text(
        json.dumps({"libraries": [{"name": "STeaMi"}], "status": "success"}), encoding="utf-8"
    )
    result = run_raw(versions, "--released", "v1.3.0", "--search", str(path))
    assert result.returncode == 2
    assert "available_versions" in result.stderr


def test_newest_listed_version_is_chosen_over_the_release(tmp_path: Path) -> None:
    """29 Nov 2026: four releases in 90 min, the Library Manager behind them."""
    versions = pinned_at(tmp_path, "0.47.1")
    listed = search(tmp_path, ["0.46.0", "0.47.0", "0.47.1", "0.48.0", "0.48.1"])
    out = run(versions, "--released", "v0.49.0", "--search", listed)
    assert out == "state=bump\nversion=0.48.1\n"


def test_write_pins_the_newest_listed_version(tmp_path: Path) -> None:
    versions = pinned_at(tmp_path, "0.47.1")
    before = versions.read_text(encoding="utf-8")
    listed = search(tmp_path, ["0.47.1", "0.48.0", "0.48.1"])
    run(versions, "--released", "v0.49.0", "--search", listed, "--write")
    after = versions.read_text(encoding="utf-8")
    assert after == before.replace('"STeaMi": "0.47.1"', '"STeaMi": "0.48.1"')


def test_nothing_newer_listed_waits_for_the_release(tmp_path: Path) -> None:
    versions = pinned_at(tmp_path, "0.47.1")
    listed = search(tmp_path, ["0.47.0", "0.47.1"])
    out = run(versions, "--released", "v0.49.0", "--search", listed)
    assert out == "state=wait\nversion=0.49.0\n"


def test_listed_version_newer_than_the_release_is_taken(versions: Path, tmp_path: Path) -> None:
    """A release published after the run read the latest one is installable too."""
    listed = search(tmp_path, ["1.2.3", "1.3.0", "1.3.1"])
    out = run(versions, "--released", "v1.3.0", "--search", listed)
    assert out == "state=bump\nversion=1.3.1\n"


@pytest.mark.parametrize(
    ("released", "state"), [("v1.3.0", "wait"), ("v1.2.3", "up-to-date"), ("v1.0.0", "up-to-date")]
)
def test_never_goes_back(versions: Path, tmp_path: Path, released: str, state: str) -> None:
    before = versions.read_bytes()
    listed = search(tmp_path, ["1.0.0", "1.2.2", "1.2.3"])
    out = run(versions, "--released", released, "--search", listed, "--write")
    assert out.splitlines()[0] == f"state={state}"
    assert versions.read_bytes() == before


def test_versions_are_sorted_as_numbers(tmp_path: Path) -> None:
    versions = pinned_at(tmp_path, "0.8.0")
    listed = search(tmp_path, ["0.10.0", "0.9.0", "0.9.10", "0.2.0"])
    out = run(versions, "--released", "v0.11.0", "--search", listed)
    assert out == "state=bump\nversion=0.10.0\n"


def test_prereleases_are_ignored(versions: Path, tmp_path: Path) -> None:
    listed = search(tmp_path, ["1.2.3", "1.3.0", "1.4.0-rc.1", "2.0.0-beta", "1.5.0+build"])
    out = run(versions, "--released", "v1.4.0", "--search", listed)
    assert out == "state=bump\nversion=1.3.0\n"


def test_only_a_prerelease_newer_waits(versions: Path, tmp_path: Path) -> None:
    listed = search(tmp_path, ["1.2.3", "1.3.0-rc.1"])
    out = run(versions, "--released", "v1.3.0", "--search", listed)
    assert out == "state=wait\nversion=1.3.0\n"
