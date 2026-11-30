# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/steami-version.py."""

from __future__ import annotations

import importlib.util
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


def outils_file(tmp_path: Path, **values: str) -> str:
    """outils.json of the library, with new versions of the three tools of the sample."""
    data = {
        "platformio-core": "6.1.19",
        "ststm32": "20.0.0",
        "framework-arduinoststm32": "4.90807.0",
        "stm32duino": "9.8.7",
        "STM32duinoBLE": "9.8.6",
        "arduino-cli": "9.8.5",
    }
    data.update(values)
    path = tmp_path / "outils.json"
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    return str(path)


def load_module():
    spec = importlib.util.spec_from_file_location("steami_version", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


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


def test_bump_without_tools_changes_only_steami(versions: Path, tmp_path: Path) -> None:
    before = versions.read_text(encoding="utf-8")
    out = run(
        versions,
        "--released", "v1.10.0",
        "--search", search(tmp_path, ["1.2.3", "1.10.0"]),
        "--write",
    )
    assert out == "state=bump\nversion=1.10.0\n"
    after = versions.read_text(encoding="utf-8")
    assert after == before.replace('"STeaMi": "1.2.3"', '"STeaMi": "1.10.0"')


def test_bump_with_tools_updates_four_keys(versions: Path, tmp_path: Path) -> None:
    data = json.loads(versions.read_text(encoding="utf-8"))
    before = versions.read_text(encoding="utf-8")
    out = run(
        versions,
        "--released", "v1.10.0",
        "--search", search(tmp_path, ["1.2.3", "1.10.0"]),
        "--outils", outils_file(tmp_path),
        "--write",
    )
    assert out.splitlines() == [
        "state=bump",
        "version=1.10.0",
        f"tool=core {data['core']} 9.8.7",
        f"tool=STM32duinoBLE {data['STM32duinoBLE']} 9.8.6",
        f"tool=arduino-cli {data['arduino-cli']} 9.8.5",
    ]
    expected = before
    for key, value in (
        ("STeaMi", "1.10.0"),
        ("core", "9.8.7"),
        ("STM32duinoBLE", "9.8.6"),
        ("arduino-cli", "9.8.5"),
    ):
        expected = expected.replace(f'"{key}": "{data[key]}"', f'"{key}": "{value}"')
    assert versions.read_text(encoding="utf-8") == expected
    assert json.loads(expected)["fqbn"] == data["fqbn"]


def test_tools_already_pinned_change_only_steami(versions: Path, tmp_path: Path) -> None:
    data = json.loads(versions.read_text(encoding="utf-8"))
    before = versions.read_text(encoding="utf-8")
    same = outils_file(
        tmp_path,
        stm32duino=data["core"],
        STM32duinoBLE=data["STM32duinoBLE"],
        **{"arduino-cli": data["arduino-cli"]},
    )
    out = run(
        versions,
        "--released", "v1.10.0",
        "--search", search(tmp_path, ["1.2.3", "1.10.0"]),
        "--outils", same,
        "--write",
    )
    assert out == "state=bump\nversion=1.10.0\n"
    after = versions.read_text(encoding="utf-8")
    assert after == before.replace('"STeaMi": "1.2.3"', '"STeaMi": "1.10.0"')


@pytest.mark.parametrize(
    "content",
    [
        "not json",
        "[]",
        json.dumps({"stm32duino": "9.8.7", "STM32duinoBLE": "9.8.6"}),
        json.dumps({"stm32duino": "9.8.7", "STM32duinoBLE": "9.8.6", "arduino-cli": "^9.8.5"}),
        json.dumps({"stm32duino": "9.8", "STM32duinoBLE": "9.8.6", "arduino-cli": "9.8.5"}),
        json.dumps({"stm32duino": "v9.8.7", "STM32duinoBLE": "9.8.6", "arduino-cli": "9.8.5"}),
        json.dumps({"stm32duino": 987, "STM32duinoBLE": "9.8.6", "arduino-cli": "9.8.5"}),
    ],
    ids=["not-json", "not-object", "missing-key", "range", "short", "prefix", "number"],
)
def test_invalid_tools_file_fails_without_writing(
    versions: Path, tmp_path: Path, content: str
) -> None:
    path = tmp_path / "outils.json"
    path.write_text(content, encoding="utf-8")
    before = versions.read_bytes()
    result = run_raw(
        versions,
        "--released", "v1.10.0",
        "--search", search(tmp_path, ["1.2.3", "1.10.0"]),
        "--outils", str(path),
        "--write",
    )
    assert result.returncode == 2
    assert "outils.json" in result.stderr
    assert result.stdout == ""
    assert versions.read_bytes() == before


def test_missing_tools_file_fails(versions: Path, tmp_path: Path) -> None:
    result = run_raw(
        versions,
        "--released", "v1.10.0",
        "--search", search(tmp_path, ["1.2.3", "1.10.0"]),
        "--outils", str(tmp_path / "absent.json"),
        "--write",
    )
    assert result.returncode == 2
    assert result.stdout == ""


@pytest.mark.parametrize("released", ["v1.3.0", "v1.2.3"])
def test_tools_are_not_written_unless_bump(
    versions: Path, tmp_path: Path, released: str
) -> None:
    before = versions.read_bytes()
    out = run(
        versions,
        "--released", released,
        "--search", search(tmp_path, ["1.2.3"]),
        "--outils", outils_file(tmp_path),
        "--write",
    )
    assert "tool=" not in out
    assert versions.read_bytes() == before


def test_apply_tools_maps_the_three_keys() -> None:
    mod = load_module()
    versions = {
        "core": "1.0.0",
        "STM32duinoBLE": "1.0.0",
        "arduino-cli": "1.0.0",
        "STeaMi": "0.1.0",
    }
    outils = {
        "platformio-core": "6.1.19",
        "framework-arduinoststm32": "4.99999.0",
        "stm32duino": "2.0.0",
        "STM32duinoBLE": "3.0.0",
        "arduino-cli": "4.0.0",
    }
    assert mod.appliquer_outils(versions, outils) == {
        "core": "2.0.0",
        "STM32duinoBLE": "3.0.0",
        "arduino-cli": "4.0.0",
        "STeaMi": "0.1.0",
    }
    assert versions["core"] == "1.0.0", "the argument is left as it is"


def test_apply_tools_without_a_file_changes_nothing() -> None:
    mod = load_module()
    versions = {"core": "1.0.0", "STeaMi": "0.1.0"}
    assert mod.appliquer_outils(versions, None) == versions


def test_apply_tools_needs_only_the_keys_of_the_sample() -> None:
    """framework-arduinoststm32 and the PlatformIO keys are not the sample's."""
    mod = load_module()
    outils = {"stm32duino": "2.0.0", "STM32duinoBLE": "3.0.0", "arduino-cli": "4.0.0"}
    assert mod.appliquer_outils({}, outils)["core"] == "2.0.0"


def test_write_changes_only_listed_keys(tmp_path: Path) -> None:
    mod = load_module()
    path = tmp_path / "versions.json"
    text = (
        '{\n  "core":"3.1.0",\n    "fqbn": "a:b:c",\n'
        '  "STM32duinoBLE" :  "1.5.0",\n  "arduino-cli": "1.6.0",\n'
        '  "STeaMi": "0.50.0"\n}\n'
    )
    path.write_text(text, encoding="utf-8")
    mod.write_versions(path, {"core": "3.2.0", "STeaMi": "0.51.0"})
    assert path.read_text(encoding="utf-8") == text.replace('"3.1.0"', '"3.2.0"').replace(
        '"0.50.0"', '"0.51.0"'
    )


def test_write_refuses_a_key_that_is_not_there(tmp_path: Path) -> None:
    mod = load_module()
    path = tmp_path / "versions.json"
    text = '{"core": "3.1.0", "STeaMi": "0.50.0"}\n'
    path.write_text(text, encoding="utf-8")
    with pytest.raises(ValueError, match="arduino-cli"):
        mod.write_versions(path, {"STeaMi": "0.51.0", "arduino-cli": "1.7.0"})
    assert path.read_text(encoding="utf-8") == text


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
