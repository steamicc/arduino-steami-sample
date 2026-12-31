# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for examples/exao/acceleration-corps, on a simulated board.

The cases are those of scripts/tests/test_acceleration_corps.py of micropython-steami-sample.
"""

from __future__ import annotations

import shutil
from itertools import pairwise

import pytest
from ecran import NARROW
from exao_mouvement import build, run

pytestmark = pytest.mark.skipif(not shutil.which("g++"), reason="g++ is not installed")

START = "A : démarrer"
HEADER = "temps_ms;ax_g;ay_g;az_g;norme_g"
WRAP = (1 << 32) - 2000  # millis() goes back to 0 during the first series
ALWAYS = 10**9


@pytest.fixture(scope="module")
def program(tmp_path_factory):
    return build("acceleration-corps", tmp_path_factory.mktemp("acceleration-corps"))


@pytest.fixture
def play(program):
    def go(**scenario):
        return run(program, **{"presses": [1000], "write_ms": 300, "start": WRAP, **scenario})

    return go


def page(value, *details):
    return ["Accélération", value, *details]


def test_nothing_is_measured_before_a(play) -> None:
    result = play(presses=[])
    assert result.reads == []
    assert result.pages == [page("--", START)]


def test_a_press_during_the_start_does_not_count(play) -> None:
    result = play(presses=[0])
    assert result.reads == []
    assert result.pages == [page("--", START)]


def test_a_records_100_measures_at_50_hz(play) -> None:
    result = play()
    assert result.name == "ACCEL.CSV"
    assert result.data.startswith(HEADER + "\n0;0.00;0.00;-1.00;1.00\n")
    assert [int(row[0]) for row in result.rows()] == [20 * k for k in range(100)]
    assert {b - a for a, b in pairwise(result.reads)} == {20}
    assert result.pages[1] == page("...", "Mesure...", "A sans effet")
    assert result.pages[-1] == page("1.00 g", "maximum", START)
    assert result.writes < 20  # blocks, not one write per line


def test_the_maximum_comes_from_the_values_before_rounding(play) -> None:
    result = play(forces=[(2000, 3.004, 4.004, 0), (ALWAYS, 0, 0, -1)])
    assert result.rows()[0][1:] == ["3.00", "4.00", "0.00", "5.01"]  # 5.00 from rounded values
    assert result.pages[-1][1] == "5.01 g"


def test_a_late_read_keeps_its_real_time_and_does_not_shift_the_next_ones(play) -> None:
    times = [int(row[0]) for row in play(slow_read=[10, 50]).rows()]
    assert times[:11] == [20 * k for k in range(11)]
    assert times[11] == 253
    assert times[20:] == [20 * k for k in range(20, 100)]


@pytest.mark.parametrize("value", [-7.99, -7.95, 7.95])
@pytest.mark.parametrize("axis", [0, 1, 2])
def test_a_value_at_the_end_of_the_range_is_told(play, axis, value) -> None:
    force = [0, 0, 0]
    force[axis] = value
    details = play(forces=[(ALWAYS, *force)]).pages[-1][2:]
    assert details == ["maximum", "limite 8 g !", START]


def test_a_value_just_below_the_limit_is_not_told(play) -> None:
    assert play(forces=[(ALWAYS, 7.8, -7.8, 7.8)]).pages[-1][2:] == ["maximum", START]


def test_a_norm_above_8_g_is_not_the_limit(play) -> None:
    assert play(forces=[(ALWAYS, 5, 5, 5)]).pages[-1] == page("8.66 g", "maximum", START)


def test_missing_values_give_no_line_and_are_told(play) -> None:
    result = play(missing=list(range(40, 65)))
    assert len(result.rows()) == 75
    assert "nan" not in result.data + result.console
    assert result.pages[-1] == page("1.00 g", "manque 25/100", START)


def test_missing_values_a_file_problem_and_the_limit_are_all_told(play) -> None:
    result = play(
        presses=[3000], missing=list(range(75, 100)), forces=[(ALWAYS, 7.99, 0, 0)], disk=0
    )
    assert result.pages[-1] == page("7.99 g", "sans fichier", "manque 25/100", "limite 8 g !")


def test_without_any_value_nothing_is_written_and_the_next_series_can_work(play) -> None:
    result = play(presses=[1000, 10000], missing=list(range(100)))
    assert page("--", "pas de mesure", START) in result.pages
    assert len(result.rows()) == 100


def test_a_press_during_the_series_does_not_start_another_one(play) -> None:
    assert len(play(presses=[1000, 2000, 4000]).reads) == 100


def test_a_refused_write_is_told_and_the_next_series_is_written_again(play) -> None:
    result = play(presses=[1000, 20000], writes_left=5, repair=19000)
    assert page("1.00 g", "incomplet", START) in result.pages
    assert result.pages[-1] == page("1.00 g", "maximum", START)
    assert len(result.rows()) > 100


@pytest.mark.parametrize("force, whole", [((-0.12, 0.34, -1.02), 6), ((-7.5, -7.5, -7.5), 5)])
def test_the_number_of_series_of_a_file(play, force, whole) -> None:
    """The numbers that the head of the sketch gives."""
    presses = [1000 + 20000 * k for k in range(whole + 2)]
    result = play(presses=presses, forces=[(ALWAYS, *force)], limit=presses[-1] + 20000)
    ends = [page_[2] for page_ in result.pages if page_[-1] == START][1:]
    assert ends == ["maximum"] * whole + ["fichier plein"] * 2
    assert 15900 < len(result.data) <= 16000


def test_nothing_is_cut_on_the_small_screen(play) -> None:
    # run() refuses the texts that would be cut.
    result = play(width=NARROW, presses=[1000, 5000], file=["autre;fichier"])
    assert result.pages[0] == ["Autre fichier", "?", "B : effacer", "A : continuer"]
    assert result.pages[-1] == page("1.00 g", "sans fichier", START)
    assert ["Relevé", "100 %", "Écriture..."] in play(width=NARROW).pages


def test_a_file_already_full_at_start_is_told_before_a(play) -> None:
    # The press answers the question of releve.
    result = play(presses=[1000], file=[HEADER] + ["1980;-0.12;0.34;-1.02;1.08"] * 590)
    assert result.reads == []
    assert result.pages[-1] == page("--", "fichier plein", START)
