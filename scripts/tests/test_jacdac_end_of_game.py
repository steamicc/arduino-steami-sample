# SPDX-License-Identifier: GPL-3.0-or-later
"""At the end of a game, the Jacdac demos ask for the knob again when it is unplugged.

The whole sketches are compiled with g++ on fake modules, a fake screen and a fake clock. Same
cases as scripts/tests/test_jacdac_end_of_game.py of micropython-steami-sample.
"""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path

import pytest

HERE = Path(__file__).resolve().parent
NATIVE = HERE / "natifs"
EXAMPLES = HERE.parents[1] / "examples" / "communication"
FLAGS = ["-std=gnu++17", "-Wall", "-Wextra", "-Werror", "-g"]
SANITIZERS = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
ASK = "Brancher :|Bouton rotatif"

GAMES = {  # what the last page says, clicks between two readings, presses while playing
    "jacdac-coffre-fort": ("OUVERT !", "0", "1"),
    "jacdac-simon": ("Perdu ! Appuyer", "5", "1"),  # another quarter than the red one
    "jacdac-un-deux-trois-soleil": ("GAGNÉ !", "5", "0"),
}

pytestmark = pytest.mark.skipif(shutil.which("g++") is None, reason="g++ is not installed")


@pytest.fixture(scope="module", params=GAMES)
def play(request, tmp_path_factory):
    name = request.param
    program = tmp_path_factory.mktemp(name) / "programme"
    includes = [f"-I{NATIVE / 'jacdac-fin-de-partie'}", f"-I{NATIVE / 'faux'}"]
    command = ["g++", *FLAGS, *SANITIZERS, *includes]
    command += [f'-DSKETCH="{EXAMPLES / name / name}.ino"']
    command += [str(NATIVE / "jacdac-fin-de-partie" / "programme.cpp"), "-o", str(program)]
    build = subprocess.run(command, capture_output=True, text=True, check=False)
    assert build.returncode == 0, build.stderr
    end = GAMES[name][0]

    def run(act: str) -> tuple[str, list[str], list[str]]:
        """The end of the game, the pages before the act, and what follows it."""
        result = subprocess.run(
            [program, *GAMES[name], act], capture_output=True, text=True, timeout=60, check=False
        )
        assert result.returncode == 0, result.stderr
        lines = result.stdout.splitlines()
        at = lines.index(f"# {act}")
        assert end in lines[at - 1]
        return lines[at - 1], lines[:at], lines[at + 1 :]

    return run


def test_the_knob_unplugged_at_the_end_is_asked_for(play):
    last, _, after = play("unplug")
    plug = after.index("# plug")
    assert after[:plug] and after[plug - 1].endswith(ASK)
    assert after[plug + 1 :] == [last]  # the end of the game is back


def test_a_press_at_the_end_starts_again(play):
    _, _, after = play("press")
    assert after and not any(ASK in page for page in after)


def test_nothing_is_drawn_again_while_the_knob_is_there(play):
    last, before, after = play("stay")
    assert before.count(last) == 1
    assert after == []
