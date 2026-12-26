# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/pendule, with the cases of test_pendule.py of micropython-steami-sample."""

from __future__ import annotations

import math

import pytest
from exao_aimant import HAS_COMPILER, World, calculate, program

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")

HEADER = "essai;passages;periode_s"


def run(world: World) -> World:
    return world.run(program("pendule", "PENDULE"))


def swings(start, count, half=700, offset=0):
    """Passages of a pendulum; with an offset magnet, the intervals are in turn longer, shorter."""
    return [start + i * half + (offset if i % 2 else 0) for i in range(count)]


def real_swings(start, period, offset=0.0, zone=0.02, decay_s=0.0, count=60):
    """Arrivals of a damped pendulum over a magnet zone, around `offset` (1: first amplitude)."""
    times = []
    before = 1.0
    for ms in range(1, count * period):
        angle = math.cos(2 * math.pi * ms / period)
        x = angle * (math.exp(-ms / 1000 / decay_s) if decay_s else 1)
        if abs(x - offset) <= zone < abs(before - offset):
            times.append(start + ms)
        before = x
    return times[:count]


def test_the_period_is_the_duration_over_the_number_of_periods() -> None:
    wrap = 2**32
    calls = ["1000 21000 21", "0 14000 21", "500 1900 3", f"{wrap - 4000} 10000 21"]
    found = [float(x) for x in calculate(program("pendule", "PENDULE"), calls)]
    assert found == pytest.approx([2.0, 1.4, 1.4, 1.4])


def test_the_round_trips_are_compared_with_20_percent() -> None:
    calls = [
        "0 700 1400 2100",
        "0 850 1400 2250",  # a magnet away from the lowest point
        "0 1 1000 1201",  # 1200 against 1000
        "0 1 1000 1202",
        "0 700 1400 2800",  # a passage is missing
    ]
    assert calculate(program("pendule", "PENDULE"), calls) == ["1", "1", "1", "0", "0"]


def test_a_series_counts_21_passages_and_records_the_period() -> None:
    world = run(World(swings(2000, 40)))
    assert world.name == "PENDULE.CSV"
    assert world.lines[0] == HEADER
    ((trial, passages, period),) = world.rows()
    assert (trial, passages) == ("1", "21")
    assert float(period) == pytest.approx(1.4, abs=0.005)
    assert ["Pendule", f"{period} s", "essai 1", "A : démarrer"] in world.shown()


def test_the_count_is_shown_as_the_series_goes() -> None:
    world = run(World(swings(2000, 21)))
    # The page of 20 is not drawn: drawing it could delay the reading of the last passage.
    for count in [*range(20), 21]:
        assert ["Pendule", f"{count}/21", "passages", "A : arrêter"] in world.shown()
    assert "20/21" not in world.texts()


@pytest.mark.parametrize("period", [800, 1000, 1400, 2000, 2500])
@pytest.mark.parametrize("offset", [0.0, 0.3, 0.9, 0.96])  # 0.96: passages 70 ms apart at 0.8 s
def test_the_display_never_delays_the_dates_of_the_period(period, offset) -> None:
    for phase in range(0, period, period // 8):
        world = run(World(real_swings(phase - period, period, offset)))
        ((_, _, shown),) = world.rows()
        assert float(shown) == pytest.approx(period / 1000, abs=0.0011), phase


@pytest.mark.parametrize("period", [800, 1400, 2500])
@pytest.mark.parametrize(("offset", "decay_s"), [(0.0, 20), (0.2, 30), (0.4, 60), (0.6, 100)])
def test_an_offset_magnet_and_the_damping_do_not_cancel_the_series(period, offset, decay_s) -> None:
    world = run(World(real_swings(1000, period, offset, decay_s=decay_s)))
    assert "Passage manqué" not in world.texts()
    assert float(world.rows()[0][2]) == pytest.approx(period / 1000, rel=0.01)


@pytest.mark.parametrize("offset", [-360, 360])
def test_two_passages_closer_than_a_page_do_not_cancel_the_series(offset) -> None:
    world = run(World(swings(1000, 40, half=400, offset=offset)))  # in turn 40 and 760 ms
    assert float(world.rows()[0][2]) == pytest.approx(0.8, abs=0.0011)


def test_the_first_press_does_not_wait_for_the_search_of_the_bus() -> None:
    assert run(World([], limit_ms=2000)).when("0/21") < 110


def test_a_magnet_passing_while_the_first_page_is_drawn_is_not_the_first_passage() -> None:
    for late in range(5, 100, 10):  # the press is read at about 100 ms, then the page is drawn
        world = run(World(swings(100 + late, 40)))
        assert float(world.rows()[0][2]) == pytest.approx(1.4, abs=0.0011)


def test_a_magnet_passing_while_the_page_is_drawn_after_a_return() -> None:
    for late in range(0, 700, 50):
        world = run(World(swings(1000 + late, 60), unplugged=[(5000, 9000)]))
        assert float(world.rows()[0][2]) == pytest.approx(1.4, abs=0.0011)


@pytest.mark.parametrize("offset", [0, 150, -150])
def test_a_missed_passage_cancels_the_series(offset) -> None:
    for missing in range(1, 21):
        magnet = swings(2000, 22, offset=offset)
        del magnet[missing]
        world = run(World(magnet))
        assert world.rows() == [], missing
        assert ["Pendule", "--", "Passage manqué", "A : démarrer"] in world.shown(), missing


@pytest.mark.parametrize("delay", [40, 120, 300])
def test_a_passage_told_twice_cancels_the_series(delay) -> None:
    magnet = swings(2000, 22)
    for double in range(20):
        world = run(World(sorted([*magnet, magnet[double] + delay])))
        assert world.rows() == [], double
        assert ["Pendule", "--", "Passage manqué", "A : démarrer"] in world.shown(), double


def test_a_short_unplugging_cancels_the_series() -> None:
    # The library does not see it: the passages of these 1.5 s are only missing.
    magnet = [t for t in swings(2000, 40) if not 9000 <= t < 10500]
    world = run(World(magnet, limit_ms=17000))
    assert world.rows() == []
    assert "Passage manqué" in world.texts()


def test_a_press_during_the_writing_does_not_start_a_series() -> None:
    world = run(World(swings(2000, 21), presses=[100, 16150]))
    assert len(world.rows()) == 1
    assert world.last()[2:] == ["essai 1", "A : démarrer"]


def test_a_passage_before_the_start_is_not_counted() -> None:
    world = run(World([50, *swings(9000, 21)]))
    assert float(world.rows()[0][2]) == pytest.approx(1.4, abs=0.005)


def test_the_first_passage_may_be_late() -> None:
    assert len(run(World(swings(20000, 21))).rows()) == 1


def test_no_passage_for_five_seconds_cancels_the_series() -> None:
    world = run(World(swings(2000, 20)))  # one passage is missing
    assert world.rows() == []
    last = 2000 + 19 * 700
    assert last + 5000 <= world.when("Série annulée") < last + 5100
    assert world.last() == ["Pendule", "--", "Série annulée", "A : démarrer"]


def test_a_stops_a_series_and_the_next_one_starts_from_zero() -> None:
    world = run(World(swings(1000, 60), presses=[100, 5000, 6000]))
    assert ["Pendule", "--", "Série arrêtée", "A : démarrer"] in world.shown()
    ((trial, passages, period),) = world.rows()
    assert (trial, passages) == ("1", "21")
    assert float(period) == pytest.approx(1.4, abs=0.005)


def test_a_press_before_the_first_passage_stops_the_series() -> None:
    assert 5000 <= run(World([], presses=[100, 5000])).when("Série arrêtée") < 5020


def test_two_series_are_numbered() -> None:
    world = run(World(swings(1000, 80), presses=[100, 20000]))
    assert [r[0] for r in world.rows()] == ["1", "2"]


def test_an_unplugged_module_restarts_the_series_when_it_is_back() -> None:
    world = run(World(swings(1000, 60), unplugged=[(5000, 9000)]))
    assert ["Pendule", "--", "Capteur absent", "A : arrêter"] in world.shown()
    ((_, passages, period),) = world.rows()
    assert passages == "21"
    assert float(period) == pytest.approx(1.4, abs=0.005)
    assert "nan" not in "".join(world.lines)


def test_a_stops_the_wait_for_the_module() -> None:
    world = run(World([], presses=[100, 5000], unplugged=[(-1000, 99999)]))
    assert 5000 <= world.when("Série arrêtée") < 5050
    assert world.rows() == []


@pytest.mark.parametrize("fault", ["disk", "disk_fails"])
def test_without_a_file_the_screen_says_so_and_the_series_go_on(fault) -> None:
    world = World(swings(3000, 80), presses=[2900, 25000])
    if fault == "disk":
        world.disk = False
    else:
        world.lines = [HEADER]  # the file is there, only the measures are refused
        world.disk_fails = True
    run(world)
    results = [p for p in world.shown() if p[2:] == ["sans fichier", "A : démarrer"]]
    assert len(results) == 2
    assert all(p[1].endswith(" s") for p in results)
    assert "1;21;1." in world.console
    assert "2;21;1." in world.console


def test_a_file_that_gets_full_is_told_and_the_series_go_on() -> None:
    world = World(swings(1000, 600, half=400), presses=range(100, 200000, 18000), limit_ms=200000)
    world.lines = [HEADER, "x" * (15890 - len(HEADER) - 2)]  # room for a few series only
    run(world)
    results = [p for p in world.shown() if p[-1] == "A : démarrer" and p[1].endswith(" s")]
    assert results[0][2] == "essai 1"
    assert results[-1][2] == "fichier plein"
    assert len("".join(line + "\n" for line in world.lines)) <= 16000
    assert f"\n{len(results)};21;0.8" in world.console


def test_a_full_file_at_the_start_is_told() -> None:
    world = World(swings(3000, 40), presses=[100, 1000])
    world.lines = [HEADER, "x" * 15950]
    run(world)
    assert len(world.lines) == 2
    assert "fichier plein" in world.texts()
