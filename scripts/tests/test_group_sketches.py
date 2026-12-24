# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for scripts/group-sketches.py."""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[1] / "group-sketches.py"


@pytest.fixture
def tree(tmp_path: Path) -> Path:
    def write(path: str, text: str) -> None:
        file = tmp_path / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8")

    write("user/STeaMi/src/Screen.h", '#include "Bus.h"\n#include <SPI.h>\n')
    write("user/STeaMi/src/Bus.h", "#include <Wire.h>\n")
    write("user/STeaMi/src/Radio.h", "#include <BLE.h>\n")
    write("user/STM32duinoBLE/src/BLE.h", "")
    write("core/Wire/src/Wire.h", "")
    write("core/SPI/src/SPI.h", "")
    write("examples/ecran/texte/texte.ino", "#include <Screen.h>\n")
    write("examples/ecran/deux/deux.ino", "#include <math.h>\n#include <Screen.h>\n")
    write("examples/radio/a/a.ino", "#include <BLE.h>\n#include <Screen.h>\n")
    write("examples/radio/b/b.ino", '#include "aide.h"\n')
    write("examples/radio/b/aide.h", "#include <Radio.h>\n")
    write("examples/io/rien/rien.ino", "// #include <Screen.h>\n")
    return tmp_path


def groups(tree: Path, *ids: str) -> list[str]:
    result = subprocess.run(
        [sys.executable, str(SCRIPT), "--examples", "examples", "user", "core", "missing"],
        input="\n".join(ids) + "\n",
        capture_output=True,
        text=True,
        check=True,
        cwd=tree,
    )
    return result.stdout.splitlines()


def test_libraries_are_listed_in_the_order_they_are_met(tree: Path) -> None:
    assert groups(tree, "ecran/texte") == ["STeaMi-Wire-SPI\tecran/texte"]
    assert groups(tree, "radio/a") == ["STM32duinoBLE-STeaMi-Wire-SPI\tradio/a"]


def test_the_headers_of_the_sketch_count(tree: Path) -> None:
    assert groups(tree, "radio/b") == ["STeaMi-STM32duinoBLE\tradio/b"]


def test_no_library_or_no_sketch_is_the_group_none(tree: Path) -> None:
    assert groups(tree, "io/rien", "nope/rien") == ["none\tio/rien", "none\tnope/rien"]


def test_output_is_sorted_by_group(tree: Path) -> None:
    assert groups(tree, "radio/a", "ecran/texte", "io/rien", "ecran/deux") == [
        "STM32duinoBLE-STeaMi-Wire-SPI\tradio/a",
        "STeaMi-Wire-SPI\tecran/deux",
        "STeaMi-Wire-SPI\tecran/texte",
        "none\tio/rien",
    ]


def test_a_sketch_with_its_own_options_is_alone(tree: Path) -> None:
    (tree / "examples/ecran/texte/build_opt.h").write_text("-DX\n")
    assert groups(tree, "ecran/deux", "ecran/texte") == [
        "STeaMi-Wire-SPI\tecran/deux",
        "alone-ecran-texte\tecran/texte",
    ]


def test_a_sketch_with_several_sources_is_alone(tree: Path) -> None:
    (tree / "examples/ecran/texte/outils.cpp").write_text("int x;\n")
    assert groups(tree, "ecran/deux", "ecran/texte") == [
        "STeaMi-Wire-SPI\tecran/deux",
        "alone-ecran-texte\tecran/texte",
    ]
