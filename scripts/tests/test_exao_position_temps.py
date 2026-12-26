# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests for examples/exao/position-temps, on a simulated board.

The cases are those of scripts/tests/test_position_temps.py of micropython-steami-sample.
"""

from __future__ import annotations

import math
import random
import re
import shutil

import pytest
from exao_mouvement import PERIOD_MS, SKETCHES, Calculation, build, run

pytestmark = pytest.mark.skipif(not shutil.which("g++"), reason="g++ is not installed")

START = "A : démarrer"
WRAP = (1 << 32) - 4000  # millis() goes back to 0 during the first series


@pytest.fixture(scope="module")
def program(tmp_path_factory):
    return build("position-temps", tmp_path_factory.mktemp("position-temps"))


@pytest.fixture(scope="module")
def analyse(program):
    calculation = Calculation(program)

    def result(times, distances, n):
        answer, *numbers = calculation(times, distances, n)
        return (answer, *map(int, numbers))

    yield result
    calculation.close()


@pytest.fixture
def play(program):
    def go(position, **scenario):
        scenario = {"presses": [1000], "screen_ms": 80, "write_ms": 300, "start": WRAP, **scenario}
        result = run(program, position, **scenario)
        for page in result.pages:
            assert len(page) <= 5
            for text in (page[0], *page[2:]):
                assert len(text) <= 14, text  # cut by the round screen
        return result

    return go


def sample(position, seconds, noise=0, lost=0, seed=1):
    """Times (ms) and distances (mm) as the sketch keeps them."""
    rng = random.Random(seed)
    times, distances = [], []
    t = rng.random() * PERIOD_MS
    while t < seconds * 1000:
        if rng.random() >= lost:
            times.append(round(t))
            distances.append(round(position(t) + rng.gauss(0, noise)))
        t += PERIOD_MS + rng.choice((0, 0, 0, 1))
    return times, distances, len(times)


def uniform(speed, length, begin=1500, origin=300):
    """At rest, then moving at `speed` (mm/s) along `length` mm, then at rest."""

    def position(ms):
        way = min(length, max(0, abs(speed) * (ms - begin) / 1000))
        return round(origin + (way if speed > 0 else -way))

    return position


def leaving(ms):
    """200 mm/s during 3 s, again every 25 s: a full series for each press of A."""
    return uniform(200, 600, begin=2000)(ms % 25000)


def speed_of(result):
    """The speed (mm/s) that a student finds again from the two points of the curve."""
    _, _, t1, x1, t2, x2 = result
    assert t2 > t1
    return 1000 * abs(x2 - x1) / (t2 - t1)


def no_speed(result, answer):
    return result[0] == answer and result[2:] == (0, 0, 0, 0)


@pytest.mark.parametrize("length, seconds", [(300, 1), (300, 3), (600, 1), (900, 3)])
@pytest.mark.parametrize("lost", [0, 0.1])
def test_a_uniform_motion_gives_its_speed(analyse, length, seconds, lost) -> None:
    errors = []
    for seed in range(60):
        speed = length / seconds * (-1 if seed % 2 else 1)
        position = uniform(speed, length, 800 + 11 * seed, 1250 if seed % 2 else 300)
        result = analyse(*sample(position, 5, 2, lost, seed))
        assert result[0] == ("s'approche" if seed % 2 else "s'éloigne")
        errors.append(abs(speed_of(result) * seconds / length - 1))
    assert sorted(errors)[30] <= 0.02 and max(errors) <= 0.06


@pytest.mark.parametrize("wrong", [-300, -100, 100, 300])
def test_one_wrong_measure_anywhere_changes_nothing(analyse, wrong) -> None:
    times, distances, n = sample(uniform(300, 600), 5, 2)
    for i in range(n):
        series = distances[:]
        series[i] += wrong
        assert speed_of(analyse(times, series, n)) == pytest.approx(300, rel=0.06)


def test_a_pause_in_the_middle_counts(analyse) -> None:
    def position(ms):
        return uniform(300, 600, 1000)(ms if ms < 2000 else max(2000, ms - 1000))

    for seed in range(20):
        result = analyse(*sample(position, 5, 2, seed=seed))
        assert speed_of(result) == pytest.approx(360 / 2.2, rel=0.03)


def test_the_speed_is_the_one_of_the_middle_of_the_way(analyse) -> None:
    def position(ms):
        u = min(1, max(0, (ms - 1000) / 1500))
        return 300 + 500 * (1 - math.cos(math.pi * u)) / 2

    truth = 300 / (1.5 * (math.acos(-0.6) - math.acos(0.6)) / math.pi)
    for seed in range(20):
        assert speed_of(analyse(*sample(position, 5, 2, seed=seed))) == pytest.approx(
            truth, rel=0.06
        )


def test_random_measures_give_no_speed(analyse) -> None:
    rng = random.Random(1)
    times = list(range(0, 38 * 130, 38))
    for low, high in ((300, 340), (300, 380), (300, 700), (1, 1300)):
        for _ in range(500):
            n = rng.randint(10, 130)
            result = analyse(times, [rng.randint(low, high) for _ in range(n)], n)
            assert result[0] in ("Immobile", "Aller-retour", "Trop agité", "Trop rapide")
            assert no_speed(result, result[0])


def test_any_series_gives_an_answer_within_its_duration(analyse) -> None:
    """Steps, holes, wrong measures, equal times: no memory error, two points of the series."""
    rng = random.Random(2)
    for _ in range(3000):
        times, distances = [], []
        t, mm = 0, rng.randint(1, 1300)
        n = rng.randint(10, 200)
        for _ in range(n):
            times.append(t)
            distances.append(mm)
            t += rng.choice((0, 1, 38, 38, 38, 290))
            mm = min(1300, max(1, mm + rng.choice((0, 0, 5, 20, -5, 40, 600, -600))))
        answer, _, t1, _, t2, _ = analyse(times, distances, n)
        if answer.startswith("s'"):
            assert 0 <= t1 < t2 <= times[-1]
        else:
            assert t1 == t2 == 0


def test_the_answers_without_speed(analyse) -> None:
    def back(ms):
        return uniform(300, 300)(ms) if ms < 2500 else uniform(-300, 80, 2500, 600)(ms)

    for seed in range(20):
        assert no_speed(analyse(*sample(lambda ms: 700, 5, 5, seed=seed)), "Immobile")
        assert no_speed(analyse(*sample(back, 5, 2, seed=seed)), "Aller-retour")
        jump = sample(lambda ms: 300 if ms < 2000 else 900, 5, 2, seed=seed)
        assert no_speed(analyse(*jump), "Trop rapide")
        quick = sample(uniform(2000, 300, 1000 + 7 * seed), 5, 2, seed=seed)
        assert no_speed(analyse(*quick), "Trop rapide")
    assert no_speed(analyse([7] * 30, list(range(300, 900, 20)), 30), "Trop rapide")


@pytest.mark.parametrize("jump", ["hand first", "wall last", "hand and wall"])
def test_a_jump_added_to_a_true_motion_gives_no_speed(analyse, jump) -> None:
    """The hand that pressed A, or the wall behind the mobile."""
    for seed in range(40):
        hand = 200 + 10 * seed if "hand" in jump else 0
        wall = 3000 + 30 * seed if "wall" in jump else 9999

        def position(ms, hand=hand, wall=wall):
            if ms < hand:
                return 100
            return 1200 if ms >= wall else 300 + min(300, max(0, ms - 1000) * 0.2)

        assert no_speed(analyse(*sample(position, 5, 2, seed=seed)), "Trop rapide")


def ramp(steps, length=600):
    """A motion of `steps` equal steps, 38 ms each, between two rests of 20 measures."""
    way = [length * k // steps for k in range(steps + 1)]
    distances = [300] * 20 + [300 + mm for mm in way] + [300 + length] * 20
    return [PERIOD_MS * k for k in range(len(distances))], distances, len(distances)


def test_the_limits_of_the_answers(analyse) -> None:
    """On each side of SEUIL_MM, SAUT, POINTS_MIN and BRUITS."""
    assert analyse(*ramp(40, 48))[0] == "Immobile"
    assert analyse(*ramp(40, 52))[0] == "s'éloigne"
    assert speed_of(analyse(*ramp(10, 920))) == pytest.approx(2420, rel=0.02)
    assert no_speed(analyse(*ramp(10, 980)), "Trop rapide")  # 2.6 mm per ms
    assert speed_of(analyse(*ramp(7))) == pytest.approx(2256, rel=0.02)
    assert no_speed(analyse(*ramp(6)), "Trop rapide")  # three measures between the two points
    for wrong, answer in ((110, "s'éloigne"), (140, "Trop agité")):  # one measure out of five
        times, distances, n = ramp(40, 200)
        distances = [mm + (wrong if i % 5 == 2 else 0) for i, mm in enumerate(distances)]
        assert analyse(times, distances, n)[0] == answer


def test_a_series_almost_all_wrong_is_not_a_still_target(analyse) -> None:
    """Four good measures only: too few to throw the others away."""
    distances = [1166, 130, 523, 242, 1015, 921, 968, 778, 430, 193]
    assert analyse(list(range(0, 380, 38)), distances, 10)[0] == "Trop agité"


def test_wrong_measures_count_no_more_than_missing_ones(analyse) -> None:
    times, distances, n = ramp(40)
    for i in range(n - 1):
        series = distances[:]
        series[i] += 700
        series[i + 1] += 700
        keep = [k for k in range(n) if not i <= k <= i + 1]
        missing = [times[k] for k in keep], [distances[k] for k in keep], len(keep)
        assert analyse(times, series, n) == analyse(*missing), i


def test_a_series_gives_the_speed_and_the_file(play) -> None:
    result = play(leaving)
    title, value, ways, times, last = result.pages[-1]
    assert (title, last) == ("Position-temps", START)
    x1, x2 = map(int, re.fullmatch(r"(\d+) à (\d+) mm", ways).groups())
    t1, t2 = map(int, re.fullmatch(r"(\d+) à (\d+) ms", times).groups())
    assert (x1, x2) == (pytest.approx(420, abs=3), pytest.approx(780, abs=3))
    speed = f"{100 * (x2 - x1) / (t2 - t1):.1f}"
    assert value == f"{speed} cm/s s'éloigne"
    assert float(speed) == pytest.approx(20, rel=0.02)
    assert f"À 20 % : {x1} mm à {t1} ms ; à 80 % : {x2} mm à {t2} ms\n" in result.console
    assert result.name == "POSITION.CSV"
    assert result.data.startswith("temps_ms;distance_mm\n0;")
    rows = result.numbers()
    assert 125 <= len(rows) <= 132
    assert {b[0] - a[0] for a, b in zip(rows, rows[1:])} == {PERIOD_MS}  # nothing delays a measure
    assert ["Position-temps", "...", "Mesure", "A : arrêter"] in result.pages


def test_the_small_screen_has_a_short_title_and_a_higher_value(play) -> None:
    """On 128 px the whole title is cut, and the unit covers the first detail."""
    large, small = play(leaving), play(leaving, width=128)
    assert (large.shift, small.shift) == (0, -10)
    # The pages of releve ("Relevé") are the same.
    titles = {"Position-temps": "Position"}
    assert small.pages == [[titles.get(page[0], page[0]), *page[1:]] for page in large.pages]
    assert large.pages != small.pages


def test_the_sensor_is_set_as_in_micropython(play) -> None:
    """The writes of VL53L1X.set_continuous(33, mode='short'), for a chip whose clock is 0x234."""
    assert sorted(play(leaving, presses=[], limit=500).registers) == sorted(
        "008700 000809 000b00 004b14 006938 005e00d607006e05 007807050606 006c000059ff 008740".split()
    )


@pytest.mark.parametrize("status", [5, 6, 7, 19])  # out of phase, too noisy, wrapped, merged
def test_a_doubtful_measure_is_lost_even_with_a_likely_distance(play, status) -> None:
    result = play(leaving, statuses=[status, 9, 9, 9, 9])
    lost = play(lambda ms: -1 if ms // PERIOD_MS % 5 == 0 else leaving(ms))
    assert (result.data, result.pages) == (lost.data, lost.pages)
    assert result.pages[-1][4].endswith(" perdues")


def test_a_distance_of_zero_is_a_lost_measure(play) -> None:
    result = play(lambda ms: 0 if ms // PERIOD_MS % 5 == 0 else leaving(ms))
    lost = play(lambda ms: -1 if ms // PERIOD_MS % 5 == 0 else leaving(ms))
    assert (result.data, result.pages) == (lost.data, lost.pages)


def test_the_two_ways_of_telling_a_measure_are_read(play) -> None:
    result = play(leaving, polarity=1)
    assert (result.data, result.pages) == (play(leaving).data, play(leaving).pages)
    assert len(result.rows()) >= 125


def test_nothing_is_measured_before_a(play) -> None:
    result = play(leaving, presses=[])
    assert result.measures == 0
    assert result.pages == [["Position-temps", "--", START]]


def test_a_press_during_the_start_does_not_count(play) -> None:
    result = play(leaving, presses=[0])
    assert result.measures == 0
    assert result.pages == [["Position-temps", "--", START]]


def test_a_stops_the_measure_and_keeps_what_was_measured(play) -> None:
    result = play(leaving, presses=[1000, 5000])
    assert 3500 < result.numbers()[-1][0] < 4000
    assert " cm/s " in result.pages[-1][1]


def test_a_press_during_the_writing_does_not_start_another_series(play) -> None:
    rows = play(leaving, presses=[1000, 7500]).numbers()
    assert [row[0] for row in rows].count(0) == 1


def test_a_series_stopped_at_once_is_not_written(play) -> None:
    result = play(leaving, presses=[1000, 1200])
    assert result.rows() == []
    assert result.pages[-1] == ["Position-temps", "--", "Série courte", START]


@pytest.mark.parametrize("end", [3500, 99999])
def test_a_target_out_of_sight_gives_no_speed_but_keeps_the_points(play, end) -> None:
    result = play(lambda ms: -1 if 3000 < ms < end else leaving(ms))
    assert result.pages[-1][1:3] == ["--", "Trop loin"]
    assert len(result.rows()) > 45


def test_lost_measures_give_no_point_and_are_counted_when_many(play) -> None:
    result = play(lambda ms: -1 if ms // PERIOD_MS % 5 == 0 else leaving(ms))
    assert all(mm > 0 and mm != 555 for _, mm in result.numbers())
    assert result.pages[-1][4] in ("26 perdues", "27 perdues")
    result = play(lambda ms: -1 if ms // PERIOD_MS % 20 == 0 else leaving(ms))
    assert result.pages[-1][4] == START


@pytest.mark.parametrize("every, told", [(9, True), (11, False)])  # 11 %, 9 %
def test_more_than_10_percent_of_lost_measures_are_told(play, every, told) -> None:
    result = play(lambda ms: -1 if ms // PERIOD_MS % every == 0 else leaving(ms))
    assert result.pages[-1][4].endswith(" perdues") == told


@pytest.mark.parametrize("lost, answer", [(6, " cm/s "), (8, "Trop loin")])  # 266 ms, 342 ms
def test_the_longest_time_without_the_target(play, lost, answer) -> None:
    result = play(lambda ms: -1 if 100 <= ms // PERIOD_MS < 100 + lost else leaving(ms))
    assert answer in " ".join(result.pages[-1])


def test_the_smallest_series(play) -> None:
    """The press of A that ends the series comes 38 ms later each time."""
    sizes = []
    for k in range(6, 14):
        result = play(lambda ms: 700, presses=[1000, 1000 + PERIOD_MS * k])
        sizes.append(len(result.rows()))
        assert result.pages[-1][2] == ("Immobile" if sizes[-1] else "Série courte")
    assert min(size for size in sizes if size) == 10 and 0 in sizes


def test_the_file_and_the_losses_come_before_the_calculation(play) -> None:
    result = play(
        lambda ms: -1 if ms // PERIOD_MS % 5 == 0 else leaving(ms), presses=[3000], disk=0
    )
    page = result.pages[-1]
    assert page[1].endswith(" cm/s s'éloigne")
    assert page[2] == "sans fichier" and page[3].endswith(" perdues") and len(page) == 4
    assert " mm à " in result.console


def test_without_sensor_nothing_is_measured(play) -> None:
    result = play(leaving, sensor=0, presses=[1000, 3000])
    assert result.measures == 0 and result.rows() == []
    assert result.pages[-1] == ["Position-temps", "--", "Pas de capteur", START]


@pytest.mark.parametrize("silence_ms", [1, 50, 100])  # refused at once, bus stuck
def test_a_sensor_that_stops_answering_is_told_and_set_again(play, silence_ms) -> None:
    result = play(
        leaving, silences=[3500, 20000], silence_ms=silence_ms, presses=[1000, 26000], limit=60000
    )
    answers = [page for page in result.pages if START in page][1:]
    assert answers[0][1:3] == ["--", "Pas de capteur"]
    assert " cm/s " in answers[-1][1]
    assert [row[0] for row in result.numbers()].count(0) == 2  # the first points are kept


def test_a_short_silence_ends_the_series_but_one_refused_read_does_not(play) -> None:
    result = play(leaving, silences=[3000, 3400])
    assert result.pages[-1][1:3] == ["--", "Pas de capteur"]
    assert result.numbers()[-1][0] < 2100
    assert " cm/s " in play(leaving, silences=[3000, 3015]).pages[-1][1]


def test_reads_refused_from_time_to_time_do_not_end_the_series(play) -> None:
    silences = [ms + shift for ms in range(2500, 5500, 500) for shift in (0, 15)]
    result = play(leaving, silences=silences)
    assert " cm/s " in result.pages[-1][1]
    assert result.numbers()[-1][0] > 4800


def test_a_sensor_that_answers_but_measures_no_more_is_told(play) -> None:
    result = play(leaving, stops=[3500, 99999])
    assert result.pages[-1][1:3] == ["--", "Pas de capteur"]
    assert len(result.rows()) > 50


def test_a_refused_write_is_told_and_the_next_series_tries_again(play) -> None:
    result = play(leaving, presses=[1000, 26000], writes_left=3, repair=26000)
    assert any(" cm/s " in page[1] and "incomplet" in page for page in result.pages)
    assert " cm/s " in result.pages[-1][1] and result.pages[-1][4] == START


def test_a_full_file_is_told_and_the_program_goes_on(play) -> None:
    presses = [1000 + 25000 * k for k in range(15)]
    result = play(leaving, presses=presses, limit=presses[-1] + 24000)
    pages = [page for page in result.pages if " cm/s " in page[1]]
    # The number of whole series that the head of the sketch gives.
    assert ["fichier plein" in page for page in pages] == [False] * 13 + [True] * 2
    assert 15400 < len(result.data) <= 16000


def test_ressort_holds_the_same_copy_of_the_fast_sensor() -> None:
    for name in ("distance_rapide.h", "distance_rapide.cpp"):
        copies = [(SKETCHES / key / name).read_bytes() for key in ("position-temps", "ressort")]
        assert copies[0] == copies[1], name
