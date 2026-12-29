# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/pin-steami.py, with a fake gh, and of .github/epinglages.json."""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "a" * 40
OUTILS = {"stm32duino": "3.2.0", "STM32duinoBLE": "1.5.0", "arduino-cli": "1.6.0", "ststm32": "20.0.0"}
PINNED = {
    "core": "3.1.0",
    "fqbn": "a:b:c",
    "STM32duinoBLE": "1.5.0",
    "arduino-cli": "1.6.0",
    "STeaMi": "0.10.0",
    "STeaMi_commit": "b" * 40,
}
FAKE_GH = """#!/usr/bin/env bash
case "$*" in
  *steamicc/arduino-steami/commits/refs/tags/v0.10.0) echo "$COMMIT" ;;
  *steamicc/arduino-steami-lib/contents/outils.json?ref=refs/tags/v0.10.0) echo "$OUTILS" ;;
  *) false ;;
esac || { echo "gh: Not Found (HTTP 404)" >&2; exit 1; }
"""


@pytest.fixture
def pin(tmp_path: Path):
    (tmp_path / "scripts").mkdir()
    for name in ("pin-steami.py", "versions.py"):
        shutil.copy(ROOT / "scripts" / name, tmp_path / "scripts" / name)
    gh = tmp_path / "gh"
    gh.write_text(FAKE_GH, encoding="utf-8")
    gh.chmod(0o755)
    pinned = tmp_path / "versions.json"
    pinned.write_text(json.dumps(PINNED), encoding="utf-8")

    def run(version: str = "0.10.0", outils: object = OUTILS, commit: str = COMMIT):
        env = {
            **os.environ,
            "PATH": f"{tmp_path}:{os.environ['PATH']}",
            "EPINGLAGE_VERSION": version,
            "EPINGLAGE_NOTE": str(tmp_path / "note"),
            "COMMIT": json.dumps({"sha": commit}),
            "OUTILS": json.dumps(outils),
        }
        result = subprocess.run(
            [sys.executable, str(tmp_path / "scripts" / "pin-steami.py")],
            capture_output=True, text=True, check=False, env=env,
        )
        note = tmp_path / "note"
        text = note.read_text(encoding="utf-8") if note.exists() else ""
        return result, json.loads(pinned.read_text(encoding="utf-8")), text

    return run


def test_the_commit_and_the_tools_are_written(pin) -> None:
    result, data, note = pin()
    assert result.returncode == 0, result.stderr
    assert data == {**PINNED, "core": "3.2.0", "STeaMi_commit": COMMIT}
    assert "`core` 3.1.0 → 3.2.0" in note and "BLE" not in note


def test_no_note_when_the_tools_do_not_change(pin) -> None:
    result, _, note = pin(outils={**OUTILS, "stm32duino": "3.1.0"})
    assert result.returncode == 0, result.stderr
    assert note == ""


@pytest.mark.parametrize(
    "case",
    [
        {"version": "0.11.0"},  # not the one of versions.json
        {"version": ""},
        {"commit": "main"},
        {"outils": {"stm32duino": "3.2.0"}},
        {"outils": {**OUTILS, "arduino-cli": "^1.6.0"}},
        {"outils": []},
    ],
)
def test_a_doubtful_case_fails_and_writes_nothing(pin, case: dict) -> None:
    result, data, _ = pin(**case)
    assert result.returncode == 1
    assert "error:" in result.stderr
    assert data == PINNED


def test_the_required_checks_are_jobs_of_their_workflow() -> None:
    conf = json.loads((ROOT / ".github" / "epinglages.json").read_text(encoding="utf-8"))
    robot = (ROOT / ".github" / "workflows" / "epinglages.yml").read_text(encoding="utf-8")
    followed = re.search(r"workflows: \[(.*)\]", robot).group(1).split(", ")
    for check, workflow in conf["checks"].items():
        text = (ROOT / ".github" / "workflows" / workflow).read_text(encoding="utf-8")
        assert re.search(rf"^    name: {check}$", text, re.MULTILINE), check
        assert re.search(r"^name: (.*)$", text, re.MULTILINE).group(1) in followed
