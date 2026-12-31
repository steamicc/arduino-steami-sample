# SPDX-License-Identifier: GPL-3.0-or-later
"""examples/exao/eolienne-levage, with the cases of test_eolienne_levage.py of
micropython-steami-sample.
"""

from __future__ import annotations

import random
from itertools import pairwise

import pytest
from exao_aimant import HAS_COMPILER, calculate, program
from exao_aimant import World as AnyWorld

pytestmark = pytest.mark.skipif(not HAS_COMPILER, reason="g++ is not installed")


# --- the calculation alone -------------------------------------------------------------------


def results(*calls):
    return calculate(program("eolienne-levage", "LEVAGE"), list(calls))


def rise(times, values, n=None, what="montee"):
    """(start, end, height at the start, at the end) of the rise, or None."""
    n = len(values) if n is None else n
    (found,) = results(" ".join(str(x) for x in [what, n, *times, *values]))
    return None if found == "none" else tuple(int(x) for x in found.split())


def test_the_power_of_50_g_lifted_1_m_in_2_s() -> None:
    found = [float(x) for x in results("puissance 0.05 1000 2000", "puissance 0.1 500 10000")]
    assert found == pytest.approx([245.25, 49.05])


def heights(rest_s, rise_s, top_mm, still_s, step_ms=200):
    times = list(range(0, int((rest_s + rise_s + still_s) * 1000) + 1, step_ms))
    values = [round(top_mm * min(1, max(0, (t / 1000 - rest_s) / rise_s))) for t in times]
    return times, values


def test_the_rise_goes_from_the_end_of_the_rest_to_the_start_of_the_stillness() -> None:
    times, values = heights(3, 10, 500, 2)
    start, end, low, high = rise(times, values)
    assert 2800 <= times[start] <= 3400  # neither the wait before the wind...
    assert 12600 <= times[end] <= 13200  # ... nor the 2 s of stillness
    assert (high - low) / (times[end] - times[start]) == pytest.approx(0.05, rel=0.02)


def test_an_isolated_wrong_measure_changes_neither_bound() -> None:
    times, values = heights(3, 10, 500, 2)
    clean = rise(times, values)[:2]
    values[5] = 900
    values[len(values) - 5] = 0
    assert rise(times, values)[:2] == clean


def test_a_mass_back_at_its_start_has_no_rise() -> None:
    values = [0, 0, 50, 150, 200, 100, 0, 0, 0, 0, 0, 0]
    assert rise(range(0, 2400, 200), values) is None


def test_a_rise_already_done_at_the_first_measure_has_no_bounds() -> None:
    assert rise(range(0, 2400, 200), [100] * 12) is None


def at(times, *points):
    """Heights (mm) at `times` along straight lines between (time in s, height) points."""
    values = []
    for t in times:
        t /= 1000
        value = points[-1][1]
        for (t0, h0), (t1, h1) in pairwise(points):
            if t < t1:
                value = h0 + (h1 - h0) * max(0, t - t0) / (t1 - t0)
                break
        values.append(round(value))
    return values


def measured(seconds, *points):
    """(height in mm, duration in ms) of the rise found along `points`, or None."""
    times = range(0, int(seconds * 1000) + 1, 200)
    found = rise(times, at(times, *points), what="orienter")
    if found is None:
        return None
    start, end, low, high = found
    return high - low, times[end] - times[start]


def assert_speed(result, speed, height):
    assert result is not None
    assert result[0] == pytest.approx(height, abs=25)
    assert result[0] / result[1] * 1000 == pytest.approx(speed, rel=0.03)


@pytest.mark.parametrize("sign", [1, -1])
@pytest.mark.parametrize("shift", [11, 15, 29, -11, -15, -29])
def test_a_shift_before_the_rise_is_not_part_of_it(shift, sign) -> None:
    top = 485 + shift
    # just after the height 0, then 3 s after the start with the wind 9 s later
    early = [(0, 0), (0.2, shift), (6, shift), (15.7, top)]
    late = [(3, 0), (3.2, shift), (12, shift), (21.7, top)]
    for points in early, late:
        points = [(t, sign * h) for t, h in points]
        assert_speed(measured(points[-1][0] + 2.2, *points), 50, 485)


def test_a_rest_a_little_longer_than_one_second_is_the_new_start() -> None:
    # at rest 1.2 s after a shift, then a rise at 50 mm/s
    points = [(3, 0), (3.2, 25), (4.4, 25), (14.1, 510)]
    assert_speed(measured(16.4, *points), 50, 485)


def test_a_wrong_height_0_below_the_rest_is_corrected() -> None:
    assert_speed(measured(13.2, (0, 100), (1.6, 100), (11, 570)), 50, 470)


def test_a_wrong_height_0_beyond_the_arrival_gives_no_power() -> None:
    assert measured(12.2, (0, 500), (2, 500), (10, 100)) is None


def test_a_hand_removed_at_once_is_not_a_rise() -> None:
    assert measured(3, (0, 0), (0.2, 500)) is None


def test_a_rise_that_starts_at_once_after_a_shift_gives_no_power() -> None:
    assert measured(12.2, (0, 20), (0.4, 20), (10, 500)) is None


def test_a_short_stop_during_the_rise_is_part_of_it() -> None:
    height, duration = measured(16.8, (3, 0), (7, 200), (8.5, 200), (14.5, 500))
    assert height == pytest.approx(490, abs=15)
    assert 11000 <= duration <= 11600


def test_a_mass_that_comes_down_before_it_stops_gives_no_power() -> None:
    assert measured(14.2, (3, 0), (4, 500), (12, 200)) is None
    # a small swing back, under SEUIL_DEPART_MM, is accepted
    assert measured(15.4, (3, 0), (13, 500), (13.2, 480)) is not None


def test_the_array_beyond_the_measures_is_ignored() -> None:
    times, values = heights(3, 10, 500, 2)
    more = [0] * 50
    assert rise(times + more, values + more, n=len(values)) == rise(times, values)


# --- the whole program -----------------------------------------------------------------------


class World(AnyWorld):
    """The mass is at distance(t) in mm (-1: not seen); a measure is ready every 200 ms."""

    def __init__(self, distance, turns=(), presses=(1000,), limit_ms=40000):
        super().__init__(turns, presses, limit_ms, distance=distance)
        self.search_ms = 0
        self.write_ms = 0


def run(world: World) -> World:
    return world.run(program("eolienne-levage", "LEVAGE"))


def lift(start=5000, end=15000, top=500, first=800, sign=-1):
    """A mass that rises from `start` to `end` (ms); the distance goes from `first`."""

    def distance(now):
        return first + sign * round(top * min(1, max(0, (now - start) / (end - start))))

    return distance


TURNS = range(5100, 15000, 1000)  # 10 turns during the rise


def milliwatts(page):
    value, unit = page[1].split()
    assert unit == "mW"
    return float(value)


@pytest.mark.parametrize("first,sign", [(800, -1), (200, 1)])
def test_a_lift_shows_the_power_and_records_the_rise(first, sign) -> None:
    world = run(World(lift(first=first, sign=sign), TURNS))
    assert world.lines[0] == "temps_ms;hauteur_mm;tours"
    data = [[int(x) for x in row] for row in world.rows()]
    assert data[0][1:] == [0, 0]
    assert data[-1][1] == 500
    assert data[-1][2] == 10
    assert [r[0] for r in data] == sorted(r[0] for r in data)
    # 0.05 kg x 9.81 x 0.5 m / 10 s = 24.5 mW
    assert milliwatts(world.last()) == pytest.approx(24.5, rel=0.03)
    assert world.last()[3] in ("9 tours", "10 tours")
    assert world.blocked_reads == 0


def test_the_run_ends_about_two_seconds_after_the_mass_stops() -> None:
    world = run(World(lift(), TURNS))
    saved = next(t for t, page in world.pages if "Enregistrement" in page)
    assert 16500 <= saved <= 17800


def test_a_noisy_sensor_does_not_prevent_the_end() -> None:
    noise = random.Random(3)
    clean = lift()
    world = run(World(lambda now: clean(now) + noise.randint(-4, 4), TURNS))
    assert milliwatts(world.last()) == pytest.approx(24.5, rel=0.1)


def test_a_wrong_measure_on_a_bound_does_not_change_the_height() -> None:
    clean = lift()
    for bad in range(4600, 5600, 200):  # around the start of the rise
        world = run(World(lambda now, bad=bad: 300 if bad <= now < bad + 200 else clean(now), TURNS))
        assert milliwatts(world.last()) == pytest.approx(24.5, rel=0.05)


def test_two_fast_turns_between_two_distances_both_count() -> None:
    turns = range(5100, 15000, 100)  # 10 turns per second, twice as many as distances
    world = run(World(lift(), turns))
    assert int(world.rows()[-1][2]) >= 95


def test_a_magnet_passing_before_the_wind_is_not_counted() -> None:
    world = run(World(lift(), [1500, *TURNS]))  # one during « Ne pas bouger »
    assert world.when("Ne pas bouger") < 1500 < world.when("Lancer le vent")
    assert world.rows()[0][2] == "0"
    assert world.rows()[-1][2] == "10"


def test_the_rest_does_not_end_the_run_before_the_rise() -> None:
    world = run(World(lift(start=20000, end=30000), range(20100, 30000, 1000)))
    assert milliwatts(world.last()) == pytest.approx(24.5, rel=0.03)


def test_no_rise_until_the_longest_time_records_nothing() -> None:
    world = run(World(lambda now: 800, limit_ms=80000))
    assert world.last()[1:3] == ["--", "Pas de montée"]
    assert world.rows() == []


def test_a_rise_longer_than_the_longest_time_is_recorded_without_power() -> None:
    world = run(World(lift(end=205000, top=2000, first=2500), limit_ms=80000))
    assert world.last()[1:3] == ["--", "Durée max."]
    assert 0 < int(world.rows()[-1][0]) <= 60300


def test_a_sensor_twice_as_fast_has_room_until_the_longest_time() -> None:
    world = World(lift(end=205000, top=2000, first=2500), limit_ms=80000)
    world.period_ms = 100
    run(world)
    assert world.last()[1:3] == ["--", "Durée max."]
    assert len(world.rows()) > 400
    assert int(world.rows()[-1][0]) >= 59500


def test_a_mass_that_falls_back_has_no_power() -> None:
    def distance(now):
        return 800 if now < 5000 or now > 6500 else 500

    world = run(World(distance))
    assert world.last()[1:3] == ["--", "À recommencer"]
    assert world.rows()


def test_a_stops_the_run_at_once_and_nothing_is_written() -> None:
    world = run(World(lift(), TURNS, presses=[1000, 9000]))
    assert world.last()[1:3] == ["--", "Arrêté"]
    assert world.pages[-1][0] <= 9200
    assert world.rows() == []


def test_a_stops_the_measure_of_the_start_too() -> None:
    world = run(World(lambda now: -1, presses=[1000, 1500]))
    assert world.last()[2] == "Arrêté"
    assert world.pages[-1][0] <= 1700


def test_a_press_during_the_writing_does_not_start_a_run() -> None:
    world = World(lift(start=8000, end=18000), TURNS, limit_ms=60000)
    world.presses = [4000, 21500]
    world.write_ms = 500  # several blocks
    run(world)
    assert 19500 < world.when("Enregistrement") < 21500 < world.pages[-1][0]
    assert world.last()[1].endswith("mW")
    assert world.shown().count(["Levage éolien", "...", "Ne pas bouger", "A : arrêter"]) == 1


def test_without_magnet_module_the_run_does_not_start_then_works_once_plugged() -> None:
    world = World(lift(), TURNS, presses=[1000])
    world.unplugged = [(0, 3000)]
    run(world)
    assert world.last()[1:] == ["--", "Magnet Sensor", "non branché"]
    assert world.rows() == []
    world = World(lift(), TURNS, presses=[1000, 3500])
    world.unplugged = [(0, 3000)]
    run(world)
    assert world.last()[1].endswith("mW")


def test_magnet_module_unplugged_during_the_rise() -> None:
    world = World(lift(), TURNS)
    world.unplugged = [(8000, 11000)]
    run(world)
    assert "nan" not in "".join(world.lines)
    assert "-1" not in "".join(world.lines)
    times = [int(row[0]) for row in world.rows()]
    assert max(b - a for a, b in pairwise(times)) >= 2800  # no line meanwhile
    assert "tours : --" in world.texts()
    assert world.last()[1].endswith("mW")
    assert world.last()[3] == "tours : --"


def test_without_target_at_the_start_the_run_does_not_start() -> None:
    world = run(World(lambda now: -1))
    assert world.last()[1:3] == ["--", "Pas de cible"]
    assert 5000 <= world.pages[-1][0] < 5300  # 4 s after the press
    assert world.rows() == []


def test_without_distance_sensor_the_run_does_not_start() -> None:
    world = World(lambda now: 800)
    world.chip = False
    run(world)
    assert world.last()[1:3] == ["--", "Pas de cible"]


def test_a_target_lost_for_a_while_shows_dashes_and_resumes() -> None:
    clean = lift()
    world = run(World(lambda now: -1 if 8000 <= now < 10000 else clean(now), TURNS))
    live = [page for t, page in world.pages if 8500 <= t < 10000]
    assert live and all(page[1] == "--" for page in live)
    assert "-1" not in "".join(world.lines)
    assert milliwatts(world.last()) == pytest.approx(24.5, rel=0.03)


def test_a_chip_that_never_says_ready_is_still_read() -> None:
    world = World(lift(start=8000, end=18000), TURNS)
    world.never_ready = True
    run(world)
    assert world.blocked_reads > 0
    assert world.last()[1].endswith("mW")


def shifted(shift, from_ms, start, speed=50, top=485, first=800):
    """At rest at `first`, shifted by `shift` mm at `from_ms`, then a rise at `speed` mm/s."""

    def distance(now):
        height = min(top, max(0, (now - start) * speed / 1000))
        return first - round(height + (shift if now >= from_ms else 0))

    return distance


@pytest.mark.parametrize("shift", [15, -15])
@pytest.mark.parametrize("from_ms,start", [(2600, 9000), (5500, 14500)])
def test_a_shift_before_the_wind_does_not_change_the_power(shift, from_ms, start) -> None:
    world = run(World(shifted(shift, from_ms, start), TURNS))
    assert milliwatts(world.last()) == pytest.approx(24.5, rel=0.04)
    data = [[int(x) for x in row] for row in world.rows()]
    assert data[-1][1] == 485 + shift


def test_a_hand_seen_as_the_height_0_gives_no_power() -> None:
    # the hand is at 300 mm during « Ne pas bouger », the mass at 800 mm then rises to 400 mm
    def distance(now):
        return 300 if now < 2150 else 800 - round(min(400, max(0, (now - 3000) / 20)))

    world = run(World(distance, TURNS))
    assert world.last()[1:3] == ["--", "À recommencer"]
    assert world.rows()


def test_a_mass_that_comes_down_in_part_has_no_power() -> None:
    def distance(now):
        return 800 - round(
            min(500, max(0, (now - 5000) / 2), max(200, 500 - (now - 6000) * 0.0375))
        )

    world = run(World(distance, TURNS))
    assert world.last()[1:3] == ["--", "À recommencer"]


def test_a_full_file_is_said_and_the_program_goes_on() -> None:
    second = lift(start=30000, end=40000)
    clean = lift()
    world = World(
        lambda now: clean(now) if now < 22000 else second(now),
        presses=[1000, 26000],
        limit_ms=60000,
    )
    world.lines = ["temps_ms;hauteur_mm;tours"] + ["1;2;3456789"] * 1312  # 15 770 bytes
    run(world)
    results = [page for _, page in world.pages if page[1].endswith(" mW")]
    assert len(results) == 2  # the second run is measured too
    for page in results:
        assert milliwatts(page) == pytest.approx(24.5, rel=0.03)
        assert page[3] == "fichier plein"
    assert len("\n".join(world.lines)) < 16000


@pytest.mark.parametrize("disk,fails", [(False, False), (True, True)])
def test_without_file_the_screen_says_so_and_the_power_is_given(disk, fails) -> None:
    world = World(lift(), TURNS)
    world.disk, world.disk_fails = disk, fails
    world.presses = [3000]  # after the message of the recorder
    run(world)
    assert world.last()[1].endswith("mW")
    assert world.last()[3] == "sans fichier"


def test_two_runs_in_a_row() -> None:
    first, second = lift(), lift(start=30000, end=40000)

    def distance(now):
        return first(now) if now < 22000 else second(now)

    turns = list(TURNS) + [t + 25000 for t in TURNS]
    world = run(World(distance, turns, presses=[1000, 26000], limit_ms=60000))
    data = world.rows()
    assert [row[0] for row in data].count(data[0][0]) >= 1
    starts = [i for i in range(1, len(data)) if int(data[i][0]) < int(data[i - 1][0])]
    assert len(starts) == 1
    assert data[starts[0]][2] == "0"  # the turns start again from 0
