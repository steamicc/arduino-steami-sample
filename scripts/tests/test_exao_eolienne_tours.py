# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/eolienne-tours, with the cases of test_eolienne_tours.py of
micropython-steami-sample.
"""

from __future__ import annotations

import pytest
from exao_aimant import HAS_COMPILER, World, calculate, program

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")

HEADER = "temps_s;tours_min"


def run(world: World) -> World:
    return world.run(program("eolienne-tours", "TOURS"))


def turns(start, stop, period):
    """Passages of one magnet, one every `period` ms."""
    return range(start, stop, period)


def speeds(world):
    return [float(r[1]) for r in world.rows()]


def test_the_speed_comes_from_the_interval_between_passages() -> None:
    # passages, first, last, is the previous one known, previous
    calls = ["5 1200 5200 1 200", "1 5000 5000 1 1000", "5 1000 5000 0 0", "2 1000 1700 0 0"]
    calls += ["1 3000 3000 1 4294966296"]  # millis() passed its limit in between
    found = [float(x) for x in calculate(program("eolienne-tours", "TOURS"), calls)]
    assert found == pytest.approx([60.0, 15.0, 60.0, 60 / 0.7, 15.0])


def test_no_passage_is_zero_and_one_alone_gives_no_speed() -> None:
    calls = ["0 0 0 0 0", "0 0 0 1 500", "1 1000 1000 0 0"]
    assert calculate(program("eolienne-tours", "TOURS"), calls) == ["0", "0", "nan"]


@pytest.mark.parametrize("period", [90, 130, 700, 1000, 3700])
def test_the_speed_is_not_rounded_to_steps_of_twelve(period) -> None:
    world = run(World(turns(300, 60000, period)))
    assert world.name == "EOLIENNE.CSV"
    assert world.lines[0] == HEADER
    assert len(speeds(world)) >= 8
    # The clock of the test reads a passage a few ms late, more visible on a short interval.
    assert speeds(world) == pytest.approx([60000 / period] * len(speeds(world)), rel=0.012)


def test_the_time_column_follows_the_windows_of_five_seconds() -> None:
    world = run(World(turns(300, 60000, 700), limit_ms=31000))
    assert [int(r[0]) for r in world.rows()] == [5, 10, 15, 20, 25, 30]


def test_the_first_press_does_not_wait_for_the_search_of_the_bus() -> None:
    assert run(World([], limit_ms=2000)).when("mesure...") < 110


def test_the_time_column_includes_the_pauses() -> None:
    world = run(World(turns(300, 60000, 700), presses=[100, 7000, 20000], limit_ms=26000))
    assert [int(r[0]) for r in world.rows()] == [5, 25]


def test_a_stopped_wheel_is_zero() -> None:
    world = run(World([], limit_ms=12000))
    assert world.rows() == [["5", "0.0"], ["10", "0.0"]]
    assert any(p[1] == "0.0 tours/min" for p in world.shown())


def test_a_passage_during_the_writing_does_not_change_the_speed() -> None:
    world = World(turns(300, 60000, 1000))
    world.write_ms = 1500  # always at least one passage while writing, sometimes two
    run(world)
    assert speeds(world)
    assert speeds(world) == pytest.approx([60.0] * len(speeds(world)), rel=0.012)


def test_only_a_passage_during_the_writing_is_not_a_stopped_wheel() -> None:
    world = run(World([1000, 2000, 5300], limit_ms=11000))
    assert [r[0] for r in world.rows()] == ["5"]
    assert ["Éolienne", "--", "Trop lent", "A : pause"] in world.shown()


def test_a_wheel_that_starts_again_is_measured_on_its_new_passages() -> None:
    # nothing from 5 to 10 s: the last passage before the stop is not a start for the speed
    world = run(World([*turns(300, 4500, 500), *turns(12000, 60000, 500)], limit_ms=21000))
    assert speeds(world) == pytest.approx([120, 0, 120, 120], rel=0.012)
    # nor the instant 0 for the first passages
    world = run(World(turns(7000, 60000, 500), limit_ms=16000))
    assert speeds(world) == pytest.approx([0, 120, 120], rel=0.012)


def test_a_module_back_after_a_passage_during_the_writing_can_tell_a_stop() -> None:
    # 5300: while writing; unplugged and back, then no passage at all: 0, not « Trop lent »
    world = run(World([1000, 2000, 5300], unplugged=[(6000, 8000)], limit_ms=14000))
    assert [r[0] for r in world.rows()] == ["5", "13"]
    assert speeds(world) == pytest.approx([60, 0], rel=0.012)
    assert "Trop lent" not in world.texts()


def test_a_writing_longer_than_a_window_starts_a_new_one() -> None:
    world = World(turns(300, 60000, 1000))
    world.write_ms = 12000
    run(world)
    assert len(world.rows()) >= 2
    assert speeds(world) == pytest.approx([60.0] * len(speeds(world)), rel=0.012)


def test_a_pauses_and_keeps_the_last_value() -> None:
    world = run(World(turns(300, 60000, 1000), presses=[100, 7000], limit_ms=30000))
    assert len(world.rows()) == 1
    when, page = world.pages[-1]
    assert page == ["Éolienne", f"{world.rows()[0][1]} tours/min", "en pause", "A : reprendre"]
    assert 7000 <= when < 7100


def test_an_unplugged_module_writes_nothing_and_measures_again_when_back() -> None:
    world = run(World(turns(300, 60000, 700), unplugged=[(12000, 22000)], limit_ms=40000))
    assert ["Éolienne", "--", "Capteur absent", "A : pause"] in world.shown()
    times = [int(r[0]) for r in world.rows()]
    assert not [t for t in times if 12 <= t < 27]
    assert [t for t in times if t >= 27]
    assert speeds(world) == pytest.approx([60 / 0.7] * len(times), rel=0.012)


def test_a_pauses_while_the_module_is_missing() -> None:
    world = run(World([], presses=[100, 5000], unplugged=[(-1000, 99999)], limit_ms=20000))
    assert 5000 <= world.when("en pause") < 5050
    assert world.last()[1:3] == ["--", "en pause"]
    assert world.rows() == []


@pytest.mark.parametrize("fault", ["disk", "disk_fails"])
def test_without_a_file_the_screen_says_so_and_the_measures_go_on(fault) -> None:
    world = World(turns(300, 60000, 1000), presses=[2900])
    if fault == "disk":
        world.disk = False
    else:
        world.lines = [HEADER]  # the file is there, only the measures are refused
        world.disk_fails = True
    run(world)
    shown = [p for p in world.shown() if p[2:] == ["sans fichier", "A : pause"]]
    assert len(shown) >= 5
    assert all(p[1].endswith(" tours/min") for p in shown)
    assert "10;" in world.console


def test_a_file_that_gets_full_is_told_and_the_measures_go_on() -> None:
    world = World(turns(300, 100000, 1000), limit_ms=100000)
    world.lines = [HEADER, "x" * (15890 - len(HEADER) - 2)]  # room for a few lines only
    run(world)
    shown = [p for p in world.shown() if p[1].endswith(" tours/min")]
    assert shown[0][2] == "5 s"
    assert shown[-1][2:] == ["fichier plein", "A : pause"]
    assert len("".join(line + "\n" for line in world.lines)) <= 16000
    assert "\n95;60.0" in world.console
